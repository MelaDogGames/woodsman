#include "engine.h"
#include "scene_one.h"
#include "scene_two.h"

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

#define SPLIT_LINE 200
// Don't let sprites approach the split line to reduce badlines.
#define SPRITE_BOTTOM_BOUNDARY 179

// Exported using C64Studio (.mapproject Export tile data as elements > Export method to C Array )
const unsigned char tile_tree_chars[]={
0x01,0x02,0x03,0x04};

const unsigned char tile_tree_colors[]={
0x0D,0x0D,0x0D,0x0D};

const unsigned char tile_rock_chars[]={
0x00,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C};

const unsigned char tile_rock_colors[]={
0x08,0x08,0x09,0x09,0x09,0x09,0x09,0x09,0x09};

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



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

// Sprites stay in bounds between (24, 50) and (320, 229)
Sprites sprites = {
    .x = { 24, 48, 72, 96, 120, 144, 168, 192 },
    .y = { 50, 60, 70, 80, 90, 100, 110, 120 },
    .xd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .yd = { 0, 0, 0, 0, 0, 0, 0, 0 },
    .p = { 0xf0U, 0xf1U, 0xf2U, 0xf3U, 0xf4U, 0xf5U, 0xf6U, 0xf7U  },
    .c = { C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE, C64_BLUE }
};



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

// Wait until the frame ends that has the sprites update to their new positions.
TASK_METHOD_FN(ReenableSprites)
{
    // Ignore compilation warnings.
    (void)frameCounter;
    (void)taskID;
    (void)data;
    SetSpritesEnabled(0xffU);
}

void RandomizeSpriteSpeeds(void)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        while ((sprites.xd[i] == 0) || (sprites.yd[i] == 0))
        {
            sprites.xd[i] = GetRandom8Bit() & 3;
            sprites.yd[i] = GetRandom8Bit() & 3;
        }
    }
}

void SaveSprites(void)
{
    SetSpritesEnabled(0x00U);

    // When writing manually like this, it must be in the same order as load.
    // We don't need to save colour or pointer updates.
    WriteSaveMemory((uint8_t*)sprites.x, sizeof(sprites.x), 0);
    WriteSaveMemory(sprites.y, sizeof(sprites.y), sizeof(sprites.x));
    WriteSaveMemory((uint8_t*)sprites.xd, sizeof(sprites.xd), sizeof(sprites.x) + sizeof(sprites.y));
    WriteSaveMemory((uint8_t*)sprites.yd, sizeof(sprites.yd), sizeof(sprites.x) + sizeof(sprites.y) + sizeof(sprites.xd));

    SaveSlot(0);

    // Stops sprites showing up in the old position for a frame.
    const uint8_t taskID = GetNextTaskSlot();
    PlaceTask(taskID, WaitForFrames(taskID, 2), &ReenableSprites, AlwaysEndSelf());
}

