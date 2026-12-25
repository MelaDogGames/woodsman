#include "framework.h"
#include <c64.h>
#include <6502.h>
#include <peekpoke.h>

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

#define CPU_DDR  (0x0000U)
#define CPU_PORT (0x0001U)
#define KERNAL_BASIC_ON (0x37U)
#define KERNAL_BASIC_OFF (0x35U)
#define KERNAL_ON_NO_BASIC (0x36U)
#define SCREEN_FRONT (0x4000U)
#define SCREEN_BACK (0x4400U)
#define CHAR_MENU (0x4800U)
#define CHAR_LEVEL (0x5000U)



/*----------------------------------------------------------
*   INTERNAL CONSTANTS
*///--------------------------------------------------------

// Bit lookup table to avoid slow runtime bit-shifting on the 6502
static const uint8_t BIT_MASK[8] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80
};



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

static bool shouldExit = false;
static uint16_t rng_state = 0xace1U; // Fallback non-zero seed.



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR FRAMEWORK
*///--------------------------------------------------------

void Start(void)
{
    // Don't let the unbanked KERNAL cause issues.
    SEI();
    POKE(CPU_PORT, KERNAL_BASIC_OFF);

    //TODO: load char rom into $4800.

    // Set bits 0 and 1 to output.
    CIA2.ddra |= 0x03U;

    // Select VIC Bank 1
    CIA2.pra = (CIA2.pra & 0xfcU) | 0x02U;

    // Select VIC Screen and Charset to $4000 and $4800
    VIC.addr = 0x02U;

    // Enforce enable multicolor character mode.
    VIC.ctrl2 |= 0x10U;

    // Enforce multicolor sprites.
    VIC.spr_mcolor = 0xffU;

    // Generate a fresh random seed by using CIA1's 10th of a second since live as MSB, and VIC Raster Line as LSB.
    uint16_t seed = ((uint16_t)CIA1.ta_lo) | VIC.rasterline;
    // Seed cannot be zero otherwise LFSR fails to multiply.
    rng_state = (seed != 0) ? seed : 0xace1U;
}

void Cleanup(void)
{
    POKE(CPU_PORT, KERNAL_BASIC_ON);
    CLI();

    // Now go KERNAL RESET.
    __asm__ volatile ("jmp $fce2");
}

void Render(void)
{
    // Wait until next frame begins (line 0)
    while ((VIC.ctrl1 & 0x80U) || (VIC.rasterline >= 250)) { }

    // Then wait until frame ends.
    while (!(VIC.ctrl1 & 0x80U) && (VIC.rasterline < 250)) { }
}

void SetBorderColor(uint8_t borderColor)
{
    VIC.bordercolor = borderColor;
}

void SetMulticolors(uint8_t backgroundColor, uint8_t charColor1, uint8_t charColor2, uint8_t spriteColor1, uint8_t spriteColor2)
{
    VIC.bgcolor0 = backgroundColor;
    VIC.bgcolor1 = charColor1;
    VIC.bgcolor2 = charColor2;

    VIC.spr_mcolor0 = spriteColor1;
    VIC.spr_mcolor1 = spriteColor2;
}

bool ShouldC64Exit(void)
{
    return shouldExit;
}

void EnableSprites(uint8_t enableMask)
{
    VIC.spr_ena = enableMask;
}

void UpdateSprite(uint8_t slot, uint8_t pointer, uint16_t x, uint8_t y, uint8_t color)
{
    if (slot > 8) 
    {
        return;
    }
    
    POKE(SCREEN_FRONT + SCREEN_SPRITE_START + (uint16_t)slot, pointer);

    VIC.spr_pos[slot].x = (unsigned char) (x & 0xffU);
    VIC.spr_pos[slot].y = y;
    uint8_t x_hi = (uint8_t)((x & 0x0100U) >> (8 - slot));
    // Clear the bit first before setting it.  LLVM-MOS optimizes this.
    VIC.spr_hi_x = (VIC.spr_hi_x & ~(1U << slot)) | x_hi;

    VIC.spr_color[slot] = color;
}

// Fast 16-bit Galois LFSR
uint8_t GetRandom8Bit(void)
{
    uint8_t lsb = rng_state & 1;
    rng_state >>= 1;
    if (lsb)
    {
        rng_state ^= 0xb400;
    }
    // XOR the high and low bytes for better 8-bit distrubtion (less bias)
    return (uint8_t)(rng_state ^ (rng_state >> 8));
}

void RequestC64Exit(void)
{
    shouldExit = true;
}

bool GetStickDown(C64StickCode stickCode)
{
    // Set back to input.
    CIA1.ddra = 0x00;

    // Buttons are active LOW, not high.
    // Control Port 2 is on PRA, not PRB.
    return !(CIA1.pra & stickCode);
}

bool GetC64KeyDown(C64KeyCode keyCode)
{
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

    // Restore Port A high to avoid phantom reads / joystick interference
    CIA1.pra = 0xFF;

    return pressed;
}