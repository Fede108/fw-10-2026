#include "uart1.h"
#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "clock.h"
#include "protocolo.h"
#include "comandos.h"

#define SILENCE_CLOCKS  40000u

void cmdproc_init()
{
    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);

    set_cmd_executor(cmd_execute);
}

void cmdproc_task(void)
{   
    char c;
    static uint32_t last_rx;
    
    static uint32_t t0 = 0;
    static uint32_t t1 = 0;
    static uint32_t max = 0;
    
    
    if(req_ready() == 0){
        if(uart1_getc(&c)) {
            last_rx = clock_cycles();
            req_put_byte(c);
            t0 = 0;
        } else {
            if (req_a_medias() && clock_elapsed(last_rx) > SILENCE_CLOCKS){ 
                req_reset();   
                t0 = 0;
            }
            else { 
                if(t0 > 0) { 
                    t1 = clock_cycles();
                    if(t1-t0 > max){
                        max = t1 - t0;
                        print_hex(max, 8);
                    } 
                }
                
                t0 = clock_cycles();
            }
        }
    }

   

    if(req_ready()){
        uart1_set_rts(0);
        process_and_execute();
        if (!req_ready())       // si sigue pendiente RTS queda en bajo
            uart1_set_rts(1);
            
        t0 = 0;
    }
        
    if(resp_pending()){
        resp_get_byte(&c);
        uart1_putc(c);
        t0 = 0;
    }

  
}
