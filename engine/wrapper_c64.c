#include "engine.h"
#include "loader.h"

#include <stdio.h>
#include <string.h>
#include <c64.h>
#include <6502.h>
#include <peekpoke.h>

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

// These are used by one byte pokes, so no need to volatile pointer them.
#define CPU_DDR                         0x00U
#define CPU_PORT                        0x01U
#define KERNAL_BASIC_ON                 0x37U
#define KERNAL_BASIC_OFF                0x35U
#define KERNAL_ON_NO_BASIC              0x36U
#define SCREEN_FRONT                    0x4000U
#define SCREEN_BACK                     0x4400U
#define COLOR_FRONT                     0xd800U
// Now provided by loader.s symbols so we don't waste all that space ahead of it.
//#define COLOR_BACK (0xcb00U) 
#define CHAR_MENU                       0x4800U
#define CHAR_LEVEL                      0x5000U
// Used to be allocated by loader.s, but as it turns out, loader.s only has 256 bytes left.  Let's support huge 1KB paragraphs.
#define FORMATTED_STRING_BUFFER         0xb000U
#define SAVE_START                      0x0400
#define VIC_CURRENTCHAR_MENU            0x02U
#define VIC_CURRENTCHAR_PLAYFIELD       0x04U

#define VIC_DEN (0x10U)

// Two byte write when doing =
#define HW_IRQ_VEC (*(volatile uint16_t *)0xFFFE)

// Some static const arrays need to stay out of zero page, otherwise register spilling becomes too common after LTO.
#define NO_ZP_RODATA __attribute__((section(".rodata.nozp")))

// Used for char sets so it optimizes down to as few LDA and STA as possible.
#define ROW_LO_TABLE(BASE) { \
    (uint8_t)((BASE) +   0), (uint8_t)((BASE) +  40), (uint8_t)((BASE) +  80), \
    (uint8_t)((BASE) + 120), (uint8_t)((BASE) + 160), (uint8_t)((BASE) + 200), \
    (uint8_t)((BASE) + 240), (uint8_t)((BASE) + 280), (uint8_t)((BASE) + 320), \
    (uint8_t)((BASE) + 360), (uint8_t)((BASE) + 400), (uint8_t)((BASE) + 440), \
    (uint8_t)((BASE) + 480), (uint8_t)((BASE) + 520), (uint8_t)((BASE) + 560), \
    (uint8_t)((BASE) + 600), (uint8_t)((BASE) + 640), (uint8_t)((BASE) + 680), \
    (uint8_t)((BASE) + 720), (uint8_t)((BASE) + 760), (uint8_t)((BASE) + 800), \
    (uint8_t)((BASE) + 840), (uint8_t)((BASE) + 880), (uint8_t)((BASE) + 920), \
    (uint8_t)((BASE) + 960)  \
}
// Used for char sets so it optimizes down to as few LDA and STA as possible.
#define ROW_HI_TABLE(BASE) { \
    (uint8_t)(((BASE) +   0) >> 8), (uint8_t)(((BASE) +  40) >> 8), (uint8_t)(((BASE) +  80) >> 8), \
    (uint8_t)(((BASE) + 120) >> 8), (uint8_t)(((BASE) + 160) >> 8), (uint8_t)(((BASE) + 200) >> 8), \
    (uint8_t)(((BASE) + 240) >> 8), (uint8_t)(((BASE) + 280) >> 8), (uint8_t)(((BASE) + 320) >> 8), \
    (uint8_t)(((BASE) + 360) >> 8), (uint8_t)(((BASE) + 400) >> 8), (uint8_t)(((BASE) + 440) >> 8), \
    (uint8_t)(((BASE) + 480) >> 8), (uint8_t)(((BASE) + 520) >> 8), (uint8_t)(((BASE) + 560) >> 8), \
    (uint8_t)(((BASE) + 600) >> 8), (uint8_t)(((BASE) + 640) >> 8), (uint8_t)(((BASE) + 680) >> 8), \
    (uint8_t)(((BASE) + 720) >> 8), (uint8_t)(((BASE) + 760) >> 8), (uint8_t)(((BASE) + 800) >> 8), \
    (uint8_t)(((BASE) + 840) >> 8), (uint8_t)(((BASE) + 880) >> 8), (uint8_t)(((BASE) + 920) >> 8), \
    (uint8_t)(((BASE) + 960) >> 8)  \
}

