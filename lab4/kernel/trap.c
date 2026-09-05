#include "trap.h"
#include "riscv.h"
#include "palloc.h"
#include "uart.h"
#include "stdint.h"
#include "proc.h"
#include "sbi.h"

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
    
#define TIMER_FREQ 10000000
#define UART0_IRQ 10

void kernelvec();

extern char trampoline[], uservec[];
struct trapframe* userframe;
static uint64_t boot_time;

void trapinit(void)
{
  w_stvec((uint64_t)kernelvec);
  w_sie(r_sie() | SIE_STIE | SIE_SEIE);
  intr_on();
}

void timerinit() {
  boot_time = rdtime();
  sbi_set_timer(boot_time + TIMER_FREQ*2);
  print_num(rdtime());
  uartwrite_buf(clock_txt, 16);
  print_num(0);
}

void
clockintr()
{ 
  uint64_t cur_time = rdtime();
  uint64_t sec = (rdtime() - boot_time) / TIMER_FREQ;
  uartwrite_buf(clock_txt, 16);
  print_num(sec);
  sbi_set_timer(cur_time + TIMER_FREQ*2);
}

void init_frame() {
  userframe = (struct trapframe*) palloc_by_size(PAGE_SIZE);
  w_sscratch((uint64_t) userframe);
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
    uartwrite_buf("wrong intr", 16);
  }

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
  userframe->epc = sepc;

  if(r_scause() == 8) {
    // system call

    uartwrite_buf(trap_txt, 64);
    uartwrite_buf(scause_txt, 16);
    print_num(scause);
    uartwrite_buf(sepc_txt, 16);
    print_hex(sepc);
    uartwrite_buf(stval_txt, 16);
    print_num(stval);

  } else if((which_dev = devintr()) == 0){
    // interrupt or trap from an unknown source
    uartwrite_buf("wrong intr", 16);
  }

  prepare_return();
}

void proc_exec(void* proc_addr)
{
  extern char userret[];
  userframe->sp = (uint64_t) palloc_by_size(PAGE_SIZE);;
  userframe->epc = (uint64_t) proc_addr;
  prepare_return();
  ((void (*)(void))userret)();
}

void prepare_return(void) {
  intr_off();

  userframe->kernel_trap = (uint64_t) usertrap;
  w_stvec((uint64_t) trampoline);
  unsigned long x = r_sstatus();
  x &= ~SSTATUS_SPP;
  x |= SSTATUS_SPIE; 
  w_sstatus(x);
  w_sepc(userframe->epc);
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

    // // the PLIC allows each device to raise at most one
    // // interrupt at a time; tell the PLIC the device is
    // // now allowed to interrupt again.
    // if(irq)
    //   plic_complete(irq);

    return 1;
  } else if(scause == 0x8000000000000005L){
    // timer interrupt.
    clockintr();
    return 2;
  } else {
    return 0;
  }
}
