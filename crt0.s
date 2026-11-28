; Startup code for cc65 and Shiru's NES library
; based on code by Groepaz/Hitmen <groepaz@gmx.net>, Ullrich von Bassewitz <uz@cc65.org>


FT_DPCM_OFF			= $c000		;$c000..$ffc0, 64-byte steps
FT_SFX_STREAMS			= 4		;number of sound effects played at once, 1..4

.define FT_DPCM_ENABLE  0			;undefine to exclude all DMC code
.define FT_SFX_ENABLE   1			;undefine to exclude all sound effects code



	.export _exit,__STARTUP__:absolute=1
	.export _fast_oam4,_fast_ghost_drop,_fast_flush_row,_fast_collision,_fast_lock_and_scan
	.import initlib,push0,popa,popax,_main,zerobss,copydata
	.import _shape_x_flat,_shape_y_flat,_row_off,_cell_to_tile,_vram_buf,_vram_len,_zp_clear_rows
	.importzp _oam_id,_zp_fo_wx,_zp_fo_wy,_zp_fo_px,_zp_fo_py,_zp_fo_tile,_zp_fo_pal,_zp_fo_off,_zp_grid,_zp_dirty,_zp_vhi,_zp_vlo

	; Linker generated symbols
	.import __RAM_START__   ,__RAM_SIZE__
	.import __ROM0_START__  ,__ROM0_SIZE__
	.import __STARTUP_LOAD__,__STARTUP_RUN__,__STARTUP_SIZE__
	.import	__CODE_LOAD__   ,__CODE_RUN__   ,__CODE_SIZE__
	.import	__RODATA_LOAD__ ,__RODATA_RUN__ ,__RODATA_SIZE__
	.import NES_MAPPER,NES_PRG_BANKS,NES_CHR_BANKS,NES_MIRRORING

	.include "zeropage.inc"



FT_BASE_ADR		=$0100	;page in RAM, should be $xx00

.define FT_THREAD       1	;undefine if you call sound effects in the same thread as sound update
.define FT_PAL_SUPPORT	1   ;undefine to exclude PAL support
.define FT_NTSC_SUPPORT	1   ;undefine to exclude NTSC support


PPU_CTRL	=$2000
PPU_MASK	=$2001
PPU_STATUS	=$2002
PPU_OAM_ADDR	=$2003
PPU_OAM_DATA	=$2004
PPU_SCROLL	=$2005
PPU_ADDR	=$2006
PPU_DATA	=$2007
PPU_OAM_DMA	=$4014
PPU_FRAMECNT	=$4017
DMC_FREQ	=$4010
CTRL_PORT1	=$4016
CTRL_PORT2	=$4017

OAM_BUF		=$0200
PAL_BUF		=$01c0



.segment "ZEROPAGE"

NTSC_MODE: 		.res 1
FRAME_CNT1: 		.res 1
FRAME_CNT2: 		.res 1
VRAM_UPDATE: 		.res 1
NAME_UPD_ADR: 		.res 2
NAME_UPD_ENABLE: 	.res 1
PAL_UPDATE: 		.res 1
PAL_BG_PTR: 		.res 2
PAL_SPR_PTR: 		.res 2
SCROLL_X: 		.res 1
SCROLL_Y: 		.res 1
SCROLL_X1: 		.res 1
SCROLL_Y1: 		.res 1
PAD_STATE: 		.res 2		;one byte per controller
PAD_STATEP: 		.res 2
PAD_STATET: 		.res 2
PPU_CTRL_VAR:		.res 1
PPU_CTRL_VAR1:		.res 1
PPU_MASK_VAR: 		.res 1
RAND_SEED: 		.res 2
FT_TEMP: 		.res 3

TEMP: 			.res 11

PAD_BUF			=TEMP+1

PTR			=TEMP	;word
LEN			=TEMP+2	;word
NEXTSPR			=TEMP+4
SCRX			=TEMP+5
SCRY			=TEMP+6
SRC			=TEMP+7	;word
DST			=TEMP+9	;word

RLE_LOW			=TEMP
RLE_HIGH		=TEMP+1
RLE_TAG			=TEMP+2
RLE_BYTE		=TEMP+3



.segment "HEADER"

    .byte $4e,$45,$53,$1a
	.byte <NES_PRG_BANKS
	.byte <NES_CHR_BANKS
	.byte <NES_MIRRORING|$02|(<NES_MAPPER<<4) ; $02 = battery-backed SRAM ($6000-$7FFF) for high scores
	.byte <NES_MAPPER&$f0
	.res 8,0



.segment "STARTUP"

start:
_exit:

    sei
    ldx #$ff
    txs
    inx
    stx PPU_MASK
    stx DMC_FREQ
    stx PPU_CTRL		;no NMI

initPPU:

    bit PPU_STATUS
@1:
    bit PPU_STATUS
    bpl @1
@2:
    bit PPU_STATUS
    bpl @2

; no APU frame counter IRQs
	lda #$40
	sta PPU_FRAMECNT

