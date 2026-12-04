#include <stdint.h>
#include "uart.h"
#include "syscall.h"
#include "video.h"

#define MAXPATH      128

uint64_t
sys_uart_read(void)
{
  uint64_t kva;
  int n;

  if (fetchaddr(0, &kva) < 0)
    return -1;
  
  argint(1, &n);
  return uartread((char*)kva, n);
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

uint64_t
sys_display(void)
{
  uint64_t img;
  int width;
  int height;
  if (fetchaddr(0, &img) < 0)
    return -1;
  argint(1, &width);
  argint(2, &height);
  video_bmp_display((unsigned int*) img, width, height);
  return 0;
}