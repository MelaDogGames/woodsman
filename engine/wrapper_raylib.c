#include "engine.h"
#include "raylib.h"

#include <stdio.h>
#include <string.h>

/*----------------------------------------------------------
*   INTERNAL LINKAGE
*///--------------------------------------------------------

// Linked from shared.c
extern void OnPlatformDraw(void);
extern void OnPlatformStart(void);
extern void OnPlatformCleanup(void);
extern bool ShouldGameClose(void);



/*----------------------------------------------------------
*   INTERNAL TYPEDEFS
*///--------------------------------------------------------

// Its fine for this one to be an Array of Structs because x86 benefits from it.
typedef struct {
    bool     enabled;
    uint16_t x;        // Full 9-bit X coordinate (0..511)
    uint8_t  y;        // Y coordinate (0..255)
    uint8_t  color;    // Individual sprite color (0..15)
    bool     expandX;  // Double width (48px)
    bool     expandY;  // Double height (42px)
} SpriteRenderRegister;



/*----------------------------------------------------------
*   INTERNAL CONSTANTS
*///--------------------------------------------------------

static const Color palette[16] = {
    { 0, 0, 0, 255 }, { 255, 255, 255, 255 }, { 146, 74, 64, 255 }, { 132, 197, 204, 255 },
    { 147, 81, 182, 255 }, { 114, 177, 75, 255 }, { 72, 58, 170, 255 }, { 213, 223, 124, 255 },
    { 153, 105, 45, 255 }, { 103, 82, 0, 255 }, { 193, 129, 120, 255 }, { 96, 96, 96, 255 },
    { 138, 138, 138, 255 }, { 179, 236, 145, 255 }, { 134, 122, 222, 255 }, { 179, 179, 179, 255 }
};
static const float STICK_DEADZONE = 0.5f;
static const uint16_t frontScreenStart = 0x0000U;
static const uint16_t swapScreenStart = 0x0400U;
static const uint16_t menuCharStart = 0x0800U;
static const uint16_t playfieldCharStart = 0x1000U;



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

static bool shouldClose = false;

// Because these are global, they couldn't possibly cause stack overflow issues allocating on Playdate nor RPi Pico 2.

static uint8_t saveRam[512] = {0};
static uint8_t sidRam[12288] = {0};
static uint8_t vicRam[16384] = {0};
static uint8_t vicColorRam[1024] = {0};
static uint8_t vicColorSwapRam[1024] = {0}; // Sits at the end of $C000 on a C64.

static uint8_t vicAtlasPixels[128 * 1024]; // Temporary buffer.
static Texture2D vicBankAsTexture = {0};
static RenderTexture2D renderTexture = {0};

static Shader multicolorShader = {0};
static Shader multicolorSpriteShader = {0};
static int locPalette = 0;
static int locPfBg0 = 0;
static int locPfBg1 = 0;
static int locPfBg2 = 0;
static int locMenuBg0 = 0;
static int locMenuBg1 = 0;
static int locMenuBg2 = 0;
static int locSpPalette = 0;
static int locSpMc0 = 0;
static int locSpMc1 = 0;
static Vector4 paletteVec4[16];

static uint8_t currentBorderColor = C64_LIGHTBLUE;
static uint8_t currentSplitLine = 251;
static bool screenVisible = true;

// These are passed to shaders which does SHADER_UNIFORM_INT
static int currentMenuBGColor0 = C64_BLUE;
static int currentMenuBGColor1 = C64_WHITE;
static int currentMenuBGColor2 = C64_RED;
static int currentPlayfieldBGColor0 = C64_BLUE;
static int currentPlayfieldBGColor1 = C64_WHITE;
static int currentPlayfieldBGColor2 = C64_RED;
static int currentSpMc0 = C64_PURPLE;
static int currentSpMc1 = C64_BLACK;

