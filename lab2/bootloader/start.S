.section .text
.global _start

_start:
  la      sp, stack_start          
  li      t0, 4096            
  add     sp, sp, t0      

  la      t0, _start_bss
  la      t1, _end_bss

clear_bss:
  bgeu    t0, t1, start   
  sd      zero, 0(t0)
  addi    t0, t0, 8
  j       clear_bss 

start:
  call main
