#include "syscall.h"
#include "timer.h"
#include "signal.h"
#include "vm.h"
#include "thread.h"

#define MAXPATH      128   // maximum file path name

uint64_t
sys_getpid(void)
{
  return thread_current()->pid;
}

uint64_t
sys_fork(void)
{
  return kfork();
}

uint64_t
sys_exec(void)
{
  char path[MAXPATH];
  if(argstr(0, path, MAXPATH) < 0)
    return -1;
  return kexec(path);
}

uint64_t
sys_waitpid(void)
{
  long pid;
  arglong(0, &pid);
  return waitpid(pid);
}

uint64_t
sys_exit(void)
{
  int status;
  argint(0, &status);
  kexit(status);
  return 0;  // not reached
}

uint64_t
sys_stop(void)
{
  long pid;
  arglong(0, &pid);
  return stop(pid);
}

uint64_t
sys_usleep(void)
{
  uint32_t usec;
  arguint(0, &usec);
  sleep(thread_current(), usec);
  return 0;
}

uint64_t
sys_signal(void)
{
  long pid;
  uint64_t handler;
  arglong(0, &pid);
  argaddr(1, &handler);
  signal(pid, handler);
  return 0;
}

uint64_t
sys_sigreturn(void)
{
  sigreturn();
  return 0;
}

uint64_t
sys_kill(void)
{
  long pid;
  int signum;
  arglong(0, &pid);
  arguint(1, &signum);
  return kill(pid,signum);
}

uint64_t
sys_mmap(void)
{
  uint64_t addr;
  unsigned long length;
  int prot;
  int flags;
  argaddr(0, &addr);
  arglong(1, &length);
  arguint(2, &prot);
  if (prot & ~PROT_ALL)
    return 0;
  arguint(3, &flags);
  if (flags != MAP_ANONYMOUS && flags != MAP_POPULATE)
    return 0;
  return mmap((void*) addr, length, prot, flags);
}