void LoadSprites(void)
{
    SetSpritesEnabled(0x00U);

    LoadSlot(0);

    // When reading back manually like this, it must be in the same order as save.
    // NOTE: usually, developers will just save entire structs.  Instead of ripping it apart like this.
    // We demonstrate how to rip it apart with the indexes, just in case.
    ReadSaveMemory((uint8_t*)sprites.x, sizeof(sprites.x), 0);
    ReadSaveMemory(sprites.y, sizeof(sprites.y), sizeof(sprites.x));
    ReadSaveMemory((uint8_t*)sprites.xd, sizeof(sprites.xd), sizeof(sprites.x) + sizeof(sprites.y));
    ReadSaveMemory((uint8_t*)sprites.yd, sizeof(sprites.yd), sizeof(sprites.x) + sizeof(sprites.y) + sizeof(sprites.xd));

    // Stops sprites showing up in the old position for a frame.
    const uint8_t taskID = GetNextTaskSlot();
    PlaceTask(taskID, WaitForFrames(taskID, 2), &ReenableSprites, AlwaysEndSelf());
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR HEADER
*///--------------------------------------------------------

void SceneOne_OnStart(void)
{
    // Force the raster split to start
    SetScreenSplit(SPLIT_LINE);

    // Load the split char rom 11.chr.
    LoadAsset(0x11U, PLAYFIELD_CHAR);

    // Test that it's the correct memory area.
    PushCharImageToSwap(12, 24, 20, 1);

    DrawC64String("WELCOME TO WOODSMAN ENGINE.\n THIS IS AN EXAMPLE!", C64_MCWHITE, 5, 20, 30, 2);
    DrawC64String("YOU CAN'T SEE ME!", C64_MCWHITE, 12, 24, 20, 1);

    SetBorderColor(C64_LIGHTBLUE);
    SetSpriteMulticolors(C64_RED, C64_BLUE);
    SetMenuMulticolors(C64_BLACK, C64_GRAY2, C64_GRAY3);
    SetPlayfieldMulticolors(C64_WHITE, C64_BROWN, C64_GRAY2);

    RandomizeSpriteSpeeds();
    SetVICCharsEnabled(true);

    // Stops sprites showing up in the old position for a partial frame.
    const uint8_t taskID = GetNextTaskSlot();
    PlaceTask(taskID, WaitForFrames(taskID, 1), &ReenableSprites, AlwaysEndSelf());
}

// Just input for now.
void SceneOne_OnUpdate(void)
{
    // Inspired by Raylib's Bunnymark.  Fires before update.
    if (GetC64KeyDown(C64_KEY_SPACE))
    {
        // Make it disappear by using clearscreen.
        FillScreen(0x00U, C64_MCWHITE);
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
        SetVICCharsEnabled(false);
        SetBorderColor(C64_BLACK);
        SwitchScene(&SceneTwo_OnStart, &SceneTwo_OnUpdate, &SceneTwo_OnPostRender, &SceneTwo_OnCleanup);
    }

    // You usually won't want to actually change the sprite rendering until later.
    // So instead we just do the motion code in here.
    // NOTE: They disappear if you LoadSprites first before generating with SaveSprites.
    for (uint8_t i = 0; i < 8; i++)
    {
        sprites.x[i] += sprites.xd[i];
        sprites.y[i] += sprites.yd[i];

        // On PAL the screen is 384 x 272, positioned 24 pixels right, 50 scanlines down
        if ((sprites.x[i] <= 24) || (sprites.x[i] >= 320))
        {
            sprites.xd[i] = -sprites.xd[i];
            sprites.x[i] += sprites.xd[i];
        }
        if ((sprites.y[i] <= 50) || (sprites.y[i] >= SPRITE_BOTTOM_BOUNDARY))
        {
            sprites.yd[i] = -sprites.yd[i];
            sprites.y[i] += sprites.yd[i];
        }
    }
}

void SceneOne_OnPostRender(void)
{
    // Demonstrating that usually you don't want to update sprites until the very end of the frame.
    for (uint8_t i = 0; i < 8; i++)
    {
        // Specifically the VIC register, not the motion code.
        UpdateSprite(i, sprites.p[i], sprites.x[i], sprites.y[i], sprites.c[i]);
    }

    const uint8_t randomX = GetRandom8Bit() & 31;
    const uint8_t randomY = GetRandom8Bit() & 15;
    const uint8_t randomT = GetRandom8Bit() & 1;

    // You usually won't need to DrawC64ColorImage immediately after DrawC64CharImage.
    // We just do so here to demonstrate that it works.
    switch (randomT)
    {
        case 0:
            DrawCharImage(tile_tree_chars, tile_tree_colors, randomX, randomY, 2, 2);
            DrawC64ColorImage(tile_tree_colors, randomX, randomY, 2, 2);
            break;
        case 1:
            DrawCharImage(tile_rock_chars, tile_rock_colors, randomX, randomY, 3, 3);
            DrawC64ColorImage(tile_rock_colors, randomX, randomY, 3, 3);
            break;
    }

    // Updates the existing message on screen with a random multicolour.
    DrawC64ColorBox((GetRandom8Bit() & 7) + 8, 5, 20, 30, 2);

    // Bring back the zeroed memory from swap to delete the "you can't see me!" text.
    RestoreCharImage(12, 24, 20, 1);
    
}

void SceneOne_OnCleanup(void)
{
    // Nothing really to do here.
}