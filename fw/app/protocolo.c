#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "protocolo.h"

#define TX_PAYLOAD_OFF  2

#define MIN_LENGTH      2                        
#define MAX_REQ_LENGTH  (MAX_REQUEST + 2)       // opcode + data + crc
#define MAX_RES_LENGTH  (MAX_RESPONSE + 3)       // opcode + status + data + crc

typedef enum {
    RX_HDR0, RX_HDR1, RX_LEN_LSB, RX_LEN_MSB, RX_PAYLOAD, RX_CRC, RX_FOOTER0, RX_FOOTER1
} rx_state_t;

typedef struct {
    rx_state_t state;
    uint16_t   length;
    uint16_t   idx;
    uint8_t    crc;
    uint8_t    status;
    uint8_t    ready;
    uint8_t    prev_byte;
    uint8_t    payload[MAX_REQ_LENGTH];
} rx_packet;

typedef enum {
    TX_HDR0, TX_HDR1, TX_LEN_LSB, TX_LEN_MSB, TX_PAYLOAD, TX_FOOTER0, TX_FOOTER1
} tx_state_t;

typedef struct {
    tx_state_t state;
    uint16_t length;
    uint16_t idx;
    uint8_t  flag;
    uint8_t  payload[TX_PAYLOAD_OFF + MAX_RES_LENGTH] __attribute__((aligned(4))); 
} tx_packet;

static rx_packet rx;
static tx_packet tx;
static command_execute *cmd_exec;

void set_cmd_executor(command_execute *c)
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
    rx.payload[0] = 0;
}

static void rx_finish(uint8_t status)
{
    rx.status = status;
    rx.ready  = 1;
    rx.state  = RX_HDR0;
}

int req_put_byte(uint8_t b)
{
    if (rx.ready) return -1;

    uint8_t is_hdr = (rx.prev_byte == PKT_HEADER_0 && b == PKT_HEADER_1);
    rx.prev_byte = b;

    if (is_hdr && rx.state != RX_HDR0 && rx.state != RX_HDR1) {
        rx.state  = RX_LEN_LSB;       
        rx.status = STATUS_ERROR_LENGTH;
        rx.ready  = 1;
        rx.length = 0;
        if(rx.idx == 1) rx.payload[0] = 0;
        return 1;
    }

    switch (rx.state) {

        case RX_HDR0:
            req_reset();
            if (b == PKT_HEADER_0) 
                rx.state = RX_HDR1;
            break;

        case RX_HDR1:
            
            if (b == PKT_HEADER_1) 
                rx.state  = RX_LEN_LSB;
            
            else if (b != PKT_HEADER_1)   
                rx.state = RX_HDR0;
            
            break;

        case RX_LEN_LSB:
            rx.length = b;
            rx.state  = RX_LEN_MSB;
            break;

        case RX_LEN_MSB:
            
            rx.length |= (uint16_t)b << 8;
            rx.idx = 0;            
            if (rx.length < MIN_LENGTH || rx.length > MAX_REQ_LENGTH) {
                rx_finish(STATUS_ERROR_LENGTH);
                rx.length = 0;
            } 
            else 
                rx.state = RX_PAYLOAD;
            
            break;

        case RX_PAYLOAD:
            rx.payload[rx.idx++] = b;
            if (rx.idx == rx.length)
                rx.state = RX_FOOTER0;
            break;

        case RX_FOOTER0:
            if (b == PKT_FOOTER_0)
                rx.state = RX_FOOTER1;
            else
                rx_finish(STATUS_ERROR_LENGTH);
            break;

        case RX_FOOTER1:
            if (b == PKT_FOOTER_1) 
                rx_finish(STATUS_OK); 
            else
                rx_finish(STATUS_ERROR_LENGTH);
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
    if(rx.length == 0)
        return STATUS_ERROR_LENGTH;

    if (str_crc8(&rx.payload[0], rx.length-1) != rx.payload[rx.length - 1]){   
        return STATUS_ERROR_CRC;
    }
    else 
        return rx.status;
}

static void build_response(uint8_t op, uint8_t status, uint16_t resp_len)
{
    tx.length = resp_len + 3;
    tx.flag   = 1;
    tx.payload[TX_PAYLOAD_OFF] = op | 0x80;
    tx.payload[TX_PAYLOAD_OFF + 1] = status;
    tx.payload[TX_PAYLOAD_OFF + resp_len + 2] = str_crc8(&tx.payload[TX_PAYLOAD_OFF], resp_len + 2);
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
    op = rx.payload[0];
    status = validar_trama();
    
    if (status == STATUS_OK) {
        const uint8_t *req = &rx.payload[1];  // después del opcode
        uint16_t req_len   = rx.length - 2;                    // sin opcode ni crc
        uint32_t *resp     = (uint32_t *)&tx.payload[TX_PAYLOAD_OFF + 2];  // después de opcode y status

        status = cmd_exec(op, req, req_len, resp, &resp_len, MAX_RESPONSE);
    }

    if(status == STATUS_ERROR_HW){
        rx.ready = 1;
        return 0;
    }
    build_response(op, status, resp_len);

    return 0;
}

int resp_get_byte(uint8_t *c)
{
    if (tx.flag == 0) return -1;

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
            tx.state = TX_PAYLOAD;
            break;

        case TX_PAYLOAD:   // opcode, status, data and crc
            *c = tx.payload[TX_PAYLOAD_OFF + tx.idx++];
            if (tx.idx == tx.length)
                tx.state = TX_FOOTER0;
            break;

        case TX_FOOTER0:
            *c = PKT_FOOTER_0;
            tx.state = TX_FOOTER1;
            break;

        case TX_FOOTER1:
            *c = PKT_FOOTER_1;
            tx.flag  = 0;
            tx.state = TX_HDR0;
            break;
    }
    return 0;
}

uint8_t resp_pending()
{
    return tx.flag;
}
