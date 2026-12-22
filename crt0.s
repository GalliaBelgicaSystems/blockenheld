; Startup code for cc65 and Shiru's NES library
; based on code by Groepaz/Hitmen <groepaz@gmx.net>, Ullrich von Bassewitz <uz@cc65.org>
; Note: FamiTone2 is omitted; audio is driven from the main loop via src/sfx.h.

	.export _exit,__STARTUP__:absolute=1
	.export _mmc1_set_bank
	.export _fast_oam4,_fast_qpiece_oam,_fast_qpiece_pair,_fast_flush_qrow,_fast_ghost_drop,_fast_flush_row,_fast_collision,_fast_lock_and_scan,_fast_shift_up,_fast_collapse_rows,_fast_bot_scan,_fast_bot_eval,_fast_bot_think_step,_fast_bot_act,_fast_bot_copy
	.import initlib,push0,popa,popax,_main,zerobss,copydata
	.import _shape_x_flat,_shape_y_flat,_qspr_tbl,_row_off,_cell_to_tile,_vram_buf,_vram_len,_zp_clear_rows,_cur_bot,_bot_col_tmp,_bot_cxs,_bot_cys
	.importzp _oam_id,_zp_fo_wx,_zp_fo_wy,_zp_fo_px,_zp_fo_py,_zp_fo_tile,_zp_fo_pal,_zp_fo_off,_zp_grid,_zp_dirty,_zp_vhi,_zp_vlo

	; Linker generated symbols
	.import __RAM_START__   ,__RAM_SIZE__
	.import __ROM0_START__  ,__ROM0_SIZE__
	.import __STARTUP_LOAD__,__STARTUP_RUN__,__STARTUP_SIZE__
	.import	__CODE_LOAD__   ,__CODE_RUN__   ,__CODE_SIZE__
	.import	__RODATA_LOAD__ ,__RODATA_RUN__ ,__RODATA_SIZE__
	.import NES_MAPPER,NES_PRG_BANKS,NES_CHR_BANKS,NES_MIRRORING

	.include "zeropage.inc"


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
	.byte (<NES_MAPPER&$f0)|$08               ; $08 = NES 2.0 header identifier
	.byte $00                                 ; Byte 8: mapper MSB / submapper
	.byte $00                                 ; Byte 9: PRG/CHR-ROM size MSB
	.byte $70                                 ; Byte 10: 8 KiB battery-backed PRG-NVRAM (64 << 7)
	.byte $00                                 ; Byte 11: CHR-RAM / CHR-NVRAM size (0 = CHR-ROM only)
	.byte $00                                 ; Byte 12: CPU/PPU timing (0 = NTSC NES)
	.byte $00                                 ; Byte 13: console type
	.byte $00                                 ; Byte 14: miscellaneous ROMs
	.byte $02                                 ; Byte 15: Default Expansion Device = NES Four Score (4P)



.segment "STARTUP"

start:
_exit:

    sei
    ldx #$ff
    txs
    ; Initialize MMC1 (Mapper 1): Vertical mirroring (10), fix Bank 3 at $C000 (11), 8KB CHR (0)
    lda #$80
    sta $8000
    lda #%00001110
    sta $8000
    lsr a
    sta $8000
    lsr a
    sta $8000
    lsr a
    sta $8000
    lsr a
    sta $8000
    ; CHR bank 0 -> $A000
    lda #0
    sta $a000
    sta $a000
    sta $a000
    sta $a000
    sta $a000
    ; PRG bank 0 -> $E000 (bit 4=0 enables 8KB battery WRAM at $6000-$7FFF)
    jsr _mmc1_set_bank
    ldx #0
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

	lda #$fd
	sta <RAND_SEED
	sta <RAND_SEED+1

	lda #0
	sta PPU_SCROLL
	sta PPU_SCROLL
	sta PPU_OAM_ADDR

	jmp _main			;no parameters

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

	; Fast path when all 4 cells have cy >= 0 (~68 cycles/row vs ~170!)
	lda <TEMP+4
	ora <TEMP+5
	ora <TEMP+6
	ora <TEMP+7
	bmi @step

	; Find max_y = max(TEMP+4..7) -> X = 19 - max_y (rows above floor)
	lda <TEMP+4
	cmp <TEMP+5
	bcs @m1
	lda <TEMP+5
