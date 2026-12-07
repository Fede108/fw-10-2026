#include "uart1.h"
#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "clock.h"
#include "comandos.h"
#include "protocolo.h"

#define RX_PAYLOAD_OFF 3
#define TX_PAYLOAD_OFF 2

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
    uint8_t    payload[MAX_LENGTH + 4] __attribute__((aligned(4)));
} rx_packet;

typedef enum {
    TX_HDR, TX_PAYLOAD, TX_CRC
} tx_state_t;

typedef struct {
    tx_state_t state;
    uint16_t size;
    uint16_t idx;
    uint8_t  flag;
    uint8_t  status;
    uint8_t  opcode;
    uint8_t  crc;
    uint8_t  payload[MAX_LENGTH] __attribute__((aligned(4)));
} tx_packet;

static rx_packet rx;
static tx_packet tx;

void init_protocol()
{
    rx.state = RX_HDR0;
    tx.flag = 0;
}

void rx_reset()
{
    rx.state   = RX_HDR0;
    rx.status  = STATUS_OK;
    rx.length  = 0;
    rx.ready   = 0;
    rx.idx     = RX_PAYLOAD_OFF;
    rx.payload[RX_PAYLOAD_OFF] = 0;
}

static void rx_finish(uint8_t status)
{
    rx.status = status;
    rx.ready  = 1;
    rx.state  = RX_HDR0;
}

void procesar_trama(uint8_t b)
{
    switch (rx.state) {

    case RX_HDR0:
        rx_reset();
        if (b == PKT_HEADER_0) rx.state = RX_HDR1;
        break;

    case RX_HDR1:
        if (b == PKT_HEADER_1) {
            rx.state  = RX_LEN_LSB;
        } else if (b != PKT_HEADER_1) {  
            rx.state = RX_HDR0;
        }
        break;

    case RX_LEN_LSB:
        rx.length = b;
        rx.payload[RX_PAYLOAD_OFF] = 0;
        rx.state  = RX_LEN_MSB;
        break;

    case RX_LEN_MSB:
        rx.length |= (uint16_t)b << 8;
        if (rx.length < MIN_LENGTH || rx.length > MAX_LENGTH) {
            rx_finish(STATUS_ERROR_LENGTH);
            rx.length = 0;
        } 
        else 
            rx.state = RX_PAYLOAD;
        
        break;

    case RX_PAYLOAD:
        rx.payload[rx.idx++] = b;
        if (rx.idx == rx.length + RX_PAYLOAD_OFF) rx.state = RX_FOOTER0;
        break;

    case RX_FOOTER0:
        if (b != PKT_FOOTER_0){
            rx_finish(STATUS_ERROR_LENGTH);
        } else
            rx.state = RX_FOOTER1;
        break;

    case RX_FOOTER1:
        if (b != PKT_FOOTER_1) rx_finish(STATUS_ERROR_LENGTH);
        else rx_finish(rx.status);
        break;
    }
}

void hdr_payload(uint8_t b)
{
    static uint8_t saw_hdr0 = 0;
    if(rx.state != RX_PAYLOAD ) return;
    if (b == 0xA5 && !saw_hdr0)
        saw_hdr0 = 1;
    else if(b == 0x5A && saw_hdr0){
        saw_hdr0 = 0;
        if(rx.idx == 2 + RX_PAYLOAD_OFF) rx.payload[RX_PAYLOAD_OFF] = 0;
        rx.state = RX_LEN_LSB;
        rx.ready = 1;
        rx.length = 0;
        rx.idx = RX_PAYLOAD_OFF;
    }
    else 
        saw_hdr0 = 0;

}

uint8_t validar_trama()
{
//    rx.ready = 0;
    if(rx.length == 0)
        return STATUS_ERROR_LENGTH;

    if (str_crc8(&rx.payload[RX_PAYLOAD_OFF], rx.length-1) != rx.payload[rx.length - 1 + RX_PAYLOAD_OFF]){   
        print_str("error crc");
        return STATUS_ERROR_CRC;
    }
    else 
        return rx.status;
}

const uint8_t *req_data()
{ 
    return &rx.payload[RX_PAYLOAD_OFF + 1]; 
}

uint16_t req_data_len(){ 
    return rx.length - 2; 
}

uint8_t trama_a_medias()
{
    return rx.state != RX_HDR0 && rx.state != RX_HDR1;
}

uint8_t trama_ready()
{
    return rx.ready;
}

uint8_t get_opcode()
{
    return rx.payload[RX_PAYLOAD_OFF];
}

void armar_resp(uint8_t status)
{
    tx.opcode = rx.payload[RX_PAYLOAD_OFF] | 0x80;
    tx.status = status;
    tx.flag   = 1;
    tx.payload[TX_PAYLOAD_OFF] = tx.opcode;
    tx.payload[TX_PAYLOAD_OFF + 1] = tx.status;
    tx.crc = str_crc8(&tx.payload[TX_PAYLOAD_OFF], tx.size + 2);
}

void send_resp()
{
    switch (tx.state) {
        case TX_HDR:
            uart1_putc(0xA5);
            uart1_putc(0x5A);
            uint16_t length = tx.size + 3;
            uart1_putc((uint8_t)length);
            uart1_putc((uint8_t)(length>>8));
            uart1_putc(tx.opcode);
            uart1_putc(tx.status);
    
            tx.state = TX_PAYLOAD;
            tx.idx = 0;
            break;

        case TX_PAYLOAD:
            if (tx.idx >= tx.size) tx.state = TX_CRC;
            else uart1_putc(tx.payload[TX_PAYLOAD_OFF + 2 + tx.idx++]);
        break;

        case TX_CRC:
            uart1_putc(tx.crc);
            uart1_putc(0xC3);
            uart1_putc(0x3C);
            tx.state = TX_HDR;
            tx.flag  = 0;
            tx.size  = 0;
            break;
    }    
}

uint8_t tx_in_progess(void)
{
    return tx.flag;
}

uint8_t *resp_data(){ 
    return &tx.payload[TX_PAYLOAD_OFF + 2]; 
}

void resp_set_len(uint16_t n) { 
    tx.size = n; 
}
