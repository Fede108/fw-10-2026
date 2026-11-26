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
#include "cmd_protocol_defs.h"


static uint8_t payload[1032];
static int header;
static int length;
static char c;
char ready;

typedef enum {HDR, LEN_LSB, LEN_MSB, PAYLOAD} state_t;
static state_t st = HDR;

void procesar_trama(uint16_t c)
{
    static int idx = 0;
    switch (st) {
    
        case HDR: 
            if(c == 0xA55A){
                st = LEN_LSB;
            }
            break;

        case LEN_LSB:
            length = (uint8_t)c;
            st = LEN_MSB;
            break;

        case LEN_MSB:
            length |= ((uint16_t)(uint8_t)c << 8);
            idx = 0;
            st = PAYLOAD;
            break;

        case PAYLOAD:
            payload[idx++] = (uint8_t)c;
            if (idx == length){ 
                st = HDR;
                ready = 1;
            }
    }
}

/*
void procesar_trama(uint16_t c)
{
    static int idx; 
    if(!header){
        if(c==0xA55A){
            header = 1;
            length = 0;
            ready = 0;
            print_str("header 1");
        }
    }
    
    else if(header && !length){
        length = c;
        idx = 0;
    }
    
    else if(length && !ready){
        payload[idx] = (uint8_t)c;
        idx++;
        if(length == idx){
            ready = 1;
            header = 0;
        }
    }
}
*/
/*void adc_acquisition()
{
    uint32_t clk_divider = payload[4]<<24 | payload[3]<<16 | payload[2]<<8 | payload[1];
    adc_read(uint32_t *data, uint32_t size);

}*/

void respuesta()
{
    if(ready){
        print_str("ready");
        print_hex(payload[0], 1);
//       switch(payload[0])
//          case 1: adc_acquisition();
//          case 2: dma_transfer();
//          case 3: mem_read();
//          case 4: mem_write();
//          case 5: led_command();   
    }
}

void main(void)
{
    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);

    int i = 0;
    uint16_t command=0;
    for (;;) {
        uart1_getc(&c);
        command = command << 8 | c;
        procesar_trama(command);
        respuesta();
    }
}
