#include "scheduler.h"
#include <stddef.h>

static task_t *list_end;
static task_t *running;

void sched_add(task_t *t)
{
    if(t == NULL)  return;

    if(list_end == 0){
        list_end = t;
        list_end->next = t;
        running = list_end;
    } else {
        task_t *czo = list_end->next;
        list_end->next = t;
        t->next  = czo;
        list_end = t;
    }
}

void sched_step(void)
{
    if(running == 0) return;
    running->run();
    running = running->next;
}

void sched_run(void)
{
    for(;;)
        sched_step();
}
