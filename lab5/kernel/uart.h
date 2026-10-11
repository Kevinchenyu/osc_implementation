#ifndef UART_H
#define UART_H

#include <stdint.h>

#define MAGIC_HEADER 0x544F4F42 // "BOOT"

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t size;
} header_t;

void init_base_addr(uintptr_t addr);
void uartinit(void);
int uartputc(char c);
int uartgetc_async(void);
int uartwrite_buf(const char buf[], int n);
int uartread(char buf[], int max_len);
int uartread_write(char buf[], int max_len);
int uartgetc(void);
void print_num(long num);
void print_hex(long num);
void print_next_line();
int printk(char *fmt, ...);
uint32_t uart_recv_uint32(void);
void uart_read_loader(uint32_t size);
void uartintr();

#endif