@m1:
	cmp <TEMP+6
	bcs @m2
	lda <TEMP+6
@m2:
	cmp <TEMP+7
	bcs @m3
	lda <TEMP+7
@m3:
	sta <TEMP+8
	lda #19
	sec
	sbc <TEMP+8
	beq @fdone
	bmi @fdone
	tax                   ; X = remaining rows to floor (1..19)

	; Convert (cx[i], cy[i]) -> flat grid index TEMP+0..3 = row_off[cy[i]] + cx[i]
	ldy <TEMP+4
	lda _row_off,y
	clc
	adc <TEMP+0
	sta <TEMP+0
	ldy <TEMP+5
	lda _row_off,y
	clc
	adc <TEMP+1
	sta <TEMP+1
	ldy <TEMP+6
	lda _row_off,y
	clc
	adc <TEMP+2
	sta <TEMP+2
	ldy <TEMP+7
	lda _row_off,y
	clc
	adc <TEMP+3
	sta <TEMP+3

@flp:
	clc
	lda <TEMP+0
	adc #10
	sta <TEMP+0
	tay
	lda (_zp_grid),y
	bne @fdone
	lda <TEMP+1
	adc #10
	sta <TEMP+1
	tay
	lda (_zp_grid),y
	bne @fdone
	lda <TEMP+2
	adc #10
	sta <TEMP+2
	tay
	lda (_zp_grid),y
	bne @fdone
	lda <TEMP+3
	adc #10
	sta <TEMP+3
	tay
	lda (_zp_grid),y
	bne @fdone
	inc <_zp_fo_py
	dex
	bne @flp
@fdone:
	rts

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

; Ultra-fast 4P packed 4x4 OAM sprite emitter (~75 cycles for 1-2 sprites!)
; Inputs: zp_fo_wx=bx, zp_fo_wy=by, zp_fo_off=st*6, zp_fo_tile=base, zp_fo_pal=pal
_fast_qpiece_oam:
	ldx <_zp_fo_off
	ldy <_oam_id
	lda _qspr_tbl+2,x
	beq @q1
	ora <_zp_fo_tile
	sta OAM_BUF+1,y
	clc
	lda _qspr_tbl+1,x
	adc <_zp_fo_wy
	sec
	sbc #1
	sta OAM_BUF+0,y
	lda <_zp_fo_pal
	sta OAM_BUF+2,y
	clc
	lda _qspr_tbl+0,x
	adc <_zp_fo_wx
	sta OAM_BUF+3,y
	iny
	iny
	iny
	iny
@q1:
	lda _qspr_tbl+5,x
	beq @qdone
	ora <_zp_fo_tile
	sta OAM_BUF+1,y
	clc
	lda _qspr_tbl+4,x
	adc <_zp_fo_wy
	sec
	sbc #1
	sta OAM_BUF+0,y
	lda <_zp_fo_pal
	sta OAM_BUF+2,y
	clc
	lda _qspr_tbl+3,x
	adc <_zp_fo_wx
	sta OAM_BUF+3,y
	iny
	iny
	iny
	iny
@qdone:
	sty <_oam_id
	rts

