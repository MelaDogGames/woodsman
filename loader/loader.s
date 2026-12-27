;-----------------------------------------------
; Install Covert Bitops then load the game, decrunched.
;-----------------------------------------------

    processor 6502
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
    lda #$00
    sta $FB         ; Target address low byte
    sta $FC         ; Target address high byte
    ldx #$00        ; Index into ASCII digits ($0806,X)

LoaderParseLoop:
    lda $0806,x     ; Read ASCII character
    beq LoaderDoneParse  ; Stop if null terminator reached (handles 4 or 5 digits)
    cmp #$30        ; Check if >= '0'
    bcc LoaderDoneParse
    cmp #$3A        ; Check if <= '9'
    bcs LoaderDoneParse

    and #$0F        ; Convert ASCII '0'-'9' to integer 0-9
    pha             ; Save digit on stack

    ; Multiply current 16-bit result ($FB/$FC) by 10: (val * 8) + (val * 2)
    asl $FB
    rol $FC         ; val * 2
    lda $FB
    sta $FD
    lda $FC
    sta $FE         ; Save (val * 2) in $FD/$FE

    asl $FB
    rol $FC         ; val * 4
    asl $FB
    rol $FC         ; val * 8

    clc
    lda $FB
    adc $FD
    sta $FB
    lda $FC
    adc $FE
    sta $FC         ; $FB/$FC is now (val * 10)

    ; Add the new digit
    pla
    clc
    adc $FB
    sta $FB
    bcc LoaderNextDigit
    inc $FC

LoaderNextDigit:
    inx
    bne LoaderParseLoop

LoaderDoneParse:
    jmp ($FB)       ; Jump directly to the llvm-mos _start entry point!


; For printing the loading string immediately.
LoaderLoadingString: dc.b "------------> LOADING GAME...", 13, 0
LoaderFileName        = $02           ; The file name is literally 02
LoaderFileStart       = $07ff         ; load at BASIC beginning

LoaderBASICrun        = $a871
LoaderBASICprint      = $ab1e
LoaderKERNALreset     = $fce2

LoaderKERNALandBASIC  = $37           ; For $01
LoaderProcessorPort   = $01

; And now we include the loader itself so it's resident here.
    include "../c64loader/config.s"
    include "../c64loader/loader.s"
    include "../c64loader/loadunpacked.s"
    include "../c64loader/loadexomizer3.s"
    include "../c64loader/loaderinit.s"

    align 256
depackBuffer:   ds.b 256

    align 256
COLOR_BACK: