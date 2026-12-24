#include "wrapper.h"
#include "raylib.h"

static const Color palette[16] = {
    { 0, 0, 0, 255 }, { 255, 255, 255, 255 }, { 146, 74, 64, 255 }, { 132, 197, 204, 255 },
    { 147, 81, 182, 255 }, { 114, 177, 75, 255 }, { 72, 58, 170, 255 }, { 213, 223, 124, 255 },
    { 153, 105, 45, 255 }, { 103, 82, 0, 255 }, { 193, 129, 120, 255 }, { 96, 96, 96, 255 },
    { 138, 138, 138, 255 }, { 179, 236, 145, 255 }, { 134, 122, 222, 255 }, { 179, 179, 179, 255 }
};

// Because this is global, it couldn't possibly cause stack overflow issues allocating on Playdate nor RPi Pico 2.
uint8_t c64_ram[65536] = {0};

Texture2D vicBankAsTexture = {0};
RenderTexture2D renderTexture = {0};

