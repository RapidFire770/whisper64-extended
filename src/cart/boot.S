; GMod2 bank 0. The KERNAL reset jumps through $8000 when it finds CBM80 at
; $8004. That happens before IOINIT and RAMTAS, so the cold start runs them.
;
; GMod2 has one register at $DE00 and nothing at $DF00, so the REU stays
; visible. Bits 0-5 pick the 8KB bank at $8000. Bit 6 set drives EXROM high
; and the cartridge is gone. Bit 7 is flash write enable and stays clear.
;
; The stub and the loader are copied to RAM. The loader is in the tape buffer
; because it copies over $0801-$CFFF and switches the bank under its own feet.
; The stub is at $02A7 so it outlives the program: a program that finds W64 at
; $02B4 jumps there to come back to the menu. SYS 679 does the same from BASIC.
; RAMTAS clears $0200-$03FF on every reset, so a disk PRG run after a power-on
; never sees W64.

GMOD2    = $de00
CART_OFF = $40
DIR      = $9f00
src      = $fb
dst      = $fd

.section .rom.header,"ax",@progbits
  .word cold
  .word cold
  .byte $c3, $c2, $cd, $38, $30

.section .rom,"ax",@progbits
.globl cold
cold:
  sei
  ldx #$ff
  txs
  cld
  stx $d016
  jsr $ff84
  jsr $ff87
  jsr $ff8a
  jsr $ff81
  cli
  ldx #stub_end - stub
copy_stub:
  lda stub_rom - 1,x
  sta stub - 1,x
  dex
  bne copy_stub
  ldx #load_end - load
copy_load:
  lda load_rom - 1,x
  sta load - 1,x
  dex
  bne copy_load
  lda #0
  jmp load

.section .stub,"ax",@progbits
.globl stub_sig
stub:
  sei
  lda #$37
  sta $01
  lda #0
  sta GMOD2
  jmp ($fffc)
stub_sig:
  .ascii "W64"
stub_end:

; A = directory index, or $FF for BASIC. A directory entry is 8 bytes: bank,
; 0, load address, length, SYS address. Each program starts at $8000 of its
; bank. Writes under ROML land in RAM, so $8000-$9FFF fills like any other page.
.section .load,"ax",@progbits
load:
  sei
  ldx #$37
  stx $01
  ldx #0
  stx GMOD2
  cmp #$ff
  beq to_basic
  asl
  asl
  asl
  tax
  lda DIR,x
  sta bank
  lda DIR+2,x
  sta dst
  lda DIR+3,x
  sta dst+1
  lda DIR+4,x
  sta count
  lda DIR+5,x
  sta count+1
  lda DIR+6,x
  sta go+1
  lda DIR+7,x
  sta go+2
  lda #0
  sta src
  lda #$80
  sta src+1
  lda bank
  sta GMOD2
  ldy #0
next:
  lda count
  ora count+1
  beq done
  lda (src),y
  sta (dst),y
  inc dst
  bne 1f
  inc dst+1
1:
  lda count
  bne 2f
  dec count+1
2:
  dec count
  inc src
  bne next
  inc src+1
  lda src+1
  cmp #$a0
  bne next
  lda #$80
  sta src+1
  inc bank
  lda bank
  sta GMOD2
  jmp next
done:
  lda #CART_OFF
  sta GMOD2
  cli
go:
  jmp $0000

; Cartridge off, then MEMTOP $A000, so BASIC cold start counts 38911 bytes.
to_basic:
  lda #CART_OFF
  sta GMOD2
  ldx #0
  ldy #$a0
  clc
  jsr $ff99
  jsr $ff8a
  jsr $ff81
  cli
  jmp ($a000)
bank:
  .byte 0
count:
  .word 0
load_end:
