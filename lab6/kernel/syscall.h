#ifndef SYS_CALL_H
#define SYS_CALL_H

#include <stdint.h>

#define SYS_getpid 0
#define SYS_uart_read 1
#define SYS_uart_write 2
#define SYS_exec 3
#define SYS_fork 4
#define SYS_waitpid 5
#define SYS_exit 6
#define SYS_stop 7
#define SYS_display 8
#define SYS_usleep 9
#define SYS_signal 10
#define SYS_sigreturn 11
#define SYS_kill 12
#define SYS_mmap 13


void syscall(void);

void arguint(int, uint32_t*);
void argint(int, int*);
void arglong(int, long*);
int  argstr(int, char*, int);
void argaddr(int, uint64_t*);
int fetchstr(uint64_t, char *, int);
int fetchaddr(int, uint64_t*);

#endif