#ifndef TRAP_H
#define TRAP_H

typedef void (*task_callback_t)(void *arg);

void init_frame();
void trapinit(void);
void prepare_return(void);
void proc_exec(void* proc_addr);
int devintr();

#endif

