#include "riscv.h"
#include "plic.h"
#include "vm.h"

#define PLIC 0x0c000000L
#define PLIC_VA (ptov(PLIC))
#define PLIC_SZ 0x600000

#define PLIC_SCLAIM(hart) (PLIC_VA + 0x201004 + (hart)*0x2000)
#define PLIC_SENABLE(hart) (PLIC_VA + 0x2080 + (hart)*0x100)
#define PLIC_SPRIORITY(hart) (PLIC_VA + 0x201000 + (hart)*0x2000)

//
// the riscv Platform Level Interrupt Controller (PLIC).
//

int cpuid() {
  // int id = r_tp();
  // return id;
  return 0;
}

void plicinit(void)
{
  init_mmio_addr(PLIC, PLIC_SZ);
  // set desired IRQ priorities non-zero (otherwise disabled).
  *(uint32_t*)(PLIC_VA + UART0_IRQ*4) = 1;
}

void
plicinithart(void)
{
  int hart = cpuid();
  
  // set enable bits for this hart's S-mode
  // for the uart and virtio disk.
  *(uint32_t*)PLIC_SENABLE(hart) = (1 << UART0_IRQ);

  // // set this hart's S-mode priority threshold to 0.
  *(uint32_t*)PLIC_SPRIORITY(hart) = 0;
}

// ask the PLIC what interrupt we should serve.
int
plic_claim(void)
{
  int hart = cpuid();
  int irq = *(uint32_t*)PLIC_SCLAIM(hart);
  return irq;
}

// tell the PLIC we've served this IRQ.
void
plic_complete(int irq)
{
  int hart = cpuid();
  *(uint32_t*)PLIC_SCLAIM(hart) = irq;
}
