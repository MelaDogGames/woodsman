#ifndef WRAPPER_H
#define WRAPPER_H

/*
* Used for wrapping general hardware interaction between platforms.
*/

#include <stdint.h>
#include <stdbool.h>

// The only keycodes we needed for Woodsman.  Add more if you need more.
typedef enum {
    RIGHT_SHIFT = 0x34,
    SPACE = 0x3C
} C64KeyCode;

typedef enum {
    NONE,
    UP,
    UP_RIGHT,
    RIGHT,
    DOWN_RIGHT,
    DOWN,
    DOWN_LEFT,
    LEFT,
    UP_LEFT
} C64StickCode;

// NOTE: Because Raylib has no interrupt callbacks during file loading (no async), we don't support IRQ loading screens.

// Load a crunched file straight into C64 memory.  DO NOT USE FOR SAVE FILES, ONLY PROGRAMS OR ASSETS.
void LoadCrunchedFile(uint8_t hexcodeFilename, uint16_t addr);
// Load a binary file straight into C64 memory.
void LoadFile(uint8_t hexcodeFilename, uint16_t addr);
// Save a binary file straight from C64 memory.  WARNING: on C64, Covert Bitops Loader requires the file already exist at the same size!
void SaveFile(uint8_t hexcodeFilename, uint16_t addr);

// Sets where on the screen it will change between char roms.  On C64 this is IRQ, on Raylib this forces the raster emulator to understand where to draw the next rectangle.
void SetScreenSplit(uint16_t line);

// The game engine is rigged to always put VIC at $4000.  This makes Raylib implementation more explicit than constantly emulating memory.
// On the C64, it waits until end of screen IRQ.  On Raylib, it emulates rasterization immediately.
void Render(void);
/* 
* Write directly to sprite registers, automatically splitting 9-bit coordinates etc.  
* Needed as wrapped just in case we multiplex with Raylib for accurate artifacting.
* All sprites are on by default.  If you want sprites off, either Poke, or point to an empty slot.
* You can manually control when sprites incur changes with this.  Saving performance the less updates you do.
*/
void UpdateSprite(uint8_t slot, uint8_t pointer, uint16_t x, uint8_t y, uint8_t color);
// Simple.  For rendering only.
void SetMulticolors(uint8_t backgroundColor, uint8_t charColor1, uint8_t charColor2, uint8_t spriteColor1, uint8_t spriteColor2);
// Simple.  For rendering only.
void SetBorderColor(uint8_t borderColor);
// Sets specifically the VIC Sprite Enable register, which only supports up to 8 slots.  That includes Raylib's emulated sprites.
void EnableSprites(uint8_t enableMask);

// Play 2-voice SID music.
void PlaySong(uint16_t addr);
// Play SID sound effects on voice 3.
void PlaySFX(uint16_t addr);
// Stop music and SFX during loading.
void StopSIDSound(void);

// Get current pressed key.
enum C64KeyCode GetKey(void);
// Get current held joystick direction.
enum C64StickCode GetStickDirection(void);
// Get current stick trigger status.
bool GetStickTrigger(void);

// Uses the SID or Raylib's random range to return an 8-bit value.
uint8_t GetRandom8Bit(void);

// Useful for the while loop of the program.  Raylib does extra stuff beyond just its own exit checks.
bool ShouldC64Exit(void);
// Set the exit flag manually.
bool RequestC64Exit(void);

// REQUIRED AT START OF main().  This will enforce multicolor char and sprite mode, and disable KERNAL.
void Start(void);

// REQUIRED AT END OF main().  This will allow return back to caller, usually the fastloader (or exit back to Desktop on PC).
void Cleanup(void);

#endif // WRAPPER_H