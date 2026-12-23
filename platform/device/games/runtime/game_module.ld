ENTRY(GS_MODULE_INFO)

MEMORY
{
    MODULE_RAM (rwx) : ORIGIN = 0x0308D000, LENGTH = 0x12000
}

SECTIONS
{
    .module :
    {
        LONG(0) LONG(0) LONG(0) LONG(0)
        KEEP(*(.rodata.GAME_MODULE_ENTRY))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > MODULE_RAM

    .data : { *(.data .data.*) } > MODULE_RAM
    .bss (NOLOAD) :
    {
        game_bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        game_bss_end = .;
    } > MODULE_RAM

    .comment 0 : { *(.comment) }
    .ARM.attributes 0 : { *(.ARM.attributes) }

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}

ASSERT(ADDR(.module) == 0x0308D000, "a game module must start at 0x0308D000")
ASSERT(GS_MODULE_INFO == 0x0308D010, "the entry table must follow the 16-byte header")
ASSERT(SIZEOF(.data) == 0, "a game module may not hold initialised data")
ASSERT(game_bss_end <= 0x0309F000, "a game module must end inside the module window at 0x0309F000")