; Fast 4P active+ghost OAM pair (~220 cycles/player vs ~850 in C!)
; Inputs: A = opt_ghost (0/1), zp_grid = Player*, zp_fo_wx = base_x_px,
;         zp_fo_wy = base_y_px, zp_fo_tile = active_base, zp_fo_pal = active_pal
; Reads Player fields at offsets 0=x, 1=y, 3=ghost_y, 4=type, 5=rot
_fast_qpiece_pair:
	sta <TEMP+7        ; opt_ghost
	lda <_zp_fo_wy
	sta <TEMP+6        ; base_y_px
	ldy #4
	lda (_zp_grid),y   ; type
	asl a
	asl a
	sta <TEMP+5
	ldy #5
	lda (_zp_grid),y   ; rot
	and #3
	ora <TEMP+5        ; st = (type<<2)|(rot&3)
	asl a              ; st*2
	sta <TEMP+5
	asl a              ; st*4
	clc
	adc <TEMP+5        ; st*6
	sta <_zp_fo_off
	ldy #0
	lda (_zp_grid),y   ; x (signed)
	asl a
	asl a
	clc
	adc <_zp_fo_wx
	sta <_zp_fo_wx
	ldy #1
	lda (_zp_grid),y   ; y (signed)
	sta <TEMP+5        ; save y
	asl a
	asl a
	clc
	adc <TEMP+6
	sta <_zp_fo_wy
	jsr _fast_qpiece_oam
	lda <TEMP+7        ; opt_ghost?
	beq @qp_done
	ldy #3
	lda (_zp_grid),y   ; ghost_y (signed)
	sec
	sbc <TEMP+5        ; ghost_y - y
	bmi @qp_done
	beq @qp_done
	lda (_zp_grid),y   ; ghost_y
	asl a
	asl a
	clc
	adc <TEMP+6
	sta <_zp_fo_wy
	lda #$B0
	sta <_zp_fo_tile
	lda #1
	sta <_zp_fo_pal
	jmp _fast_qpiece_oam
@qp_done:
	rts

; Ultra-fast 4P quarter-tile row packer (~260 cycles for 5 tiles = 20 Tetris cells!)
; Inputs: zp_grid = &grid[row_off[r0]], zp_vhi = nt_hi|HORZ, zp_vlo = nt_lo|wx
_fast_flush_qrow:
	ldx _vram_len
	lda <_zp_vhi
	sta _vram_buf,x
	inx
	lda <_zp_vlo
	sta _vram_buf,x
	inx
	lda #5
	sta _vram_buf,x
	inx
	stx <TEMP+4
	ldy #0
@qlp:
	lda #0
	sta <TEMP
	sta <TEMP+1
	lda (_zp_grid),y
	beq @qtr
	inc <TEMP
	cmp #8
	bne @qtr
	inc <TEMP+1
@qtr:
	iny
	lda (_zp_grid),y
	beq @qbl
	lda <TEMP
	ora #2
	sta <TEMP
	lda (_zp_grid),y
	cmp #8
	bne @qbl
	inc <TEMP+1
@qbl:
	tya
	clc
	adc #9
	tay
	lda (_zp_grid),y
	beq @qbr
	lda <TEMP
	ora #4
	sta <TEMP
	lda (_zp_grid),y
	cmp #8
	bne @qbr
	inc <TEMP+1
@qbr:
	iny
	lda (_zp_grid),y
	beq @qemit
	lda <TEMP
	ora #8
	sta <TEMP
	lda (_zp_grid),y
	cmp #8
	bne @qemit
	inc <TEMP+1
@qemit:
	lda <TEMP+1
	beq @qnorm
	lda #$E0
	bne @qor
@qnorm:
	lda #$D0
@qor:
	ora <TEMP
	ldx <TEMP+4
	sta _vram_buf,x
	inx
	stx <TEMP+4
	tya
	sec
	sbc #9
	tay
	cpy #10
	bne @qlp
	stx _vram_len
	rts

; Fast 10-row bot grid scanner (~1,700 cycles for 100 cells -> 2 frames per full board!)
; Input: A = start_row (0 or 10), zp_grid = &grid[row_off[start_row]]
; Updates _cur_bot+10 (top_y[0..9]) and _cur_bot+20 (row_cnt[r])
_fast_bot_scan:
	sta <TEMP          ; r = start_row
	clc
	adc #10
	sta <TEMP+1        ; end_r = start_row + 10
	ldy #0             ; grid index 0..99
@bs_row:
	lda #0
	sta <TEMP+2        ; cnt = 0
	ldx #0             ; col x = 0..9
@bs_col:
	lda (_zp_grid),y
	beq @bs_empty
	inc <TEMP+2        ; cnt++
	lda <TEMP          ; r
	cmp _cur_bot+10,x  ; r < top_y[x]?
	bcs @bs_empty
	sta _cur_bot+10,x  ; top_y[x] = r
@bs_empty:
	iny
	inx
	cpx #10
	bne @bs_col
	ldx <TEMP
	lda <TEMP+2
	sta _cur_bot+20,x  ; row_cnt[r] = cnt
	inc <TEMP
	lda <TEMP
	cmp <TEMP+1
	bne @bs_row
	rts

