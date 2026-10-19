#ifndef TRAP_H
#define TRAP_H

typedef void (*task_callback_t)(void *arg);

void trapinit(void);
int devintr();

#endif

