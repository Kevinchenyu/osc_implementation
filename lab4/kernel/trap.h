#ifndef TRAP_H
#define TRAP_H

void init_frame();
void trapinit(void);
void prepare_return(void);
void proc_exec(void* proc_addr);
void timerinit();
int devintr();

#endif

