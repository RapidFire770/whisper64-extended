#!/usr/bin/env python3
"""Host checks for tools/mkcrt.py.

The header and CHIP layout are compared with VICE's cartconv when it is on
PATH. Run: python3 tools/test_mkcrt.py
"""

import os
import shutil
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkcrt  # noqa: E402


def fake_prg(size, sys_addr=2061):
    stub = bytes([0x0B, 0x08, 0x5D, 0x1E, 0x9E]) + str(sys_addr).encode() + b"\0\0\0"
    body = stub + bytes((i * 7) & 0xFF for i in range(size - len(stub)))
    return bytes([0x01, 0x08]) + body


def fake_boot():
    boot = bytearray(mkcrt.BANK_SIZE)
    boot[0:9] = bytes([0x09, 0x80, 0x09, 0x80, 0xC3, 0xC2, 0xCD, 0x38, 0x30])
    return bytes(boot)


def refuses(boot, prgs, text):
    try:
        mkcrt.pack(boot, prgs)
    except mkcrt.PackError as e:
        assert text in str(e), str(e)
        return
    raise AssertionError("no refusal: " + text)


def main():
    boot = fake_boot()
    prgs = [("menu", fake_prg(3000)), ("edit", fake_prg(43258, 2071)),
            ("conv", fake_prg(16384)), ("renum", fake_prg(8193)),
            ("label", fake_prg(36033))]
    rom = mkcrt.pack(boot, prgs)
    assert len(rom) == 512 * 1024
    assert rom[:9] == boot[:9]

    bank = 1
    for i, (_name, prg) in enumerate(prgs):
        ent = struct.unpack_from("<BBHHH", rom, mkcrt.DIR_OFFSET + i * 8)
        data = prg[2:]
        assert ent[0] == bank, (i, ent)
        assert ent[1:4] == (0, 0x0801, len(data)), (i, ent)
        off = bank * mkcrt.BANK_SIZE
        assert rom[off:off + len(data)] == data
        bank += (len(data) + mkcrt.BANK_SIZE - 1) // mkcrt.BANK_SIZE
    assert struct.unpack_from("<H", rom, mkcrt.DIR_OFFSET + 6)[0] == 2061
    assert struct.unpack_from("<H", rom, mkcrt.DIR_OFFSET + 14)[0] == 2071
    # 3000, 43258, 16384, 8193, 36033 bytes take 1, 6, 2, 2, 5 banks.
    assert [rom[mkcrt.DIR_OFFSET + i * 8] for i in range(5)] == [1, 2, 8, 10, 12]

    image = mkcrt.crt(rom)
    assert len(image) == 0x40 + 64 * (0x10 + mkcrt.BANK_SIZE)
    assert image[:16] == b"C64 CARTRIDGE   "
    assert struct.unpack_from(">IHHBB", image, 16) == (0x40, 0x0100, 60, 0, 1)
    for b in range(64):
        at = 0x40 + b * (0x10 + mkcrt.BANK_SIZE)
        assert image[at:at + 4] == b"CHIP"
        assert struct.unpack_from(">IHHHH", image, at + 4) == (0x2010, 2, b, 0x8000, 0x2000)
        assert image[at + 0x10:at + 0x10 + mkcrt.BANK_SIZE] == \
            rom[b * mkcrt.BANK_SIZE:(b + 1) * mkcrt.BANK_SIZE]

    if shutil.which("cartconv"):
        with tempfile.TemporaryDirectory() as tmp:
            raw = os.path.join(tmp, "rom.bin")
            out = os.path.join(tmp, "ref.crt")
            with open(raw, "wb") as f:
                f.write(rom)
            subprocess.run(["cartconv", "-t", "gmod2", "-i", raw, "-o", out],
                           check=True, capture_output=True)
            with open(out, "rb") as f:
                ref = f.read()
            # Only the 32-byte cartridge name differs.
            assert ref[:0x20] == image[:0x20]
            assert ref[0x40:] == image[0x40:]
        print("cartconv layout matches")

    long_boot = bytearray(boot)
    long_boot[mkcrt.DIR_OFFSET] = 0xEA
    refuses(bytes(long_boot), prgs, "reaches the directory")
    refuses(boot[:-1], prgs, "not 8192")
    refuses(boot, [("high", bytes([0x00, 0xC0]) + b"\0" * 10)], "not $0801")
    refuses(boot, [("big", fake_prg(0xD000 - 0x0801 + 1))], "past $D000")
    refuses(boot, [("nosys", bytes([0x01, 0x08]) + b"\0" * 40)], "no SYS")
    refuses(boot, [("p%d" % i, fake_prg(40000)) for i in range(13)], "no banks left")

    print("ok mkcrt")


if __name__ == "__main__":
    main()
