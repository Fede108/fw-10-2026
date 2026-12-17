# Trabajo Práctico 7

**1. Un byte llega cada 320 clocks y el FIFO RX tiene 16. Con la bajada de RTS del TP6 (con 8 bytes en el FIFO, y hasta 3 más después de bajarlo), ¿cuánto puede tardar como máximo una corrida de `producer_task()` sin que se pierdan bytes? ¿Por qué `cmdproc_task()` toma a lo sumo un byte por corrida?**

Una corrida de `producer_task()` puede demorar como mucho 5 × 320 = 1.600 clocks, menos el tiempo de ejecución del scheduler, que también hay que considerar. El 5 sale de los 16 lugares del FIFO, menos el nivel actual (8), menos los bytes que pueden llegar después de bajar el RTS (3). Representa la cantidad máxima de bytes que pueden llegar mientras `cmdproc_task()` no corre. Si tarda más en volver a correr, pueden llegar más bytes y reescribir los bytes más antiguos del FIFO RX.


`cmdproc_task()` toma a lo sumo un solo byte para que las otras tareas también puedan ejecutar sus instrucciones. Como un byte llega cada 320 clocks, si nos quedamos bloqueados esperando que llegue otro byte (si la fifo está vacía) estamos frenando la ejecución de las otras tareas sin hacer nada con el procesador.

**2. En el TP6 midieron el silencio de una trama incompleta con `clock_elapsed()` y no contando vueltas del lazo. Ahora el lazo también corre la productora: ¿cuántos clocks tarda una vuelta del scheduler? ¿Qué le habría pasado, medido en clocks, a un timeout de 600 vueltas? ¿Y al de ustedes? ¿Cada cuánto se fija su timeout si pasó el silencio, y por qué eso no importa con un límite de decenas de miles de clocks?**

Una vuelta del scheduler, es decir, desde que se ejecuta `cmdproc_task()` hasta que se vuelve a ejecutar, depende de si se ejecuta un comando o si es una vuelta en silencio. Una vuelta en silencio tarda unos **498 ciclos de clock** (cmdproc sin byte + productora + scheduler), una vuelta que ejecuta un comando puede tardar bastante más. La ejecución de la productora + el scheduler tarda alrededor de **352 ciclos de clock**.

Un timeout de 600 vueltas no descartaría la trama incompleta. Serían 600 vueltas multiplicado por lo que tarda en volver a ejecutar la tarea `cmdproc_task()`, 498 ciclos de clock. Son 600 × 498 = 298.800 ciclos de clock, muy superior a los 100.000 clocks de silencio del test `idle_margin.txt`. Incluso si la cuenta la hacemos con lo que tarda la productora + scheduler, 352 ciclos de clock, el resultado da 600 × 352 = 211.200, que también supera los 100.000.

Mi timeout no depende de las vueltas, sino de los ciclos de reloj que pasaron. Esto se chequea cada vez que corre `cmdproc_task()` y no hay un byte para leer, una vez por vuelta del scheduler. Como cada corrida de `cmdproc_task()` se da cada 498 ciclos, el timeout se verifica cada 498 ciclos.

Como en mi implementación primero veo si llegó un byte y, en caso contrario, verifico la cantidad de ciclos de clock que pasaron desde el último byte, el error posible es aceptar como continuación de la trama un byte que llegó hasta 498 ciclos pasado el límite. Otra manera sería verificar el timeout antes de ver si llegó un byte, pero en ese caso descartaríamos la trama por un byte que llegó hasta 498 ciclos antes del límite pero que recién se evalúa después de él, cuando se vuelve a ejecutar `cmdproc_task()`.

Pero como el límite de silencio en mi implementación se configura en 40.000 ciclos, que un byte se acepte hasta 40.498 ciclos después del anterior no afecta, ya que el límite que hay que cumplir son los 100.000 del test `idle_margin.txt`.


**3. Mientras `cmdproc_task()` ejecuta un Memory Write de 256 palabras, ¿corre la productora? ¿Qué le pasaría a una tarea que tuviera que hacer algo cada un tiempo fijo?**

No corre la productora, el procesador está ocupado ejecutando el Memory Write. Si una tarea tuviera que hacer algo cada un tiempo fijo menor que el tiempo del Memory Write de 256 palabras la tarea no se llegaría a ejecutar a tiempo.

