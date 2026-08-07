#include "init.h"
#include "shell.h"
#include "uart.h"
#include "ramdisk.h"
#include "libfdt.h"

__attribute__ ((aligned (16))) char stack_start[1<< 20];

#ifdef ORANGEPI
#define Reg(base, reg) ((volatile uint32_t *)(base + (reg << 2)))
#else
#define Reg(base, reg) ((volatile unsigned char *)(base + (reg)))
#endif

#define ReadReg(base, reg)       (*(Reg(base, reg)))
#define WriteReg(base, reg, v)   (*(Reg(base, reg)) = (v))
void *dtb_ptr = (void *)0;

int main(void) {
  init_base_addr(0x10000000);
  // init_address();
  init_ramdisk_addr();
  open_shell();
}

void init_address() {
  int offset = fdt_path_offset(dtb_ptr, "/soc/uart@d4017100");
  if (offset < 0) 
    return;
  int len = 0;
  const fdt32_t *reg = fdt_getprop(dtb_ptr, offset, "reg", &len);
  if (reg && len >= 8) {
    uint32_t base_addr = fdt32_to_cpu(reg[0]);
    init_base_addr(base_addr);
  }
}

void init_ramdisk_addr() {
  print_hex((uintptr_t) dtb_ptr);
  print_next_line();
  int offset = fdt_path_offset(dtb_ptr, "/chosen");
  if (offset < 0) 
    return;
  int len = 0;
  
  const fdt32_t *start = fdt_getprop(dtb_ptr, offset, "linux,initrd-start", &len);
  uint32_t addr_s;
  uint32_t addr_e;
  if (start &&  len >= 4) {
    addr_s = fdt32_to_cpu(start[0]);
    print_hex(addr_s);
    print_next_line();
    const fdt32_t *end = fdt_getprop(dtb_ptr, offset, "linux,initrd-end", &len);
    if (end &&  len >= 4) {
      addr_e = fdt32_to_cpu(end[0]);
      print_hex(addr_e);
      print_next_line();
      init_cpio_addr(addr_s, addr_e);
    }
  }
  
}
