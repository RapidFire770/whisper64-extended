#!/usr/bin/env python3
"""Pack the boot bank and the PRGs into a 512KB GMod2 .crt.

usage: mkcrt.py OUT.crt BOOT.bin MENU.prg EDITOR.prg CONV.prg RENUM.prg LABEL.prg

Bank 0 is BOOT.bin (8192 bytes). Its last 256 bytes, $9F00-$9FFF, are the
directory that the loader in src/cart/boot.S reads: 8 bytes per PRG in
argument order, bank, 0, load address, length, SYS address. Each PRG starts
at $8000 of the next free bank and runs on through the banks that follow.
"""

import struct
import sys

BANK_SIZE = 0x2000
BANKS = 64
DIR_OFFSET = 0x1F00
LOAD_ADDR = 0x0801
RAM_END = 0xD000
GMOD2_TYPE = 60
SYS_TOKEN = 0x9E


class PackError(Exception):
    pass


def sys_address(name, prg):
    """The number after SYS in the BASIC stub that LLVM-MOS puts at $0801."""
    body = prg[2:]
    at = body.find(bytes([SYS_TOKEN]))
    if at < 0 or at > 16:
        raise PackError(f"{name}: no SYS in the BASIC stub")
    digits = b""
    for b in body[at + 1:]:
        if b == 0x20 and not digits:
            continue
        if not 0x30 <= b <= 0x39:
            break
        digits += bytes([b])
    if not digits:
        raise PackError(f"{name}: no SYS address")
    return int(digits)


def pack(boot, prgs):
    """boot is bank 0. prgs is a list of (name, bytes). Returns the ROM image."""
    if len(boot) != BANK_SIZE:
        raise PackError(f"boot bank is {len(boot)} bytes, not {BANK_SIZE}")
    if any(boot[DIR_OFFSET:]):
        raise PackError("boot code reaches the directory at $9F00")
    if len(prgs) * 8 > BANK_SIZE - DIR_OFFSET:
        raise PackError("too many programs for the directory")

    rom = bytearray(boot) + bytearray(BANK_SIZE * (BANKS - 1))
    bank = 1
    for i, (name, prg) in enumerate(prgs):
        if len(prg) < 3:
            raise PackError(f"{name}: empty PRG")
        load = prg[0] | prg[1] << 8
        data = prg[2:]
        if load != LOAD_ADDR:
            raise PackError(f"{name}: loads at ${load:04X}, not $0801")
        if load + len(data) > RAM_END:
            raise PackError(f"{name}: ends at ${load + len(data):04X}, past $D000")
        start = sys_address(name, prg)
        need = (len(data) + BANK_SIZE - 1) // BANK_SIZE
        if bank + need > BANKS:
            raise PackError(f"{name}: no banks left")
        rom[bank * BANK_SIZE:bank * BANK_SIZE + len(data)] = data
        struct.pack_into("<BBHHH", rom, DIR_OFFSET + i * 8,
                         bank, 0, load, len(data), start)
        bank += need
    return bytes(rom)


def crt(rom):
    """CRT header and one CHIP packet per bank, as cartconv -t gmod2 writes."""
    name = b"WHISPER64 EXTENDED".ljust(32, b"\0")
    out = bytearray(b"C64 CARTRIDGE   ")
    out += struct.pack(">IHHBB6s", 0x40, 0x0100, GMOD2_TYPE, 0, 1, b"")
    out += name
    for bank in range(BANKS):
        out += b"CHIP" + struct.pack(">IHHHH", 0x10 + BANK_SIZE, 2, bank,
                                     0x8000, BANK_SIZE)
        out += rom[bank * BANK_SIZE:(bank + 1) * BANK_SIZE]
    return bytes(out)


def main(argv):
    if len(argv) != 8:
        sys.stderr.write(__doc__)
        return 2
    out, boot_path, *prg_paths = argv[1:]
    with open(boot_path, "rb") as f:
        boot = f.read()
    prgs = []
    for path in prg_paths:
        with open(path, "rb") as f:
            prgs.append((path, f.read()))
    try:
        image = crt(pack(boot, prgs))
    except PackError as e:
        sys.stderr.write(f"mkcrt: {e}\n")
        return 1
    with open(out, "wb") as f:
        f.write(image)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
