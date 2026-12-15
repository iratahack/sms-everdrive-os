.area	_HEADER (ABS)
.org 	0
    jp	sms_rst

.org	0x08
    reti
.org	0x10
    reti
.org	0x18
    reti
.org	0x20
    reti
.org	0x28
    reti
.org	0x30
    reti
.org	0x38
    reti
.org	0x66
    reti

; RAM map: the data (_DATA, _INITIALIZED) starts at 0xC000, the stack grows down
; from STACK_TOP. STACK_SIZE bytes below STACK_TOP are reserved for it
; (STACK_BOTTOM..STACK_TOP). Everything between the end of the data
; (_bi_ram_end) and STACK_BOTTOM is the osMallocRam pool. sms_rst fills the
; reserved stack with STACK_FILL so _bi_stack_used can report how deep the stack
; has been (a high-water mark). Measured peak so far: 212 bytes.
STACK_TOP = 0xDFF0
STACK_SIZE = 512
STACK_FILL = 0xAA
STACK_BOTTOM = STACK_TOP - STACK_SIZE

.org 0x80
.ascii "EDOS"
.area	_CODE
.globl _os_ver
_os_ver:
.db 9
.area	_HOME
.area	_INITIALIZER
.area	_DATA
.area	_INITIALIZED
.area	_CODE




VDP_DAT = 0xBE
VDP_CNT = 0xBF

VDP_CRAM = 0b11000000

.globl	_main
.globl _cart_3e

.globl s__DATA
.globl l__DATA
.globl s__INITIALIZED
.globl s__INITIALIZER
.globl l__INITIALIZER
.globl l__INITIALIZED

; No crt0 is linked (--no-std-crt0), so do what its gsinit would do:
; clear _DATA and copy the initial values of initialized globals into RAM.
sms_rst:
    di
    ld sp, #STACK_TOP
    ld a, (0xc000)          ; must be read before _DATA is cleared
    push af                 ; keep it on the stack (outside _DATA)

    ld bc, #l__DATA
    ld a, b
    or a, c
    jr z, 2$
    ld hl, #s__DATA
    ld de, #s__DATA + 1
    ld (hl), #0
    dec bc
    ld a, b
    or a, c
    jr z, 2$
    ldir
2$:
    ld bc, #l__INITIALIZER
    ld a, b
    or a, c
    jr z, 3$
    ld de, #s__INITIALIZED
    ld hl, #s__INITIALIZER
    ldir
3$:
    pop af
    ld (_cart_3e), a

    ; mark the stack watermark area (the stack is empty here)
    ld hl, #STACK_BOTTOM
    ld de, #STACK_BOTTOM + 1
    ld bc, #STACK_SIZE - 1
    ld (hl), #STACK_FILL
    ldir
    jp _main

;ram regs. write only
REG_CFG = 0xfff8
REG_KEY = 0xfff9
REG_BNK_CFG0 = 0xfffa
REG_BNK_CFG1 = 0xfffb
REG_BNK_CFG2 = 0xfffc

REG_SPI = 0x7f00
REG_STATE = 0x7f01
REG_FIFO = 0x7f02
REG_FIRM = 0x7f03

ST_SPI_BUSY = 128
ST_ROM_BUSY = 64
ST_FIFO_RD_BUSY = 32
ST_FIFO_WR_BUSY = 16
ST_DEV_GG = 8

CFG_ROM_REGS_ON = 1
CFG_SPI_SS = 2
CFG_SPI_FULL_SPEED = 4
CFG_CDM_MAP = 8
CFG_AUTO_BUSY = 16
CFG_ROM_WE_OFF = 32
CFG_SMS_MODE = 64

BCFG_ROM_BANK = 2
BCFG_RAM_BANK = 4
BCFG_RAM_NROM = 8

.globl _bi_init
.globl _bi_spi_qq
.globl _bi_spi_q
.globl _bi_spi
.globl _bi_ss_on
.globl _bi_ss_off
.globl _bi_spi_speed_on
.globl _bi_spi_to_ram
.globl _bi_flash_erase
.globl _bi_flash_probe
.globl _bi_usb_rd_busy
.globl _bi_usb_rd_byte
.globl _bi_usb_wr_byte
.globl _bi_spi_to_rom
.globl _bi_start_game
.globl _bi_get_cpld_ver
.globl _bi_set_ram_bank
.globl _bi_set_rom_bank
.globl _bi_ram_to_spi
.globl _bi_is_gg_cart
.globl _bi_install_os
.globl _bi_stack_size
.globl _bi_stack_used
.globl _bi_ram_end
.globl _bi_stack_bottom
.globl _bi_usb_to_rom

