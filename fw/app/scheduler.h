#pragma once

typedef struct task_t;

typedef struct {
    void run(*)(void);
    task_t *next;
} task_t;

void sched_add(task_t *t);
void sched_step(void);
void sched_run(void);
