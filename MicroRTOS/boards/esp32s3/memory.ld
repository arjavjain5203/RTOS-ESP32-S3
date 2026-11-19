ENTRY(_start)

/* ESP-IDF v5.4.2 esp32s3/memory.ld.in and bootloader.ld describe the
   DIRAM alias (+0x6f0000) and the ROM-reserved high SRAM. */
MEMORY
{
    iram (rx) : ORIGIN = 0x40378000, LENGTH = 0x8000
    dram (rw) : ORIGIN = 0x3fc90000, LENGTH = 0x20000
}

SECTIONS
{
    .vectors : ALIGN(1024)
    {
        KEEP(*(.vectors))
    } > iram

    .iram.text : ALIGN(16)
    {
        *(.literal .literal.* .text .text.*)
        . = ALIGN(16);
    } > iram

    .dram.data : ALIGN(16)
    {
        *(.data .data.* .sdata .sdata.* .rodata .rodata.*)
        . = ALIGN(16);
    } > dram

    .bss (NOLOAD) : ALIGN(16)
    {
        __bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(16);
        __bss_end = .;
    } > dram

    .stacks (NOLOAD) : ALIGN(16)
    {
        . += 4096;
        __boot_stack_top = .;
        . += 4096;
        __interrupt_stack_top = .;
    } > dram

    /DISCARD/ : { *(.eh_frame .eh_frame.* .comment .note.GNU-stack) }
}

ASSERT((ADDR(.vectors) & 1023) == 0, "VECBASE alignment")
ASSERT(ORIGIN(iram) + LENGTH(iram) <= ORIGIN(dram) + 0x6f0000,
       "IRAM overlaps data through the SRAM alias")