static SpriteRenderRegister spriteRenderRegisters[8] = {
    { .enabled = false, .x = 0, .y = 0, .color = C64_WHITE,     .expandX = false, .expandY = false }, // Sprite 0
    { .enabled = false, .x = 0, .y = 0, .color = C64_RED,       .expandX = false, .expandY = false }, // Sprite 1
    { .enabled = false, .x = 0, .y = 0, .color = C64_CYAN,      .expandX = false, .expandY = false }, // Sprite 2
    { .enabled = false, .x = 0, .y = 0, .color = C64_PURPLE,    .expandX = false, .expandY = false }, // Sprite 3
    { .enabled = false, .x = 0, .y = 0, .color = C64_GREEN,     .expandX = false, .expandY = false }, // Sprite 4
    { .enabled = false, .x = 0, .y = 0, .color = C64_BLUE,      .expandX = false, .expandY = false }, // Sprite 5
    { .enabled = false, .x = 0, .y = 0, .color = C64_YELLOW,    .expandX = false, .expandY = false }, // Sprite 6
    { .enabled = false, .x = 0, .y = 0, .color = C64_LIGHTBLUE, .expandX = false, .expandY = false }, // Sprite 7
};



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

static inline Color VICColorToRaylibColor(uint8_t color)
{
    // Only the right nibble has the color, everything else is garbage in this hi-res example.
    uint8_t colorIndex = color & 0b00001111;
    return palette[colorIndex];
}

static inline void UpdateVICAtlas(void)
{
    // Update VIC texture on the GPU.
    // 16KB = 2048 8-byte tiles arranged in a 16-column x 128-row grid (128x1024 px)
    for (uint16_t tile = 0; tile < 2048; tile++) {
        uint16_t tileX = (tile & 0x0FU) << 3U;
        uint16_t tileY = (tile >> 4U) << 3U;
        const uint8_t *glyph = &vicRam[tile << 3U];

        for (uint8_t row = 0; row < 8; row++) {
            uint8_t byte = glyph[row];
            uint8_t *dst = &vicAtlasPixels[(tileY + row) * 128U + tileX];

            // Unpack 4 double-wide bit-pairs (0..3) into 8 pixels
            // Note: For mixed hi-res/MCM on the same screen, see caveat below
            uint8_t p0 = (byte >> 6U) & 0x03U;
            uint8_t p1 = (byte >> 4U) & 0x03U;
            uint8_t p2 = (byte >> 2U) & 0x03U;
            uint8_t p3 =  byte        & 0x03U;

            dst[0] = p0; dst[1] = p0;
            dst[2] = p1; dst[3] = p1;
            dst[4] = p2; dst[5] = p2;
            dst[6] = p3; dst[7] = p3;
        }
    }

    UpdateTexture(vicBankAsTexture, vicAtlasPixels);
}

