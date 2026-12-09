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
    uint8_t  status;
//    for (;;) {
       
        if(req_ready() == 0){
        if(uart1_getc(&c)) {
            last_rx = clock_cycles();
            req_put_byte(c);
        } else {
            if (req_a_medias() && clock_elapsed(last_rx) > SILENCE_CLOCKS) 
                req_reset();   
        }
        }

        if(req_ready()){
            uart1_set_rts(0);
            process_and_execute();         
            uart1_set_rts(1);
        }
        
        if(resp_pending()){
            resp_get_byte(&c);
            uart1_putc(c);
        }
  //  }
}


