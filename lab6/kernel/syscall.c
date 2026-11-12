#include "syscall.h"
#include "vm.h"
#include "thread.h"
#include "uart.h"
#include "../lib/string.h"

#define NELEM(x) (sizeof(x)/sizeof((x)[0]))

extern uint64_t sys_getpid(void);
extern uint64_t sys_uart_read(void);
extern uint64_t sys_uart_write(void);
extern uint64_t sys_exec(void);
extern uint64_t sys_fork(void);
extern uint64_t sys_waitpid(void);
extern uint64_t sys_exit(void);
extern uint64_t sys_stop(void);
extern uint64_t sys_display(void);
extern uint64_t sys_usleep(void);
extern uint64_t sys_signal(void);
extern uint64_t sys_sigreturn(void);
extern uint64_t sys_kill(void);

static uint64_t (*syscalls[])(void) = {
[SYS_getpid]     sys_getpid,
[SYS_uart_read]  sys_uart_read,
[SYS_uart_write] sys_uart_write,
[SYS_exec]       sys_exec,
[SYS_fork]       sys_fork,
[SYS_waitpid]    sys_waitpid,
[SYS_exit]       sys_exit,
[SYS_stop]       sys_stop,
[SYS_display]    sys_display,
[SYS_usleep]     sys_usleep,
[SYS_signal]     sys_signal,
[SYS_sigreturn]  sys_sigreturn,
[SYS_kill]       sys_kill,
};

static inline bool is_user_vaddr(uint64_t vaddr) {
  struct thread* c = thread_current();
  return true;
}

static uint64_t argraw(int n)
{
  struct thread *t = thread_current();
  switch (n) {
  case 0:
    return t->trapframe->a0;
  case 1:
    return t->trapframe->a1;
  case 2:
    return t->trapframe->a2;
  case 3:
    return t->trapframe->a3;
  case 4:
    return t->trapframe->a4;
  case 5:
    return t->trapframe->a5;
  }
  return -1;
}

// Fetch the nth 32-bit system call argument.
void
arguint(int n, uint32_t *ip)
{
  *ip = argraw(n);
}

// Fetch the nth 32-bit system call argument.
void
argint(int n, int *ip)
{
  *ip = argraw(n);
}

// Fetch the nth 32-bit system call argument.
void
arglong(int n, long *ip)
{
  *ip = argraw(n);
}

// Retrieve an argument as a pointer.
// Doesn't check for legality, since
// copyin/copyout will do that.
void
argaddr(int n, uint64_t *ip)
{
  *ip = argraw(n);
}

// Fetch the nth word-sized system call argument as a null-terminated string.
// Copies into buf, at most max.
// Returns string length if OK (including nul), -1 if error.
int
argstr(int n, char *buf, int max)
{
  uint64_t addr;
  argaddr(n, &addr);
  return fetchstr(addr, buf, max);
}

int
fetchstr(uint64_t addr, char *buf, int max)
{
  struct thread* t = thread_current();
  if (is_user_vaddr(addr) ) {
    if (copyinstr(t->pagetable, buf, addr, max) == 0);
      return strlen(buf);
    // memcpy(buf, (void*) addr, max);
  }
  return -1;
}

int
fetchaddr(int n, uint64_t* kva)
{
  uint64_t addr;
  argaddr(n, &addr);
  struct thread* t = thread_current();
  if (is_user_vaddr(addr)) {
    uint64_t kv_addr = useraddr_trans(t->pagetable, addr);
    if (kv_addr != 0) {
      *kva = kv_addr;
      return 0;
    }
  }
  return -1;
}


void syscall(void)
{
  int num;
  struct thread* t = thread_current();

  num = t->trapframe->a7;
  if(num >= 0 && num < NELEM(syscalls) && syscalls[num]) {
    // Use num to lookup the system call function for num, call it,
    // and store its return value in p->trapframe->a0
    t->trapframe->a0 = syscalls[num]();
  } else {
    printk("%d : unknown sys call %d\n",
            t->pid, num);
    t->trapframe->a0 = -1;
  }
}