static inline void DrawChars(void)
{
    const float charSize = 8.0f;
    // Only used for raylib positioning.
    const float screenOriginX = 32.0f;
    const float screenOriginY = 36.0f;

    // Convert the 16KB-relative charset byte offset into a Y pixel coordinate
    // (128px width = 16 bytes per pixel row -> divide byte offset by 16)
    float menuAtlasY = (float)(menuCharStart >> 4U);
    float playfieldAtlasY = (float)(playfieldCharStart >> 4U);

    // Setup once before the loop
    BeginShaderMode(multicolorShader);

    SetShaderValue(multicolorShader, locPfBg0, &currentPlayfieldBGColor0, SHADER_UNIFORM_INT);
    SetShaderValue(multicolorShader, locPfBg1, &currentPlayfieldBGColor1, SHADER_UNIFORM_INT);
    SetShaderValue(multicolorShader, locPfBg2, &currentPlayfieldBGColor2, SHADER_UNIFORM_INT);

    SetShaderValue(multicolorShader, locMenuBg0, &currentMenuBGColor0, SHADER_UNIFORM_INT);
    SetShaderValue(multicolorShader, locMenuBg1, &currentMenuBGColor1, SHADER_UNIFORM_INT);
    SetShaderValue(multicolorShader, locMenuBg2, &currentMenuBGColor2, SHADER_UNIFORM_INT);

    bool switchedToMenuColors = false;
    uint16_t i = 0;

    for (uint8_t row = 0; row < 25; row++) {
        int rowTopY    = row * 8;
        int rowBottomY = rowTopY + 8;

        if (currentSplitLine >= rowBottomY) {
            // Entire row is above the split -> Playfield charset & Playfield colors
            for (uint8_t col = 0; col < 40; col++, i++) {
                uint8_t screenCode = vicRam[frontScreenStart + i];
                // G = 0 -> Playfield
                Color encodedTint  = { vicColorRam[i] & 0x0fU, 0, 255, 255 };

                Rectangle src = { (float)((screenCode & 0x0fU) << 3U), playfieldAtlasY + (float)((screenCode >> 4U) << 3U), 8.0f, 8.0f };
                Rectangle dst = { screenOriginX + (float)col * charSize, screenOriginY + (float)row * charSize, 8.0f, 8.0f };
                DrawTexturePro(vicBankAsTexture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, encodedTint);
            }
        } else if (currentSplitLine <= rowTopY) {
            // Entire row is at or below the split -> Menu charset & Menu colors
            for (uint8_t col = 0; col < 40; col++, i++) {
                uint8_t screenCode = vicRam[frontScreenStart + i];
                // G = 255 -> Menu
                Color encodedTint  = { vicColorRam[i] & 0x0fU, 255, 255, 255 };

                Rectangle src = { (float)((screenCode & 0x0fU) << 3U), menuAtlasY + (float)((screenCode >> 4U) << 3U), 8.0f, 8.0f };
                Rectangle dst = { screenOriginX + (float)col * charSize, screenOriginY + (float)row * charSize, 8.0f, 8.0f };
                DrawTexturePro(vicBankAsTexture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, encodedTint);
            }
        } else {
            // Mid-character split row: draw all 40 top slices with Playfield colors, then switch uniforms and draw all 40 bottom slices
            float topPx    = (float)(currentSplitLine - rowTopY);
            float bottomPx = 8.0f - topPx;
            uint16_t rowStartIndex = i;

            for (uint8_t col = 0; col < 40; col++, i++) {
                uint8_t screenCode = vicRam[frontScreenStart + i];
                // G = 0 -> Playfield
                Color encodedTint  = { vicColorRam[i] & 0x0fU, 0, 255, 255 };

                Rectangle srcTop = { (float)((screenCode & 0x0fU) << 3U), playfieldAtlasY + (float)((screenCode >> 4U) << 3U), 8.0f, topPx };
                Rectangle dstTop = { screenOriginX + (float)col * charSize, screenOriginY + (float)row * charSize, 8.0f, topPx };
                DrawTexturePro(vicBankAsTexture, srcTop, dstTop, (Vector2){ 0.0f, 0.0f }, 0.0f, encodedTint);
            }

            // Flush all queued playfield quads NOW using playfield BG0-2
            switchedToMenuColors = true;

            i = rowStartIndex;
            for (uint8_t col = 0; col < 40; col++, i++) {
                uint8_t screenCode = vicRam[frontScreenStart + i];
                // G = 255 -> Menu
                Color encodedTint  = { vicColorRam[i] & 0x0fU, 255, 255, 255 };

                Rectangle srcBot = { (float)((screenCode & 0x0fU) << 3U), menuAtlasY + (float)((screenCode >> 4U) << 3U) + topPx, 8.0f, bottomPx };
                Rectangle dstBot = { screenOriginX + (float)col * charSize, screenOriginY + (float)row * charSize + topPx, 8.0f, bottomPx };
                DrawTexturePro(vicBankAsTexture, srcBot, dstBot, (Vector2){ 0.0f, 0.0f }, 0.0f, encodedTint);
            }
        }
    }

    EndShaderMode();
}

