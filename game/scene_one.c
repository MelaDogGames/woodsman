#include "engine.h"
#include "scene_one.h"
#include "scene_two.h"

// print conversions.
#include <stdio.h>

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

#define SPLIT_LINE 200
// Don't let sprites approach the split line to reduce badlines.
#define SPRITE_BOTTOM_BOUNDARY 179

// Sprites take slots 0-7.
#define AABB_BORDER_TOP_INDEX 8
#define AABB_BORDER_LEFT_INDEX 9
#define AABB_BORDER_RIGHT_INDEX 10
#define AABB_BORDER_BOTTOM_INDEX 11

const uint8_t nine_square_eight_chars[]={
0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};

// Exported using C64Studio (.mapproject Export tile data as elements > Export method to C Array )
const char tile_tree_chars[]={
0x01,0x02,0x03,0x04};

const uint8_t tile_tree_color = 0x0D;

const char tile_rock_chars[]={
0xff,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C};

const uint8_t tile_rock_color = 0x09;



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------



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
        // Randomness is not entirely true random, should be near impossible to see a completely zeroed velocity.
        // Velocity between 0 and 3 pixels/frame.
        // One 8-bit random value directly covers 0..255 (0.0 to 3 and 63/64 px/frame).
        SetSpriteVelocityX(i, (Fraction196)GetRandom8Bit());
        SetSpriteVelocityY(i, (Fraction196)GetRandom8Bit());
    }
}

void SaveSprites(void)
{
    SetSpritesEnabled(0x00U);

    // When writing manually like this, it must be in the same order as load.
    // We don't need to save colour or pointer updates.
    uint16_t offset = 0;
    for (uint8_t i = 0; i < MAX_SPRITES; i++)
    {
        Fraction196 val;

        val = GetSpritePositionX(i);
        WriteSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        offset += sizeof(Fraction196);

        val = GetSpritePositionY(i);
        WriteSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        offset += sizeof(Fraction196);

        val = GetSpriteVelocityX(i);
        WriteSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        offset += sizeof(Fraction196);

        val = GetSpriteVelocityY(i);
        WriteSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        offset += sizeof(Fraction196);
    }
    

    SaveSlot(0);

    // Stops sprites showing up in the old position for a frame.
    NEW_TASK(WaitForFrames(_task_id, 2), &ReenableSprites, AlwaysEndSelf()) 
    // No data setup to do.
    END_NEW_TASK;
}

void LoadSprites(void)
{
    SetSpritesEnabled(0x00U);

    LoadSlot(0);

    uint16_t offset = 0;
    for (uint8_t i = 0; i < MAX_SPRITES; i++)
    {
        Fraction196 val;

        ReadSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        SetSpritePositionX(i, val);
        offset += sizeof(Fraction196);

        ReadSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        SetSpritePositionY(i, val);
        offset += sizeof(Fraction196);

        ReadSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        SetSpriteVelocityX(i, val);
        offset += sizeof(Fraction196);

        ReadSaveMemory((uint8_t*)&val, sizeof(Fraction196), offset);
        SetSpriteVelocityY(i, val);
        offset += sizeof(Fraction196);
    }

    // Stops sprites showing up in the old position for a frame.
    NEW_TASK(WaitForFrames(_task_id, 2), &ReenableSprites, AlwaysEndSelf()) 
    // No data setup to do.
    END_NEW_TASK;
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

    FillScreen(0x00U, C64_MCWHITE, ENTIRE_SCREEN);

    // Test that it's the correct memory area.
    PushCharImageToSwap(12, 24, 20, 1);

    Draw9Square(nine_square_eight_chars, C64_MCYELLOW, 4, 19, 32, 4);
    DrawC64String("WELCOME TO WOODSMAN ENGINE.\n THIS IS AN EXAMPLE!", C64_MCWHITE, 5, 20, 30, 2);
    DrawC64String("YOU CAN'T SEE ME!", C64_MCWHITE, 12, 24, 20, 1);
    // Bring back the zeroed memory from swap to delete the "you can't see me!" text.
    // Costs around 1000 cycles.
    RestoreCharImage(12, 24, 20, 1);

    SetBorderColor(C64_LIGHTBLUE);
    SetSpriteMulticolors(C64_RED, C64_BLUE);
    SetMenuMulticolors(C64_BLACK, C64_GRAY2, C64_GRAY3);
    SetPlayfieldMulticolors(C64_WHITE, C64_BROWN, C64_GRAY2);

    RandomizeSpriteSpeeds();
    SetVICCharsEnabled(true);

    for (uint8_t i = 0; i < 8; i++)
    {
        SetSpritePointer(i, 0xf8U + i);
        SetSpritePositionX(i, CreateFraction196(150, 0));
        SetSpritePositionY(i, CreateFraction196(150, 0));
        AddAABBToPool(MAKE_AABB(SPRITE_HALFRES_X(150), 150, SPRITE_HALFRES_X(174), 171));
    }

    // Add screen border as AABBs.
    // PAL visible screen starts at X = 24, Y = 50 (320 x 200 inner area).
    // Standard sprites are 24 x 21 px, so right edge is 24 + 320 - 24 = 320.
    // HBlank is 160 wide (the right hand side of the border show up there)
    // Bottom border is not a hardware blank.  It stretches down 50 lines past 250.  However, AABBs clamp to 255!
    // A smart programmer wouldn't do this.  A smart programmer would check boundaries themselves.  
    // But this is a benchmark of what happens with extremely sized aabbs.
    AddAABBToPool(MAKE_AABB(0, 0, SPRITE_HALFRES_X(320 + 24 + 160 - 1), 50 - 1)); // AABB_BORDER_TOP_INDEX
    AddAABBToPool(MAKE_AABB(0, 50, SPRITE_HALFRES_X(24 - 1), 255)); // AABB_BORDER_LEFT_INDEX
    AddAABBToPool(MAKE_AABB(SPRITE_HALFRES_X(320 + 24), 50, SPRITE_HALFRES_X(320 + 24 + 160 - 1), 255)); // AABB_BORDER_RIGHT_INDEX
    // The last AABB also takes the menu into account, which starts at SPLIT_LINE.
    AddAABBToPool(MAKE_AABB(SPRITE_HALFRES_X(24), SPLIT_LINE, SPRITE_HALFRES_X(24 + 320 - 1), 255)); // AABB_BORDER_BOTTOM_INDEX

    // Stops sprites showing up in the old position for a partial frame.
    NEW_TASK(WaitForFrames(_task_id, 1), ReenableSprites, AlwaysEndSelf()) 
    // No data setup to do.
    END_NEW_TASK;
}

