#include "uart1.h"
#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "clock.h"
#include "comandos.h"
#include "protocolo.h"

#define SILENCE_CLOCKS  40000u

static uint8_t procesar_comando()
{
    switch (get_opcode()) {
        case 1: return adc_acquisition();
        case 2: return dma_transfer(); 
        case 3: return mem_read();
        case 4: return mem_write();
        case 5: return led_command();
        default: return STATUS_ERROR_UNKNOWN_OPCODE;
    }
}

void main(void)
{   
    char c;
    static uint32_t last_rx;
    uint8_t  status;

    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);
    
    init_protocol();

    for (;;) {
        
        if(uart1_getc(&c)) {
            last_rx = clock_cycles();
            procesar_trama(c);
            hdr_payload(c);
        } else {
            if (trama_a_medias() && clock_elapsed(last_rx) > SILENCE_CLOCKS) 
                rx_reset();   
        }
        
        if(trama_ready()){
            uart1_set_rts(0);

            status = validar_trama();
         
            if(status == STATUS_OK)
               status = procesar_comando();
             
            armar_resp(status);
            uart1_set_rts(1);
        }
        
        if(tx_in_progess()) 
            send_resp();
    }
}