.globl _flash_erase_code
.globl _flash_probe_code
.globl _spi_to_rom_code
.globl _usb_to_rom_code

_bi_init:
    ld a, #0x00
    ld (REG_KEY), a
    ld a, #0x52
    ld (REG_KEY), a
    ld a, #0x45
    ld (REG_KEY), a
    ld a, #0x4E
    ld (REG_KEY), a

    ld a, #CFG_ROM_REGS_ON
    ld (REG_CFG), a

    ld a, #BCFG_ROM_BANK
    ld (REG_BNK_CFG2), a

    ret

_bi_spi_q:
_bi_spi:
    ld hl, #2
    add hl, sp
    ld a, (hl)
    ld (REG_SPI), a
1$:
    ld a, (REG_STATE)
    rlca
    jr c, 1$
    ld a, (REG_SPI)
    ld l, a
    ret

_bi_spi_qq:
    push ix
    ld	ix,#0
    add	ix,sp
    
    ld a, 4(ix)
    ld (REG_SPI), a
1$:
    ;ld a, (REG_STATE)
    ;rlca
    ;jr c, 1$

    pop ix
    ret


_bi_ss_on:
    ld a, (REG_CFG)
    or a, #CFG_SPI_SS
    ld (REG_CFG), a
    ret

_bi_ss_off:
    ld a, (REG_CFG)
    and a, #~CFG_SPI_SS
    ld (REG_CFG), a
    ret

_bi_spi_speed_on:
    ld a, (REG_CFG)
    or a, #CFG_SPI_FULL_SPEED
    ld (REG_CFG), a
    ret

bi_spi_ff:
    ld a, #0xff
bi_spi_a:
    ld (REG_SPI), a
1$:
    ld a, (REG_STATE)
    rlca
    jr c, 1$
    ld a, (REG_SPI)
    ret



bi_spi_to_ram_256:
    ld de, #REG_SPI
1$:
    nop
    ld a, (de)
    ld (hl), a

    ld a, #0xff
    ld (de), a

    inc hl

    dec c
    jr nz, 1$
    ret

_bi_spi_to_ram:
    push ix
    ld	ix,#0
    add	ix,sp
    
    ld l, 4(ix)
    ld h, 5(ix)
    ld b, 6(ix)
    ld c, #0  
1$:
    ld de, #0
11$:
    call bi_spi_ff
    cp #0xfe
    jr z, 3$
    dec d
    jr nz, 11$
    dec e
    jr nz, 11$
    jr err_fe
3$:
    ld a, #0xff
    ld (REG_SPI), a

    call bi_spi_to_ram_256
    call bi_spi_to_ram_256
       
    call bi_spi_ff
    ;call bi_spi_ff

    dec b
    jr nz, 1$

    ld l, #0

    pop ix
    ret
err_fe:
    ld a, #0xD3
    ld l, a
    pop ix
    ret





_bi_usb_rd_busy:
    ld a, (REG_STATE)
    and a, #ST_FIFO_RD_BUSY
    ld l, a
    ret

_bi_usb_rd_byte:
    ld a, (REG_STATE)
    and a, #ST_FIFO_RD_BUSY
    jr nz, _bi_usb_rd_byte
    ld a, (REG_FIFO)
    ld l, a
    ret


_bi_usb_wr_byte:
    ld a, (REG_STATE)
    and a, #ST_FIFO_WR_BUSY
    jr nz, _bi_usb_wr_byte
    
    push ix
    ld	ix,#0
    add	ix,sp
    
    ld a, 4(ix)
    ld (REG_FIFO), a
    
    pop ix
    ret

;void bi_flash_erase(u32 base_addr, u16 len64k);
_bi_flash_erase:
    push ix
    ld	ix,#0
    add	ix,sp

    ld a, 6(ix)
    ;ld a, #16
    sla a
    sla a
    ld (0xffff), a
    ld b, 8(ix)

    jp _flash_erase_code
; RAM routines: the bytes live in _INITIALIZER (flash) and sms_rst copies them to
; their _INITIALIZED RAM labels (declared at the end of this file) at reset.
.area _INITIALIZER
bi_flash_erase_code:
    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a
    ld a, #0x80
    ld (0x8aaa), a
    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a

    ld c, #4
