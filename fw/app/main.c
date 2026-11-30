/* Hito 2: procesador de comandos sobre UART1.
 *
 * Completar segun la consigna (tps/tp6.md):
 *   - sincronizarse al flujo de bytes y detectar tramas validas (HEADER, LENGTH, CRC, FOOTER);
 *     el CRC se calcula con str_crc8() de lib/inc/strutils.h: no hay que reescribirlo
 *   - ejecutar el comando SOLO cuando la trama entera llego y es correcta
 *   - ante una trama corrupta: descartarla entera, no ejecutarla y responder el error que
 *     corresponde (ERROR_CRC, ERROR_LENGTH; ver 3.5 de la consigna)
 *   - CONTROL DE FLUJO (hito 1): frenar al host con RTS antes de cada tramo en que no se lee
 *     la UART (verificar el CRC de una trama larga, ejecutar el comando, mandar la respuesta);
 *     si no, el FIFO RX se llena y se pierden bytes (el test lo prueba con tramas largas
 *     pegadas). Despues de bajar RTS todavia pueden llegar hasta 3 bytes: bajarlo con margen
 *   - decodificar OPCODE y parametros, y ejecutar el comando con los drivers
 *   - validar direcciones ANTES de tocar el bus (consigna 3.7): una direccion invalida
 *     cuelga el core, y REG_MCU_RESET no se puede escribir. Las regiones validas estan en
 *     config.h (ADDR_START_* / ADDR_SIZE_*, generado desde project_config.def)
 *   - recuperarse de tramas incompletas (dejan de llegar bytes) sin colgarse: para medir el
 *     silencio usen clock_cycles() / clock_elapsed() de lib/inc/clock.h (consigna, 3.6)
 *
 * El diseno interno es libre. Pueden agregar modulos propios (.c y .h) en esta carpeta (app/):
 * hay que listar cada .c en fw/sources.mk (SRC += app/mi_modulo.c), igual que los drivers.
 *
 * Se prueba con (desde la raiz del repo):
 *      make test_main               compila este main, lo simula y corre fw/tests/main.txt
 *      make test_main VERBOSE=1     ademas imprime cada byte que pasa por UART1
 * Constantes del protocolo: cmd_protocol_defs.h (en esta carpeta). Driver: drivers/inc/uart1.h
 * (el del TP5; uart1_set_rts() es del hito 1).
 */
#include "uart1.h"
#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "clock.h"

#define HDR_B0      0xA5
#define HDR_B1      0x5A
#define FOOTER_B    0xC3

#define MAX_PAYLOAD  1032
#define MIN_LENGTH   2
#define MAX_SAMPLES  256
#define SILENCE_CLOCKS  40000u

typedef enum {
    RX_HDR0, RX_HDR1, RX_LEN_LSB, RX_LEN_MSB, RX_PAYLOAD, RX_CRC, RX_FOOTER
} rx_state_t;

typedef struct {
    rx_state_t state;
    uint16_t   length;
    uint16_t   idx;
    uint8_t    crc;
    uint8_t    status;
    uint8_t    ready;
    uint8_t    payload[MAX_PAYLOAD];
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
    uint8_t  payload[MAX_PAYLOAD];
} tx_packet;