// Map directly to the Y addressing mode by putting the row directly in a zero page pair.
// NOT VOLATILE, do not use on register reads.
#define MAKE_PTR(lo, hi) ((volatile uint8_t *)((uint16_t)(lo) | ((uint16_t)(hi) << 8)))



/*----------------------------------------------------------
*   INTERNAL LINKAGE
*///--------------------------------------------------------

// Linked from shared.c
extern void OnPlatformDraw(void);
extern void OnPlatformStart(void);
extern void OnPlatformCleanup(void);
extern bool ShouldGameClose(void);



/*----------------------------------------------------------
*   INTERNAL CONSTANTS
*///--------------------------------------------------------

// Bit lookup table to avoid slow runtime bit-shifting on the 6502
// These lookup tables total to 133 bytes.  Let's make sure there's no boundary cross.
__attribute__((aligned(256)))
NO_ZP_RODATA static const uint8_t BIT_MASK[8] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80
};

// All four buffers are $xx00-aligned, so they all share the exact same 25 low bytes!
// Don't allow LLVM-MOS to have to poll the table multiple times since they're all separate memory areas.
NO_ZP_RODATA static const uint8_t rowLo[25]          = ROW_LO_TABLE(SCREEN_FRONT);
NO_ZP_RODATA static const uint8_t scrFrontRowHi[25]  = ROW_HI_TABLE(SCREEN_FRONT);
NO_ZP_RODATA static const uint8_t colFrontRowHi[25]  = ROW_HI_TABLE(COLOR_FRONT);
NO_ZP_RODATA static const uint8_t scrBackRowHi[25]   = ROW_HI_TABLE(SCREEN_BACK);
NO_ZP_RODATA static const uint8_t colBackRowHi[25]   = ROW_HI_TABLE(COLOR_BACK);



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

static volatile bool shouldExit = false;
static volatile bool nextIsMenu = true;
static volatile uint16_t rngState = 0xace1U; // Fallback non-zero seed.
static volatile uint8_t currentStick = 0xffU; // Just optimizes out uneccessary rechecks per frame.
static volatile uint16_t splitLine = VIC_CHAR_BOTTOM_LINE;    // By default, don't split.

// Used for changing the colours during raster IRQ.
static volatile uint8_t playfieldBackgroundColor = 0x00U;
static volatile uint8_t playfieldCharColor1 = 0x00U;
static volatile uint8_t playfieldCharColor2 = 0x00U;
static volatile uint8_t menuBackgroundColor = 0x00U;
static volatile uint8_t menuCharColor1 = 0x00U;
static volatile uint8_t menuCharColor2 = 0x00U;



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

// Visible space ends at line 251, don't complicate it.
static inline void SetVICIRQLine(const uint8_t line)
{
    VIC.rasterline = line;
    VIC.ctrl1 &= 0x7F;
}

static inline void SetVICCurrentMulticolor(const uint8_t background, const uint8_t charColor1, const uint8_t charColor2)
{
    VIC.bgcolor0 = background;
    VIC.bgcolor1 = charColor1;
    VIC.bgcolor2 = charColor2;
}