1$:
    ld a, #0x30
    ld (0x8000), a
    ld (0xa000), a
    ld a, (0xffff)
    inc a
    ld (0xffff), a
    dec c
    jr nz, 1$
    ld c, #4
    dec b
    jr nz, 1$

2$:;wait ry
    ld a, (0x8000)
    ld b, a
    ld a, (0x8000)
    cp a, b
    jr nz, 2$

    pop ix
    ret
bi_flash_erase_code_end:
.area _CODE

;void bi_flash_probe(u8 *buf);
; Read only probe of the flash chip, writes 224 bytes to buf:
;   buf[0..15]     autoselect (manufacturer / device id), commands at 0xaaa/0x555
;   buf[16..111]   CFI query bytes 0x00-0x5f, entered with byte mode address 0xaa
;   buf[112..207]  CFI query bytes 0x00-0x5f, entered with address 0x55
;   buf[208..223]  autoselect, commands at 0x5555/0x2aaa
; Only command writes are done, no flash content is changed.
; The code runs from RAM because the chip does not return array data while it
; is in autoselect / CFI mode. Only relative jumps may be used in it (it is
; copied to RAM, absolute jumps would go back to the flash copy).
; Every command write is followed by a wait for the CPLD rom busy flag.
_bi_flash_probe:
    push ix
    ld  ix,#0
    add ix,sp

    ld e, 4(ix)
    ld d, 5(ix)

    ld a, #0
    ld (0xffff), a

    jp _flash_probe_code
.area _INITIALIZER
bi_flash_probe_code:
;autoselect, 0xaaa / 0x555
    ld a, #0xaa
    ld (0x8aaa), a
1$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 1$
    ld a, #0x55
    ld (0x8555), a
2$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 2$
    ld a, #0x90
    ld (0x8aaa), a
3$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 3$
    ld hl, #0x8000
    ld bc, #16
    ldir
    ld a, #0xf0
    ld (0x8000), a
4$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 4$
;cfi query, byte mode address
    ld a, #0x98
    ld (0x80aa), a
5$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 5$
    ld hl, #0x8000
    ld bc, #96
    ldir
    ld a, #0xf0
    ld (0x8000), a
6$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 6$
;cfi query, x8 address
    ld a, #0x98
    ld (0x8055), a
7$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 7$
    ld hl, #0x8000
    ld bc, #96
    ldir
    ld a, #0xf0
    ld (0x8000), a
8$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 8$
;autoselect, 0x5555 / 0x2aaa (bank 1 offset 0x1555, bank 0 offset 0x2aaa)
    ld a, #1
    ld (0xffff), a
    ld a, #0xaa
    ld (0x9555), a
9$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 9$
    ld a, #0
    ld (0xffff), a
    ld a, #0x55
    ld (0xaaaa), a
10$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 10$
    ld a, #1
    ld (0xffff), a
    ld a, #0x90
    ld (0x9555), a
11$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 11$
    ld a, #0
    ld (0xffff), a
    ld hl, #0x8000
    ld bc, #16
    ldir
    ld a, #0xf0
    ld (0x8000), a
12$:
    ld a, (REG_STATE)
    and a, #ST_ROM_BUSY
    jr nz, 12$

    pop ix
    ret
bi_flash_probe_code_end:
.area _CODE

;u8 bi_spi_to_rom(void *addr, u16 slen);
_bi_spi_to_rom:
    push ix
    ld	ix,#0
    add	ix,sp

    ld l, 4(ix)
    ld h, 5(ix)
    ld b, 6(ix)

    ld a, (hl)
    
    srl a
    srl a
    srl a
    srl a
    srl a
    ld c, a
    inc hl
    ld a, (hl)
    
    sla a
    sla a
    sla a
    or a, c
    ;ld a, #0
    ld (0xffff), a
    dec hl
    
    ld a, (hl)
    and a, #31
    sla a
    add a, #0x80
    ld h, a
    ld l, #0

1$:;copy block 512b
    ld de, #REG_SPI
    call _spi_to_rom_code
    ;the code already clocked in crc byte 1, wait for it then read crc byte 2
2$:
    ld a, (REG_STATE)
    rlca
    jr c, 2$
    call bi_spi_ff
    dec b
    jr nz, 1$

    ld a, #0
    ld l, a
    pop ix

    ret


