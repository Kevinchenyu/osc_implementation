ENTRY(_entry)

SECTIONS { 

    . = 0xffffffc000000000;
    . += 0x80200000;
    _kernel_start = .;

    .text : { *(.text) } 
    .rodata : { *(.rodata) } 

    . = ALIGN(0x1000);
    .trampoline : {
        *(trampsec)
        . = ALIGN(0x1000);
    }

    .data : { *(.data) } 

    . = ALIGN(8);
    _start_bss = .;
    .bss : { *(.sbss) *(.bss) *(COMMON)}
    . = ALIGN(8);
    _end_bss = .;
    . = ALIGN(16);
    . = . + 0x4000;
    _kernel_end = .;
}
