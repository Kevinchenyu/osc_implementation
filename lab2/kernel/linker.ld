ENTRY(_entry)

SECTIONS { 
    . = 0x82000000; 
    .text : { 
        *(.text.entry) 
        *(.text .text.*) 
    }
    .rodata : { 
        *(.rodata .rodata.*) 
    }
    . = ALIGN(0x1000);
    .data : { 
        *(.data .data.*) 
        *(.sdata .sdata.*) 
    }

    . = ALIGN(8);
    _start_bss = .;
    .bss : { *(.sbss) *(.bss) *(COMMON)}
    . = ALIGN(8);
    _end_bss = .;
}
