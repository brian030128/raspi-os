
#ifndef SCHED_H
#define SCHED_H


#include "list.h"

#define THREAD_STACK_SIZE (4*1024)

struct cpu_context {
    u64 x19, x20, x21, x22, x23, x24, x25, x26, x27, x28;
    u64 fp, lr, sp;
};

enum task_state { TASK_RUNNING, TASK_DEAD };


struct task{
    struct cpu_context ctx;
    int pid;
    enum task_state state;
    void *kStack;
    struct list_head;
}

_Static_assert(offsetof(struct task, ctx) == 0, offsetof(struct cpu_context, sp) == 96)

void switch_to(struct task *prev, struct task *next);

void sched_init();

void thread_create(void (*fn)(void));




#endif

