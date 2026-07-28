#include "uart.h"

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
#define LSR_RX_READY (1<<0)   // input is waiting to be read from RHR
#define LSR_TX_IDLE (1<<5)    // THR can accept another character to send
#define MSR 6                 // Modem Status register

#define ReadReg(reg) (*(Reg(reg)))
#define WriteReg(reg, v) (*(Reg(reg)) = (v))

static const char *digits = "0123456789ABCDEF";
static char buf[4096];

void uartinit(void) {

  // disable interrupts.
  WriteReg(IER, 0x00);

  // special mode to set baud rate.
  WriteReg(LCR, LCR_BAUD_LATCH);

  // DLL for baud rate of 38.4K.
  WriteReg(DLL, 0x03);

  // DLH for baud rate of 38.4K.
  WriteReg(DLH, 0x00);

  // leave set-baud mode,
  // and set word length to 8 bits, no parity.
  WriteReg(LCR, LCR_EIGHT_BITS);

  // reset and enable FIFOs.
  WriteReg(FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);

  uartwrite("start success!\n", 20);
}

void uartwrite(const char buf[], int n) {
    int i = 0;
    while (buf[i] != '\0') {
        if (i > n) 
            break;
        while ((ReadReg(LSR) & (LSR_TX_IDLE)) == 0) {
        }
        WriteReg(THR, buf[i]);
        i++;
    }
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

char uartgetc(void) {
  while (!(ReadReg(LSR) & LSR_RX_READY)){
  }
  return ReadReg(RBR);
}

void print_hex(long num) {
    if (num == 0) {
        uartwrite("0", 1);
        return;
    }

    char buf[17];
    char *p = &buf[16];
    *p = '\0';


    while (num > 0) {
        *(--p) = digits[num & 0xF];
        num >>= 4;
    }
    while (p > buf) {
        *(--p) = '0';
    }

    uartwrite("0x", 2);
    uartwrite(p, 17);
}