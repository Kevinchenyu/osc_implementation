.section .text
.global _entry

_entry:
  mv      tp, a0
  la      sp, stack_start          
  li      t0, (1 << 14)            
  add     sp, sp, t0      

  la      t0, _start_bss
  la      t1, _end_bss

clear_bss:
  bgeu    t0, t1, start   
  sd      zero, 0(t0)
  addi    t0, t0, 8
  j       clear_bss 

start:
  la t0, dtb_ptr
  sd a1, 0(t0)
  call main