; Clear bonus table for 0..4 cleared lines
_bot_clr_tbl:
	.byte 0, 22, 58, 105, 200

; Ultra-fast O(1) bot placement evaluator (~820 cycles!)
; Inputs: zp_fo_off = SH_OFF(type, rot), zp_fo_wx = tx + 2 (0..11)
; Returns: A/X = signed 16-bit score (-30000 = $8AD0 if invalid/top-out)
_fast_bot_eval:
	lda #24
	sta <TEMP          ; TEMP = gy4 (start at H+4 = 24)
	ldy #0
	ldx <_zp_fo_off
@be_lp1:
	lda _shape_x_flat,x
	clc
	adc <_zp_fo_wx
	cmp #2
	bcc @be_inv0
	cmp #12
	bcs @be_inv0
	sec
	sbc #2
	sta _bot_cxs,y     ; cx = 0..9
	stx <TEMP+1
	tax
	lda _cur_bot+10,x  ; top_y[cx]
	clc
	adc #3
	ldx <TEMP+1
	sec
	sbc _shape_y_flat,x ; top_y[cx] + 3 - sy (>= 0)
	cmp <TEMP
	bcs @be_nomin
	sta <TEMP
@be_nomin:
	inx
	iny
	cpy #4
	bne @be_lp1
	beq @be_after1
@be_inv0:
	lda #$D0
	ldx #$8A
	rts
@be_after1:

	ldx #9
@be_cp:
	lda _cur_bot+10,x
	sta _bot_col_tmp,x
	dex
	bpl @be_cp

	lda #0
	sta <TEMP+2        ; clears = 0
	ldy #0
	ldx <_zp_fo_off
@be_lp2:
	lda <TEMP          ; gy4
	clc
	adc _shape_y_flat,x ; py4 = gy4 + sy
	cmp #4
	bcc @be_inv_res0
	cmp #24
	bcs @be_inv_res0
	sec
	sbc #4             ; py = 0..19
	sta _bot_cys,y
	stx <TEMP+1
	tax
	inc _cur_bot+20,x  ; row_cnt[py]++
	lda _cur_bot+20,x
	cmp #10
	bne @be_noclr
	inc <TEMP+2        ; clears++
@be_noclr:
	txa
	ldx _bot_cxs,y
	cmp _bot_col_tmp,x
	bcs @be_notop
	sta _bot_col_tmp,x
@be_notop:
	ldx <TEMP+1
	inx
	iny
	cpy #4
	bne @be_lp2
	beq @be_after2
@be_inv_res0:
	dey
	bmi @be_inv0
	ldx _bot_cys,y
	dec _cur_bot+20,x
	jmp @be_inv_res0
@be_after2:

	ldy #3
@be_res:
	ldx _bot_cys,y
	dec _cur_bot+20,x
	dey
	bpl @be_res

	lda #0
	sta <TEMP+3        ; holes
	sta <TEMP+4        ; bump
	ldx #9
@be_hb:
	lda _cur_bot+10,x
	sec
	sbc _bot_col_tmp,x
	clc
	adc <TEMP+3
	sta <TEMP+3
	cpx #9
	beq @be_hb_nxt
	lda _bot_col_tmp,x
	sec
	sbc _bot_col_tmp+1,x
	bcs @be_hb_pos
	eor #$FF
	clc
	adc #1
@be_hb_pos:
	clc
	adc <TEMP+4
	sta <TEMP+4
@be_hb_nxt:
	dex
	bpl @be_hb

	lda <TEMP+3
	sec
	sbc #4
	bcs @be_hol_ok
	lda #0
