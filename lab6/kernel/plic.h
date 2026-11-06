#ifndef PLIC_H
#define PLIC_H

#define UART0_IRQ 10

int plic_claim(void);
void plic_complete(int irq);
void plicinit(void);
void plicinithart(void);

#endif