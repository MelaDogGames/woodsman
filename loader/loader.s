;-----------------------------------------------
; Install Covert Bitops then load the game, decrunched.
;-----------------------------------------------

    processor 6502
    seg code
    org $c000

LoaderStart:
    ; Print "loading"
    lda #<LoaderLoadingString
    ldy #>LoaderLoadingString
    jsr LoaderBASICprint

    clc             ; Fastloading is allowed.
    jsr InitLoader  ; KERNAL switches off here.
    
    ; Load Game.c, which its name has been transformed to 02
    lda #LoaderFileName
    ldx #<LoaderFileStart
    ldy #>LoaderFileStart
    clc
    cld
    jsr LoadExomizer3Raw
    
    ; Execute game.c with KERNAL enabled.  This stops lowercase from sending Shift to PUTCHR ($ffd2) to an unbanked ROM.
    cli
    ; Disable these later in C when ready!
    lda #LoaderKERNALandBASIC
    sta LoaderProcessorPort

;-----------------------------------------------
; Workaround for issues with LLVM-MOS moving around its start address, we can use its generated BASIC header instead of messing with CMakeLists.txt
;-----------------------------------------------

    ; Parse the 4 ASCII digits at $0806..$0809 into a 16-bit address at $FB/$FC
    ldx #$00        ; Index into ASCII digits ($0806,X)

LoaderParseLoop:
    lda LoaderBASICstubsys,x     ; Read ASCII character
    beq LoaderDoneParse  ; Stop if null terminator reached (handles 4 or 5 digits)
    cmp #$30        ; Check if >= '0'
    bcc LoaderDoneParse
    cmp #$3A        ; Check if <= '9'
    bcs LoaderDoneParse

    and #$0F        ; Convert ASCII '0'-'9' to integer 0-9
    pha             ; Save digit on stack

    ; Multiply current 16-bit result ($FB/$FC) by 10: (val * 8) + (val * 2)
    asl LoaderDoneParse + 1
    rol LoaderDoneParse + 2         ; val * 2
    lda LoaderDoneParse + 1
    sta $FD
    lda LoaderDoneParse + 2
    sta $FE         ; Save (val * 2) in $FD/$FE

    asl LoaderDoneParse + 1
    rol LoaderDoneParse + 2         ; val * 4
    asl LoaderDoneParse + 1
    rol LoaderDoneParse + 2         ; val * 8

    clc
    lda LoaderDoneParse + 1
    adc $FD
    sta LoaderDoneParse + 1
    lda LoaderDoneParse + 2
    adc $FE
    sta LoaderDoneParse + 2         ; $FB/$FC is now (val * 10)

    ; Add the new digit
    pla
    clc
    adc LoaderDoneParse + 1
    sta LoaderDoneParse + 1
    bcc LoaderNextDigit
    inc LoaderDoneParse + 2

LoaderNextDigit:
    inx
    bne LoaderParseLoop

; We need to be able to return here after main() exits in C so....
LoaderDoneParse:
    ; Self modified!
    jsr $0000       ; Jump directly to the llvm-mos _start entry point!

LoaderReset:
    ; We need a full reset.
    sei
    ldx #$ff
    txs                 ; Reset hardware stack pointer

    ; Disable VIC-II and CIA interrupts
    lda #$00
    sta LoaderVICIRQCtrl
    lda #$ff
    sta LoaderVICIRQStatus
    lda #$7f
    sta LoaderCIA1IRQ
    sta LoaderCIA2NMI 
    lda LoaderCIA1IRQ   ; Acknowledge pending CIA1 IRQs
    lda LoaderCIA2NMI   ; Acknowledge pending CIA2 NMIs

    ; Restore default C64 memory map (BASIC + KERNAL + I/O mapped in)
    lda #$2f
    sta LoaderProcessorPDir
    lda #$37
    sta LoaderProcessorPort

    ; If running from RAM (not an active cartridge), ensure no stale CBM80 signature
    lda #$00
    sta LoaderCartSignature

    ; The user cannot restart the game without loading again.
    jmp LoaderKERNALreset

; For printing the loading string immediately.
LoaderLoadingString: dc.b "------------> LOADING GAME...", 13, 0
LoaderFileName        = $02           ; The file name is literally 02
LoaderFileStart       = $07ff         ; load at BASIC beginning

LoaderBASICstubsys    = $0806
LoaderBASICrun        = $a871
LoaderBASICprint      = $ab1e
LoaderKERNALreset     = $fce2

LoaderCIA1IRQ         = $dc0d
LoaderCIA2NMI         = $dd0d
LoaderCartSignature   = $8004
LoaderVICIRQCtrl      = $d01a
LoaderVICIRQStatus    = $d019

LoaderKERNALandBASIC  = $37           ; For $01
LoaderProcessorPort   = $01
LoaderProcessorPDir   = $00

; And now we include the loader itself so it's resident here.
    include "../c64loader/config.s"
    include "../c64loader/loader.s"
    include "../c64loader/loadunpacked.s"
    include "../c64loader/loadexomizer3.s"
    include "../c64loader/loaderinit.s"

LoaderEndOfCode = *

    seg.u bss
    org LoaderEndOfCode

    align 256
depackBuffer:   ds.b 256

; Used later by the swap buffer routines in wrapper_c64.c
; Usually ends up at $cb00, which makes it finish at $ceff
    align 256
COLOR_BACK:     ds.b 1024