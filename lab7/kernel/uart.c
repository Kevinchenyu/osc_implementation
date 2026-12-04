#include "uart.h"
#include "../lib/string.h"
#include <stdint.h>
#include <stdarg.h>
#include "buf.h"

#define RBR 0                 // receive buffer register (for input bytes)
#define THR 0                 // transmit holding register (for output bytes)
#define DLL 0                 // Divisor Latch Low Byte Register
#define DLH 1                 // Divisor Latch High Byte Register
#define IER 1                 // Interrupt enable register
#define IER_RX_ENABLE (1<<0)
#define IER_TX_ENABLE (1<<1)
#define IIR 2                 // Interrupt Identification Register (ISR status register)
#define FCR 2                 // FIFO control register
#define FCR_FIFO_ENABLE (1<<0)
#define FCR_FIFO_CLEAR (3<<1) // clear the content of the two FIFOs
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
#define RING_BUF_SIZE (1 << 12)

typedef void (*kernel_entry_t)(void);
void init_buf();

static void printint(long long xx, int base, int sign);
static void printptr(uint64_t x);

static const char *digits = "0123456789ABCDEF";
static char read_buf[RING_BUF_SIZE];
static char write_buf[RING_BUF_SIZE];
static volatile uint8_t *kernel_ptr = (uint8_t *)0x82000000;
static uintptr_t uart0_base = 0;
static ring_buf_t read_ring_buf;
static ring_buf_t write_ring_buf;


void uartinit(void) {

  volatile unsigned char value =
    *(volatile unsigned char *)uart0_base;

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
  
  // enable transmit and receive interrupts.
  WriteReg(uart0_base, IER, IER_TX_ENABLE | IER_RX_ENABLE);

  init_buf();

  uartwrite_buf("start success!\n", 20);
}

void init_buf() {
    read_ring_buf.buffer = read_buf;
    read_ring_buf.size = RING_BUF_SIZE;
    read_ring_buf.head = 0;
    read_ring_buf.tail = 0;
    write_ring_buf.buffer = write_buf;
    write_ring_buf.size = RING_BUF_SIZE;
    write_ring_buf.head = 0;
    write_ring_buf.tail = 0;
}

void init_base_addr(uintptr_t addr) {
    uart0_base = addr;
}

int uartwrite_buf(const char buf[], int n) {
    int i = 0;
    while (buf[i] != '\0') {
        if (i >= n) 
            break;
        uartputc(buf[i]);
        i++;
    }
    return i;
}   

int uartputc(char c) {
    uint8_t p = (uint8_t) c;
    if ((ReadReg(uart0_base, LSR) & (LSR_TX_IDLE)) == 0)
       return write_r_buf(&write_ring_buf, &p, 1);
    WriteReg(uart0_base, THR, c);
    return 1;
}

