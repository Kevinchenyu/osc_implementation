#ifndef INIT_H
#define INIT_H

#include "../lib/string.h"

#ifdef ORANGEPI
#define KERNEL_START 0x00200000
#define UART_PATH "/soc/uart@d4017100"
#define MEMORY_PATH "/memory@0"
#else
#define KERNEL_START 0x80200000
#define UART_PATH "/soc/serial@10000000"
#define MEMORY_PATH "/memory@80000000"
#endif

void init_uart_address();
void init_ramdisk_addr();
void init_page();

#endif