static inline uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t read_le32(const uint8_t *p)
{
    return  (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

void procesar_trama(rx_packet *rx, uint8_t b)
{
    switch (rx->state) {

    case RX_HDR0:
        if (b == HDR_B0) rx->state = RX_HDR1;
        rx->status = STATUS_OK;          /* fresh frame: clear old error */
        rx->length = 0;
        rx->ready  = 0;
        break;

    case RX_HDR1:
        if (b == HDR_B1) {
            rx->state  = RX_LEN_LSB;
        } else if (b != HDR_B0) {            /* A5 A5 5A still syncs */
            rx->state = RX_HDR0;
        }
        break;

    case RX_LEN_LSB:
        rx->length = b;
        rx->state  = RX_LEN_MSB;
        break;

    case RX_LEN_MSB:
        rx->length |= (uint16_t)b << 8;
        if (rx->length < MIN_LENGTH || rx->length > MAX_PAYLOAD) {
            rx->status = STATUS_ERROR_LENGTH;
            rx->ready  = 1;                  /* report the error... */
            rx->state  = RX_HDR0;            /* ...and hunt for a new header */
        } else {
            rx->idx   = 0;
            rx->state = RX_PAYLOAD;
        }
        break;

    case RX_PAYLOAD:
        rx->payload[rx->idx++] = b;
        if (rx->idx == rx->length) rx->state = RX_CRC;
        break;

    case RX_CRC:
        rx->crc   = b;
        rx->state = RX_FOOTER;
        break;

    case RX_FOOTER:
        if (b != FOOTER_B) rx->status = STATUS_ERROR_LENGTH;
        rx->ready = 1;
        rx->state = RX_HDR0;
        break;
    }
}

void send_resp(tx_packet *tx)
{
    switch (tx->state) {
        case TX_HDR:
            uart1_putc(0xA5);
            uart1_putc(0x5A);
            uart1_putc(tx->opcode);
            uart1_putc(tx->status);
            
            tx->status = TX_PAYLOAD;
            tx->idx = 0;
            break;

        case TX_PAYLOAD:
            uart1_putc(tx->payload[2 + tx->idx++]);
            if (tx->idx == tx->size) tx->state = TX_CRC;
        break;

        case TX_CRC:
            uart1_putc(tx->crc);
            tx->state = TX_HDR;
            tx->flag  = 0;
            break;
    }    
}

static uint8_t adc_acquisition(const rx_packet *rx, tx_packet *tx)
{
    if (rx->length < 7) return STATUS_ERROR_LENGTH;

    uint32_t clk_divider = read_le32(&rx->payload[1]);
    uint16_t size        = read_le16(&rx->payload[5]);

    if (size > MAX_SAMPLES || size < 1) return STATUS_ERROR_INVALID_PARAM;

    adc_read(tx->payload + 2, size);
    tx->size = size;
    return STATUS_OK;
}

static uint8_t procesar_comando(const rx_packet *rx, tx_packet *tx)
{
    tx->opcode = rx->payload[0] | 0x80;
    tx->size   = 0;
    tx->flag   = 1;
    switch (rx->payload[0]) {
    case 1:  return adc_acquisition(rx, tx);
    /* case 2: dma_transfer, 3: mem_read, 4: mem_write, 5: led_command */
    default: return STATUS_ERROR_UNKNOWN_OPCODE;
    }
}

static uint8_t validar_trama(const rx_packet *rx)
{
    if (rx->status)                        
        return rx->status; 
    if (str_crc8(rx->payload, rx->length) != rx->crc)   
        return STATUS_ERROR_CRC;
    return STATUS_OK;                                  
}

void main(void)
{   
    char c;
    static rx_packet rx;
    static tx_packet tx;
    static uint32_t last_rx;

    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);
    
    rx.state = RX_HDR0;
    tx.flag = 0;

    for (;;) {
        
        if(uart1_getc(&c)) {
            last_rx = clock_cycles();
            procesar_trama(&rx, c);
        } else {
            if (rx.state != RX_HDR0 && rx.state != RX_HDR1 && clock_elapsed(last_rx) > SILENCE_CLOCKS) 
                rx.state = RX_HDR0;   
        }
        
        if(rx.ready){
            uart1_set_rts(0);
            tx.status = validar_trama(&rx);
            rx.ready = 0;

            if(tx.status == STATUS_OK){
               tx.status = procesar_comando(&rx, &tx);
            } else {
               tx.opcode = 0x80; tx.size = 0; tx.flag=1;
            }
              
            tx.payload[0] = tx.opcode;
            tx.payload[1] = tx.status;
            tx.crc = str_crc8(tx.payload, tx.size + 2);
            uart1_set_rts(1);
        }
       
        if (tx.flag) 
            send_resp(&tx);
    }
}