int uartread(char buf[], int max_len) {
    int i = 0;
    while (i < max_len) {
        int c = uartgetc_async();
        if (c == -1) {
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
        int c = uartgetc_async();
        if (c == -1) {
            continue;
        }
        if (c == '\n' || c == '\r') {
            print_next_line();
            break;
        }
        uartputc(c);
        buf[i++] = c;
    }
    buf[i] = '\0';
    return i;
}

int uartgetc(void) {
  if (ReadReg(uart0_base, LSR) & LSR_RX_READY){
    return ReadReg(uart0_base, RBR);
  }
  return -1;
}

int uartgetc_async(void) {
  uint8_t c;
  if (read_r_buf(&read_ring_buf, &c, 1) == 1){
    return c;
  }
  return -1;
}

void print_next_line() {
    uartwrite_buf("\r\n", 2);
}

void print_hex(long num) {
    if (num == 0) {
        uartputc('0');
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
        uartputc('0');
        print_next_line();
        return;
    }

    char tmp_buf[17];
    char *p = &tmp_buf[16];
    *p = '\0';

    long remainer = 0;
    while (num > 0) {
        remainer = num % 10;
        num = num / 10;
        *(--p) = '0' + remainer;
    }
    uartwrite_buf(p, 17);
    print_next_line();
}

static void
printint(long long xx, int base, int sign)
{
  char buf[20];
  int i;
  unsigned long long x;

  if(sign && (sign = (xx < 0)))
    x = -xx;
  else
    x = xx;

  i = 0;
  do {
    buf[i++] = digits[x % base];
  } while((x /= base) != 0);

  if(sign)
    buf[i++] = '-';

  while(--i >= 0)
    uartputc(buf[i]);
}

static void
printptr(uint64_t x)
{
  int i;
  uartputc('0');
  uartputc('x');
  for (i = 0; i < (sizeof(uint64_t) * 2); i++, x <<= 4)
    uartputc(digits[x >> (sizeof(uint64_t) * 8 - 4)]);
}

int
printk(char *fmt, ...)
{
  va_list ap;
  int i, cx, c0, c1, c2;
  char *s;

  va_start(ap, fmt);
  for(i = 0; (cx = fmt[i] & 0xff) != 0; i++){
    if(cx != '%'){
      uartputc(cx);
      continue;
    }
    i++;
    c0 = fmt[i+0] & 0xff;
    c1 = c2 = 0;
    if(c0) c1 = fmt[i+1] & 0xff;
    if(c1) c2 = fmt[i+2] & 0xff;
    if(c0 == 'd'){
      printint(va_arg(ap, int), 10, 1);
    } else if(c0 == 'l' && c1 == 'd'){
      printint(va_arg(ap, uint64_t), 10, 1);
      i += 1;
    } else if(c0 == 'l' && c1 == 'l' && c2 == 'd'){
      printint(va_arg(ap, uint64_t), 10, 1);
      i += 2;
    } else if(c0 == 'u'){
      printint(va_arg(ap, uint32_t), 10, 0);
    } else if(c0 == 'l' && c1 == 'u'){
      printint(va_arg(ap, uint64_t), 10, 0);
      i += 1;
    } else if(c0 == 'l' && c1 == 'l' && c2 == 'u'){
      printint(va_arg(ap, uint64_t), 10, 0);
      i += 2;
    } else if(c0 == 'x'){
      printint(va_arg(ap, uint32_t), 16, 0);
    } else if(c0 == 'l' && c1 == 'x'){
      printint(va_arg(ap, uint64_t), 16, 0);
      i += 1;
    } else if(c0 == 'l' && c1 == 'l' && c2 == 'x'){
      printint(va_arg(ap, uint64_t), 16, 0);
      i += 2;
    } else if(c0 == 'p'){
      printptr(va_arg(ap, uint64_t));
    } else if(c0 == 'c'){
      uartputc(va_arg(ap, unsigned int));
    } else if(c0 == 's'){
      if((s = va_arg(ap, char*)) == 0)
        s = "(null)";
      for(; *s; s++)
        uartputc(*s);
    } else if(c0 == '%'){
      uartputc('%');
    } else if(c0 == 0){
      break;
    } else {
      // Print unknown % sequence to draw attention.
      uartputc('%');
      uartputc(c0);
    }
  }
  va_end(ap);
  return 0;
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
    int c;
    for (i = 0; i < size; i++) {
        c = uartgetc();
        if (c == -1) {
            break;
        }
        kernel_ptr[i] = (uint8_t) c;
    }
    if (i != size) {
        return;
    }
    kernel_entry_t jump = (kernel_entry_t)kernel_ptr;
    jump();
}   

void uartintr(void)
{
  ReadReg(uart0_base, IIR);

  uint8_t c;
  while(ReadReg(uart0_base, LSR) & LSR_TX_IDLE){
    if (read_r_buf(&write_ring_buf, &c, 1) == 0) {
        break;
    }
    WriteReg(uart0_base, THR, c);
  }
  
  // read and process incoming characters.
  int r;
  while((r = uartgetc()) != -1) {
    c = (char) r;
    if (write_r_buf(&read_ring_buf, &c, 1) == 0) {
        break;
    }
  }
}