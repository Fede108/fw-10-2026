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
#include "comandos.h"

void procesar_trama(rx_packet *rx, uint8_t b)
{
    switch (rx->state) {

    case RX_HDR0:
        if (b == PKT_HEADER_0) rx->state = RX_HDR1;
        rx->status = STATUS_OK;    
        rx->length = 0;
        rx->ready  = 0;
        rx->idx    = 0;
        rx->payload[0] = 0;
        break;

    case RX_HDR1:
        if (b == PKT_HEADER_1) {
            rx->state  = RX_LEN_LSB;
        } else if (b != PKT_HEADER_1) {  
            rx->state = RX_HDR0;
        }
        break;

    case RX_LEN_LSB:
        rx->length = b;
        rx->payload[0] = 0;
        rx->state  = RX_LEN_MSB;
        break;

    case RX_LEN_MSB:
        rx->length |= (uint16_t)b << 8;
        if (rx->length < MIN_LENGTH || rx->length > MAX_PAYLOAD) {
            rx->status = STATUS_ERROR_LENGTH;
            rx->ready  = 1;            
            rx->state  = RX_HDR0;       
            rx->length = 0;
        } 
        else 
            rx->state = RX_PAYLOAD;
        
        break;

    case RX_PAYLOAD:
        rx->payload[rx->idx++] = b;
    //    if(rx->idx==1)print_hex(rx->payload[0], 2);
        if (rx->idx == rx->length) rx->state = RX_FOOTER0;
        break;

    case RX_CRC:
        rx->crc   = b;
        rx->state = RX_FOOTER0;
        break;

    case RX_FOOTER0:
        if (b != PKT_FOOTER_0){
            rx->status = STATUS_ERROR_LENGTH;
            rx->ready = 1;
            rx->state = RX_HDR0;
        } else
            rx->state = RX_FOOTER1;
        break;

    case RX_FOOTER1:
        if (b != PKT_FOOTER_1) rx->status = STATUS_ERROR_LENGTH;
        rx->ready = 1;
        rx->state = RX_HDR0;
        break;
    }
}

void hdr_payload(rx_packet *rx, uint8_t b)
{
    static uint8_t saw_hdr0 = 0;
    if(rx->state != RX_PAYLOAD ) return;
    if (b == 0xA5 && !saw_hdr0)
        saw_hdr0 = 1;
    else if(b == 0x5A && saw_hdr0){
        saw_hdr0 = 0;
        rx->state = RX_LEN_LSB;
        rx->ready = 1;
        rx->length = 0;
        rx->idx = 0;
    }
    else 
        saw_hdr0 = 0;

}

void send_resp(tx_packet *tx)
{
    switch (tx->state) {
        case TX_HDR:
            uart1_putc(0xA5);
            uart1_putc(0x5A);
            uint16_t length = tx->size + 3;
            uart1_putc((uint8_t)length);
            uart1_putc((uint8_t)(length>>8));
            uart1_putc(tx->opcode);
            uart1_putc(tx->status);
    
            tx->state = TX_PAYLOAD;
            tx->idx = 0;
            break;

        case TX_PAYLOAD:
            if (tx->idx >= tx->size) tx->state = TX_CRC;
            else uart1_putc(tx->payload[2 + tx->idx++]);
        break;

        case TX_CRC:
            uart1_putc(tx->crc);
            uart1_putc(0xC3);
            uart1_putc(0x3C);
            tx->state = TX_HDR;
            tx->flag  = 0;
            break;
    }    
}

static uint8_t procesar_comando(const rx_packet *rx, tx_packet *tx)
{
    tx->opcode = rx->payload[0] | 0x80;
    tx->size   = 0;
    tx->flag   = 1;
    switch (rx->payload[0]) {
        case 1: return adc_acquisition(rx, tx);
        case 2: return dma_transfer(rx, tx); 
        case 3: return mem_read(rx, tx);
        case 4: return mem_write(rx, tx);
        case 5: return led_command(rx, tx);
        default: return STATUS_ERROR_UNKNOWN_OPCODE;
    }
}

static uint8_t validar_trama(const rx_packet *rx)
{
    if(rx->length == 0)
        return STATUS_ERROR_LENGTH;
    if (str_crc8(rx->payload, rx->length-1) != rx->payload[rx->length - 1]){   
        print_str("error crc");
        return STATUS_ERROR_CRC;
    }
    else 
        return rx->status;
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
            hdr_payload(&rx, c);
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
                if(rx.payload[0] < 0x06) 
                    tx.opcode = 0x80 | rx.payload[0]; 
                else
                    tx.opcode = 0x80;
             
                tx.size = 0; tx.flag=1;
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
