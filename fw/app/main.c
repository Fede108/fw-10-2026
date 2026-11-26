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
static uint8_t resp[1032];
static int length;
char ready;

typedef struct{
    uint16_t length;
    uint16_t footer;
    uint8_t  payload[1032];
    uint8_t  crc;
} request_paquet;

typedef enum {HDR, LEN_LSB, LEN_MSB, PAYLOAD} state_t;
static state_t st = HDR;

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

void procesar_trama(uint16_t c, request_paquet *req)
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
            req->length |= ((uint16_t)(uint8_t)c << 8);
            idx = 0;
            st = PAYLOAD;
            break;

        case PAYLOAD:
            if(req->length<2 || req->length >1032){
                ready = 1;
                st = HDR;
            }
            payload[idx++] = (uint8_t)c;
            if (idx == length + 3){ 
                st = HDR;
                ready = 1;
            }
    }
}

typedef enum {IDLE, HDR_OPC, PAYLOAD, CRC} s_state;
static s_state s = HDR_OPC;

void send_resp(int size, uint8_t status)
{
    static int idx = 0;

    switch (s) {
        case IDLE:
            if(rsta.flag)
                s = HDR_OPC;
            break;

        case HDR_OPC:
            
            uart1_putc(0xA5);
            uart1_putc(0x5A);
            uar1_putc(rsta.opcode);
            uart1_putc(rsta.status);
            
            s = PAYLOAD;
            break;

        case PAYLOAD:
        
            uart1_putc(rsta.pay[idx]);
            if(idx==size)
                s = CRC;
            
            break;

        case CRC:
            uart1_putc(rsta.crc);
            s = HDR_OPC;
            rsta.flag = 0;
    }
}

typedef struct{
    uint16_t size;
    uint8_t  flag;
    uint8_t  status;
    uint8_t  opcode;
    uint8_t  crc;
    uint8_t  pay[1032];
} ack_packet;

static ack_packet rsta;

void adc_acquisition()
{
    uint32_t clk_divider = read_le32(&payload[1]);
    uint16_t size        = read_le16(&payload[5]);
    adc_read(rsta.pay, size);
    rsta.size   = size;
    rsta.opcode = payload[0] | 0x80;
    rsta.status = 0;
    rsta.flag   = 1;
}

void procesar_command(void)
{
    if (ready) {
        ready = 0; // Clear flag immediately so it only executes once
        print_str("ready");
        print_hex(payload[0], 1);


        switch (payload[0]) {
            case 1: adc_acquisition(); break;
    //        case 2: dma_transfer();    break;
    //        case 3: mem_read();        break;
    //        case 4: mem_write();       break;
    //        case 5: led_command();     break;
            default: break;
        }
    }
}

void validar_trama(){
    
}

void main(void)
{
    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);
    char c;
    uint16_t command=0;
    for (;;) {
        uart1_getc(&c);
        command = command << 8 | c;
        procesar_trama(command);
        validar_trama();
        procesar_command();
    }
}