static inline void DrawSprites(void)
{
    BeginShaderMode(multicolorSpriteShader);
    SetShaderValue(multicolorSpriteShader, locSpMc0, &currentSpMc0, SHADER_UNIFORM_INT);
    SetShaderValue(multicolorSpriteShader, locSpMc1, &currentSpMc1, SHADER_UNIFORM_INT);

    // Loop 7 -> 0 so Sprite 0 has highest visual priority
    for (int s = 7; s >= 0; s--) {
        const SpriteRenderRegister* sp = &spriteRenderRegisters[s];
        if (!sp->enabled) continue;

        // Sprite data pointer at end of current screen RAM in vicRam ($03F8..$03FF)
        uint8_t ptr = vicRam[frontScreenStart + SCREEN_SPRITE_START + s];

        Rectangle src = {
            .x = (float)((ptr & 0x01U) << 6U),
            .y = (float)((ptr >> 1U) << 3U),
            .width = 64.0f,
            .height = 8.0f
        };

        Rectangle dst = {
            .x = 8.0f + (float)sp->x,
            .y = -14.0f + (float)sp->y,
            .width  = sp->expandX ? 48.0f : 24.0f,
            .height = sp->expandY ? 42.0f : 21.0f
        };

        Color encodedTint = {
            .r = sp->color & 0x0F,
            .g = (uint8_t)(ptr & 0x01U),
            .b = 1U,
            .a = 255
        };

        DrawTexturePro(vicBankAsTexture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, encodedTint);
    }

    EndShaderMode();
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR SHARED
*///--------------------------------------------------------

// Not static, linked with extern to shared.c
bool ShouldGameClose(void)
{
    return shouldClose | WindowShouldClose();
}

// Not static, linked with extern to shared.c
void OnPlatformDraw()
{
    UpdateVICAtlas();

    BeginTextureMode(renderTexture);
        // 384x272 window (320x200 active area + 32px left/right & 36px top/bottom borders)

        // Fill border
        Color borderColor = VICColorToRaylibColor(currentBorderColor);
        ClearBackground(borderColor);
        
        if (screenVisible)
        {
            DrawChars();
        }

        // Handles if each one is active or not separately.
        DrawSprites();

        // Draw outer border on top of sprites.
        DrawRectangle(0.0f, 0.0f, 384.0f, 36.0f, borderColor);
        DrawRectangle(0.0f, 0.0f, 32.0f, 272.0f, borderColor);
        DrawRectangle(32.0f + 320.0f, 0.0f, 384.0f, 272.0f, borderColor);
        DrawRectangle(0.0f, 36.0f + 200.0f, 384.0f, 272.0f, borderColor);

    EndTextureMode();

    BeginDrawing();
        ClearBackground(BLACK);

        // Note the negative height on src to flip OpenGL's Y-axis back right-side up
        Rectangle src = {
            0.0f,
            0.0f,
            (float)renderTexture.texture.width,
            -(float)renderTexture.texture.height
        };

        Rectangle dst = {
            0.0f,
            0.0f,
            (float)GetScreenWidth(),
            (float)GetScreenHeight()
        };

        DrawTexturePro(renderTexture.texture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);

        DrawFPS(10, 10);

    EndDrawing();
}

// Not static, linked with extern to shared.c
void OnPlatformStart(void)
{
    for (uint16_t i = 0; i < 16384; i++) {
        // VICE-style short-period DRAM init pattern (00 00 FF FF FF FF 00 00...)
        // Every 8-byte character glyph gets striped rows, matching VICE's $4000 view
        uint8_t base = ((i + 2U) & 0x04U) ? 0xFFU : 0x00U;
        vicRam[i] = base;
    }

    // Enforce clearing the screen for VICE's random noise emulation, and real hardware RAM warmups.
    FillScreen(0x00U, 0x00U, ENTIRE_SCREEN);

    SetTargetFPS(50);

    InitWindow(384 * 2, 272 * 2, "Woodsman Demo");
    SetExitKey(KEY_NULL);

    // Shaders can't accept Color.
    for (int i = 0; i < 16; i++) {
        paletteVec4[i] = ColorNormalize(palette[i]);
    }

    Image img = {
        .data = vicAtlasPixels,
        .width = 128,
        .height = 1024,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE
    };
    vicBankAsTexture = LoadTextureFromImage(img);
    SetTextureFilter(vicBankAsTexture, TEXTURE_FILTER_POINT);

    renderTexture = LoadRenderTexture(384, 272);
    SetTextureFilter(renderTexture.texture, TEXTURE_FILTER_POINT);

    multicolorShader = LoadShader(NULL, "shaders/multicolorMode.fs");
    locPalette = GetShaderLocation(multicolorShader, "uPalette[0]");
    locPfBg0 = GetShaderLocation(multicolorShader, "uPfBg0");
    locPfBg1 = GetShaderLocation(multicolorShader, "uPfBg1");
    locPfBg2 = GetShaderLocation(multicolorShader, "uPfBg2");
    locMenuBg0 = GetShaderLocation(multicolorShader, "uBg0");
    locMenuBg1 = GetShaderLocation(multicolorShader, "uBg1");
    locMenuBg2 = GetShaderLocation(multicolorShader, "uBg2");
    SetShaderValueV(multicolorShader, locPalette, paletteVec4, SHADER_UNIFORM_VEC4, 16);

    multicolorSpriteShader = LoadShader(NULL, "shaders/multicolorSprite.fs");
    locSpPalette = GetShaderLocation(multicolorSpriteShader, "uPalette[0]");
    locSpMc0 = GetShaderLocation(multicolorSpriteShader, "uSpMc0");
    locSpMc1 = GetShaderLocation(multicolorSpriteShader, "uSpMc1");
    SetShaderValueV(multicolorSpriteShader, locSpPalette, paletteVec4, SHADER_UNIFORM_VEC4, 16);

    // Raylib doesn't need to turn on VIC chars nor sprites, because it doesn't draw anything at all until end of update.
}

// Not static, linked with extern to shared.c
void OnPlatformClose(void)
{
    // Don't need to disable sprites or anything, we're already closing the window.
    UnloadTexture(vicBankAsTexture);
    UnloadRenderTexture(renderTexture);

    // Force Raylib to hand back desktop resolution if we were in fullscreen.
    CloseWindow();
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR ENGINE
*///--------------------------------------------------------

void FillScreen(const char ch, const uint8_t color, const uint16_t untilPosition)
{
    memset(vicRam, ch, untilPosition);
    memset(vicColorRam, color, untilPosition);
}

void SetScreenSplit(uint8_t line)
{
    currentSplitLine = line - VIC_CHAR_TOP_LINE;
}

void SetBorderColor(const uint8_t borderColor)
{
    currentBorderColor = borderColor;
}

void SetSpriteMulticolors(const uint8_t spriteColor1, const uint8_t spriteColor2)
{
    currentSpMc0 = spriteColor1;
    currentSpMc1 = spriteColor2;
}

void SetMenuMulticolors(const uint8_t background, const uint8_t multiColor1, const uint8_t multiColor2)
{
    currentMenuBGColor0 = background;
    currentMenuBGColor1 = multiColor1;
    currentMenuBGColor2 = multiColor2;
}

void SetPlayfieldMulticolors(const uint8_t background, const uint8_t multiColor1, const uint8_t multiColor2)
{
    currentPlayfieldBGColor0 = background;
    currentPlayfieldBGColor1 = multiColor1;
    currentPlayfieldBGColor2 = multiColor2;
}

void SetSpritesEnabled(const uint8_t enableMask)
{
    for (int i = 0; i < 8; i++)
    {
        uint8_t bit = (enableMask >> i) & 1;
        spriteRenderRegisters[i].enabled = bit;
    }
}

uint8_t GetSpritesEnabled(void)
{
    uint8_t enableMask = 0;
    for (uint8_t i = 0; i < 8; i++)
    {
        enableMask |= ((uint8_t)spriteRenderRegisters[i].enabled << i);
    }
    return enableMask;
}

void UpdateSpriteRegistersLo(const uint8_t slot, const uint8_t pointer, const uint16_t x, const uint8_t y, const uint8_t color)
{
    vicRam[frontScreenStart + SCREEN_SPRITE_START + slot] = pointer;
    spriteRenderRegisters[slot].x = x;
    spriteRenderRegisters[slot].y = y;
    spriteRenderRegisters[slot].color = color;
}

void UpdateSpriteRegistersHi(const uint8_t xHi)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        if (xHi & (1U << i))
        {
            spriteRenderRegisters[i].x |= 0x0100U;
        }
        else
        {
            spriteRenderRegisters[i].x &= 0x00ffU;
        }
    }
}

