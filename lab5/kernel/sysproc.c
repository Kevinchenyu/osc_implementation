#include "thread.h"
#include "syscall.h"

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