#include "sched.h"
#include "list.h"
#include "mm/dynamic_allocator.h"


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



static struct task task_list;


void sched_init(){
    INIT_LIST_HEAD(task_list);
}

void thread_create(void (*fn)(void)){
    struct task* t = kmalloc(sizeof(struct task));
    memset((void *)t, 0, sizeof(t));
    
    t->kStack = kmalloc(THREAD_STACK_SIZE);
    t->ctx.sp = t->kStack + THREAD_STACK_SIZE;
    t->ctx.fp = 0;
    
    
    task
    task.ctx.
    task -> 
        struct cpu_context ctx;
    int pid;
    enum task_state state;
    void *kStack;
    struct list_head;

    list_add(&task.list_head, task_list);
}