;===============================================================================
; bi_spi_to_rom_code
;
; Copies one 512 byte SD data block into flash.
;
; This is copied to RAM (_spi_to_rom_code) by bi_init because the 0x8000-0xBFFF
; window it programs is the flash itself, so it cannot run from there.
; It is called once per sector by _bi_spi_to_rom.
;
; In:   HL = destination in the 0x8000 window (the 0xffff register selects
;            which 16k flash bank is mapped there)
;       DE = REG_SPI
;       B  = sectors left (not touched here)
; Out:  HL = next destination. When the end of the 16k bank was reached the
;            0xffff bank register is incremented and HL is reset to 0x8000.
; Uses: A, C, AF'
;===============================================================================
.area _INITIALIZER
bi_spi_to_rom_code:

    ; --- enter flash unlock bypass mode -------------------------------------
    ; Afterwards a byte needs only the 2 bus writes "A0, data" instead of the
    ; full 4 cycle program sequence.
    ld      a, #0xaa
    ld      (0x8aaa), a
    ld      a, #0x55
    ld      (0x8555), a
    ld      a, #0x20
    ld      (0x8aaa), a

    ld      c, #0xa0                ; program command, kept in C for the loop

    ; --- wait for the SD data start token (0xfe) ----------------------------
    ; The card answers 0xff while it is still fetching the block.
    ; NOTE: there is no timeout, this hangs if the token never arrives.
spirom_wait_token:
    ld      a, #0xff
    ld      (de), a                 ; clock one byte
spirom_wait_token_spi:
    ld      a, (REG_STATE)
    rlca
    jr      c, spirom_wait_token_spi    ; spi busy (bit 7), wait

    ld      a, (de)                 ; byte received from the card
    cp      a, #0xfe
    jr      nz, spirom_wait_token   ; not the token yet, clock another

    ; --- copy 512 bytes: spi -> flash, with spi read ahead -------------------
    ; The next byte is always clocked in while the flash is busy programming
    ; the current one, so it is already waiting when the program is done.
    ; After the last data byte this clocks in crc byte 1 (the wrapper reads
    ; it and then reads crc byte 2).
    ld      a, #0xff
    ld      (de), a                 ; clock in data byte 0
    ex      af, af'                 ; AF' = 0xff, kept for the whole loop
spirom_wait_first:
    ld      a, (REG_STATE)
    rlca
    jr      c, spirom_wait_first    ; spi busy (bit 7), wait

spirom_next_byte:
    ld      a, (de)                 ; data byte, clocked in earlier
    cp      #0xff                  ; skip programming bytes which are $ff
    jr      z, skip_ff
    ld      (hl), c                 ; unlock bypass program command (0xa0)
    ld      (hl), a                 ; program it, flash starts its program cycle

skip_ff:
    ex      af, af'                 ; A = 0xff, the data byte waits in AF'
    ld      (de), a                 ; clock in the next byte while the flash
    ex      af, af'                 ; is busy. A = data byte, AF' = 0xff again

    ; data polling: while the chip programs, a read returns the status
    ; register with DQ7 inverted, so it can only equal the written byte once
    ; the program cycle is finished (datasheet: Data Polling Bit, DQ7).
    ; NOTE: no timeout / DQ5 check, hangs if the program fails.
spirom_wait_program:
    cp      (hl)                    ; A holds the byte we wrote
    jr      nz, spirom_wait_program

    inc     l
    jr      nz, spirom_next_byte    ; still in the same 256 byte page
    inc     h

    ; H starts even: after 256 bytes H is odd,
    ; after 512 bytes it is even again = done
    bit     0, h
    jr      nz, spirom_next_byte

    ; --- sector done: wait for the last byte to finish programming ----------
spirom_wait_last:
    ld      a, (REG_STATE)
    and     a, #ST_ROM_BUSY
    jr      nz, spirom_wait_last

    ; --- leave unlock bypass mode -------------------------------------------
    ld      a, #0x90
    ld      (0x8000), a
    ld      a, #0x00
    ld      (0x8000), a

    ; --- advance to the next 16k bank when the window is full ---------------
    ld      a, h
    cp      a, #0xc0
    jr      nz, spirom_done
    ld      a, (0xffff)
    inc     a
    ld      (0xffff), a
    ld      hl, #0x8000
spirom_done:
    ret
bi_spi_to_rom_code_end:
.area _CODE




; u16 bi_ram_end(void): first byte after the data, from the linker symbols
_bi_ram_end:
    ld hl, #s__INITIALIZED
    ld de, #l__INITIALIZED
    add hl, de
    ret