@be_hol_ok:
	sta <TEMP+3        ; holes

	; pos = gy4 * 6 + clear_bonus[clears]
	lda <TEMP
	asl a
	sta <TEMP+5
	asl a
	clc
	adc <TEMP+5
	ldx <TEMP+2
	clc
	adc _bot_clr_tbl,x
	sta <TEMP+5
	lda #0
	adc #0
	sta <TEMP+6

	; sub holes * 18 (= holes*16 + holes*2)
	lda #0
	sta <TEMP+1
	lda <TEMP+3
	asl a
	rol <TEMP+1
	sta <TEMP+0
	ldx <TEMP+1
	asl a
	rol <TEMP+1
	asl a
	rol <TEMP+1
	asl a
	rol <TEMP+1
	clc
	adc <TEMP+0
	sta <TEMP+0
	txa
	adc <TEMP+1
	sta <TEMP+1

	lda <TEMP+5
	sec
	sbc <TEMP+0
	sta <TEMP+5
	lda <TEMP+6
	sbc <TEMP+1
	sta <TEMP+6

	; sub bump * 3 (= bump*2 + bump)
	lda #0
	sta <TEMP+1
	lda <TEMP+4
	asl a
	rol <TEMP+1
	clc
	adc <TEMP+4
	sta <TEMP+0
	bcc @be_b3ok
	inc <TEMP+1
@be_b3ok:
	lda <TEMP+5
	sec
	sbc <TEMP+0
	sta <TEMP+5
	lda <TEMP+6
	sbc <TEMP+1
	tax
	lda <TEMP+5
	rts

; Ultra-fast 6502 batch bot placement thinker (~2,600 cycles for 3-4 valid evals!)
; Inputs: A = max_r (1, 2, or 4), zp_fo_tile = piece type (0..6), zp_fo_pal = valid_budget
; Updates _cur_bot (phase/cur_rot/cur_x/best_rot/best_x/best_score/move_tick) directly.
; Returns: A = 1 if finished (phase transitioned to BOT_ACT), 0 if more evals remain.
_fast_bot_think_step:
	sta <TEMP+8        ; max_r
	lda <_zp_fo_pal
	sta <TEMP+9        ; valid_rem
	lda #10
	sta <TEMP+10       ; total iteration cap
@bt_loop:
	lda <_zp_fo_tile
	asl a
	asl a
	ora _cur_bot+1     ; (type<<2) | cur_rot
	asl a
	asl a
	sta <_zp_fo_off
	lda _cur_bot+2     ; cur_x (-2..9)
	clc
	adc #2
	sta <_zp_fo_wx
	jsr _fast_bot_eval ; A=sc_lo, X=sc_hi ($8AD0 if invalid)
	cpx #$8A
	bne @bt_valid
	cmp #$D0
	beq @bt_adv
@bt_valid:
	dec <TEMP+9        ; valid_rem--
	sta <TEMP+7        ; sc_lo
	stx <TEMP+0        ; sc_hi
	lda _cur_bot+5     ; best_lo
	cmp <TEMP+7
	lda _cur_bot+6     ; best_hi
	sbc <TEMP+0
	bvc @bt_nv
	eor #$80
@bt_nv:
	bpl @bt_adv        ; best >= sc -> skip
	lda <TEMP+7
	sta _cur_bot+5
	lda <TEMP+0
	sta _cur_bot+6
	lda _cur_bot+1
	sta _cur_bot+3     ; best_rot = cur_rot
	lda _cur_bot+2
	sta _cur_bot+4     ; best_x = cur_x
@bt_adv:
	inc _cur_bot+2     ; cur_x++
	lda _cur_bot+2
	cmp #10
	bne @bt_chk
	lda #$FE           ; cur_x = -2
	sta _cur_bot+2
	inc _cur_bot+1     ; cur_rot++
	lda _cur_bot+1
	cmp <TEMP+8        ; cur_rot >= max_r?
	bcc @bt_chk
	lda #3             ; BOT_ACT
	sta _cur_bot+0
	lda #0
	sta _cur_bot+7     ; move_tick = 0
	lda #1
	ldx #0
	rts
@bt_chk:
	lda <TEMP+9
	beq @bt_ret0
	dec <TEMP+10
	bne @bt_loop
@bt_ret0:
	lda #0
	ldx #0
	rts

_bot_delay_tbl:
	.byte 9, 6, 4

