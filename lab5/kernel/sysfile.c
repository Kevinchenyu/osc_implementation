#include <stdint.h>
#include "uart.h"
#include "syscall.h"

#define MAXPATH      128

uint64_t
sys_uart_read(void)
{
  uint64_t p;
  int n;

  argaddr(0, &p);
  argint(1, &n);
  return uartread((char*)p, n);
}

uint64_t
sys_uart_write(void)
{
  char buf[MAXPATH];
  int n;
  
  if(argstr(0, buf, MAXPATH) < 0)
    return -1;
  argint(1, &n);
  return uartwrite_buf(buf, n);
}