; u16 bi_stack_bottom(void): lowest address of the stack reserve
_bi_stack_bottom:
    ld hl, #STACK_BOTTOM
    ret

; u16 bi_stack_size(void): size of the watermark area
_bi_stack_size:
    ld hl, #STACK_SIZE
    ret

; u16 bi_stack_used(void): bytes of the area that were overwritten, counted from
; the highest address down to the deepest changed byte
_bi_stack_used:
    ld hl, #STACK_BOTTOM
    ld bc, #STACK_SIZE
    ld a, #STACK_FILL
stack_used_loop:
    cpi
    jr nz, stack_used_hit
    jp pe, stack_used_loop
    ld hl, #0
    ret
stack_used_hit:
    inc bc
    ld l, c
    ld h, b
    ret

_bi_get_cpld_ver:
    ld a, (REG_FIRM)
    ld l, a
    ret

_bi_set_ram_bank:
    ld hl, #2
    add hl, sp
    ld a, (hl)
    and a, #1
    sla a
    sla a
    or a, #BCFG_RAM_NROM
    ld (REG_BNK_CFG2), a
    ret


_bi_set_rom_bank:
    ld hl, #2
    add hl, sp
    ld a, (hl)
    and a, #1
    sla a
    ld (REG_BNK_CFG2), a
    ret

_bi_ram_to_spi:
    push ix
    ld	ix,#0
    add	ix,sp
    
    ld l, 4(ix)
    ld h, 5(ix)
    ld b, 6(ix)
    ld c, #0

1$:
    call bi_spi_ff
    call bi_spi_ff
    ld a, #0xfc
    call bi_spi_a
2$:
    ld a, (hl)
    call bi_spi_a
    inc hl
    ld a, (hl)
    call bi_spi_a
    inc hl
    dec c
    jr nz, 2$

    call bi_spi_ff
    call bi_spi_ff
    call bi_spi_ff

    and a, #0x1f
    cp a, #0x05
    jr nz, wr_err1

    ld de, #0
3$:
    call bi_spi_ff
    cp a, #0xff
    jr z, 4$
    inc d
    jr nz, 3$
    inc e
    jr nz, 3$
    jr wr_err2

4$:
    dec b
    jr nz, 1$


    ld a, #0xfd
    call bi_spi_a
    ld a, #0xff
    call bi_spi_a
    ld de, #0
5$:
    call bi_spi_ff
    and a, #1
    cp a, #0
    jr nz, 6$
    inc d
    jr nz, 5$
    inc e
    jr nz, 5$
    jr wr_err3

6$:
    
    ld a, #0
    ld l, a
    pop ix
    ret

wr_err1:
    ld a, #0xd5
    jr wr_err
wr_err2:
    ld a, #0xd6
    jr wr_err
wr_err3:
    ld a, #0xd7
wr_err:
    ld l, a
    pop ix
    ret


_bi_is_gg_cart:
    ld a, (REG_STATE)
    and a, #ST_DEV_GG
    ld l, a
    ret


;7	Expansion slot enable	SMS2, GG, Genesis
;6	Cartridge slot enable	GG, Genesis
;5	Card slot enable	SMS2, GG, Genesis
;4	RAM enable	 
;3	BIOS ROM enable	Genesis
;2	I/O enable	GG, Genesis
;1	Unknown	 
;0	Unknown	 


_bi_start_game:
    push ix
    ld	ix,#0
    add	ix,sp
    ld a, (_cart_3e)
    ld (0xc800), a
    ld a, 4(ix)
    ld hl, #start_game_code
    ld de, #0xc000
    ld bc, #128
    ldir
    jp 0xc000
start_game_code:
    ld b, a
    ld a, #0
    ld (0xfffd), a
    ld a, #1
    ld (0xfffe), a
    ld a, #2
    ld (0xffff), a

    ld a, #BCFG_ROM_BANK
    ld (REG_BNK_CFG0), a
    ld (REG_BNK_CFG1), a
    ld (REG_BNK_CFG2), a

    ;ld a, (_r_start_cfg)
    ;ld a, #64 | 32
    ld a, b
    ld (REG_CFG), a
    ld a, #0
    ld (REG_KEY), a
    ld sp, #STACK_TOP
    
    ;ld a, (0xc800)
    ld a, #~(128 | 64 | 16 | 4)
    ld (0xc000), a
    ;out (0x3e), a

    ;ld a, #~(1 << 6 | 1<< 4 | 1 << 2)
    ;ld (0xc000), a
    ;ld a, #~(1 << 6 | 1<< 4 | 1 << 2)
    ;out (0x3e), a


    jp 0


