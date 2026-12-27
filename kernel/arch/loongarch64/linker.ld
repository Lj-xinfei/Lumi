OUTPUT_ARCH(loongarch)
ENTRY(_start)

BASE_ADDRESS = 0x9000000000200000;

SECTIONS
{
    . = BASE_ADDRESS;

    .text : AT(0x00200000) {
        *(.text.entry)
        *(.text .text.*)
    }

    . = ALIGN(4K);
    .rodata : {
        *(.rodata .rodata.*)
    }

    . = ALIGN(4K);
    .data : {
        *(.data .data.*)
    }

    . = ALIGN(4K);
    _bss_start = .;
    .bss : {
        *(.bss.stack)
        *(.bss .bss.*)
        *(COMMON)
    }
    . = ALIGN(4K);
    _bss_end = .;
    _kernel_end = .;
}
