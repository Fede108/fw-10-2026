#include "scheduler.h"
#include "prod_task.h"
#include "cmdproc_task.h"

static task_t t1, t2;
void main(void)
{
    cmd_proc_init()
    t1->run = cmdproc_task();
    t2->run = prod_task();

    sched_add(t1);
    sched_add(t2);

    sched_run();
}
