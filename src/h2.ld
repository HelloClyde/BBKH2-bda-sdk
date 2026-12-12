OUTPUT_ARCH(mips)
ENTRY(h2_entry)

SECTIONS {
    . = 0x81c30040;
    .entry : { KEEP(*(.text.h2_entry)) }
    .text : { *(.text .text.* .gnu.linkonce.t.*) }
    .rodata : { *(.rodata .rodata.* .srodata .srodata.* .gnu.linkonce.r.*) }
    .data : { *(.data .data.* .sdata .sdata.* .gnu.linkonce.d.*) }
    .bss (NOLOAD) : {
        __h2_bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        __h2_bss_end = .;
    }
    ASSERT(h2_entry == 0x81c30040, "H2 entry point moved")
    ASSERT(. <= 0x82000000, "Application exceeds the H2 32 MiB RAM address space")
    /DISCARD/ : { *(.reginfo .MIPS.abiflags .pdr .comment .gnu.attributes .eh_frame*) }
}
