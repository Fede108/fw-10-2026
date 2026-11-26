#include "uart1.h"
#include "includes.h"

void main()
{
    REG_UART1_CTRL = 1;
    REG_UART1_TX_DATA = 1;
    REG_UART1_TX_DATA = 1;
    REG_UART1_TX_DATA = 1;

    print_hex(REG_UART1_STATUS>>7, 1);
    print_hex(REG_UART1_STATUS>>16, 2);

    REG_UART1_CTRL = 0;
    REG_UART1_TX_DATA = 1;
    REG_UART1_TX_DATA = 1;
    REG_UART1_TX_DATA = 1;

    print_hex(REG_UART1_STATUS>>7, 1);
    print_hex(REG_UART1_STATUS>>16, 2);

}