uint8_t GetSpriteRegistersHi(void)
{
    uint8_t xHi = 0;
    for (uint8_t i = 0; i < 8; i++)
    {
        if (spriteRenderRegisters[i].x & 0x0100U)
        {
            xHi |= (1U << i);
        }
    }
    return xHi;
}

uint8_t GetRandom8Bit(void)
{
    // No modulo bias here, we divide evenly into the bits with this.
    return GetRandomValue(0, 255);
}

void RequestC64Exit(void)
{
    shouldClose = true;
}

bool GetStickTrigger(void)
{
    // Some platforms don't disconnect controllers cleanly.
    bool gamepadButton = false;
    if (IsGamepadAvailable(0))
    {
        gamepadButton = IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    }

    return IsKeyPressed(KEY_LEFT_SHIFT) || gamepadButton;
}

bool GetStickDown(const C64StickCode stickCode)
{
    uint8_t current = C64_JOY_NONE;

    if (IsGamepadAvailable(0))
    {
        float x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        float y = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);

        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP)    || y < -STICK_DEADZONE) current |= C64_JOY_UP;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)  || y >  STICK_DEADZONE) current |= C64_JOY_DOWN;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)  || x < -STICK_DEADZONE) current |= C64_JOY_LEFT;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || x >  STICK_DEADZONE) current |= C64_JOY_RIGHT;
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))                        current |= C64_JOY_FIRE;
    }

    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP) || IsKeyDown(KEY_KP_8))             current |= C64_JOY_UP;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_KP_4))           current |= C64_JOY_LEFT;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_KP_2))           current |= C64_JOY_DOWN;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_KP_6))          current |= C64_JOY_RIGHT;
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_Z) || IsKeyDown(KEY_KP_0))     current |= C64_JOY_FIRE;

    if (stickCode == C64_JOY_NONE)
    {
        return current == C64_JOY_NONE;
    }

    return (current & stickCode) == stickCode;
}

