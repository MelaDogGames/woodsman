/* Custom C64 linker script shifting imaginary registers to $14-$33 */

/* Place 32 imaginary registers (__rc0 - __rc31) at $10 - $2F */
__rc0 = 0x10;
INCLUDE imag-regs.ld
ASSERT(__rc0 == 0x10, "Inconsistent zero page map.")
ASSERT(__rc31 == 0x2F, "Inconsistent zero page map.")

MEMORY {
    /* Remaining zero page ($30-$8F) available for LTO zp variables.  Leave KERNAL area ($90-$FF) untouched if fallback loading */
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x90 - (__rc31 + 1)

    /* Standard C64 RAM without entering $C000 bank space as the loader is resident there ($0801 - $BFFF) */
    ram (rw) : ORIGIN = 0x0801, LENGTH = 0xc000 - 0x0801
}

REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
     /* Inline C64 BASIC SYS header ($0801), just in case we need uncompressed testing during a loader failure */
    .basic_header : {
        SHORT(0x080b)           /* Pointer to next BASIC line */
        SHORT(0x000a)           /* Line number: 10 */
        BYTE(0x9e)              /* BASIC SYS token */
        BYTE(0x32)              /* '2' */
        BYTE(0x30)              /* '0' */
        BYTE(0x36)              /* '6' */
        BYTE(0x39)              /* '9' ($0815, skipping over the bitmask lookup table) */
        BYTE(0x00)              /* End of BASIC line */
        SHORT(0x0000)           /* End of BASIC program */
    } >ram

    INCLUDE c.ld
}

/* Initial soft stack pointer (__rc0/__rc1) set to $C000 so it never touches it, growing downward */
__stack = 0xc000;

OUTPUT_FORMAT {
    /* Standard 2-byte PRG load address header ($0801) */
    SHORT(ORIGIN(ram))
    TRIM(ram)
}