// Just input for now.
// NOTE: Currently this demo takes about 6000 cycles per frame, which is pretty good for its worst case scenario approach.
void SceneOne_OnUpdate(void)
{
    // Inspired by Raylib's Bunnymark.  Fires before update.
    if (GetC64KeyDown(C64_KEY_SPACE))
    {
        // Make the random rocks and trees disappear only, not the menu text.
        FillScreen(0x00U, C64_MCWHITE, 18 * 40);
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
        SwitchScene(SceneTwo_OnStart, SceneTwo_OnUpdate, SceneTwo_OnPostRender, SceneTwo_OnCleanup);
    }

    // ROLL YOUR OWN COLLISIONS.
    // In this demo, all sprites sweep all borders.  A smart game would only have a few sprites sweeping.
    for (uint8_t s = 0; s < MAX_SPRITES; s++)
    {
        const uint8_t x0 = GetSpriteRegisterXHalfRes(s);
        const uint8_t y0 = GetSpriteRegisterY(s);
        // In this demo our sprites use their full size as the AABB.  You would usually want to change the addition values for smaller ones.
        UpdateAABBInPool(MAKE_AABB(x0, y0, x0 + SPRITE_HALFRES_X(24) - 1, y0 + 21 - 1), s);

        if (CheckAABBToPool(s, AABB_BORDER_TOP_INDEX, AABB_BORDER_BOTTOM_INDEX))
        {
            const uint8_t hitCount = GetAABBHitCount();
            for (uint8_t h = 0; h < hitCount; h++)
            {
                switch (GetAABBIndexFromHit(h))
                {
                    case AABB_BORDER_TOP_INDEX:
                    {
                        Fraction196 vy = GetSpriteVelocityY(s);
                        if (vy < 0) SetSpriteVelocityY(s, -vy);
                        break;
                    }
                    case AABB_BORDER_BOTTOM_INDEX:
                    {
                        Fraction196 vy = GetSpriteVelocityY(s);
                        if (vy > 0) SetSpriteVelocityY(s, -vy);
                        break;
                    }
                    case AABB_BORDER_LEFT_INDEX:
                    {
                        Fraction196 vx = GetSpriteVelocityX(s);
                        if (vx < 0) SetSpriteVelocityX(s, -vx);
                        break;
                    }
                    case AABB_BORDER_RIGHT_INDEX:
                    {
                        Fraction196 vx = GetSpriteVelocityX(s);
                        if (vx > 0) SetSpriteVelocityX(s, -vx);
                        break;
                    }
                }
            }
        }
    }
    
    // After this a loop moves all the sprites then puts them into registers, costing around 3000 cycles. 
    // You can save cycles by having some sprites disabled.
}

void SceneOne_OnPostRender(void)
{
    //NOTE: Sprites will get updated BEFORE PostRender.
    const uint8_t randomX = GetRandom8Bit() & 31;
    const uint8_t randomY = GetRandom8Bit() & 15;
    const uint8_t randomT = GetRandom8Bit() & 1;

    switch (randomT)
    {
        case 0:
            // Demonstrate using DrawC64String to save time by not drawing the colours via an array either.
            // Costs exactly 602 cycles
            DrawC64String(tile_tree_chars, tile_tree_color, randomX, randomY, 2, 2);
            break;
        case 1:
            // Costs 834 cycles
            DrawC64String(tile_rock_chars, tile_rock_color, randomX, randomY, 3, 3);
            break;
    }

    // Updates the existing message on screen with a random multicolour.
    // Most expensive, nearly 2500 cycles.
    //DrawC64ColorBox((GetRandom8Bit() & 7) + 8, 5, 20, 30, 2);
}

void SceneOne_OnCleanup(void)
{
    // Nothing really to do here.
}