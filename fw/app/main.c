#include "scheduler.h"
#include "task_productor.h"
#include "task_cmdproc.h"

static task_t t1;
static task_t t2;

void main(void)
{
    cmdproc_init();
    t1.run = cmdproc_task;
    t2.run = prod_task;

    sched_add(&t1);
    sched_add(&t2);

    sched_run();
}