; Ultra-fast zero-copy 6502 bot actuator (~85 cycles/bot -> all 4 bots act simultaneously!)
; Inputs: A = lvl (0=EASY, 1=MED, 2=HARD), zp_grid = Player*, zp_dirty = BotState*
; Returns: A = PAD_* button (0 if waiting/not in BOT_ACT), X = 0
_fast_bot_act:
	sta <TEMP+2        ; lvl
	ldy #27
	lda (_zp_grid),y   ; p->over
	bne @ba_ret0
	iny                ; y = 28: p->clear_timer
	lda (_zp_grid),y
	bne @ba_ret0
	ldy #0
	lda (_zp_dirty),y  ; b->phase
	cmp #3             ; BOT_ACT?
	bne @ba_ret0
	ldy #36
	lda (_zp_grid),y   ; p->piece_seq
	ldy #8
	cmp (_zp_dirty),y  ; b->last_seq
	bne @ba_ret0
	ldy #7
	lda (_zp_dirty),y  ; b->move_tick
	beq @ba_go
	sec
	sbc #1
	sta (_zp_dirty),y
@ba_ret0:
	lda #0
	ldx #0
	rts
@ba_go:
	ldx <TEMP+2        ; lvl
	lda _bot_delay_tbl,x
	sta (_zp_dirty),y  ; b->move_tick = delay

	ldy #5
	lda (_zp_grid),y   ; p->rot
	ldy #3
	cmp (_zp_dirty),y  ; b->best_rot
	beq @ba_chkx
	lda #$01           ; PAD_A
	ldx #0
	rts

@ba_chkx:
	ldy #0
	lda (_zp_grid),y   ; p->x (signed)
	ldy #4
	cmp (_zp_dirty),y  ; b->best_x (signed)
	beq @ba_drop
	sec
	sbc (_zp_dirty),y  ; p->x - best_x (signed)
	bvc @ba_nv
	eor #$80
@ba_nv:
	bmi @ba_right      ; p->x < best_x -> move RIGHT
	ldy #0
	lda (_zp_grid),y
	sec
	sbc #1
	sta <_zp_fo_px
	lda #$40           ; PAD_LEFT
	bne @ba_try_move
@ba_right:
	ldy #0
	lda (_zp_grid),y
	clc
	adc #1
	sta <_zp_fo_px
	lda #$80           ; PAD_RIGHT
@ba_try_move:
	sta <TEMP+3        ; save desired dir button
	ldy #1
	lda (_zp_grid),y
	sta <_zp_fo_py
	ldy #4
	lda (_zp_grid),y   ; p->type
	asl a
	asl a
	sta <TEMP+4
	iny                ; y = 5: p->rot
	lda (_zp_grid),y
	and #3
	ora <TEMP+4
	asl a
	asl a
	sta <_zp_fo_off
	lda <_zp_grid
	clc
	adc #87            ; offsetof(Player, grid) = 87
	sta <_zp_grid
	bcc @ba_noc
	inc <_zp_grid+1
@ba_noc:
	jsr _fast_collision
	cmp #0
	bne @ba_ret_up
	lda <TEMP+3        ; PAD_LEFT or PAD_RIGHT
	ldx #0
	rts

@ba_drop:
	lda <TEMP+2        ; lvl == BOT_EASY?
	bne @ba_ret_up
	ldy #3
	lda (_zp_grid),y   ; ghost_y
	sec
	sbc #3
	sta <TEMP+3
	ldy #1
	lda (_zp_grid),y   ; y
	sec
	sbc <TEMP+3
	bvc @ba_nv2
	eor #$80
@ba_nv2:
	bpl @ba_ret_up
	ldy #7
	lda #1
	sta (_zp_dirty),y  ; move_tick = 1
	lda #$20           ; PAD_DOWN
	ldx #0
	rts

@ba_ret_up:
	lda #$10           ; PAD_UP
	ldx #0
	rts

; Fast 40-byte BotState copy between _cur_bot and (_zp_grid) (~580 cycles!)
; Input: A = 0 (save _cur_bot -> (_zp_grid)), A = 1 (load (_zp_grid) -> _cur_bot)
_fast_bot_copy:
	ldy #39
	cmp #0
	bne @bc_load
@bc_save:
	lda _cur_bot,y
	sta (_zp_grid),y
	dey
	bpl @bc_save
	rts
@bc_load:
	lda (_zp_grid),y
	sta _cur_bot,y
	dey
	bpl @bc_load
	rts

