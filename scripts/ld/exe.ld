MEMORY {
    rom (rx) : ORIGIN = 0x00000000 , LENGTH = 64K
    ram (rw) : ORIGIN = LENGTH(rom), LENGTH = 64K
}

PHDRS
{
    code         PT_LOAD;
    got          PT_LOAD;
    data         PT_LOAD;
    dynamic      PT_DYNAMIC;
}

SECTIONS {
    .text : ALIGN(8) {
        *(.text)
        *(.text*)
        . = ALIGN(8);
        *(.rodata)
        *(.rodata*)
        . = ALIGN(8);
    } > rom : code

    .got : ALIGN(8) {
        EXE_GOT_START = .;
        *(.got*)
        . = ALIGN(8);
        EXE_GOT_END = .;
    } > ram : got

    .data : ALIGN(8) {
        EXE_DATA_START = .;
        *(.data)
        *(.data*)
        . = ALIGN(8);
        EXE_DATA_END = .;
    } > ram : data

    .bss : ALIGN(8) {
        EXE_BSS_START = .;
        *(.bss)
        *(.bss*)
        . = ALIGN(8);
        EXE_BSS_END = .;
    } > ram : data

    .dynamic : ALIGN(8) {
        *(.dynamic)
    } : data : dynamic
}