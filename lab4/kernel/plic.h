#ifndef PLIC_H
#define PLIC_H

#define PLIC 0x0c000000L
#define UART0_IRQ 10

#define PLIC_SCLAIM(hart) (PLIC + 0x201004 + (hart)*0x2000)
#define PLIC_SENABLE(hart) (PLIC + 0x2080 + (hart)*0x100)
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart)*0x2000)

int plic_claim(void);
void plic_complete(int irq);
void plicinit(void);
void plicinithart(void);

#endif