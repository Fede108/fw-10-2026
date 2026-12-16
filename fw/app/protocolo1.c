#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "protocolo.h"

#define OPCODE_LEN      1
#define STATUS_LEN      1
#define CRC_LEN         1
#define MIN_LENGTH      (OPCODE_LEN + CRC_LEN)
#define MAX_REQ_LENGTH  (MAX_REQUEST + OPCODE_LEN + CRC_LEN)       // opcode + data + crc
#define MAX_RES_LENGTH  (MAX_RESPONSE + OPCODE_LEN + CRC_LEN + STATUS_LEN)       // opcode + status + data + crc

#define RX_OPCODE_IDX   0

#define RX_PAD      3
#define TX_PAD      2
#define WORDS(n)    (((n) + 3) / 4)

typedef enum {
    RX_HDR0, RX_HDR1, RX_LEN_LSB, RX_LEN_MSB, RX_PAYLOAD, RX_FOOTER0, RX_FOOTER1
} rx_state_t;

typedef union {
    struct {                            
        uint8_t pad_f[RX_PAD];
        uint8_t frame[MAX_REQ_LENGTH];      // opcode | data | crc
    };
    struct {                             
        uint8_t  pad[RX_PAD];
        uint8_t  opcode;                    // byte 3
        uint32_t data[WORDS(MAX_REQUEST + CRC_LEN)];    // byte 4: data + crc
    };
} rx_payload_t;

typedef struct {
    rx_state_t   state;
    uint16_t     length;
    uint16_t     idx;
    uint8_t      status;
    uint8_t      ready;
    uint8_t      prev_byte;
    uint8_t      crc;                       // CRC: running crc of opcode + data
    rx_payload_t payload;
} rx_packet;

typedef enum {
    TX_HDR0, TX_HDR1, TX_LEN_LSB, TX_LEN_MSB, TX_PAYLOAD, TX_FOOTER0, TX_FOOTER1
} tx_state_t;

typedef union {
    struct {                               
        uint8_t pad_f[TX_PAD];
        uint8_t frame[MAX_RES_LENGTH];      // opcode | status | data | crc
    };
    struct {                              
        uint8_t  pad[TX_PAD];
        uint8_t  opcode;                    // byte 2
        uint8_t  status;                    // byte 3
        uint32_t data[WORDS(MAX_RESPONSE + CRC_LEN)];   // byte 4: data + crc
    };
} tx_payload_t;

typedef struct {
    tx_state_t   state;
    uint16_t     length;
    uint16_t     idx;
    uint8_t      pending;
    uint8_t      crc;                       // CRC: running crc of opcode + status + data
    tx_payload_t payload;
} tx_packet;

static rx_packet rx;
static tx_packet tx;
static command_execute_fn cmd_exec = NULL;

void set_cmd_executor(command_execute_fn c)
{ 
    cmd_exec = c; 
}

void req_reset()
{
    rx.state   = RX_HDR0;
    rx.status  = STATUS_OK;
    rx.length  = 0;
    rx.ready   = 0;
    rx.idx     = 0;
    rx.payload.opcode = 0;
}

static inline uint8_t is_hdr(uint8_t prev, uint8_t b)
{
    return prev == PKT_HEADER_0 && b == PKT_HEADER_1;
}

static void rx_finish(uint8_t status, uint8_t b)
{
    rx.status = status;
    rx.ready  = 1;
    rx.state  = (b == PKT_HEADER_0) ? RX_HDR1 : RX_HDR0;
}

static void rx_abort_frame(void)
{
    if (rx.state == RX_PAYLOAD || rx.state == RX_FOOTER0) {
        if(rx.idx <= RX_OPCODE_IDX + 1) 
            rx.payload.opcode = 0; // la trama interrumpida no llego a enviar un opcode
    }
    rx.status = STATUS_ERROR_LENGTH;
    rx.ready  = 1;
    rx.length = 0;
    rx.state  = RX_LEN_LSB;
}

