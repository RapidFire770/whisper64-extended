/* GMod2 bank 0: boot code from $8000, directory at $9F00 (mkcrt.py fills it).
 * The stub runs at $02A7 and the loader in the tape buffer at $0340. */

ENTRY(cold)

MEMORY {
    rom  (rx)  : ORIGIN = 0x8000, LENGTH = 0x1F00
    dir  (r)   : ORIGIN = 0x9F00, LENGTH = 0x0100
    stub (rwx) : ORIGIN = 0x02A7, LENGTH = 0x0059
    load (rwx) : ORIGIN = 0x0340, LENGTH = 0x00BC
}

SECTIONS {
    .header : { KEEP(*(.rom.header)) } > rom
    .rom    : { KEEP(*(.rom)) } > rom
    .stub   : { KEEP(*(.stub)) } > stub AT> rom
    stub_rom = LOADADDR(.stub);
    .load   : { KEEP(*(.load)) } > load AT> rom
    load_rom = LOADADDR(.load);
}

/* basic_zp.S and menu.c use these two addresses. */
ASSERT(ADDR(.stub) == 0x02A7, "stub moved")
ASSERT(stub_sig == 0x02B4, "stub signature moved")
ASSERT(ADDR(.load) == 0x0340, "loader moved")

OUTPUT_FORMAT { FULL(rom) FULL(dir) }
