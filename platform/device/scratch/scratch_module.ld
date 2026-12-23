ENTRY(SCRATCH_MODULE_ENTRY)

MEMORY
{
    MODULE_RAM (rwx) : ORIGIN = 0x0308D000, LENGTH = 0x12000
}

SECTIONS
{
    .module :
    {
        LONG(0) LONG(0) LONG(0) LONG(0)
        KEEP(*(.rodata.SCRATCH_MODULE_ENTRY))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > MODULE_RAM

    .data : { *(.data .data.*) } > MODULE_RAM
    .bss (NOLOAD) :
    {
        scratch_bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        scratch_bss_end = .;
    } > MODULE_RAM

    .comment 0 : { *(.comment) }
    .ARM.attributes 0 : { *(.ARM.attributes) }

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}

ASSERT(ADDR(.module) == 0x0308D000, "the scratch module must start at 0x0308D000")
ASSERT(SCRATCH_MODULE_ENTRY == 0x0308D010, "the entry table must follow the 16-byte header")
ASSERT(SIZEOF(.data) == 0, "the scratch module may not hold initialised data")
ASSERT(scratch_bss_end <= 0x03097000, "leave at least 32 KB of High RAM for samples")
