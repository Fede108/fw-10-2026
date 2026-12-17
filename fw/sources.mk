# Fuentes que se compilan junto con el programa (main de app/ o de tests/).
#
# Sumen acá los .c de sus drivers, uno por línea, por ejemplo:
SRC += drivers/src/led.c drivers/src/uart.c drivers/src/uart1.c \
       drivers/src/dma.c drivers/src/adc.c lib/src/strutils.c
SRC += app/comandos.c app/protocolo.c 

SRC += app/shared_res.c app/task_cmdproc.c app/task_productor.c app/scheduler.c
