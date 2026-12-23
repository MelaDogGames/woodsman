;-----------------------------------------------
; Load Covert Bitops then launch the game.
;-----------------------------------------------

    processor 6502
    org $0801

; BASIC init: 10 SYS 2062
    dc.w NextLine
    dc.w 10
    dc.b $9e            ; SYS token
    dc.b " 2062"
    dc.b 0              ; end line
NextLine:
    dc.w 0              ; end of BASIC program (null pointer)

Start:
    ; Print "loading"
    lda #<LoadingString1
    ldy #>LoadingString1
    jsr BASICprint
    lda #<LoadingString2
    ldy #>LoadingString2
    jsr BASICprint
    lda #<LoadingString3
    ldy #>LoadingString3
    jsr BASICprint
    lda #<LoadingString4
    ldy #>LoadingString4
    jsr BASICprint

    ; Set drive
    lda #$01
    ldx #$08
    ldy #$01
    jsr KERNALsetlfs

    ; Set file name
    lda #EndFileName - FileName
    ldx #<FileName
    ldy #>FileName
    jsr KERNALsetnam

    ; Load file (we rely on it being compiled to load into $c000 properly)
    lda #$00
    jsr KERNALload

    ; Execute file.
    jmp $c000

; For printing the loading string immediately. (13 is a carriage return)
LoadingString1: dc.b "LOADING COVERT BITOPS LOADER V3", 13, 0
LoadingString2: dc.b "COPYRIGHT (C) 2002-2023, LASSE OORNI", 13, 0
LoadingString3: dc.b "MIT LICENSE", 13, 0
LoadingString4: dc.b "AVAILABLE BY RUNNING LICENSE", 13, 0

FileName: 
    dc.b "01"
EndFileName:

BASICprint      = $ab1e
KERNALsetlfs    = $ffba
KERNALsetnam    = $ffbd
KERNALload      = $ffd5
