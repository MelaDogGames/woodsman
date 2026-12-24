#include "wrapper.h"
#include <c64.h>
#include <peekpoke.h>

#define CPU_DDR  (0x0000U)
#define CPU_PORT (0x0001U)
#define KERNAL_BASIC_ON (0x37U)
#define KERNAL_BASIC_OFF (0x35U)
#define KERNAL_ON_NO_BASIC (0x36U)

static bool shouldExit = false;

void Start(void)
{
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
}

void Cleanup(void)
{
    POKE(CPU_PORT, KERNAL_BASIC_ON);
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
