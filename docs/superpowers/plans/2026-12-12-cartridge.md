# GMod2 Cartridge Build Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build `whisper64.crt`, a 512KB GMod2 cartridge with a startup menu that runs the editor or a tool and comes back to the menu when the program exits, while the four PRG builds keep working from disk.

**Architecture:** Bank 0 holds a boot routine, a 16-byte return stub that is copied to `$02A7`, a loader copied to `$0340`, and a directory at `$9F00`. The boot copies the menu PRG into RAM. The menu calls the loader with an index; the loader copies that PRG out of the banks to its load address, turns the cartridge off (`$DE00 = $40`), and jumps to the `SYS` address. A program leaving through `tool_exit_ready` checks the bytes `W64` at `$02B4`. With them it jumps to `$02A7`, which turns bank 0 back on and resets, so the cartridge boots the menu again. Without them it warm-starts BASIC as before.

**Tech Stack:** LLVM-MOS SDK (`c64`), 6502 assembly in `.S` files, Python 3 for the CRT packer, VICE `x64sc -cartcrt` for the emulator check.

**Spec:** Thread request (Josh, December 11–12, 2026): a cartridge with a startup menu that lists the editor and each tool, each program returns to the menu, the menu can exit to BASIC, and the PRG builds keep working.

## Global Constraints

- GMod2 only uses `$DE00`. Nothing on the cartridge side may touch `$DF00`, which is the REU.
- GMod2 is CRT type 60, EXROM 0, GAME 1, 64 CHIP packets of `$2000` at `$8000`, chip type 2. `cartconv -t gmod2` only accepts a 512KB image, so the packer pads to 512KB.
- `$DE00 = $40` turns the cartridge off. `$DE00 = $00` is bank 0, cartridge on. Bit 7 stays 0 (flash write enable).
- Every program image must load at `$0801` and end at or below `$D000`.
- The PRG builds stay byte-compatible in behavior: no signature in RAM, no change.
- The editor stays under `__bss_end` `$CC00`.

## Review Focus

- A program exits while 80-column mode is on: the menu must come back on a normal 40-column text screen.
- A tool exits with a drive channel still open: the menu still boots and the next LOAD from BASIC works.
- Exit to BASIC from the menu: BASIC shows the full 38911 bytes free and `SYS 679` brings the menu back.
- A PRG run from disk after power-on (no cartridge, no signature) exits to BASIC exactly as before.
- A program image grows past `$D000` or the banks run out: the packer refuses to write the CRT.

---

### Task 1: Boot ROM, return stub, and loader

**Files:**
- Create: `src/cart/boot.S`, `src/cart/boot.ld`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `build/w64boot.bin`, exactly 8192 bytes for bank 0. Stub at `$02A7` (entry, `SYS 679`), signature `W64` at `$02B4`. Loader at `$0340`, called with the index in A: 0 menu, 1 editor, 2 W64CONV, 3 W64RENUM, 4 W64LABEL, `$FF` exit to BASIC. Directory at `$9F00`, 8 bytes per entry: bank, 0, load address, length, `SYS` address (all little-endian words).

- [ ] Cold start: `SEI`, stack, IOINIT, RAMTAS, RESTOR, CINT through the KERNAL jump table, copy the stub and the loader, `LDA #0`, `JMP $0340`.
- [ ] Loader: `$01 = $37`, `$DE00 = 0`, read the entry, copy across banks (source wraps from `$A000` to `$8000` and selects the next bank), `$DE00 = $40`, `CLI`, jump to the `SYS` address. `$FF` sets MEMTOP to `$A000`, RESTOR, CINT, and jumps through `($A000)`.
- [ ] CMake target `w64boot.bin` links with `-nostartfiles -nostdlib -T src/cart/boot.ld`.

### Task 2: Menu program

**Files:**
- Create: `src/cart/menu.c`
- Modify: `CMakeLists.txt`

- [ ] `w64menu.prg`, `-Oz`, same screen colors as the tools (border 12, background black, green text, yellow selection). Rows: editor, W64CONV, W64RENUM, W64LABEL, EXIT TO BASIC. Keys 1–5, cursor up/down, RETURN. The footer says `SYS 679 RETURNS TO THIS MENU`.
- [ ] A selection calls the loader at `$0340` with the index in A.

### Task 3: Programs return to the menu

**Files:**
- Modify: `src/conv/basic_zp.S`, `src/main.c`, `src/help.c`, `CMakeLists.txt`

- [ ] `tool_exit_ready` checks `W64` at `$02B4` after it restores `$02`–`$8F`. Match: `JMP $02A7`. No match: `JMP ($A002)` as today.
- [ ] Editor links `src/conv/basic_zp.S`. CTRL+X (24) asks `EXIT WHISPER64? (Y/N)`. Yes leaves 80-column mode, then calls `tool_exit_ready(current_drive)`. Help page 1 lists `CTRL+X - EXIT`.
- [ ] Check `__bss_end` in `build/whisper64.map` stays under `$CC00`.

### Task 4: CRT packer and build target

**Files:**
- Create: `tools/mkcrt.py`, `tools/test_mkcrt.py`
- Modify: `CMakeLists.txt`, `run_vice.sh`

- [ ] `python3 tools/mkcrt.py OUT.crt BOOT.bin MENU.prg EDITOR.prg CONV.prg RENUM.prg LABEL.prg`. Each PRG starts on a bank boundary at bank 1 and up. The `SYS` address comes from the BASIC stub (`$9E` then digits). Refuse a load address other than `$0801`, an end past `$D000`, a boot image that is not 8192 bytes or reaches `$9F00`, and running out of 64 banks.
- [ ] `tools/test_mkcrt.py`: header bytes match `cartconv -t gmod2` (type `$003C`, EXROM 0, GAME 1, 64 CHIP packets, chip type 2), directory entries match the PRGs, payload round-trips, and each refusal case raises.
- [ ] CMake `whisper64_crt` target in `ALL` writes `build/whisper64.crt`. `./run_vice.sh cart` starts VICE with it, the REU, and the D64.

### Task 5: Emulator check, docs

- [ ] VICE with the REU: menu shows, each program starts, RUN/STOP in a tool and CTRL+X in the editor (40 and 80 columns) return to the menu, exit to BASIC shows 38911 bytes free, `SYS 679` returns.
- [ ] Disk PRGs: W64CONV RUN/STOP still ends at `READY.`; editor CTRL+X ends at `READY.`.
- [ ] README, AGENTS.md, and `docs/Todo-List.md` describe the cartridge.
