/*
*   This current C file has an example for using the wrapper to create a cross platform application for C64 and PC.
*   Expand as needed to make a full game!
*/


#include "framework.h"

uint8_t nextColor = 0;
uint8_t nextSprite = 0xf0U;
uint8_t frames = 0;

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
    .xd = { 1, 2, 3, 4, 1, 1, 1, 1 },
    .yd = { 1, 1, 1, 1, 2, 3, 4, 5 },
    .p = { 0xf0U, 0xf1U, 0xf2U, 0xf3U, 0xf4U, 0xf5U, 0xf6U, 0xf7U  },
    .c = { 0, 0, 0, 0, 0, 0, 0, 0 }
};

void RandomizeSpriteSpeeds()
{
    for (uint8_t i = 0; i < 8; i++)
    {
        sprites.xd[i] = GetRandom8Bit() & 7;
        sprites.yd[i] = GetRandom8Bit() & 7;
    }
}

void StepColours(void)
{
    nextColor += 1;
    nextSprite += 1;

    SetBorderColor(nextColor);
    SetMulticolors(nextColor + 1, nextColor + 2, nextColor + 3, nextColor + 4, nextColor + 5);

    for (uint8_t i = 0; i < 8; i++)
    {
        sprites.c[i] = nextColor + 6 + i;
        sprites.p[i] = nextSprite;

        // Specifically demo the sprite pointers at $f0 to $f7, each one cycles through the frames.
        nextSprite++;
        if (nextSprite >= 0xf8)
        {
            nextSprite = 0xf0;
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

    EnableSprites(0xffU);

    RandomizeSpriteSpeeds();

    while (!ShouldC64Exit())
    {
        BounceMark();

        // Always the last step so we wait for end of inner frame.
        Render();


        if (GetC64KeyDown(C64_KEY_SPACE))
        frames++;
        if (frames >= 5)
        {
            frames = 0;

            StepColours();
        }

        if (GetStickDown(C64_JOY_FIRE))
        {
            RequestC64Exit();
        }
    }

    Cleanup();
    return 0;
}