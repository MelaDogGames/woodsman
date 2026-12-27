;-----------------------------------------------
; Load Covert Bitops.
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
    lda #<LoadingString0
    ldy #>LoadingString0
    jsr BASICprint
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
    lda #<LoadingString5
    ldy #>LoadingString5
    jsr BASICprint
    lda #<LoadingString6
    ldy #>LoadingString6
    jsr BASICprint
    lda #<LoadingString7
    ldy #>LoadingString7
    jsr BASICprint
    lda #<LoadingString8
    ldy #>LoadingString8
    jsr BASICprint
    lda #<LoadingString9
    ldy #>LoadingString9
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
    bcs ErrorOrExit

    ; Execute file.
    jmp LoaderEntry

ErrorOrExit:
    ; crashed, no disk or closed.
    sei
    lda #DefaultROM
    sta ProcessorPort
    jmp KERNALreset

; For printing the loading string immediately. (13 is a carriage return)
LoadingString0: dc.b "------------------------------------", 13, 0
LoadingString1: dc.b "WOODSMAN FRAMEWORK", 13, 0
LoadingString2: dc.b "COPYRIGHT (C) 2026, COLIN JAMES WOOD", 13, 0
LoadingString3: dc.b "CODE ONLY IS MIT LICENSE", 13, 0
LoadingString4: dc.b "AVAILABLE BY RUNNING LICENSE", 13, 0
LoadingString5: dc.b "------------------------------------", 13, 0
LoadingString6: dc.b "LOADING COVERT BITOPS LOADER V3", 13, 0
LoadingString7: dc.b "COPYRIGHT (C) 2002-2023, LASSE OORNI", 13, 0
LoadingString8: dc.b "MIT LICENSE", 13, 0
LoadingString9: dc.b "AVAILABLE BY RUNNING LOADLICENSE", 13, 0

FileName: 
    dc.b "01"       ; Shortened at build time so that it's easier to lookup.
EndFileName:

BASICprint      = $ab1e
KERNALsetlfs    = $ffba
KERNALsetnam    = $ffbd
KERNALload      = $ffd5
KERNALreset     = $fce2

LoaderEntry     = $c000
DefaultROM      = $37
ProcessorPort   = $01
