ENTRY(_start)
SECTIONS
{
    . = 1M;
    /* Multiboot2 header must be early in the image and 8-byte aligned. */
    .multiboot2 ALIGN(8) : { KEEP(*(.multiboot2)) }
    .text ALIGN(4K) : { *(.text*) }
    .rodata ALIGN(4K) : { *(.rodata*) }
    .data ALIGN(4K) : { *(.data*) }
    .bss ALIGN(4K) : { *(COMMON) *(.bss*) }
}
