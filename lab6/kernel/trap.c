#include "trap.h"
#include "riscv.h"
#include "palloc.h"
#include "uart.h"
#include "stdint.h"
#include "proc.h"
#include "sbi.h"
#include "plic.h"
#include "timer.h"
#include "vm.h"
#include "thread.h"
#include "syscall.h"

const char *trap_txt =     
    "=== S-Mode trap ===\r\n";
const char *scause_txt =     
    "scause: ";
const char *sepc_txt =     
    "sepc: ";
const char *stval_txt =     
    "stval: ";    
const char *clock_txt =     
    "boot time: ";    

void kernelvec();

extern char trampoline[], uservec[];
struct trapframe* userframe;
static uint64_t boot_time;

void trapinit(void)
{
  w_stvec((uint64_t)kernelvec);
  w_sie(r_sie() | SIE_STIE | SIE_SEIE);
  init_kernel_space(TRAMPOLINE, vtop((uint64_t)trampoline), PAGE_SIZE);
}

void
clockintr()
{
  struct timer_t* t = get_first_timer();
  uint64_t now = rdtime();
  if (t != NULL && t->time > now)  {
    list_del(&t->node);
    thread_unblock(t->thread);
  }
  sbi_set_timer(now + TIMER_FREQ * 2);
}

void 
kerneltrap()
{
  int which_dev = 0;
  uint64_t sepc = r_sepc();
  uint64_t sstatus = r_sstatus();
  uint64_t scause = r_scause();

  if((which_dev = devintr()) == 0){
    // interrupt or trap from an unknown source
    uartwrite_buf("wrong intr\n", 16);
  }

  if (which_dev == 2)
    yield();

  w_sepc(sepc);
  w_sstatus(sstatus);
}

uint64_t
usertrap(void)
{
  int which_dev = 0;
  // send interrupts and exceptions to kerneltrap(),
  // since we're now in the kernel.
  w_stvec((uint64_t)kernelvec);
  
  uint64_t scause = r_scause();
  uint64_t sepc = r_sepc();
  uint64_t stval = r_stval();

  // save user program counter.
  struct thread *t = thread_current();
  t->trapframe->epc = sepc;

  if(r_scause() == 8) {
    // system call
    t->trapframe->epc += 4;
    syscall();
  } else if((which_dev = devintr()) != 0){
    // interrupt or trap from an unknown source
  } else if((r_scause() == 15 || r_scause() == 13) &&
            vmfault(t->pagetable, r_stval(), (r_scause() == 13)? 1 : 0) != 0) {
    // page fault on lazily-allocated page
  } else {
    uartwrite_buf("wrong intr\n", 16);
    kexit(0);
  }

  if (which_dev == 2)
    yield();

  prepare_return();

  uint64_t satp = MAKE_SATP(vtop((uint64_t)t->pagetable));
  return satp;
}

void prepare_return(void) {
  intr_off();

  struct thread* c = thread_current();

  uint64_t trampoline_uservec = TRAMPOLINE + (uservec - trampoline);

  c->trapframe->kernel_satp = r_satp();
  c->trapframe->kernel_trap = (uint64_t) usertrap;
  c->trapframe->kernel_sp = c->kstack_base + PAGE_SIZE;
  c->trapframe->kernel_ptr = (uint64_t) c;
  w_stvec(trampoline_uservec);
  unsigned long x = r_sstatus();
  x &= ~SSTATUS_SPP;
  x |= SSTATUS_SPIE; 
  w_sstatus(x);
  w_sepc(c->trapframe->epc);
  // w_sscratch((uint64_t) c->trapframe);
}

int
devintr()
{
  uint64_t scause = r_scause();

  if(scause == 0x8000000000000009L){
    // this is a supervisor external interrupt, via PLIC.

    // irq indicates which device interrupted.
    int irq = plic_claim();

    if(irq == UART0_IRQ){
      uartintr();
    }
    // } else if(irq == VIRTIO0_IRQ){
    //   virtio_disk_intr();
    // } else if(irq){
    //   printf("unexpected interrupt irq=%d\n", irq);
    // }

    // the PLIC allows each device to raise at most one
    // interrupt at a time; tell the PLIC the device is
    // now allowed to interrupt again.
    if(irq)
      plic_complete(irq);

    return 1;
  } else if(scause == 0x8000000000000005L){
    // timer interrupt.
    clockintr();
    return 2;
  } else {
    return 0;
  }
}