clearPalette:

	lda #$3f
	sta PPU_ADDR
	stx PPU_ADDR
	lda #$0f
	ldx #$20
@1:
	sta PPU_DATA
	dex
	bne @1

clearVRAM:

	txa
	ldy #$20
	sty PPU_ADDR
	sta PPU_ADDR
	ldy #$10
@1:
	sta PPU_DATA
	inx
	bne @1
	dey
	bne @1

clearRAM:

    txa
@1:
    sta $000,x
    sta $100,x
    sta $200,x
    sta $300,x
    sta $400,x
    sta $500,x
    sta $600,x
    sta $700,x
    inx
    bne @1

	lda #4
	jsr _pal_bright
	jsr _pal_clear
	jsr _oam_clear

    jsr	zerobss
	jsr	copydata

    lda #<(__RAM_START__+__RAM_SIZE__)
    sta	sp
    lda	#>(__RAM_START__+__RAM_SIZE__)
    sta	sp+1            ; Set argument stack ptr

	jsr	initlib

	lda #%10000000
	sta <PPU_CTRL_VAR
	sta PPU_CTRL		;enable NMI
	lda #%00000110
	sta <PPU_MASK_VAR

waitSync3:
	lda <FRAME_CNT1
@1:
	cmp <FRAME_CNT1
	beq @1

detectNTSC:
	ldx #52				;blargg's code
	ldy #24
@1:
	dex
	bne @1
	dey
	bne @1

	lda PPU_STATUS
	and #$80
	sta <NTSC_MODE

	jsr _ppu_off

.ifdef USE_FAMITONE
	ldx #<music_data
	ldy #>music_data
	lda <NTSC_MODE
	jsr FamiToneInit

.if(FT_SFX_ENABLE)
	ldx #<sounds_data
	ldy #>sounds_data
	jsr FamiToneSfxInit
.endif
.endif

	lda #$fd
	sta <RAND_SEED
	sta <RAND_SEED+1

	lda #0
	sta PPU_SCROLL
	sta PPU_SCROLL
	sta PPU_OAM_ADDR

	jmp _main			;no parameters

.ifdef USE_NESLIB_EXTRAS
	.include "display.sinc"
.endif

	.include "neslib.sinc"

; ---------------------------------------------------------------------------
; void __fastcall__ fast_oam4(void);
; Ultra-fast 6502 sprite emitter: writes 4 tetromino cells directly to OAM_BUF
; (~150 cycles total vs ~7,000 cycles in C).
; Inputs in ZP: _oam_id, _zp_fo_wx, _zp_fo_wy, _zp_fo_px, _zp_fo_py,
;               _zp_fo_tile, _zp_fo_pal, _zp_fo_off
; ---------------------------------------------------------------------------
.segment "CODE"
_fast_oam4:
	ldx <_oam_id
	ldy <_zp_fo_off
	lda #4
	sta <TEMP
@loop:
	clc
	lda _shape_y_flat,y
	adc <_zp_fo_py
	cmp #20
	bcs @skip             ; skip if py < 0 (unsigned >= 20) or py >= 20
	adc <_zp_fo_wy
	asl a
	asl a
	asl a
	sec
	sbc #1
	sta OAM_BUF+0,x       ; Y
	lda <_zp_fo_tile
	sta OAM_BUF+1,x       ; Tile
	lda <_zp_fo_pal
	sta OAM_BUF+2,x       ; Attr
	clc
	lda _shape_x_flat,y
	adc <_zp_fo_px
	clc
	adc <_zp_fo_wx
	asl a
	asl a
	asl a
	sta OAM_BUF+3,x       ; X
	inx
	inx
	inx
	inx
@skip:
	iny
	dec <TEMP
	bne @loop
	stx <_oam_id
	rts

; ---------------------------------------------------------------------------
; void __fastcall__ fast_ghost_drop(void);
; Fast 6502 vertical ghost drop: drops _zp_fo_py down _zp_grid until collision.
; Inputs in ZP: _zp_grid (ptr), _zp_fo_px, _zp_fo_py, _zp_fo_off.
; Output: _zp_fo_py = final ghost_y. Uses TEMP+0..TEMP+7.
; ---------------------------------------------------------------------------
_fast_ghost_drop:
	ldy <_zp_fo_off
	ldx #0
@prep:
	clc
	lda _shape_x_flat,y
	adc <_zp_fo_px
	sta <TEMP,x           ; TEMP+0..3 = cx[0..3]
	clc
	lda _shape_y_flat,y
	adc <_zp_fo_py
	sta <TEMP+4,x         ; TEMP+4..7 = y[0..3]
	iny
	inx
	cpx #4
	bne @prep

@step:
	ldx #0
@chk:
	inc <TEMP+4,x         ; y[x]++
	lda <TEMP+4,x
	bmi @next             ; above top of well -> empty
	cmp #20
	bcs @done             ; hit floor
	tay
	lda _row_off,y
	clc
	adc <TEMP,x
	tay
	lda (_zp_grid),y
	bne @done             ; hit occupied block
