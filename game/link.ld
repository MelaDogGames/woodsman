/* Custom C64 linker script */

/* Place 32 imaginary registers (__rc0 - __rc31) at $10 - $2F */
__rc0 = 0x10;
INCLUDE imag-regs.ld
ASSERT(__rc0 == 0x10, "Inconsistent zero page map.")
ASSERT(__rc31 == 0x2F, "Inconsistent zero page map.")

MEMORY {
    /* Remaining zero page ($30-$8F) available for LTO zp variables.  Leave KERNAL area ($90-$FF) untouched if fallback loading */
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x90 - (__rc31 + 1)

    /* Don't let the program cross into the intended VIC space ($4000 - $7FFF).  Error if too big. */
    ram (rw) : ORIGIN = 0x0801, LENGTH = 0x4000 - 0x0801

    /* Give C stack 256 bytes to work with (we aren't using heap here much at all on 6502). Instead, fill it with structs of arrays. */
    soa_ram (rw) : ORIGIN = 0xB000, LENGTH = 0xBF00 - 0xB000
}

INPUT(basic-header.o)

REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    /* Must come before c.ld so the BASIC stub sits right at $0801 */
    .basic_header : { *(.basic_header) } >ram

    INCLUDE c.ld

    .soa_pools (NOLOAD) : {
        *(.soa_pools*)
    } > soa_ram
}

/* Initial soft stack pointer (__rc0/__rc1) set so it never touches the resident loader at $C000, growing downward toward $B000 */
__stack = 0xc000;
__heap_limit = 0x4000;

OUTPUT_FORMAT {
    SHORT(ORIGIN(ram))
    TRIM(ram)
}