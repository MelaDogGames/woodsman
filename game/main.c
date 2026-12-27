/*
*   This current C file has an example for using the wrapper to create a cross platform application for C64 and PC.
*   Expand as needed to make a full game!
*/


#include "framework.h"

// Struct of Arrays style, for optimization on 6502.  More important than cache hits are on x86/ARM.
typedef struct
{
    uint16_t x[8];
    uint8_t y[8];
    int8_t xd[8];  // Speed in pixels per frame.  A real game would use fixed point.
    int8_t yd[8];  // Speed in pixels per frame.  A real game would use fixed point.
    uint8_t p[8];
    uint8_t c[8];
} Sprites;

Sprites sprites = {
    .x = { 0, 32, 64, 96, 120, 152, 184, 216 },
    .y = { 0, 32, 64, 96, 120, 152, 184, 216 },
    .xd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .yd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .p = { 0xf0U, 0xf1U, 0xf2U, 0xf3U, 0xf4U, 0xf5U, 0xf6U, 0xf7U  },
    .c = { C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE }
};

void RandomizeSpriteSpeeds()
{
    for (uint8_t i = 0; i < 8; i++)
    {
        while ((sprites.xd[i] == 0) || (sprites.yd[i] == 0))
        {
            sprites.xd[i] = GetRandom8Bit() & 7;
            sprites.yd[i] = GetRandom8Bit() & 7;
        }
    }
}

// Inspired by Raylib's Bunnymark.
void BounceMark(void)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        sprites.x[i] += sprites.xd[i];
        sprites.y[i] += sprites.yd[i];

        // On PAL the screen is 384 x 272.
        if ((sprites.x[i] <= 0) || (sprites.x[i] >= 383))
        {
            sprites.xd[i] = -sprites.xd[i];
        }
        if ((sprites.y[i] <= 0) || (sprites.y[i] >= 254))
        {
            sprites.yd[i] = -sprites.yd[i];
        }

        UpdateSprite(i, sprites.p[i], sprites.x[i], sprites.y[i], sprites.c[i]);
    }
}

int main(void)
{
    Start();

    // Load the menu char rom 10.chr.
    LoadAsset(0x10U, MENU_CHAR);

    for (uint8_t y = 0; y < 25; y++)
    {
        for (uint8_t x = 0; x < 40; x++)
        {
            // Enforce clearing the screen for VICE's random noise emulation, and real hardware RAM warmups.
            SetChar(0, x, y);
            SetColor(C64_MCWHITE, x, y);
            PushCharToSwap(x, y);
            SetChar(GetRandom8Bit(), x, y);
        }
    }

    EnableSprites(0xffU);

    SetBorderColor(C64_LIGHTBLUE);
    SetMulticolors(C64_BLACK, C64_GRAY2, C64_GRAY3, C64_RED, C64_GREEN);

    RandomizeSpriteSpeeds();

    while (!ShouldC64Exit())
    {
        BounceMark();

        // Always the last step so we wait for end of inner frame.
        Render();
        
        if (GetC64KeyDown(C64_KEY_SPACE))
        {
            // Make it disappear by pulling $00 and $FF all back.
            for (uint8_t y = 0; y < 25; y++)
            {
                for (uint8_t x = 0; x < 40; x++)
                {
                    RestoreChar(x, y);
                }
            }
        }

        if (GetStickDown(C64_JOY_FIRE))
        {
            RequestC64Exit();
        }
    }

    Cleanup();
    return 0;
}