int req_put_byte(uint8_t b)
{
    if (rx.ready) return -1;

    uint8_t prev = rx.prev_byte;
    rx.prev_byte = b;

    switch (rx.state) {
        case RX_HDR0:
            req_reset();
            if (b == PKT_HEADER_0) 
                rx.state = RX_HDR1;
            break;

        case RX_HDR1:
            if (b == PKT_HEADER_1) 
                rx.state  = RX_LEN_LSB;
            
            else if (b != PKT_HEADER_0)   
                rx.state = RX_HDR0;
            
            break;

        case RX_LEN_LSB:
            rx.idx = 0;
            rx.crc = STR_CRC8_INIT;         // CRC: restart for every frame (also after rx_abort_frame)
            rx.payload.opcode = 0;
            rx.length = b;
            rx.state  = RX_LEN_MSB;
            break;

        case RX_LEN_MSB:
            if (is_hdr(prev, b)) {
                rx_abort_frame();
                break;
            }
            rx.length |= (uint16_t)b << 8;
            if (rx.length < MIN_LENGTH || rx.length > MAX_REQ_LENGTH) {
                rx_finish(STATUS_ERROR_LENGTH, b);
                rx.length = 0;       // indica que fue un error del parametro length y no del footer 
            } 
            else 
                rx.state = RX_PAYLOAD;
            
            break;

        case RX_PAYLOAD:
            if (is_hdr(prev, b)) {
                rx_abort_frame();
                break;
            }
            if (rx.idx < rx.length - CRC_LEN)               // CRC: opcode + data only, not the crc byte
                rx.crc = str_crc8_update(rx.crc, &b, 1);
            rx.payload.frame[rx.idx++] = b;
            if (rx.idx == rx.length)
                rx.state = RX_FOOTER0;
            break;

        case RX_FOOTER0:
            if (is_hdr(prev, b))
                rx_abort_frame();
            else if (b == PKT_FOOTER_0)
                rx.state = RX_FOOTER1;
            else
                rx_finish(STATUS_ERROR_LENGTH, b);
            break;

        case RX_FOOTER1:
            if (b == PKT_FOOTER_1) 
                rx_finish(STATUS_OK, b); 
            else
                rx_finish(STATUS_ERROR_LENGTH, b);
            break;
    }

    return 0;
}

uint8_t req_a_medias()
{
    return rx.state != RX_HDR0 && rx.state != RX_HDR1;
}

uint8_t req_ready()
{
    return rx.ready;
}

static uint8_t validar_trama()
{
    // un length incorrecto tiene la prioridad
    if(rx.length == 0)
        return STATUS_ERROR_LENGTH;

    // despues sigue un bad crc (CRC: already computed by the FSM, just compare)
    if (rx.crc != rx.payload.frame[rx.length - CRC_LEN])  
        return STATUS_ERROR_CRC;
    
    // por ultimo, si hay un error de footer o algun otro error detectado en la FSM
    else 
        return rx.status;
}

static void build_response(uint8_t op, uint8_t status, uint16_t resp_len)
{
    uint16_t crc_idx = OPCODE_LEN + STATUS_LEN + resp_len;

    tx.length  = crc_idx + CRC_LEN;
    tx.pending = 1;
    tx.payload.opcode = op | OP_RESPONSE_FLAG;
    tx.payload.status = status;
    // CRC: removed, resp_get_byte() computes it while transmitting
}

int process_and_execute()
{
    uint8_t  status, op;
    uint16_t resp_len = 0;

    if(rx.ready == 0 || resp_pending()) 
        return -1;
        
    if(cmd_exec == NULL)
        return -1;

    rx.ready = 0;
    op = rx.payload.opcode;
    status = validar_trama();
    
    if (status == STATUS_OK) {
        uint16_t req_len = rx.length - OPCODE_LEN - CRC_LEN;    // sin opcode ni crc

        status = cmd_exec(op, rx.payload.data, req_len, tx.payload.data, &resp_len, MAX_RESPONSE);
    }

    build_response(op, status, resp_len);

    return 0;
}

int resp_get_byte(uint8_t *c)
{
    if (tx.pending == 0) return -1;

    switch (tx.state) {
        case TX_HDR0:
            *c = PKT_HEADER_0;
            tx.state = TX_HDR1;
            break;

        case TX_HDR1:
            *c = PKT_HEADER_1;
            tx.state = TX_LEN_LSB;
            break;

        case TX_LEN_LSB:
            *c = (uint8_t)tx.length;
            tx.state = TX_LEN_MSB;
            break;

        case TX_LEN_MSB:
            *c = (uint8_t)(tx.length >> 8);
            tx.idx   = 0;
            tx.crc   = STR_CRC8_INIT;       // CRC: restart for every response
            tx.state = TX_PAYLOAD;
            break;

        case TX_PAYLOAD:   // opcode, status, data y crc
            if (tx.idx < tx.length - CRC_LEN) {             // CRC: opcode + status + data
                uint8_t b = tx.payload.frame[tx.idx];
                tx.crc = str_crc8_update(tx.crc, &b, 1);
                *c = b;
            } else {
                *c = tx.crc;                                // CRC: last byte of the payload is the crc
            }
            tx.idx++;
            if (tx.idx == tx.length)
                tx.state = TX_FOOTER0;
            break;

        case TX_FOOTER0:
            *c = PKT_FOOTER_0;
            tx.state = TX_FOOTER1;
            break;

        case TX_FOOTER1:
            *c = PKT_FOOTER_1;
            tx.pending  = 0;
            tx.state = TX_HDR0;
            break;
    }
    return 0;
}

uint8_t resp_pending()
{
    return tx.pending;
}
