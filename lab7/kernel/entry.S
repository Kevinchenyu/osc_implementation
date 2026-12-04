.section .text
.global _entry

_entry:
  la      t0, _start_bss
  la      t1, _end_bss

clear_bss:
  bgeu    t0, t1, start   
  sd      zero, 0(t0)
  addi    t0, t0, 8
  j       clear_bss  

start:
  la t0, dtb_pa
  sd a1, 0(t0)        // a1 = dtb address
  mv tp, a0          // a0 =  hart_id
  
  la      sp, stack_start
  li      t0, (1 << 14)
  add     sp, sp, t0
  
  call   setup_vm
  la    t0, higher_half_entry          # 低位的 PA（medany: auipc，PC 在低位）
  li    t1, 0xffffffc000000000         # VA_OFFSET
  add   t0, t0, t1                     # 變成高位 VA
  jr    t0

.align 2
higher_half_entry:
  li      t0, 0xffffffc000000000
  add     sp, sp, t0               

  call    drop_identity_map
  call    main
