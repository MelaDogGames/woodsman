;-----------------------------------------------
; Install Covert Bitops then load the game, decrunched.
;-----------------------------------------------

    processor 6502
    org $c000

Start:
    ; Print "loading"
    lda #<LoadingString
    ldy #>LoadingString
    jsr BASICprint

    clc             ; Fastloading is allowed.
    jsr InitLoader  ; KERNAL switches off here.
    
    ; Load Game.c, which its name has been transformed to 02
    lda #FileName
    ldx #<FileStart
    ldy #>FileStart
    clc
    cld
    jsr LoadExomizer3Raw
    
    ; Execute game.c with KERNAL enabled.  This stops lowercase from sending Shift to PUTCHR ($ffd2) to an unbanked ROM.
    cli
    ; Disable these later in C when ready!
    lda #KERNALandBASIC
    sta ProcessorPort

;-----------------------------------------------
; Workaround for issues with LLVM-MOS moving around its start address, we can use its generated BASIC header instead of messing with CMakeLists.txt
;-----------------------------------------------

    ; Parse the 4 ASCII digits at $0806..$0809 into a 16-bit address at $FB/$FC
    lda #$00
    sta $FB         ; Target address low byte
    sta $FC         ; Target address high byte
    ldx #$00        ; Index into ASCII digits ($0806,X)

ParseLoop:
    lda $0806,x     ; Read ASCII character
    beq DoneParse  ; Stop if null terminator reached (handles 4 or 5 digits)
    cmp #$30        ; Check if >= '0'
    bcc DoneParse
    cmp #$3A        ; Check if <= '9'
    bcs DoneParse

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
    bcc NextDigit
    inc $FC

NextDigit:
    inx
    bne ParseLoop

DoneParse:
    jmp ($FB)       ; Jump directly to the llvm-mos _start entry point!


; For printing the loading string immediately.
LoadingString: dc.b "------------> LOADING GAME...", 13, 0
FileName        = $02           ; The file name is literally 02
FileStart       = $07ff         ; load at BASIC beginning

BASICrun        = $a871
BASICprint      = $ab1e
KERNALreset     = $fce2

KERNALandBASIC  = $37           ; For $01
ProcessorPort   = $01

; And now we include the loader itself so it's resident here.
    include "../c64loader/config.s"
    include "../c64loader/loader.s"
    include "../c64loader/loadunpacked.s"
    include "../c64loader/loadexomizer3.s"
    include "../c64loader/loaderinit.s"

    align 256
depackBuffer:   ds.b 256

; A jump table straight to the loader's relative routines to make it dead easy to code into C via LLVM-MOS.
; Params for SaveFile: 
; zpSrcLo = $06
; zpSrcHi = $07
; zpBitsLo = $08
; zpBitsHi = $09

    org $cffa

CJumpTable:
    ; The comments to the right note the exact address to jump to in C.
    ; DO NOT MODIFY THE ORDER IF YOU DON'T WANNA BREAK LoadCrunchedFile (etc) IN WRAPPER
    jmp LoadExomizer3Raw    ;jsr $cffa
    jmp LoadUnpackedRaw     ;jsr $cffc
    jmp SaveFile            ;jsr $cffe
CJumpTableEnd:

    org $d000
