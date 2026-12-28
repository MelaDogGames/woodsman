/*
*   This current C file has an example for using the wrapper to create a cross platform application for C64 and PC.
*   Expand as needed to make a full game!
*/


#include "engine.h"

// Used for the line pingpong test in BounceMark
uint8_t currentSplitLine = 151;
int8_t currentSplitLineDelta = 1;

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

// Sprites stay in bounds between (24, 50) and (320, 229)
Sprites sprites = {
    .x = { 24, 48, 72, 96, 120, 144, 168, 192 },
    .y = { 50, 75, 100, 125, 150, 175, 200, 225 },
    .xd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .yd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .p = { 0xf0U, 0xf1U, 0xf2U, 0xf3U, 0xf4U, 0xf5U, 0xf6U, 0xf7U  },
    .c = { C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE }
};

void RandomizeSpriteSpeeds(void)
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

void SaveSprites(void)
{
    for (uint8_t s = 0; s < 8; s++)
    {
        // When writing manually like this, it must be in the same order as load.
        // We don't need to save colour or pointer updates.
        WriteSaveMemory((uint8_t*)sprites.x, sizeof(sprites.x), 0);
        WriteSaveMemory(sprites.y, sizeof(sprites.y), sizeof(sprites.x));
        WriteSaveMemory((uint8_t*)sprites.xd, sizeof(sprites.xd), sizeof(sprites.x) + sizeof(sprites.y));
        WriteSaveMemory((uint8_t*)sprites.yd, sizeof(sprites.yd), sizeof(sprites.x) + sizeof(sprites.y) + sizeof(sprites.xd));
    }

    SaveSlot(0);
}

void LoadSprites(void)
{
    LoadSlot(0);

    for (uint8_t s = 0; s < 8; s++)
    {
        // When reading back manually like this, it must be in the same order as save.
        // NOTE: usually, developers will just save entire structs.  Instead of ripping it apart like this.
        // We demonstrate how to rip it apart with the indexes, just in case.
        ReadSaveMemory((uint8_t*)sprites.x, sizeof(sprites.x), 0);
        ReadSaveMemory(sprites.y, sizeof(sprites.y), sizeof(sprites.x));
        ReadSaveMemory((uint8_t*)sprites.xd, sizeof(sprites.xd), sizeof(sprites.x) + sizeof(sprites.y));
        ReadSaveMemory((uint8_t*)sprites.yd, sizeof(sprites.yd), sizeof(sprites.x) + sizeof(sprites.y) + sizeof(sprites.xd));
    }
}

// Inspired by Raylib's Bunnymark.
void OnUpdate(void)
{
    if (GetC64KeyDown(C64_KEY_SPACE))
    {
        // Make it disappear by pulling $00 all back.
        for (uint8_t y = 0; y < 25; y++)
        {
            for (uint8_t x = 0; x < 40; x++)
            {
                RestoreChar(x, y);
            }
        }
    }

    if (GetStickDown(C64_JOY_UP))
    {
        LoadSprites();
    }

    if (GetStickDown(C64_JOY_DOWN))
    {
        SaveSprites();
    }

    if (GetStickDown(C64_JOY_FIRE))
    {
        RequestC64Exit();
    }

    // You usually won't want to actually change the sprite rendering until later.
    // So instead we just do the motion code in here.
    for (uint8_t i = 0; i < 8; i++)
    {
        sprites.x[i] += sprites.xd[i];
        sprites.y[i] += sprites.yd[i];

        // On PAL the screen is 384 x 272.
        if ((sprites.x[i] <= 24) || (sprites.x[i] >= 320))
        {
            sprites.xd[i] = -sprites.xd[i];
        }
        if ((sprites.y[i] <= 50) || (sprites.y[i] >= 229))
        {
            sprites.yd[i] = -sprites.yd[i];
        }
    }
}

// Specifically, to upload them to the VIC registers.
void UpdateAllSprites(void)
{
    // Demonstrating that usually you don't want to update sprites until the very end of the frame.
    for (uint8_t i = 0; i < 8; i++)
    {
        UpdateSprite(i, sprites.p[i], sprites.x[i], sprites.y[i], sprites.c[i]);
    }
}

void OnStart(void)
{
    // Force the raster split to start in the middle.
    SetScreenSplit(currentSplitLine);

    // Load the menu char rom 10.chr.
    LoadAsset(0x10U, MENU_CHAR);
    // Load the split char rom 11.chr.
    LoadAsset(0x11U, PLAYFIELD_CHAR);

    // Fill COLOR RAM with white so that char rom 2 shows up.
    FillScreen(0x00U, C64_MCWHITE);

    DrawC64String("WELCOME TO WOODSMAN ENGINE.\n THIS IS AN EXAMPLE!", C64_MCWHITE, 5, 20, 30, 2);

    SetBorderColor(C64_LIGHTBLUE);
    SetMulticolors(C64_BLACK, C64_GRAY2, C64_GRAY3, C64_RED, C64_GREEN);

    // NOTE: This can cause them to show up half visible mid frame, but that's much easier to deal with on the eyes.
    RandomizeSpriteSpeeds();
    UpdateAllSprites();

    // Get ready to save sprite positions.
    SaveSprites();
}

void OnCleanup(void)
{
    // Don't need to do anything in here.
}

void OnPostRender(void)
{
    UpdateAllSprites();

    // Minimize the chance of screen tearing by making sure the change is queued in border space.
    currentSplitLine += currentSplitLineDelta;
    // Only split in visible space.
    if ((currentSplitLine == VIC_CHAR_BOTTOM_LINE) || (currentSplitLine == VIC_CHAR_TOP_LINE))
    {
        currentSplitLineDelta = -currentSplitLineDelta;
    }
    SetScreenSplit(currentSplitLine);
}