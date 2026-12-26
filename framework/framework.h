#ifndef FRAMEWORK_H
#define FRAMEWORK_H

/*
* Used for wrapping general hardware interaction between platforms.
* It's more like a massive Framework than it is a true Wrapper, but it does Wrap quite a lot too.
*/

#include <stdint.h>
#include <stdbool.h>

#define MENU_CHAR             0x4800U
#define SCREEN_SPRITE_START   0x07f8U

#define C64_BLACK             0x00
#define C64_WHITE             0x01
#define C64_RED               0x02
#define C64_CYAN              0x03
#define C64_PURPLE            0x04
#define C64_GREEN             0x05
#define C64_BLUE              0x06
#define C64_YELLOW            0x07
#define C64_ORANGE            0x08
#define C64_BROWN             0x09
#define C64_LIGHTRED          0x0A
#define C64_GRAY1             0x0B
#define C64_GRAY2             0x0C
#define C64_LIGHTGREEN        0x0D
#define C64_LIGHTBLUE         0x0E
#define C64_GRAY3             0x0F
// Multicolor characters actually use the first 8 in the palette.
#define C64_MCBLACK           0x08
#define C64_MCWHITE           0x09
#define C64_MCRED             0x0A
#define C64_MCCYAN            0x0B
#define C64_MCPURPLE          0x0C
#define C64_MCGREEN           0x0D
#define C64_MCBLUE            0x0E
#define C64_MCYELLOW          0x0F

// The only keycodes we needed for Woodsman.  Add more if you need more.
typedef enum {
    C64_KEY_RIGHT_SHIFT = 0x34,
    C64_KEY_SPACE = 0x3C
} C64KeyCode;

// For diagonals, check multiple.
typedef enum {
    C64_JOY_NONE = 0x00,
    C64_JOY_UP = 0x01,
    C64_JOY_RIGHT = 0x02,
    C64_JOY_DOWN = 0x04,
    C64_JOY_LEFT = 0x08,
    C64_JOY_FIRE = 0x10
} C64StickCode;

// NOTE: Because Raylib has no interrupt callbacks during file loading (no async), we don't support IRQ loading screens.

// Play 2-voice SID music.
void PlaySong(uint16_t addr);
// Play SID sound effects on voice 3.
void PlaySFX(uint16_t addr);
// Stop music and SFX during loading.
void StopSIDSound(void);

/*
* Load a crunched file straight into C64 memory.  ONLY ASSETS.
* The Raylib side of the wrapper will ASSUME ADDRESS BETWEEN $4000 AND $AFFF (VIC AND SID MEMORY)
*/
void LoadAsset(uint8_t hexcodeFilename, uint16_t addr);
// Load a SAVE FILE straight into C64 memory.  YOU HAVE FILENAMES $f8 TO $ff AVAILABLE
void LoadSlot(uint8_t slot);
/*
* Save a SAVE FILE straight from C64 memory.  
* WARNING: on C64, Covert Bitops Loader requires the file already exist at the same size! 
* YOU HAVE FILENAMES $f8 TO $ff AVAILABLE
*/
void SaveSlot(uint8_t slot);

// Sets where on the screen it will change between char roms.  On C64 this is IRQ, on Raylib this forces the raster emulator to understand where to draw the next rectangle.
void SetScreenSplit(uint16_t line);

/* 
* REQUIRED SOMEWHERE IN while(ShouldC64Exit()) { }.
* The game engine is rigged to always put VIC at $4000.  This makes Raylib implementation more explicit than constantly emulating memory.
* On the C64, it waits until end of screen IRQ.  On Raylib, it emulates rasterization immediately.
*/
void Render(void);
/* 
* Write directly to sprite registers, automatically splitting 9-bit coordinates etc.  
* Needed as wrapped just in case we multiplex with Raylib for accurate artifacting.
* All sprites are on by default.  If you want sprites off, either Poke, or point to an empty slot.
* You can manually control when sprites incur changes with this.  Saving performance the less updates you do.
* Slot starts at 0.
*/
void UpdateSprite(uint8_t slot, uint8_t pointer, uint16_t x, uint8_t y, uint8_t color);
// Simple.  For rendering only.
void SetMulticolors(uint8_t backgroundColor, uint8_t charColor1, uint8_t charColor2, uint8_t spriteColor1, uint8_t spriteColor2);
// Simple.  For rendering only.
void SetBorderColor(uint8_t borderColor);
// Sets specifically the VIC Sprite Enable register, which only supports up to 8 slots.  That includes Raylib's emulated sprites.
void EnableSprites(uint8_t enableMask);

// Set a character on the FRONT BUFFER.
void SetChar(const uint8_t newChar, const uint8_t x, const uint8_t y, const uint8_t color);
void PushCharToSwap(const uint8_t x, const uint8_t y);
// Restore a character from the SWAP BUFFER.  Useful for temporary text displays that need to restore tiles behind them.
void RestoreChar(const uint8_t x, const uint8_t y);

// Get current pressed key.
bool GetC64KeyDown(C64KeyCode keyCode);
// Get current held joystick direction.
bool GetStickDown(C64StickCode stickCode);

// Uses the SID or Raylib's random range to return an 8-bit value.
uint8_t GetRandom8Bit(void);

// REQUIRED IN while() LOOP OF GAME.  Raylib does extra stuff beyond just its own exit checks.
bool ShouldC64Exit(void);
// Set the exit flag manually.
void RequestC64Exit(void);

// REQUIRED AT START OF main().  This will enforce multicolor char and sprite mode, and disable KERNAL.
void Start(void);

// REQUIRED AT END OF main().  This will allow return back to caller, usually the fastloader (or exit back to Desktop on PC).
void Cleanup(void);

#endif // FRAMEWORK_H