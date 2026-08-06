#include "init.h"
#include "uart.h"

__attribute__ ((aligned (16))) char stack_start[1<< 8];

const char *wrong_h_txt = "Wrong Header!\n";

typedef void (*kernel_entry_t)(void);

#define KERNEL_ADDR 0x82000000

int main(void) {
  while (1) {
    bootloader();
  }
}

void bootloader()
{
    uartinit();
    uint32_t magic = uart_recv_uint32();
    if (magic == MAGIC_HEADER) {
      uint32_t kernel_size = uart_recv_uint32();
      uart_read_loader(kernel_size);        
    } 
    uartwrite_buf(wrong_h_txt, 256);
}