; Fast shift_well_up_n: shifts zp_grid up by A rows (1..19) in ONE pass (~2,000 cycles!)
; Input: A = rows (1..19), zp_grid = p->grid
; unsigned char __fastcall__ fast_shift_up(unsigned char rows);
; Shifts well up by `rows`, fills bottom `rows` with GARBAGE (8),
; and returns 1 if any cell in top `rows` was non-empty (ceiling top-out).
; Preserves: _zp_grid. Clobbers: TEMP+0..TEMP+4, A, X, Y.
_fast_shift_up:
	tax
	lda _row_off,x     ; byte offset = rows * 10
	sta <TEMP+2
	ldy #0
	sty <TEMP+4        ; over_flag = 0
@su_chk:
	lda (_zp_grid),y
	beq @su_chk_ok
	lda #1
	sta <TEMP+4
	bne @su_chk_done
@su_chk_ok:
	iny
	cpy <TEMP+2
	bne @su_chk
@su_chk_done:
	lda #200
	sec
	sbc <TEMP+2        ; count = 200 - rows*10
	sta <TEMP+3
	lda <_zp_grid
	clc
	adc <TEMP+2
	sta <TEMP+0
	lda <_zp_grid+1
	adc #0
	sta <TEMP+1
	ldy #0
@su_lp:
	lda (TEMP+0),y
	sta (_zp_grid),y
	iny
	cpy <TEMP+3
	bne @su_lp
	lda #8             ; GARBAGE cell value
@su_fill:
	sta (_zp_grid),y
	iny
	cpy #200
	bne @su_fill
	lda <TEMP+4
	ldx #0
	rts

; Fast line-clear grid collapse (~2,600 cycles vs ~25,000!)
; Inputs: A = clear_cnt (1..4), zp_grid = p->grid, zp_dirty = p->clear_rows
_fast_collapse_rows:
	sta <TEMP+2        ; clear_cnt
	lda #19
	sta <TEMP+3        ; write_y = 19
	sta <TEMP+4        ; row = 19
@fc_row:
	ldy <TEMP+2
	dey
	lda <TEMP+4
@fc_chk:
	cmp (_zp_dirty),y
	beq @fc_next
	dey
	bpl @fc_chk
	ldx <TEMP+3
	cpx <TEMP+4
	beq @fc_decw
	ldy <TEMP+4
	lda <_zp_grid
	clc
	adc _row_off,y
	sta <TEMP+0
	lda <_zp_grid+1
	adc #0
	sta <TEMP+1
	lda <_zp_grid
	clc
	adc _row_off,x
	sta <TEMP+5
	lda <_zp_grid+1
	adc #0
	sta <TEMP+6
	ldy #9
@fc_cp:
	lda (TEMP+0),y
	sta (TEMP+5),y
	dey
	bpl @fc_cp
@fc_decw:
	dec <TEMP+3
@fc_next:
	dec <TEMP+4
	bpl @fc_row
	lda <TEMP+3
	bmi @fc_done
	tay
	lda _row_off,y
	clc
	adc #9
	tay
	lda #0
@fc_clr:
	sta (_zp_grid),y
	dey
	bpl @fc_clr
@fc_done:
	rts

; Switch 16KB MMC1 PRG bank at $8000-$BFFF (A = bank 0..2, bit 4=0 keeps WRAM enabled)
_mmc1_set_bank:
	sta $e000
	lsr a
	sta $e000
	lsr a
	sta $e000
	lsr a
	sta $e000
	lsr a
	sta $e000
	rts

.segment "CHARS"
	.incbin "assets/tiles.chr"

; Hardware-safe MMC1 reset stubs in switchable banks 0..2 ($BFF0..$BFFF -> $FFF0..$FFFF)
.macro MMC1_STUB
	sei
	lda #$80
	sta $8000
	jmp start
	.byte 0
	.word nmi
	.word $fff0
	.word irq
.endmacro

.segment "STUB0"
	MMC1_STUB
.segment "STUB1"
	MMC1_STUB
.segment "STUB2"
	MMC1_STUB

.segment "VECTORS"

	.word nmi	;$fffa vblank nmi
	.word start	;$fffc reset
	.word irq	;$fffe irq / brk

