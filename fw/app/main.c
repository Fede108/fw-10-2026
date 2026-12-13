#include "uart1.h"
#include "strutils.h"
#include "cmd_protocol_defs.h"
#include "clock.h"
#include "protocolo.h"
#include "comandos.h"

#define SILENCE_CLOCKS  40000u

static uint32_t max = 0;

void max_time(uint32_t t0, uint32_t t1)
{
    uint32_t candidate = t1 - t0;
    if(candidate > max)
        max = candidate;
}

void main(void)
{   
    char c;
    static uint32_t last_rx;
    uint8_t  status;

    uint32_t t0;
    uint32_t t1;

    REG_FW_STATUS = 0;
    uart1_init(UART1_SIM_BAUD_DIV);
    uart1_set_rts(1);

    set_cmd_executor(cmd_execute);

    for (;;) {
        
        if (!req_ready()) {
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
            t0 = clock_cycles();
            process_and_execute();
            uart1_set_rts(1);
            t1 = clock_cycles();
            max_time(t0, t1);
            uart1_set_rts(1);
        }
        
        if(resp_pending()){
            resp_get_byte(&c);
            uart1_putc(c);
        }

        print_hex(max, 4);
    }
}