bool GetC64KeyDown(const C64KeyCode keyCode)
{
    bool gamepadEquivalentDown = false;
    if (IsGamepadAvailable(0))
    {
        switch (keyCode)
        {
            case C64_KEY_RIGHT_SHIFT: 
                gamepadEquivalentDown = IsGamepadButtonDown(0, GAMEPAD_BUTTON_MIDDLE_RIGHT);
                break;
            case C64_KEY_SPACE:       
                gamepadEquivalentDown = IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
                break;
        }
    }

    bool keyboardDown = false;
    switch (keyCode)
    {
        case C64_KEY_RIGHT_SHIFT: 
            keyboardDown = IsKeyDown(KEY_RIGHT_SHIFT);
            break;
        case C64_KEY_SPACE:       
            keyboardDown = IsKeyDown(KEY_SPACE);
            break;
    }

    return gamepadEquivalentDown || keyboardDown;
}

// NOTE: We don't decrunch in here for simplicity sake.  So the files that ship with the Raylib build will be uncompressed .bin.
void LoadAsset(uint8_t hexcodeFilename, const uint16_t addr)
{
    if ((addr < 0x4000U) || (addr > 0xAFFFU))
    {
        return;
    }

    char assetPath[14];
    snprintf(assetPath, sizeof(assetPath), "assets/%02x.bin", hexcodeFilename);

    int dataSize = 0;
    uint8_t *outData = LoadFileData(assetPath, &dataSize);

    if (outData == NULL)
    { 
        return;
    }

    uint16_t vicMemStart = 0, vicMemLength = 0;
    uint16_t sidMemStart = 0, sidMemLength = 0;

    if (addr >= 0x8000U)
    {
        sidMemStart = addr - 0x8000U;
        sidMemLength = (uint16_t)dataSize;
    }
    else if (addr >= 0x4000U && ((uint32_t)addr + (uint32_t)dataSize) > 0x8000UL)
    {
        vicMemStart = addr - 0x4000U;
        vicMemLength = 0x8000U - addr;
        sidMemStart = 0;
        sidMemLength = (uint16_t)((size_t)dataSize - vicMemLength);
    }
    else if (addr >= 0x4000U)
    {
        vicMemStart = addr - 0x4000U;
        vicMemLength = (uint16_t)dataSize;
    }

    if (vicMemLength > 0 && ((size_t)vicMemStart + vicMemLength) <= sizeof(vicRam))
    {
        memcpy(&vicRam[vicMemStart], outData, vicMemLength);
    }

    if (sidMemLength > 0 && ((size_t)sidMemStart + sidMemLength) <= sizeof(sidRam))
    {
        memcpy(&sidRam[sidMemStart], outData + vicMemLength, sidMemLength);
    }

    UnloadFileData(outData);
}