**4. ¿Qué hay que cambiar en el scheduler para agregar una tercera tarea?**

No hay que cambiar nada, solo hay que llamar una vez más a `sched_add()` con otra task.

**5. El scheduler es cooperativo: ninguna tarea pierde la CPU en medio de una instrucción de C. ¿Por qué hay carrera igual en el hito 2? ¿Qué lecturas inconsistentes vieron y qué dicen de en qué palabra estaba la productora?**

Porque la tarea productora devuelve la CPU antes de escribir en el total del arreglo. Escribe solo una palabra y retorna. Entonces, la tarea de ejecución de comandos puede ver el arreglo con solo algunos valores actualizados.

La cantidad de palabras nuevas indica cuántas llevaba la productora escritas en el momento que se ejecuta el comando `RES READ`. Por ejemplo en la lectura 2 la productora había llegado a actualizar hasta la mitad del arreglo.

```
❯ python3 fw/tools/check_resource.py fw/build/test_main.sim.log
lectura  1: 1 1 1 1 1 1 1 1
lectura  2: 8 8 8 8 7 7 7 7   <- inconsistente
lectura  3: 15 14 14 14 14 14 14 14   <- inconsistente
lectura  4: 21 21 21 21 21 21 20 20   <- inconsistente
lectura  5: 28 28 28 28 27 27 27 27   <- inconsistente
lectura  6: 35 35 34 34 34 34 34 34   <- inconsistente
lectura  7: 42 41 41 41 41 41 41 41   <- inconsistente
lectura  8: 48 48 48 48 48 48 48 48
lectura  9: 55 55 55 55 55 55 55 55
lectura 10: 62 62 62 62 62 62 62 62
lectura 11: 70 69 69 69 69 69 69 69   <- inconsistente
lectura 12: 77 77 76 76 76 76 76 76   <- inconsistente
lectura 13: 84 84 84 83 83 83 83 83   <- inconsistente
lectura 14: 91 91 91 91 91 90 90 90   <- inconsistente
lectura 15: 98 98 98 98 98 98 98 97   <- inconsistente
lectura 16: 106 106 105 105 105 105 105 105   <- inconsistente
[FAIL] recurso: 12 de 16 lecturas inconsistentes (carrera con la tarea productora)
```

**6. ¿Por qué no escribir las 8 palabras en una sola corrida de `producer_task()`, que también arreglaría la carrera? Piensen en una actualización de 8.000 palabras en lugar de 8.**

Porque si tuviéramos más tareas que no necesitan ver las 8 palabras actualizadas, no se podrían ejecutar y estarían obligadas a esperar a que se actualicen el total de las palabras.

Acapararíamos el tiempo del procesador en una sola tarea mientras que las otras que no dependen de ella igualmente deben esperar a que termine con la actualización de las palabras.

Por ejemplo en nuestro caso, durante esas 8.000 palabras `cmdproc_task()` no correría, así que no podría mirar el timeout de una trama incompleta o atender la UART. Afecta a toda la ejecución de `cmdproc_task()`, por mas que las palabras solo las necesite el comando `RES READ`.

**7. ¿Qué pasa si `RES_READ` espera el lock con `while (!res_try_lock(...));`? ¿Qué vería el host?**

Si el lock lo tuviera la otra tarea, el host no vería nada, ya que al usar un solo procesador la otra tarea no tendría oportunidad de soltar el lock. Se ejecutaría el while por siempre.

**8. Con el lock, ¿cuánto puede tener que esperar un `RES_READ`, en corridas de la productora? ¿Por qué el comando pendiente tiene que mantener RTS en bajo?**

Puede tener que esperar hasta 7 corridas de la productora. Si se quiere ejecutar un comando `RES_READ` justo después de que `producer_task()` tome el lock, en la primera corrida, todavía le quedan 7 corridas pendientes.

La trama pendiente, que aún no fue ejecutada, se queda en el único buffer de recepción. Por lo tanto, el procesador de comandos no sigue leyendo bytes de la UART para que los nuevos bytes no pisen los del comando pendiente. Como el procesador de comandos no atiende la UART durante esas corridas, se debe mantener el RTS en bajo evitando que la FIFO de RX se desborde.