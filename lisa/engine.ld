ENTRY(los_entry)
SECTIONS {
 . = 0;
 .text : { KEEP(*(.entry)) *(.text*) }
 .rodata : { *(.rodata*) }
 .data : { *(.data*) }
 . = ALIGN(2); __image_end = .;
 .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(2); __bss_end = .; }
 /DISCARD/ : { *(.comment*) *(.eh_frame*) }
}
