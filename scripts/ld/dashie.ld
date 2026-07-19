MEMORY
{
    flash (rx)      : ORIGIN = 0x08000000, LENGTH = 512K
    ram   (xrw)     : ORIGIN = 0x20000000, LENGTH = 96K
}

STACK_END = 0x20017000;

PHDRS
{
    code         PT_LOAD;
    data         PT_LOAD;
}

SECTIONS
{
    . = ORIGIN(flash);
    .text : {
        *(.vectors);
        . = ALIGN(1024);
        *(.text);
        *(.text*);
        . = ALIGN(4);
        *(.rodata);
        *(.rodata*);
        . = ALIGN(4);
        INCLUDE scripts/ld/section_common.ld
    } > flash : code

    .plt : ALIGN(4) {
        PLT_START = .;
        *(.plt)
        . = ALIGN(4);
        PLT_END = .;
    } > flash : code

    .dynsym : ALIGN(4) {
        DYNSYM_START = .;
        *(.dynsym)
        . = ALIGN(4);
        DYNSYM_END = .;
    } > flash : code

    .rel.plt : ALIGN(4) {
        REL_PLT_START = .;
        *(.rel.plt)
        . = ALIGN(4);
        REL_PLT_END = .;
    } > flash : code

    .dynstr : ALIGN(4) {
        DYNSTR_START = .;
        *(.dynstr)
        . = ALIGN(4);
        DYNSTR_END = .;
    } > flash : code

    INIT_DATA_VALUES = LOADADDR(.data);

    .data : {
        INIT_DATA_START = .;
        *(.data);
        *(.data*);
        . = ALIGN(4);
    } > ram AT > flash : data

    .got : ALIGN(4) {
        GOT_START = .;
        *(.got)
        . = ALIGN(4);
        GOT_END = .;
    } > ram AT > flash : data

    .got.plt : ALIGN(4) {
        GOT_PLT_START = .;
        *(.got.plt)
        . = ALIGN(4);
        GOT_PLT_END = .;
        INIT_DATA_END = .;
    } > ram AT > flash : data

    .bss : {
        BSS_START = .;
        *(.bss);
        *(.bss*);
        . = ALIGN(4);
        BSS_END = .;
    } > ram : data

    .heap_stack : {
    . = ALIGN(4);
    HEAP_START = .;
    . = ALIGN(4);
    } > ram : data
}
