#pragma once

typedef struct task_t {
    void (*run)(void);
    struct task_t *next;
} task_t;

void sched_add(task_t *t);
void sched_step(void);
void sched_run(void);
