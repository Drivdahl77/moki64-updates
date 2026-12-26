OUTPUT_FORMAT(elf64-x86-64)
ENTRY(_start)
PHDRS { text PT_LOAD FLAGS(5); rodata PT_LOAD FLAGS(4); data PT_LOAD FLAGS(6); }
SECTIONS {
 . = 0x88000001000;
 .text : { *(.text .text.*) } :text
 . = ALIGN(4096); .rodata : { *(.rodata .rodata.*) } :rodata
 . = ALIGN(4096); .data : { *(.data .data.* .got .got.*) . = ALIGN(8); init_from = .; KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array)) init_to = .; } :data
 .bss : { *(.bss .bss.*) *(COMMON) } :data
 /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment*) }
}