__attribute__((interrupt_norecurse)) 
void IRQSplitScreen(void) {
    if (nextIsMenu)
    {
        // Wait for left border of the next scanline to prevent mid-line color/charset tear
        const uint8_t targetLine = VIC.rasterline + 1;
        while (VIC.rasterline != targetLine) {}

        // Burn 32 cycles so these get set in HBLANK.  This will still work even on a badline because 
        __asm__ volatile (
            "nop\n\t nop\n\t nop\n\t nop\n\t nop\n\t"
            "nop\n\t nop\n\t nop\n\t nop\n\t nop\n\t"
            "nop\n\t nop\n\t nop\n\t nop\n\t nop\n\t"
            "nop\n\t"
        );
        VIC.addr = VIC_CURRENTCHAR_MENU;
        SetVICCurrentMulticolor(menuBackgroundColor, menuCharColor1, menuCharColor2);

        SetVICIRQLine(VIC_CHAR_END_FRAME_LINE);
        nextIsMenu = false;
    }
    else
    {
        VIC.addr = VIC_CURRENTCHAR_PLAYFIELD;
        SetVICCurrentMulticolor(playfieldBackgroundColor, playfieldCharColor1, playfieldCharColor2);

        // Trigger 1 line early so the while-loop above lands cleanly in the left border
        SetVICIRQLine(splitLine - 1);
        nextIsMenu = true;
    }

    // Acknowledge VIC-II raster interrupt
    VIC.irr = 0x01;
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR SHARED_C
*///--------------------------------------------------------

// Not static, linked with extern to shared.c
bool ShouldGameClose(void)
{
    return shouldExit;
}

// Not static, linked with extern to shared.c
void OnPlatformStart(void)
{
    // Don't let the unbanked KERNAL cause issues.
    SEI();
    POKE(CPU_PORT, KERNAL_BASIC_OFF);

    SetVICCharsEnabled(false);

    // Disable CIA-1 and CIA-2 timer interrupts and acknowledge pending ones
    CIA1.icr = 0x7F;
    CIA2.icr = 0x7F;
    (void)CIA1.icr;
    (void)CIA2.icr;

    // Point hardware IRQ vector directly to our C ISR
    HW_IRQ_VEC = (uint16_t)&IRQSplitScreen;

    // Set to only show menu chars by default.
    SetVICIRQLine(VIC_CHAR_TOP_LINE);

    // Enable VIC-II raster interrupts (Interrupt Mask Register: $D01A)
    VIC.imr = 0x01;

    // Clear any pending VIC-II interrupts
    VIC.irr = 0x0F;

    // Now that kernal interrupt is overridden, let's reenable them.
    CLI();

    // Set bits 0 and 1 to output.
    CIA2.ddra |= 0x03U;

    // Select VIC Bank 1
    CIA2.pra = (CIA2.pra & 0xfcU) | 0x02U;

    // Select VIC Screen and Charset to $4000 and $4800
    VIC.addr = VIC_CURRENTCHAR_MENU;

    // Enforce enable multicolor character mode.
    VIC.ctrl2 |= 0x10U;

    // Enforce multicolor sprites.
    VIC.spr_mcolor = 0xffU;

    // Enforce clearing the screen for VICE's random noise emulation, and real hardware RAM warmups.
    FillScreen(0x00U, 0x00U, ENTIRE_SCREEN);

    // Generate a fresh random seed by using CIA1's 10th of a second since live as MSB, and VIC Raster Line as LSB.
    uint16_t seed = ((uint16_t)CIA1.ta_lo) | VIC.rasterline;
    // Seed cannot be zero otherwise LFSR fails to multiply.
    rngState = (seed != 0) ? seed : 0xace1U;
}

// Not static, linked with extern to shared.c
// (shared.c calls it only twice but a jsr wouldn't kill us here.)
__attribute__((noinline))
void OnPlatformDraw(void)
{
    // Make it easy to pull out the token from the elf so you can benchmark it in vice
    __asm__ volatile (".global BenchmarkGameEnd\nBenchmarkGameEnd:");

    // All rendering is handled by the hardware.  Just wait until it's done, then get the joystick state.
    // Setting a flag inside the IRQ didn't work, so here's a while loop that I know did work.
    while (VIC.rasterline > VIC_CHAR_END_FRAME_LINE) {}
    while (VIC.rasterline < VIC_CHAR_END_FRAME_LINE) {}

    __asm__ volatile (".global BenchmarkGameStart\nBenchmarkGameStart:");

    // Now we get the input state of the joysticks at the end of this frame to optimize masked checks later.
    // Both ports as inputs so neither side drives the keyboard matrix.
    CIA1.ddra = 0x00;
    CIA1.ddrb = 0x00;

    // Control Port 2 is on PRA, not PRB.
    currentStick = CIA1.pra;
}

// Not static, linked with extern to shared.c
void OnPlatformClose(void)
{    // Clear BASIC's screen so it doesn't flash garbage.
    memset((uint8_t*)0x0400U, 0, 1024);

    // Now go KERNAL RESET.
    asm volatile (
        "jsr %[fn]"
        : // No constraints
        : [fn] "i"(LoaderReset)
    );
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR ENGINE_H
*///--------------------------------------------------------

void FillScreen(const char ch, const uint8_t color, const uint16_t untilPosition)
{
    memset((uint8_t*)SCREEN_FRONT, ch, untilPosition);
    memset((uint8_t*)COLOR_FRONT, color, untilPosition);
}

void SetVICCharsEnabled(bool on)
{
    if (on)
    {
        VIC.ctrl1 |= VIC_DEN;
    }
    else
    {
        VIC.ctrl1 &= (uint8_t)~VIC_DEN;
    }
}

void SetScreenSplit(uint8_t line)
{
    // Give time for register saving.
    splitLine = line - 2;
}

void SetBorderColor(const uint8_t borderColor)
{
    VIC.bordercolor = borderColor;
}

void SetSpriteMulticolors(const uint8_t multiColor1, const uint8_t multiColor2)
{
    VIC.spr_mcolor0 = multiColor1;
    VIC.spr_mcolor1 = multiColor2;
}

void SetMenuMulticolors(const uint8_t background, const uint8_t multiColor1, const uint8_t multiColor2)
{
    menuBackgroundColor = background;
    menuCharColor1 = multiColor1;
    menuCharColor2 = multiColor2;
}

void SetPlayfieldMulticolors(const uint8_t background, const uint8_t multiColor1, const uint8_t multiColor2)
{
    playfieldBackgroundColor = background;
    playfieldCharColor1 = multiColor1;
    playfieldCharColor2 = multiColor2;
}

void SetSpritesEnabled(const uint8_t enableMask)
{
    VIC.spr_ena = enableMask;
}

uint8_t GetSpritesEnabled(void)
{
    return VIC.spr_ena;
}

void UpdateSpriteRegistersLo(const uint8_t slot, const uint8_t pointer, const uint16_t x, const uint8_t y, const uint8_t color)
{
    POKE(SCREEN_FRONT + SCREEN_SPRITE_START + slot, pointer);

    VIC.spr_pos[slot].x = x;
    VIC.spr_pos[slot].y = y;
    VIC.spr_color[slot] = color;
}

void UpdateSpriteRegistersHi(const uint8_t xHi)
{
    VIC.spr_hi_x = xHi;
}

uint8_t GetSpriteRegistersHi(void)
{
    return VIC.spr_hi_x;
}

// Fast 16-bit Xorshift (period 65535, no diagonal correlation on consecutive calls)
uint8_t GetRandom8Bit(void)
{
    uint16_t x = rngState;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    rngState = x;
    return (uint8_t)(x ^ (x >> 8));
}

void RequestC64Exit(void)
{
    shouldExit = true;
}

bool GetStickDown(const C64StickCode stickCode)
{
    // For the special case that you wan't to check for no tilts.
    if (stickCode == 0)
    {
        return ((currentStick & 0x1F) == 0x1F);
    }

    // stickCode is updated once per frame.
    // Buttons are active LOW, not high.
    return !(currentStick & stickCode);
}

bool GetC64KeyDown(const C64KeyCode keyCode)
{
    // Unfortunately keyboard polls are driven per request to a hardware matrix.
    // So for each key being tested on a frame, we have to do this again.
    // Can't just cache a single bitmask byte like we can a joystick.
    uint8_t col_mask = BIT_MASK[keyCode >> 3];
    uint8_t row_mask = BIT_MASK[keyCode & 0x07];
    bool pressed;

    // Set Port A as outputs (columns) and Port B as inputs (rows)
    CIA1.ddra = 0xFF;
    CIA1.ddrb = 0x00;

    // Drive target column LOW (0), all others HIGH (1)
    CIA1.pra = ~col_mask;

    // Row bit reads LOW (0) if the switch is closed
    pressed = !(CIA1.prb & row_mask);

    // Release Port A back to passive high-impedance inputs so joystick reads aren't affected
    CIA1.pra = 0xFF;
    CIA1.ddra = 0x00;

    return pressed;
}

// NOTE: This is the reason hexcodeFilename cannot be const.  asm volatile in llvm-mos cannot accept it as an lvalue into +a.
void LoadAsset(uint8_t hexcodeFilename, const uint16_t addr)
{
    uint8_t destLo = (uint8_t)addr;
    uint8_t destHi = (uint8_t)(addr >> 8);

    // The symbols get put into loader.h on compile time.
    asm volatile (
        "clc\n\t"
        "cld\n\t"
        "jsr %[fn]"
        : "+a"(hexcodeFilename), "+x"(destLo), "+y"(destHi)
        : [fn] "i"(LoadExomizer3Raw)
        : "c", "v", "memory"
    );
}

void LoadSlot(const uint8_t slot)
{
    uint8_t slotMasked = slot & 7;
    uint8_t finalSlot = 0xf8U + slotMasked;

    // Save files always go between $0400 and $07ff
    // The symbols get put into loader.h on compile time.
    asm volatile (
        "ldx #0x00\n\t"
        "ldy #0x04\n\t"
        "clc\n\t"
        "cld\n\t"
        "jsr %[fn]"
        : "+a"(finalSlot)
        : [fn] "i"(LoadUnpackedRaw)
        : "x", "y", "c", "v", "memory"
    );
}

void SaveSlot(const uint8_t slot)
{
    uint8_t slotMasked = slot & 7;
    uint8_t finalSlot = 0xf8U + slotMasked;

    // We save 512 byte wide save files.  Reliably.
    // Save files always go between $0400 and $07ff
    // The symbols get put into loader.h on compile time.
    asm volatile (
        "ldx #0x00\n\t"
        "ldy #0x04\n\t"
        "stx %[srcLo]\n\t"
        "sty %[srcHi]\n\t"
        "ldx #0x00\n\t"
        "ldy #0x03\n\t"
        "stx %[lenLo]\n\t"
        "sty %[lenHi]\n\t"
        "clc\n\t"
        "cld\n\t"
        "jsr %[fn]"
        : "+a"(finalSlot)
        : [fn] "i"(SaveFile),
          [srcLo] "i"(zpSrcLo),
          [srcHi] "i"(zpSrcHi),
          [lenLo] "i"(zpBitsLo),
          [lenHi] "i"(zpBitsHi)
        : "x", "y", "c", "v", "memory"
    );
}

void WriteSaveMemory(uint8_t* dataIn, const size_t length, const uint16_t startIndex)
{
    memcpy((uint8_t*)(SAVE_START + startIndex), dataIn, length);
}

void ReadSaveMemory(uint8_t* dataOut, const size_t length, const uint16_t startIndex)
{
    memcpy(dataOut, (uint8_t*)(SAVE_START + startIndex), length);
}

void SetChar(const uint8_t newChar, const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    MAKE_PTR(lo, scrFrontRowHi[y])[x] = newChar;
}

void SetColor(const uint8_t color, const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    MAKE_PTR(lo, colFrontRowHi[y])[x] = color;
}

void PushCharToSwap(const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    MAKE_PTR(lo, scrBackRowHi[y])[x] = MAKE_PTR(lo, scrFrontRowHi[y])[x];
    MAKE_PTR(lo, colBackRowHi[y])[x] = MAKE_PTR(lo, colFrontRowHi[y])[x] & 0x0F;
}

void RestoreChar(const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    MAKE_PTR(lo, scrFrontRowHi[y])[x] = MAKE_PTR(lo, scrBackRowHi[y])[x];
    MAKE_PTR(lo, colFrontRowHi[y])[x] = MAKE_PTR(lo, colBackRowHi[y])[x];
}

uint8_t GetChar(const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    return MAKE_PTR(lo, scrFrontRowHi[y])[x];
}

uint8_t GetC64Color(const uint8_t x, const uint8_t y)
{
    const uint8_t lo = rowLo[y];
    return MAKE_PTR(lo, colFrontRowHi[y])[x];
}

uint8_t GetSpriteRegisterY(const uint8_t slot)
{
    return VIC.spr_pos[slot].y;
}

uint8_t GetSpriteRegisterXHalfRes(const uint8_t slot)
{
    const uint8_t mask = BIT_MASK[slot];
    const uint8_t hi_bit = (VIC.spr_hi_x & mask) ? 0x80u : 0x00u;

    return (uint8_t)((VIC.spr_pos[slot].x >> 1) | hi_bit);
}