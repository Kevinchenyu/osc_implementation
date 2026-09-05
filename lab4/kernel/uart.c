#include "uart.h"
#include "../lib/string.h"
#include <stdint.h>

#define RBR 0                 // receive buffer register (for input bytes)
#define THR 0                 // transmit holding register (for output bytes)
#define DLL 0                 // Divisor Latch Low Byte Register
#define DLH 1                 // Divisor Latch High Byte Register
#define IER 1                 // Interrupt enable register
#define IER_RX_ENABLE (1<<0)
#define IER_TX_ENABLE (1<<1)
#define IIR 2                 // Interrupt Identification Register
#define FCR 2                 // FIFO control register
#define FCR_FIFO_ENABLE (1<<0)
#define FCR_FIFO_CLEAR (3<<1) // clear the content of the two FIFOs
#define ISR 2                 // interrupt status register
#define LCR 3                 // line control register
#define LCR_EIGHT_BITS (3<<0)
#define LCR_BAUD_LATCH (1<<7) // special mode to set baud rate
#define MCR 4                 // Modem Control register
#define LSR 5                 // line status register
#define LSR_RX_READY (1<<0)   // input is waiting to be read from RBR
#define LSR_TX_IDLE (1<<5)    // THR can accept another character to send
#define MSR 6                 // Modem Status register

#ifdef ORANGEPI
#define Reg(base, reg) ((volatile uint32_t *)(base + (reg << 2)))
#else
#define Reg(base, reg) ((volatile unsigned char *)(base + (reg)))
#endif

#define ReadReg(base, reg)       (*(Reg(base, reg)))
#define WriteReg(base, reg, v)   (*(Reg(base, reg)) = (v))

typedef void (*kernel_entry_t)(void);

static const char *digits = "0123456789ABCDEF";
static char read_buf[4096];
static char write_buf[4096];
static volatile uint8_t *kernel_ptr = (uint8_t *)0x82000000;
static uintptr_t uart0_base = 0;


void uartinit(void) {

  // disable interrupts.
  WriteReg(uart0_base, IER, 0x00);

  // special mode to set baud rate.
  WriteReg(uart0_base, LCR, LCR_BAUD_LATCH);

  // DLL for baud rate of 38.4K.
  WriteReg(uart0_base, DLL, 0x03);

  // DLH for baud rate of 38.4K.
  WriteReg(uart0_base, DLH, 0x00);

  // leave set-baud mode,
  // and set word length to 8 bits, no parity.
  WriteReg(uart0_base, LCR, LCR_EIGHT_BITS);

  // reset and enable FIFOs.
  WriteReg(uart0_base, FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);

  // reset and enable FIFOs.
  WriteReg(uart0_base, FCR, IER_TX_ENABLE | IER_RX_ENABLE);

  uartwrite_buf("start success!\n", 20);
}

void init_base_addr(uintptr_t addr) {
    uart0_base = addr;
}

void uartwrite_buf(const char buf[], int n) {
    int i = 0;
    while (buf[i] != '\0') {
        if (i > n) 
            break;
        uartwrite_char(buf[i]);
        i++;
    }
}   

void uartwrite_char(char c) {
    while ((ReadReg(uart0_base, LSR) & (LSR_TX_IDLE)) == 0) {
    }
    WriteReg(uart0_base, THR, c);
}

int uartread(char buf[], int max_len) {
    int i = 0;
    while (i < max_len - 1) {
        char c = uartgetc();
        if (c == '\n' || c == '\r') {
            break;
        }
        buf[i++] = c;
    }
    buf[i] = '\0';
    return i;
}

int uartread_write(char buf[], int max_len) {
    int i = 0;
    while (i < max_len - 1) {
        char c = uartgetc();
        if (c == '\n' || c == '\r') {
            print_next_line();
            break;
        }
        uartwrite_char(c);
        buf[i++] = c;
    }
    buf[i] = '\0';
    return i;
}

char uartgetc(void) {
  if (ReadReg(uart0_base, LSR) & LSR_RX_READY){
    return ReadReg(uart0_base, RBR);
  }
  return -1;
}

void print_next_line() {
    uartwrite_buf("\r\n", 2);
}

void print_hex(long num) {
    if (num == 0) {
        uartwrite_char('0');
        print_next_line();
        return;
    }

    char tmp_buf[17];
    char *p = &tmp_buf[16];
    *p = '\0';


    while (num > 0) {
        *(--p) = digits[num & 0xF];
        num >>= 4;
    }
    while (p > tmp_buf) {
        *(--p) = '0';
    }

    uartwrite_buf("0x", 2);
    uartwrite_buf(p, 17);
    print_next_line();
}

void print_num(long num) {
    if (num == 0) {
        uartwrite_char('0');
        print_next_line();
        return;
    }

    char tmp_buf[17];
    char *p = &tmp_buf[16];
    *p = '\0';

    int remainer = 0;
    while (num > 0) {
        remainer = num % 10;
        num = num / 10;
        *(--p) = '0' + remainer;
    }
    uartwrite_buf(p, 17);
    print_next_line();
}

uint32_t uart_recv_uint32(void) {
    uint32_t val = 0;
    val |= ((uint32_t)uartgetc()) << 0;   
    val |= ((uint32_t)uartgetc()) << 8;
    val |= ((uint32_t)uartgetc()) << 16;
    val |= ((uint32_t)uartgetc()) << 24;
    return val;
}

void uart_read_loader(uint32_t size) {
    uint32_t i;
    for (i = 0; i < size; i++) {
        kernel_ptr[i] = (uint8_t) uartgetc();
        uartwrite_char('1');
    }
    kernel_entry_t jump = (kernel_entry_t)kernel_ptr;
    jump();
}   

void uartintr() {
    
}