@next:
	inx
	cpx #4
	bne @chk
	inc <_zp_fo_py
	jmp @step
@done:
	rts

; ---------------------------------------------------------------------------
; void __fastcall__ fast_flush_row(void);
; Emits a 10-tile horizontal well row directly into _vram_buf (~316 cycles!).
; Inputs: _zp_grid = &p->grid[row_off[r]], _zp_vhi = MSB|NT_UPD_HORZ, _zp_vlo = LSB.
; Updates _vram_len += 13.
; ---------------------------------------------------------------------------
_fast_flush_row:
	ldx _vram_len
	lda <_zp_vhi
	sta _vram_buf,x
	inx
	lda <_zp_vlo
	sta _vram_buf,x
	inx
	lda #10
	sta _vram_buf,x
	inx
	ldy #0
@rloop:
	lda (_zp_grid),y
	sty <TEMP
	tay
	lda _cell_to_tile,y
	sta _vram_buf,x
	inx
	ldy <TEMP
	iny
	cpy #10
	bne @rloop
	stx _vram_len
	rts

; ---------------------------------------------------------------------------
; unsigned char __fastcall__ fast_collision(void);
; Checks 4 tetromino cells against well bounds and _zp_grid (~110 cycles!).
; Inputs in ZP: _zp_grid (ptr), _zp_fo_px, _zp_fo_py, _zp_fo_off.
; Returns: A = 1 (collision) or 0 (clear), X = 0.
; ---------------------------------------------------------------------------
_fast_collision:
	ldx <_zp_fo_off
	lda #4
	sta <TEMP
@cloop:
	clc
	lda _shape_x_flat,x
	adc <_zp_fo_px
	cmp #10
	bcs @hit              ; cx < 0 (unsigned >= 10) or cx >= 10
	sta <TEMP+1           ; save cx
	clc
	lda _shape_y_flat,x
	adc <_zp_fo_py
	bmi @ok               ; cy < 0 (above top of well -> empty)
	cmp #20
	bcs @hit              ; cy >= 20 -> hit floor
	tay
	lda _row_off,y
	clc
	adc <TEMP+1           ; row_off[cy] + cx
	tay
	lda (_zp_grid),y
	bne @hit              ; cell != EMPTY
@ok:
	inx
	dec <TEMP
	bne @cloop
	lda #0
	tax
	rts
@hit:
	lda #1
	ldx #0
	rts

; ---------------------------------------------------------------------------
; unsigned char __fastcall__ fast_lock_and_scan(void);
; Places 4 tetromino cells into _zp_grid, sets _zp_dirty[py]=1, scans
; min_y..max_y for full rows into _zp_clear_rows[0..3].
; Returns: A = cleared count (0..4), or 0xFF if any cell has py < 0 (topout).
; ---------------------------------------------------------------------------
_fast_lock_and_scan:
	lda #19
	sta <TEMP             ; TEMP+0 = min_y
	lda #0
	sta <TEMP+1           ; TEMP+1 = max_y
	sta <TEMP+4           ; TEMP+4 = cleared
	ldx <_zp_fo_off
	lda #4
	sta <TEMP+5           ; loop count = 4
@place:
	clc
	lda _shape_y_flat,x
	adc <_zp_fo_py
	bmi @topout           ; py < 0 -> top-out
	cmp <TEMP
	bcs @no_min
	sta <TEMP             ; min_y = py
@no_min:
	cmp <TEMP+1
	bcc @no_max
	sta <TEMP+1           ; max_y = py
@no_max:
	tay
	lda #1
	sta (_zp_dirty),y     ; dirty_row[py] = 1
	clc
	lda _shape_x_flat,x
	adc <_zp_fo_px
	clc
	adc _row_off,y        ; row_off[py] + px
	tay
	lda <_zp_fo_tile      ; cell = type + 1
	sta (_zp_grid),y
	inx
	dec <TEMP+5
	bne @place

	; Scan touched rows y = min_y .. max_y for full rows
	ldx <TEMP             ; X = y = min_y
@row_loop:
	ldy _row_off,x
	lda #10
	sta <TEMP+5
@col_loop:
	lda (_zp_grid),y
	beq @not_full
	iny
	dec <TEMP+5
	bne @col_loop
	; Row X is full
	ldy <TEMP+4
	txa
	sta _zp_clear_rows,y
	inc <TEMP+4
@not_full:
	cpx <TEMP+1
	beq @ldone
	inx
	jmp @row_loop
@ldone:
	lda <TEMP+4
	ldx #0
	rts
@topout:
	lda #$FF
	ldx #0
	rts

.segment "RODATA"

music_data:
;	.include "music.sinc"

.if(FT_SFX_ENABLE)
sounds_data:
;	.include "sounds.sinc"
.endif

.segment "CHARS"
	.incbin "assets/tiles.chr"

.segment "VECTORS"

	.word nmi	;$fffa vblank nmi
	.word start	;$fffc reset
	.word irq	;$fffe irq / brk

