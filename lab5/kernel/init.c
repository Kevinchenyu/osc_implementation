#include "init.h"
#include "shell.h"
#include "palloc.h"
#include "uart.h"
#include "riscv.h"
#include "ramdisk.h"
#include "trap.h"
#include "plic.h"
#include "timer.h"
#include "thread.h"
#include "../lib/libfdt.h"

__attribute__ ((aligned (16))) char stack_start[1<< 14];
void *dtb_ptr = (void *)0;

void mem_reserve();

int main(void) {
  init_uart_address();
  init_ramdisk_addr();
  init_page();
  init_frame();

  timerinit();
  trapinit();
  plicinit();
  plicinithart();
  thread_init();
  // open_shell();
}

void init_uart_address() {
  int offset = fdt_path_offset(dtb_ptr, UART_PATH);
  if (offset < 0) 
    return;
  int len = 0;
  const fdt32_t *reg = fdt_getprop(dtb_ptr, offset, "reg", &len);
  if (reg && len >= 8) {
    uint32_t base_addr = fdt32_to_cpu(reg[1]);
    init_base_addr(base_addr);
  }
  uartinit();
}

void init_ramdisk_addr() {
  int offset = fdt_path_offset(dtb_ptr, "/chosen");
  if (offset < 0) 
    return;
  int len = 0;
  
  const fdt32_t *start = fdt_getprop(dtb_ptr, offset, "linux,initrd-start", &len);
  uint32_t addr_s;
  uint32_t addr_e;
  if (start &&  len >= 4) {
    addr_s = fdt32_to_cpu(start[0]);
    const fdt32_t *end = fdt_getprop(dtb_ptr, offset, "linux,initrd-end", &len);
    if (end &&  len >= 4) {
      addr_e = fdt32_to_cpu(end[0]);
      init_cpio_addr(addr_s, addr_e);
      region_reserve(addr_s, addr_e - addr_s);
    }
  }
}

void init_page() {
  // uartwrite_buf("start_init_page\n", 32);
  int offset = fdt_path_offset(dtb_ptr, MEMORY_PATH);
  if (offset < 0) 
    return;
  int len = 0;
  const fdt32_t *reg = fdt_getprop(dtb_ptr, offset, "reg", &len);
  if (reg && len >= 8) {
    uint32_t base_addr = fdt32_to_cpu(reg[1]);
    uint32_t size = fdt32_to_cpu(reg[3]);
    pool_init(base_addr, size);
  }
  mem_reserve();
  free_init();
  slab_pool_init();
}

void mem_reserve() {
  extern char _end_bss;
  region_reserve(KERNEL_START, (uintptr_t) &_end_bss - KERNEL_START);
  uint64_t addr, size;
  int num;
  for (int n = 0; ; n++) {
      num = fdt_get_mem_rsv(dtb_ptr, n, &addr, &size);
      if (num < 0) {
          break; 
      }
      if (size == 0) {
          break; 
      }
      region_reserve(addr, size);
  }
}
