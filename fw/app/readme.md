## FSM

Se utilizó una FSM para saber qué bytes llegaron antes y conocer el estado de la trama de manera sencilla, sin tener que usar variables sueltas por cada tipo de byte del protocolo.

Se descartó usar un if-else con variables por cada parte de la trama superada, ya que esto hace al código poco legible y poco extensible si crecen los estados y las variables.

Además se incorporó una segunda FSM para poder transmitir al mismo tiempo que se recibe, aprovechando que tenemos dos líneas (tx y rx).

## Encapsulamiento y patrón Singleton (protocolo.c)

Se encapsularon las FSM y la validación del protocolo dentro de `protocolo.c`, exponiendo solo funciones al usuario. De esta manera `main.c` no necesita conocer lo interno del protocolo.

Existe una sola instancia de la estructura de recepción y una sola de transmisión, ambas privadas en `protocolo.c`. La desventaja de esto es que no se pueden tener dos instancias del protocolo (por ejemplo, el mismo protocolo para dos UART a la vez).

Hay una excepción, el buffer de respuesta (tx) se presta al callback como parámetro de salida para ahorrar la copia. El costo es que `protocolo.c` confía en que el comando respete `resp_max_bytes`. La alternativa descartada sería que el comando escriba con una función, por ejemplo resp_write(), que valide los límites, pero agrega una copia por cada dato.

Se descartó que `main.c` acceda directamente a los campos de las structs para conocer el estado de la trama (si es válida o si terminó), ya que cualquier cambio en la lógica de `protocolo.c` obligaba a cambiar también `main.c`. En su lugar, las funciones son el contrato entre ambos, y `main.c` no necesita revisarse por cada cambio en la sincronización o validación.

Esto limita el scope de las variables y hace el código menos propenso a errores. Como costo, acceder mediante funciones agrega algo de overhead, pero mantiene la lógica más controlada y legible.

Además, `protocolo.c` recibe un byte y devuelve un byte para la respuesta, desacoplando la transmisión del dato (que en este caso es por UART) de la sincronización y validación. De esta manera el protocolo es agnóstico al medio.

## Callback

Se desacopló el protocolo de los comandos, la idea es que la validación del protocolo no sepa de qué se trata el contenido interno de los datos que se transmiten.

La razon es evitar que protocolo llame directamente a la tabla de punteros de los comandos, porque acopla la validación y sincronización del protocolo con una implementación específica de los comandos.

Se define un contrato (`command_execute_fn`) que tanto el protocolo como la implementación propia de los comandos tiene que cumplir. Al usar un callback, el usuario (en este caso `main.c`) puede elegir qué implementación de los comandos usar, cambiando por ejemplo toda la implementación de la ejecución de los comandos por una nueva.

Se descartó que `main.c` acceda a los buffers de tx y rx para llamar a los comandos por su cuenta, porque tendría que conocer cosas internas del protocolo (por ejemplo, cómo manejar el status).

El costo es que se debe llamar a `set_cmd_executor()` antes de `process_and_execute()`. Si no, esta devuelve -1.

## Tabla de despacho

`comandos.c` tiene internamente una tabla de punteros a función indexada por el opcode, lo que facilita agregar comandos nuevos.

El costo es que la tabla está dimensionada por `N_OP` (definida por el comando con el opcode mas alto) y puede tener huecos, especialmente si los comandos no tuvieran valores de opcode consecutivos, por eso se chequea `handlers[op] == NULL`.

Ademas, `N_OP` se define a mano a partir del opcode más alto, hay que actualizarlo al agregar un comando con un opcode mayor.

Para sumar un comando se toca solamente `comandos.c`, `comandos.h` y se agrega el opcode a `cmd_protocol_defs.h`. No hace falta modificar nada de `protocolo.c`.

## Tests

Se buscó primero testear los casos límite que no cubre `main.txt`:
- Un length interrumpido por un header.
- Un footer interrumpido por un header.
- Un DMA que escribe en la reset region.

Luego se armó una lista de tests con dos casos por comando, uno válido y otro con error. Después de cada error se verifica que no se ejecutó nada, leyendo la memoria o el LED. 

## Organización general del código

Los headers quedan de esta manera:
- `protocolo.h`: la API del protocolo.
- `comandos.h`: definiciones de los lengths, offsets de los comandos y la declaración de `cmd_execute`.
- `cmd_protocol_defs.h`: el contrato compartido (constantes del protocolo, opcodes, status y el tipo command_execute_fn).

`protocolo` no necesita conocer `comandos` ni viceversa, se comunican por el contrato definido en `cmd_protocol_defs.h`. El único que conoce a los dos es `main.c`, que los conecta con `set_cmd_executor(cmd_execute)`.

## Espera activa

Ninguna función de `protocolo.c` se queda esperando, todas hacen un paso y vuelven. Cuando no se puede hacer nada devuelven -1 en vez de esperar. De esta manera `main.c` puede hacer polling en su loop y seguir atendiendo la UART entre llamadas. El costo es que `main.c` podria tener que reintentar.
