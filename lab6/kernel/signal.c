#include "signal.h"
#include "uart.h"
#include "vm.h"
#include "thread.h"

extern char sigreturn_trap[];

long signal(int signum, uint64_t handler) {
    struct thread* t = thread_current();
    if (signum >= SIGNUM || signum < 0)
        return -1;
    t->sig_handler[signum] = handler;
    printk("signum: %d\n", signum);
    return 0;
}

void sigreturn() {
    struct thread* t = thread_current();
    struct signal_frame* frame = (struct signal_frame *)t->trapframe->sp;
    *(t->trapframe) = frame->saved_tf;
    printk("sigreturn");
}


// send signal
int kill(long pid, int signum)
{
  struct thread* target = find_by_pid(pid);
  if (target == NULL) {
    printk("signum_disable");
    return -1;
  }
  if (signum >= SIGNUM || signum < 0) {
    printk("signum_disable");
    return -1;
  }
  uint64_t sig_handler = target->sig_handler[signum];
  if (sig_handler == 0) {
    printk("handler empty");
    return -1;
  }
  struct signal_frame* frame =
        (struct signal_frame *)(target->trapframe->sp - sizeof(*frame));
  if ((uint64_t)frame < target->ustack_base) {
    printk("stack error");
    return -1;
  }
  frame->saved_tf = *(target->trapframe);     
  target->trapframe->epc = sig_handler;
  target->trapframe->ra = (uint64_t) sigreturn_trap;
  target->trapframe->sp = (uint64_t)frame;
  return 0;
}

