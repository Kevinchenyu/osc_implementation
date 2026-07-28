#ifndef UART_H
#define UART_H

#ifdef ORANGEPI
#define UART0 0xD4017000
#define Reg(reg) ((volatile uint32_t *)(UART0 + (reg)))
#else
#define UART0 0x10000000L
#define Reg(reg) ((volatile unsigned char *)(UART0 + (reg)))
#endif

void uartinit(void);
void uartwrite(const char buf[], int n);
int uartread(char buf[], int max_len);
char uartgetc(void);
void print_hex(long num);

#endif