_bi_install_os:
    ld hl, #install_os_code
    ld de, #0xc000
    ld bc, #256
    ldir
    jp 0xc000
install_os_code:
    ld a, #0
    ld (REG_BNK_CFG2), a
    ld a, #4
    ld (0xffff), a

    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a
    ld a, #0x80
    ld (0x8aaa), a
    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a
    ld a, #0x30
    ld (0x8000), a
1$:;wait erase
    ld a, (REG_STATE)
    and #ST_ROM_BUSY
    jr nz, 1$


2$:;prog block 16k
    ld hl, #0x8000
3$:;AAA AA 555 55 AAA A0 PA PD
    ld a, (REG_STATE)
    and #ST_ROM_BUSY
    jr nz, 3$
    
    ld a, #BCFG_ROM_BANK
    ld (REG_BNK_CFG2), a
    ld a, (hl)
    push af

    ld a, #0
    ld (REG_BNK_CFG2), a
    
    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a
    ld a, #0xA0
    ld (0x8aaa), a

    pop af
    ld (hl), a

    inc hl
    ld a, h
    cp a, #0xc0
    jr nz, 3$

    ld a, (0xffff)
    inc a
    ld (0xffff), a
    cp a, #6
    jr nz, 2$

4$:
    ld a, (REG_STATE)
    and #ST_ROM_BUSY
    jr nz, 4$

    ld a, #4
    ld (0xfffd), a
    ld a, #5
    ld (0xfffe), a


    ld a, #0
    ld (REG_BNK_CFG0), a
    ld (REG_BNK_CFG1), a
    ld (REG_CFG), a
    ld (REG_KEY), a

    jp 0

;*******************************************************************************
_bi_usb_to_rom:
    push ix
    ld	ix,#0
    add	ix,sp

    ld l, 4(ix)
    ld h, 5(ix)
    ld b, 6(ix)

    ld a, (hl)
    
    srl a
    srl a
    srl a
    srl a
    srl a
    ld c, a
    inc hl
    ld a, (hl)
    
    sla a
    sla a
    sla a
    or a, c
    ;ld a, #0
    ld (0xffff), a
    dec hl
    
    ld a, (hl)
    and a, #31
    sla a
    add a, #0x80
    ld h, a
    ld l, #0

    ld de, #REG_FIFO
1$:;copy block 512b
    call _usb_to_rom_code
    dec b
    jr nz, 1$

    pop ix
    ret


.area _INITIALIZER
bi_usb_to_rom_code:
;unlock bypass
    ld a, #0xaa
    ld (0x8aaa), a
    ld a, #0x55
    ld (0x8555), a
    ld a, #0x20
    ld (0x8aaa), a
1$:
    
4$:
    ld a, (REG_STATE) 
    and a, #ST_ROM_BUSY | ST_FIFO_RD_BUSY
    jr nz, 4$

    ld a, #0xa0
    ld (hl), a

    ld a, (de)
    ld (hl), a
    inc l
    jr nz, 1$
    inc h

    ld a, h
    and a, #1
    jr nz, 1$

5$:;block 512b  end. wait ry
    ld a, (REG_STATE) 
    and a, #ST_ROM_BUSY
    jr nz, 5$

;unlock bypass reset
    ld a, #0x90
    ld (0x8000), a
    ld a, #0x00
    ld (0x8000), a

    ld a, h
    cp a, #0xc0
    jr nz, 6$
;inc block 16k
    ld a, (0xffff)
    inc a
    ld (0xffff), a
    ld hl, #0x8000
6$:
    ret
bi_usb_to_rom_code_end:
.area _CODE

; RAM images of the routines above. The order must match the _INITIALIZER
; pieces above, sms_rst copies _INITIALIZER over _INITIALIZED as one block.
.area _INITIALIZED
_flash_erase_code:
    .ds bi_flash_erase_code_end - bi_flash_erase_code
_flash_probe_code:
    .ds bi_flash_probe_code_end - bi_flash_probe_code
_spi_to_rom_code:
    .ds bi_spi_to_rom_code_end - bi_spi_to_rom_code
_usb_to_rom_code:
    .ds bi_usb_to_rom_code_end - bi_usb_to_rom_code
.area _CODE
