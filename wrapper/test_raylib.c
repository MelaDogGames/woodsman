#include "test.h"
#include "raylib.h"
#include <malloc.h>

static uint16_t vicAddressBase = 0;
static uint16_t vicAddressChar = 0;
static uint16_t vicAddressScreen = 0;
static uint8_t vicBorderColor = 0;
// Yes, this is a very large object on the stack.
// No, it's not a problem.
static uint8_t c64_ram[65536] = {0};

static const Color palette[16] = {
    { 0, 0, 0, 255 }, { 255, 255, 255, 255 }, { 146, 74, 64, 255 }, { 132, 197, 204, 255 },
    { 147, 81, 182, 255 }, { 114, 177, 75, 255 }, { 72, 58, 170, 255 }, { 213, 223, 124, 255 },
    { 153, 105, 45, 255 }, { 103, 82, 0, 255 }, { 193, 129, 120, 255 }, { 96, 96, 96, 255 },
    { 138, 138, 138, 255 }, { 179, 236, 145, 255 }, { 134, 122, 222, 255 }, { 179, 179, 179, 255 }
};

Texture2D charMap = {0};
RenderTexture2D renderTexture = {0};

uint16_t get_vic_bank_base(uint8_t dd00) {
    /* Bits 1..0 of $DD00 are inverted:
     * %11 -> Bank 0 ($0000)
     * %10 -> Bank 1 ($4000)
     * %01 -> Bank 2 ($8000)
     * %00 -> Bank 3 ($C000)
     */
    return (uint16_t)((~dd00) & 0x03U) << 14U;
}

uint16_t get_vic_screen_addr(uint8_t dd00, uint8_t d018) {
    return get_vic_bank_base(dd00) | ((uint16_t)(d018 & 0xF0U) << 6U);
}

uint16_t get_vic_charset_addr(uint8_t dd00, uint8_t d018) {
    return get_vic_bank_base(dd00) | ((uint16_t)(d018 & 0x0EU) << 10U);
}

/* Pseudo random number generator using SID noise */
uint8_t rand8(void) { return (uint8_t)GetRandomValue(0, 255); }

// Decode by getting which bank the VIC wants ($DD00), then the pages for screen and char (masked together at $D018)
void set_vic_address(uint8_t newAddress)
{
    uint8_t vicDD00 = 0b00000011;
    vicAddressBase = get_vic_bank_base(vicDD00);
    vicAddressChar = get_vic_charset_addr(vicDD00, newAddress);
    vicAddressScreen = get_vic_screen_addr(vicDD00, newAddress);
}

void increment_vic_bordercolor(void)
{
    vicBorderColor++;
}

void poke(uint16_t index, uint8_t val)
{
    c64_ram[index] = val;
}

void start(void)
{
    SetTargetFPS(50);
    InitWindow(384 * 2, 272 * 2, "Woodsman Demo");
    renderTexture = LoadRenderTexture(384, 272);
    SetTextureFilter(renderTexture.texture, TEXTURE_FILTER_POINT);
}

bool should_finish(void)
{
    return WindowShouldClose();
}

Color c64_to_raycolor(uint8_t color)
{
    // Only the right nibble has the color, everything else is garbage in this hi-res example.
    uint8_t colorIndex = color & 0b00001111;
    return palette[colorIndex];
}

void render(void)
{
    const float scale = 2.0f;

    BeginTextureMode(renderTexture);
        // Example: 384x272 window (320x200 active area + 32px left/right & 36px top/bottom borders)
        
        const float charSize = 8.0f;
        const float screenOriginX = 32.0f;
        const float screenOriginY = 36.0f;

        // Fill border
        ClearBackground(c64_to_raycolor(14));

        // Render all 40x25 characters from Screen RAM
        int col = 0;
        int row = 0;

        for (int i = vicAddressScreen; i < vicAddressScreen + 1000; i++) {
            uint8_t screenCode = c64_ram[i];

            // Source glyph in 128x128 character atlas
            Rectangle src = {
                .x = (float)((screenCode & 0x0F) << 3),
                .y = (float)((screenCode >> 4) << 3),
                .width = 8.0f,
                .height = 8.0f
            };

            // Destination position on screen (including border offset)
            Rectangle dst = {
                .x = screenOriginX + (float)col * charSize,
                .y = screenOriginY + (float)row * charSize,
                .width = 8.0f,
                .height = 8.0f
            };

            DrawTexturePro(charMap, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);

            // Advance 40-column screen cursor
            if (++col == 40) {
                col = 0;
                row++;
            }
        }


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
    EndDrawing();
}

void cleanup(void)
{
    UnloadRenderTexture(renderTexture);
}

void finalize_charset(uint16_t indexInRam)
{
    Color *unpacked = (Color *)RL_MALLOC(2048 * 8 * sizeof(Color));
    Color fg = c64_to_raycolor(14); // Light blue
    Color bg = c64_to_raycolor(6);  // Blue

    // 256 characters, 8 bytes (rows) per character, 8 pixels per row
    for (int ch = 0; ch < 256; ch++) {
        int gridX = (ch % 16) * 8;
        int gridY = (ch / 16) * 8;

        for (int row = 0; row < 8; row++) {
            uint8_t byte = c64_ram[(ch * 8) + row + indexInRam];
            for (int col = 0; col < 8; col++) {
                bool isSet = (byte >> (7 - col)) & 1;
                int texIndex = (gridY + row) * 128 + (gridX + col);
                unpacked[texIndex] = (isSet ? fg : bg);
            }
        }
    }

    Image img = {
        .data = unpacked,
        .width = 128, // Totals to 16,384 pixels.  Keep it POT.
        .height = 128,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8
    };

    charMap = LoadTextureFromImage(img);
    UnloadImage(img); // Frees the 'unpacked' buffer allocated with RL_MALLOC
}