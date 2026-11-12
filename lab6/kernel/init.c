#include "vm.h"
#include "init.h"
#include "palloc.h"
#include "uart.h"
#include "riscv.h"
#include "ramdisk.h"
#include "trap.h"
#include "plic.h"
#include "timer.h"
#include "thread.h"
#include "video.h"
#include "../lib/libfdt.h"

__attribute__ ((aligned (16))) char stack_start[1 << 14];
uint64_t dtb_pa = 0;
void* dtb_ptr;

void mem_reserve();
void init_dtb();

int main(void) {
  init_dtb();
  trapinit();
  init_uart_address();
  init_ramdisk_addr();
  video_init();
  timerinit();
  plicinit();
  plicinithart();

  init_page();
  thread_init();
  
  schedule();
}

void init_dtb() {
  uint64_t dtb_va = init_mmio_addr(dtb_pa, PAGE_SIZE);
  dtb_ptr = (void*) dtb_va;
  uint64_t filesize = fdt_totalsize(dtb_ptr);
  if (filesize > (uint64_t)PMD_SIZE)
    init_mmio_addr(dtb_pa + PMD_SIZE, filesize);
}

void init_uart_address() {
  int offset = fdt_path_offset(dtb_ptr, UART_PATH);
  if (offset < 0) 
    return;
  int len = 0;
  const fdt32_t *reg = fdt_getprop(dtb_ptr, offset, "reg", &len);
  
  if (reg && len >= 8) {
    uint32_t uart_base = fdt32_to_cpu(reg[1]);
    uint64_t size = ((uint64_t)fdt32_to_cpu(reg[2]) << 32) | fdt32_to_cpu(reg[3]);
    uint64_t addr_va = init_mmio_addr(uart_base, size);
    init_base_addr(addr_va);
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
      init_mmio_addr(addr_s, addr_e - addr_s);
      init_cpio_addr(ptov(addr_s), ptov(addr_e));
      region_reserve(addr_s, addr_e - addr_s);
    }
  }
}

void init_page() {
  uartwrite_buf("start_init_page\n", 32);
  region_init();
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