void SaveSlot(const uint8_t slot)
{
    if (!DirectoryExists("saves"))
    {
        MakeDirectory("saves");
    }
    
    char nameBuffer[14];

    // String format with 0x dropped.
    snprintf(nameBuffer, sizeof(nameBuffer), "saves/%02X.bin", slot);

    const char* hexFileName = nameBuffer;

    SaveFileData(hexFileName, saveRam, 512);
}

void LoadSlot(const uint8_t slot)
{
    if (!DirectoryExists("saves"))
    {
        MakeDirectory("saves");
    }

    char nameBuffer[14];

    // String format with 0x dropped.
    snprintf(nameBuffer, sizeof(nameBuffer), "saves/%02X.bin", slot);

    const char* hexFileName = nameBuffer;

    // Raylib lets us get the size of the full file.
    int dataSize = 0;
    uint8_t* outData = LoadFileData(hexFileName, &dataSize);

    if (outData != NULL)
    {
        if (dataSize >= 512)
        {
            memcpy(outData, saveRam, 512);
        }
        else
        {
            // Use the zeroed array as a way to generate a new save file.  Saves CMakeLists some complexity.
            SaveSlot(slot); 
        }

        UnloadFileData(outData);
    }
}

void WriteSaveMemory(uint8_t* dataIn, const size_t length, const uint16_t startIndex)
{
    memcpy(&saveRam[startIndex], dataIn, length);
}

void ReadSaveMemory(uint8_t* dataOut, const size_t length, const uint16_t startIndex)
{
    memcpy(dataOut, &saveRam[startIndex], length);
}

void SetChar(const uint8_t newChar, const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    
    vicRam[characterAddress] = newChar;
}

void SetColor(const uint8_t color, const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    
    vicColorRam[characterAddress] = color;
}

void PushCharToSwap(const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    vicRam[characterAddress + swapScreenStart] = vicRam[characterAddress];
    vicColorSwapRam[characterAddress] = vicColorRam[characterAddress];
}

void RestoreChar(const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    vicRam[characterAddress] = vicRam[characterAddress + swapScreenStart];
    vicColorRam[characterAddress] = vicColorSwapRam[characterAddress];
}

uint8_t GetChar(const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    return vicRam[characterAddress];
}

uint8_t GetC64Color(const uint8_t x, const uint8_t y)
{
    const uint16_t characterAddress = x + (y * 40);
    return vicColorRam[characterAddress];
}

void SetVICCharsEnabled(bool on)
{
    screenVisible = on;
}

uint8_t GetSpriteRegisterY(const uint8_t slot)
{
    return spriteRenderRegisters[slot].y;
}

uint8_t GetSpriteRegisterXHalfRes(const uint8_t slot)
{
    return (spriteRenderRegisters[slot].x >> 1);
}