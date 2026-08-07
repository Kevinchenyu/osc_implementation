ENTRY(_start)

SECTIONS { 
    . = 0x80200000; 
    .text : { *(.text.start) *(.text)} 
    .rodata : { *(.rodata) } 
    . = ALIGN(0x1000);
    .data : { *(.data) } 

    . = ALIGN(8);
    _start_bss = .;
    .bss : { *(.sbss) *(.bss) *(COMMON)}
    . = ALIGN(8);
    _end_bss = .;
}
