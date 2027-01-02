#ifndef FRAMEWORK_H
#define FRAMEWORK_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*----------------------------------------------------------
*   OPTIONS
*///--------------------------------------------------------

// The max value is also a replacement for "return 0 on error/select all."  Theoretical maximum is 128.
#define MAX_TASKS                 16
// Task's temporary memory.  MUST BE POWER OF TWO FOR MAXIMUM SPEED
#define TASK_DATA_LENGTH          16
// Maybe for sprite multiplexing in the future...
#define MAX_SPRITES               8
// For the AABB sweeping pool.
#define MAX_AABBS                 32
// For the formatted string.
#define MAX_FORMATTED_STRING_SIZE 1024
// For the menu generation.
#define MAX_MENU_OPTIONS          24



/*----------------------------------------------------------
*   DEFINES
*///--------------------------------------------------------

#define MENU_CHAR             0x4800U
#define PLAYFIELD_CHAR        0x5000U
#define SCREEN_SPRITE_START   0x03f8U

#define VIC_CHAR_TOP_LINE     51
#define VIC_CHAR_BOTTOM_LINE  250
// WARNING: Use VIC_CHAR_BOTTOM_LINE if you're trying to fill the entire screen with Playfield instead, or it will deadlock!
#define VIC_CHAR_END_FRAME_LINE 251

// Used by FillScreen to do everything, not just a playfield section.
#define ENTIRE_SCREEN         1000



/*----------------------------------------------------------
*   Typedefs
*///--------------------------------------------------------

/*
* WARNING; X IS HALF RES (STEPS IN 2 INSTEAD OF 1).  USE SPRITE_HALFRES_X TO SET.
* Used for passing around 8-bit AABB information.
* As it turns out, LLVM-MOS has a "sweet spot" for passing values 4 bytes wide.
* Even if it was passed as four separate parameters, it would still end up
* loaded into registers A, X, RC2 and RC3.
*/ 
typedef struct
{
    uint8_t x0;
    uint8_t x1;
    uint8_t y0;
    uint8_t y1;
} AABB;

//TODO: enforce enum parameters to stop missteps if you try using x when it's supposed to be color.

// The only keycodes we needed for Woodsman.  Add more if you need more.
typedef enum 
{
    C64_KEY_RIGHT_SHIFT = 0x34,
    C64_KEY_SPACE = 0x3C
} C64KeyCode;

// For diagonals, check multiple.
typedef enum 
{
    C64_JOY_NONE = 0x00,
    C64_JOY_UP = 0x01,
    C64_JOY_DOWN = 0x02,
    C64_JOY_LEFT = 0x04,
    C64_JOY_RIGHT = 0x08,
    C64_JOY_FIRE = 0x10
} C64StickCode;

// Cross compat with raylib.
typedef enum {
    C64_BLACK       = 0x00,
    C64_WHITE       = 0x01,
    C64_RED         = 0x02,
    C64_CYAN        = 0x03,
    C64_PURPLE      = 0x04,
    C64_GREEN       = 0x05,
    C64_BLUE        = 0x06,
    C64_YELLOW      = 0x07,
    C64_ORANGE      = 0x08,
    C64_BROWN       = 0x09,
    C64_LIGHTRED    = 0x0A,
    C64_GRAY1       = 0x0B,
    C64_GRAY2       = 0x0C,
    C64_LIGHTGREEN  = 0x0D,
    C64_LIGHTBLUE   = 0x0E,
    C64_GRAY3       = 0x0F,

    // Multicolor characters actually use the first 8 in the palette.
    C64_MCBLACK     = 0x08,
    C64_MCWHITE     = 0x09,
    C64_MCRED       = 0x0A,
    C64_MCCYAN      = 0x0B,
    C64_MCPURPLE    = 0x0C,
    C64_MCGREEN     = 0x0D,
    C64_MCBLUE      = 0x0E,
    C64_MCYELLOW    = 0x0F
} C64Color;

// Indices on the eightChars array for a 9 square image (the middle is always empty)
typedef enum {
    EIGHT_CHARS_TOP_LEFT     = 0,
    EIGHT_CHARS_TOP_RIGHT    = 1,
    EIGHT_CHARS_BOTTOM_LEFT  = 2,
    EIGHT_CHARS_BOTTOM_RIGHT = 3,
    EIGHT_CHARS_TOP          = 4,
    EIGHT_CHARS_BOTTOM       = 5,
    EIGHT_CHARS_LEFT         = 6,
    EIGHT_CHARS_RIGHT        = 7
} EightCharsIndex;

typedef bool TaskReadyFn(const uint8_t taskID, uint16_t* frameCounter);
typedef void TaskMethodFn(const uint8_t taskID, uint16_t* frameCounter);
typedef void TaskTransitionFn(const uint8_t taskID, uint16_t* frameCounter);

typedef TaskReadyFn* TaskReadyCallback;
typedef TaskMethodFn* TaskMethodCallback;
typedef TaskTransitionFn* TaskTransitionCallback;

// Make it known your intention is a fixed point value compatible with sprite positions in the VIC.
typedef int16_t Fraction196;



/*----------------------------------------------------------
*   Helper Macros
*///--------------------------------------------------------

// Specifically to help engineering memory out of the program file on compilation.  DO NOT ZERO INIT OR THIS WILL BE IGNORED.
#define SOA_POOL __attribute__((section(".soa_pools"), aligned(256)))

// Used by the menu system to denote that the direction selected will not change the selection.
#define MENU_OPTION_NOWHERE 255

/*
* Define variables that will be used by menus only.  Syntaxed so intention is clearly not for gameplay.  
* Allows preceding static and extern so you can link globals between translation units.
*/ 
#define DEFINE_MENU_LOCAL_PASS(name, type) type name##_ForMenus
/*
* Define the actual function to be wrapped in voids, so you can variate the values.
* Follow with your own {} for implementation or ; for prototypes.
* Allows preceding static.
*/     
#define DEFINE_MENU_FN(name, ...) \
    void name##_Actual(__VA_ARGS__)
#define CALL_MENU_FN(name, ...) \
    name##_Actual(__VA_ARGS__)
// Get or set the variable so it gets passed to your menu option bind.  Used only in scope.
#define MENU_LOCAL_PASS(name) name##_ForMenus
/*
* Creates a specific void(void) wrapper bound to custom values.
* Leave ... blank if void.
* Allows preceding static for header usage, or C files it shouldn't escape from.
* wrapperName is a new name so that you can create multiple fixed binds for the same function.
*/   
#define BIND_MENU_OPTION(wrapperName, name, ...) \
    void wrapperName(void) \
    { \
        name##_Actual(__VA_ARGS__); \
    }


// NOTE: Recently changed so you use GetTaskData instead of viewing an array directly.
// Easily spin up a callback without nasty syntax repetition.  Remember to make static for maximum speed.
#define TASK_READY_FN(name) bool name(const uint8_t taskID, uint16_t* frameCounter)
// Easily spin up a callback without nasty syntax repetition.  Remember to make static for maximum speed.
#define TASK_METHOD_FN(name) void name(const uint8_t taskID, uint16_t* frameCounter)
// Easily spin up a callback without nasty syntax repetition.  Remember to make static for maximum speed.
#define TASK_TRANSITION_FN(name) void name(const uint8_t taskID, uint16_t* frameCounter)

// Task data for frame comparison on WaitForFrames, not colliding with EndIfValue.
#define TASK_DATA_FRAMECOUNT_HI TASK_DATA_LENGTH - 1
// Task data for frame comparison on WaitForFrames, not colliding with EndIfValue.
#define TASK_DATA_FRAMECOUNT_LO TASK_DATA_LENGTH - 2
// Task data for what value it must be, for EndIfValue, not colliding with WaitForFrames.
#define TASK_DATA_VALUE_REQUIRED TASK_DATA_LENGTH - 3
// Task data for what value it currently is in EndIfValue, not colliding with WaitForFrames.  Task Methods should update this.
#define TASK_DATA_VALUE_CURRENT TASK_DATA_LENGTH - 4

// Used for defining AABBS with the correct coordinate formatting.  X steps in 2 not 1.
#define SPRITE_HALFRES_X(val) ((val) >> 1)

// Don't worry about messy C syntax, just build an AABB, consistently, in this order specified.
#define MAKE_AABB(newX0, newY0, newX1, newY1) (AABB){ .x0 = newX0, .y0 = newY0, .x1 = newX1, .y1 = newY1 }

#define FRAC196_SHIFT 6
#define FRAC196_MASK  0x3F

#define INT_TO_FRAC196(x)   ((Fraction196)((int16_t)(x) << FRAC196_SHIFT))
#define FRAC196_TO_INT(x)   ((int16_t)((x) >> FRAC196_SHIFT))
// Pretty much only used for feeding hardware registers.
#define FRAC196_TO_UINT(x) ((uint16_t)((uint16_t)(x) >> FRAC196_SHIFT))
// Exact 8-bit Y extraction: 2 left shifts + high byte read (instead of 6 right shifts)
#define FRAC196_TO_VIC_Y(x) ((uint8_t)(((uint16_t)(x) << 2) >> 8))
// Exact 9-bit X extraction: keeps bit 14 (the 9th X bit / $D010 MSB) intact
#define FRAC196_TO_VIC_X(x) ((uint16_t)(((uint16_t)(x) >> 6) & 0x1ffU))

/*
* Creates (name) (pointing to start of buffer) and _fmt_cursor (advancing write pointer)
* WARNING: Overwrites whatever string was previously formatted!
* Maximum string size 1024.
* Name is used to let the programmer extract to a variable name they can remember.
*/ 
#define NEW_FORMATTED_STRING(name) \
    { \
        char* _fmt_cursor = NewFormattedString(); \
        const char* name = _fmt_cursor;
// Append an 8 bit number as hex.
#define APPEND_FORMATTED_HEX8(val)  _fmt_cursor = AppendFormattedHex8(_fmt_cursor, val)
// Append an 8 bit number as dec.
#define APPEND_FORMATTED_DEC8(val)  _fmt_cursor = AppendFormattedDec8(_fmt_cursor, val)
// Append an 16 bit number as hex.
#define APPEND_FORMATTED_HEX16(val) _fmt_cursor = AppendFormattedHex16(_fmt_cursor, val)
// Append an 16 bit number as dec.
#define APPEND_FORMATTED_DEC16(val) _fmt_cursor = AppendFormattedDec16(_fmt_cursor, val)
// Append text.
#define APPEND_FORMATTED_TEXT(val) _fmt_cursor = AppendString(_fmt_cursor, val)
// The programmer would now be free to use name inside of DrawC64String etc...
#define END_FORMATTED_STRING \
    }

/*
* Helper that creates a task by using a scoped block.
* Makes it harder to forget to cache the ID around.
* This task system is rather easy to use.
* The difference to using a static lookup table would be negligible ~(200-800 cycles)
* You have _task_id available to you so your Callback generators (like WaitForFrames)
* can be given where the scratchpad is.
*/
#define NEW_TASK(ready_fn, method_fn, transition_fn) \
    { \
        const uint8_t _task_id = GetNextTaskSlot(); \
        PlaceTask(_task_id, ready_fn, method_fn, transition_fn); \
// The programmer can do whatever else needed to _task_id in here but they probably shouldn't.
#define END_NEW_TASK \
    }



/*----------------------------------------------------------
*   Global variables.
*///--------------------------------------------------------



/*----------------------------------------------------------
*   Shared API Functions
*///--------------------------------------------------------

// TODO: See how many bytes of RAM can be saved in tradeoff for cycles to spend by making bool flags instead of copied variants.

// Menus are static sized and don't support dynamic removal.  Disable them in their functions instead.

/*
* Set the current set of pointers for transitioning in and out of.
* Use the helper to wrap your functions in voids.
* Use Tasks to make tickers for flashing etc.
*
* entry - performed later if the option is switched to.
* selected - performed later if the menu updater detects a click.
* leave - performed later if the option is changed away from.
* up/down/left/right - indices of what to jump to on joystick tilt.  Use MENU_OPTION_NOWHERE to denote it doesn't take that direction.
*/ 
void AddMenuOption(void (*entry)(void), void (*selected)(void), void (*leave)(void), const uint8_t up, const uint8_t down, const uint8_t left, const uint8_t right);
// Reset the menu entry counter so you can generate a new one later.  Doesn't zero the old memory.
void CleanMenu(void);
// Manually change to a menu choice, usually for initialization.   Must do on the same frame.
void SetMenuOption(const uint8_t index);
// Cause all menu options to fire leave so graphics can be updated.
void RefreshMenu(void);
// Forcibly ignore input for a moment.
void SetMenuInputActive(const bool active);

/*
* Since it's very unoptimal for us to constantly check the status of things,
* instead we'll have the programmer roll their own collision system loop.
* The best way to do the AABB creation is with the GetSpriteRegsiterXLowRes and GetSpriteRegisterY
* Because that results in an easy 8-bit AABB build, which is light on maths cycles on the 6502.
*/ 

// Sweep the pool only once for an AABB you pass in, using the list chunk bounds provided.  Returns true if at least one thing found.
bool CheckAABBToPool(const uint8_t sweepingIndex, const uint8_t firstIndex, const uint8_t lastIndex);
// Get the amount of hits in the last AABB sweep.
// TODO: on simple fetches like these, try putting "extern" of what they're looking at in the header and then defining them static inline in here.
uint8_t GetAABBHitCount(void);
// Get who the AABB that was hit belongs to (as an ID in the Pool).
uint8_t GetAABBIndexFromHit(const uint8_t hitIndex);
// Add a new AABB to the sweeping pool.
uint8_t AddAABBToPool(const AABB poolValue);
// Set the AABB in the pool to a new position.  Avoids messing with stack length.
// TODO: Now that I know about the register order thing let's check if anything else needs structs or byte ordering.
void UpdateAABBInPool(const AABB poolValue, const uint8_t index);
/*
* Remove an AABB from the pool using pop-and-swap.  
* Returns false if there are no more aabbs in the pool.
* You can use GetAABBPoolCount to get the "old index" since it's minus one anyway.
*/ 
bool RemoveAABBFromPool(const uint8_t index);
// Reset the stack pointer to 0.  Leaves garbage behind.  Same approach as the task pool to reduce reset times.
void CleanAABBPool(void);
// Get how many AABBs are currently in the pool.
uint8_t GetAABBPoolCount(void);

// REQUIRED FOR FORMATTED STRING APPENDING.  WARNING: ERASES OLD STRING.
char* NewFormattedString(void);

/*
* Append in a chain such as:
* char* p = NewFormattedString();
* p = AppendStr(p, "SLOT ");
* p = AppendFormattedDec8(p, slot);
* p = AppendStr(p, " PTR:$");
* p = AppendFormattedHex8(p, pointer);
* This makes it explicit instead of having to strcat.
*/ 
char* AppendFormattedHex8(char* buf, const uint8_t val);
/*
* Append in a chain such as:
* char line[32];
* char* p = line;
* p = AppendStr(p, "SLOT ");
* p = AppendFormattedDec8(p, slot);
* p = AppendStr(p, " PTR:$");
* p = AppendFormattedHex8(p, pointer);
* This makes it explicit instead of having to strcat.
*/ 
char* AppendFormattedDec8(char* buf, const uint8_t val);
/*
* Append in a chain such as:
* char line[32];
* char* p = line;
* p = AppendStr(p, "SLOT ");
* p = AppendFormattedDec8(p, slot);
* p = AppendStr(p, " PTR:$");
* p = AppendFormattedHex8(p, pointer);
* This makes it explicit instead of having to strcat.
*/ 
char* AppendFormattedHex16(char* buf, const uint16_t val);
/*
* Append in a chain such as:
* char line[32];
* char* p = line;
* p = AppendStr(p, "SLOT ");
* p = AppendFormattedDec8(p, slot);
* p = AppendStr(p, " PTR:$");
* p = AppendFormattedHex8(p, pointer);
* This makes it explicit instead of having to strcat.
*/ 
char* AppendFormattedDec16(char* buf, const uint16_t val);
/*
* Append in a chain such as:
* char line[32];
* char* p = line;
* p = AppendStr(p, "SLOT ");
* p = AppendFormattedDec8(p, slot);
* p = AppendStr(p, " PTR:$");
* p = AppendFormattedHex8(p, pointer);
* This makes it explicit instead of having to strcat.
*/ 
char* AppendString(char* dst, const char* src);


/* 
* Build a Fraction196 from whole pixels and a 6-bit fraction (0..63).
* Positive: whole + frac/64. Negative: -(abs_whole + frac/64) via two's complement. 
*/
Fraction196 CreateFraction196(const int16_t whole, const uint8_t frac);

// NOTE: The API has massively changed here.  It is no longer permitted to set the registers directly, use the built in API instead.
// It's designed this way so you don't have to worry about accessing the Struct of Arrays yourself, which is an unusual pattern for newer C devs.

// Get sprite velocity in Fraction196.  Useful for acceleration or deceleration.
Fraction196 GetSpriteVelocityX(const uint8_t slot);
// Get sprite velocity in Fraction196.  Useful for acceleration or deceleration.
Fraction196 GetSpriteVelocityY(const uint8_t slot);
// Get sprite position in Fraction196.  Useful for velocity changes.
Fraction196 GetSpritePositionX(const uint8_t slot);
// Get sprite position in Fraction196.  Useful for velocity changes.
Fraction196 GetSpritePositionY(const uint8_t slot);
// Gets a sprite colour, useful for detecting rarity.
uint8_t GetSpriteColor(const uint8_t slot);
// Gets a sprite pointer, useful for detecting attack state.
uint8_t GetSpritePointer(const uint8_t slot);
// Move a sprite smoothly using Fraction196.  Split between X and Y for optimization and convenience.
void SetSpriteVelocityX(const uint8_t slot, const Fraction196 xSpeed);
// Move a sprite smoothly using Fraction196.  Split between X and Y for optimization and convenience.
void SetSpriteVelocityY(const uint8_t slot, const Fraction196 ySpeed);
// Set a sprite's position.  Split between X and Y for optimization and convenience.
void SetSpritePositionX(const uint8_t slot, const Fraction196 x);
// Set a sprite's position.  Split between X and Y for optimization and convenience.
void SetSpritePositionY(const uint8_t slot, const Fraction196 y);
// Set the sprite visual on a sprite.
void SetSpritePointer(const uint8_t slot, const uint8_t pointer);
// Set the colour on a sprite. 
void SetSpriteColor(const uint8_t slot, const uint8_t color);

/*
* Get the next available task ID.  Useful for calling the template ready and transition functions.  
* Returns MAX_TASKS if out of slots.
* WARNING: Cache this, do not call multiple times!
* You also should not use it to update actors.  Let the task callbacks do that; they get their own copy of the current taskID.
*/ 
uint8_t GetNextTaskSlot(void);
/*
* Queue a task into the Task Pool system to a specific slot.
*
* For each function pointer you get:
* uint16_t will be the timer of the task.
* uint8_t* is a small amount of memory that persists between ready checks.
* uint8_t is the current ID of the task, useful for self destructing.  NOTE: the ID changes as tasks get removed.
*
* And the function pointers themselves:
* Ready - returns true if it's time to execute Method.  
* Method - returns void when completed.  Placed this way so the exits are clearly intentional.
* Transition - Executes after Method returns.  Used to trigger either a self destruct, chained task, or keeping it alive to reset.
*
* You can either pass GetNextTaskSlot() into taskID, or an explicit taskID to replace a task.  Great for state swapping.
* WARNING: DO NOT USE IN ANY NMI/IRQ
*
* NOTE: Tasks are guaranteed not to tick until the next frame after they're spawned.  So tasks spawning tasks never causes immediate tick.
*/
void PlaceTask(const uint8_t taskID, TaskReadyCallback ready, TaskMethodCallback method, TaskTransitionCallback transition);
/*
* Forget about the current task and shrink the pool.  Useful on self destructs for transitions (such as for one-and-done tasks).
* If you pass MAX_TASKS into TaskID, it will completely empty the pool instead.
* WARNING: DO NOT USE IN ANY NMI/IRQ
*/ 
void DestroyTask(const uint8_t taskID);

/*
* Optional.  Store some data inside of the task to pass it like parameters without messy templating. 
* WARNING: Index must be lower than TASK_DATA_LENGTH.
* Especially useful for passing things like Sprite ID to a task so it knows what to check outside of its scope.
*/ 
void SetTaskData(const uint8_t taskID, const uint8_t value, const uint8_t index);
/*
* Optional.  Get some data inside of the task to pass it like parameters without messy templating. 
* WARNING: Index must be lower than TASK_DATA_LENGTH.
* Especially useful for passing things like Sprite ID to a task so it knows what to check outside of its scope.
*/ 
uint8_t GetTaskData(const uint8_t taskID, const uint8_t index);

/*
 * Draw a string using maximum coordinate constraints.
 * WARNING: THE TEXT MUST BE UTF-8, NOT PETSCII.  NEEDS NULL TERMINATION.  
 * If you're drawing an image instead of text, use FF as an empty spot instead of 00.
 * Your char rom must be UTF-8 aligned!
 * COST: Somewhere around 400 cycles of overhead, with 50 cycles per character it needs to draw.
 */
void DrawC64String(const char* string, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Draw a box of a single colour.  Useful for updating the flashing colour of an existing String on screen.  Similar cycle cost to String.
void DrawC64ColorBox(const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
/*
 * Draw a char image using maximum coordinate constraints.
 * This one lets you define a string of colours as well, very useful for taking in C array exports from C64Studio .mapprojects
 * This can also be used to make your strings rainbow.
 * Your char rom must be UTF-8 aligned!
 * COST: around 500 cycles overhead, around 80 cycles per character.
 */
void DrawCharImage(const uint8_t* chars, const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// A variant of DrawCharImage that only does one colour.
void DrawCharImageOneColor(const uint8_t* chars, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
/*
 * Draw an image's colours only using maximum coordinate constraints.
 * Very useful for taking in C array exports from C64Studio .mapprojects
 * Used for flashing an existing image's colours, such as if a tile takes damage.
 * COST: Similar to String.
 */
void DrawC64ColorImage(const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Push an entire image area to swap.  Very useful for growing tiles.  Costs twice as much as DrawCharImage.
void PushCharImageToSwap(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Pop an entire image from swap.  Very useful for restoring the background an image got placed on.  Costs twice as much as DrawCharImage.
void RestoreCharImage(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);

// Draw a nine square using only 8 characters.
void Draw9Square(const uint8_t* eightChars, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Only draw in the nine square zone of a rectangle.  Avoids wasting time skipping the middle.
void Draw9SquareColor(const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);



/*----------------------------------------------------------
*   Wrapper API Functions
*///--------------------------------------------------------


// Play SID music.  DOES NOT SUPPORT HEADERS, PLEASE EXPORT AS PRG.
void PlaySong(const uint16_t addr);
// Stop music and SFX during loading.
void StopSID(void);

// Sets specifically the VIC Sprite Enable register, which only supports up to 8 slots.  That includes Raylib's emulated sprites.
void SetSpritesEnabled(const uint8_t enableMask);
// Used to restore the state after a load or save, or checking during sprite updates.
uint8_t GetSpritesEnabled(void);
/*
* Resolution halved for the purpose of collision detection coordinates.  Build an AABB off of this.
* Perfectly fine for multicolor sprites since they're two wide anyway.
*/
uint8_t GetSpriteRegisterXHalfRes(const uint8_t slot);
// Remains full resolution so the bottom of the actor is pixel perfect.
uint8_t GetSpriteRegisterY(const uint8_t slot);

// Turn on and off visible viewport
void SetVICCharsEnabled(bool on);

// NOTE: Because Raylib has no interrupt callbacks during file loading (no async), we don't support IRQ loading screens.

/*
* Load a crunched file straight into C64 memory.  ONLY ASSETS.
* The Raylib side of the wrapper will ASSUME ADDRESS BETWEEN $4000 AND $AFFF (VIC AND SID MEMORY)
* WARNING: SPRITES MUST BE DISABLED!
* This is stitched into one instead of separating music and graphics
* because without it, it's impossible to pack bin assets that have both.
*/
void LoadAsset(uint8_t hexcodeFilename, const uint16_t addr);

/*
* Load a SAVE FILE straight into C64 memory. 
* WARNING: SPRITES MUST BE DISABLED!
* YOU HAVE FILENAMES $f8 TO $ff AVAILABLE.
*/  
void LoadSlot(const uint8_t slot);
/*
* Save a SAVE FILE straight from C64 memory.  
* WARNING: on C64, Covert Bitops Loader requires the file already exist at the same size! 
* WARNING: SPRITES MUST BE DISABLED!
* YOU HAVE FILENAMES $f8 TO $ff AVAILABLE
*/
void SaveSlot(const uint8_t slot);
// Put a struct or array into the save area.  Starts at 0, up to 511.
void WriteSaveMemory(uint8_t* dataIn, const size_t length, const uint16_t startIndex);
// Get a struct or array from the save area.  Starts at 0, up to 511
void ReadSaveMemory(uint8_t* dataOut, const size_t length, const uint16_t startIndex);

/*
* Sets where on the screen it will change between char roms.  
* On C64 this is IRQ, on Raylib this forces the raster emulator to understand where to draw the next rectangle. 
* If you do line 251, it will stop swaps altogether and just playfield,
* Where as if you do line 0, only the menu will be visible.
*/ 
void SetScreenSplit(const uint8_t line);

// Simple.  Lets you regain one extra colour versus the seasonal ground.  Kept separate so it swaps on the raster IRQ.
void SetMenuMulticolors(const uint8_t backgroundColor, const uint8_t multiColor1, const uint8_t multiColor2);
// Simple.  Combined with background because most of the time, you're going to update all of them to change day/night cycles or seasons.
void SetPlayfieldMulticolors(const uint8_t backgroundColor, const uint8_t multiColor1, const uint8_t multiColor2);
// Simple.  Since sprites are only used on the playfield, no use changing their shared colours around.
void SetSpriteMulticolors(const uint8_t multiColor1, const uint8_t multiColor2);
// Simple.  Useful for flashes.  For rendering only.
void SetBorderColor(const uint8_t borderColor);


// Set a character on the FRONT BUFFER.
void SetChar(const uint8_t newChar, const uint8_t x, const uint8_t y);
// Set just the colour.  Separated so that damage flashes are optimized.  Inlines very nicely beside SetChar though.
void SetColor(const uint8_t color, const uint8_t x, const uint8_t y);

/*
* Push a character at that coordinate to the SWAP BUFFER,
* such as to display an image on top of background to be restored later.
* For safety, this also pushes the index at COLOR_RAM into COLOR_BACK (at $b000)
* You're allowed to do this explicitly so that objects that resize etc.
* But, don't push their previous sizes to the back.  Restore the previous first.
*/ 
void PushCharToSwap(const uint8_t x, const uint8_t y);
/*
* Restore a character at that coordinate from SWAP to FRONT BUFFER,
* such as to recover the background that an image drew on top of.
* For safety, this also pushes the index at COLOR_RAM into COLOR_BACK (at $b000)
*/ 
void RestoreChar(const uint8_t x, const uint8_t y);

// Get a character on the FRONT BUFFER.  Useful for collision detection.
uint8_t GetChar(const uint8_t x, const uint8_t y);
// Get a color on the COLOR RAM.  Useful for rarity detection (shiny metals etc).  Named C64 to avoid Raylib name.
uint8_t GetC64Color(const uint8_t x, const uint8_t y);

// Mostly used internally, but helpful to clear everything in the playfield as quick as possible.  Use ENTIRE_SCREEN to do the entire screen.
void FillScreen(const char ch, const uint8_t color, const uint16_t untilPosition);

// Get current pressed key.
bool GetC64KeyDown(const C64KeyCode keyCode);
// Get current held joystick direction.
bool GetStickDown(const C64StickCode stickCode);

// Uses Fast 16-bit Galois LFSR or Raylib's GetRandomInRange to return an 8-bit value.
uint8_t GetRandom8Bit(void);

// Set the exit flag manually.
void RequestC64Exit(void);

/*
* REQUIRED IN MAIN_C, happens just after the VIC is completely setup.  Load your character rom and main menu now.
* NOTE: VIC character screen will be turned off during this, and it arrives here with sprites off too.  
* You don't have to enable either of them during this step.  It's recommended not to or you could see asset flashing.
* When the callback returns, VIC character screen and sprites will be turned back on.
*/
void OnGameStart(void);
// REQUIRED IN MAIN_C, happens just after the while loop finally exits.  Useful for final file saves.
void OnGameCleanup(void);

// REQUIRED IN ONGAMESTART.  Switch the current scene callbacks, by first cleaning up the old one.
void SwitchScene(void (*start)(void), void (*update)(void), void (*postRender)(void), void (*cleanup)(void));



/*----------------------------------------------------------
*   Built-in Callbacks Builders.
*///--------------------------------------------------------

// Blink a menu 9 square a specific color.
DEFINE_MENU_FN(Flash9SquareColorAndWait, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t framesEach, const uint8_t flashCount, const uint8_t defaultColor);
// Blink a menu box a specific color.
DEFINE_MENU_FN(FlashBoxColorAndWait, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t framesEach, const uint8_t flashCount, const uint8_t defaultColor);

// NOTE: Bind these with your specified parameters.

// Set a string's colour for your menu option.
DEFINE_MENU_FN(SetStringOptionColor, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color);
// Set a nine square's colour for your menu option.
DEFINE_MENU_FN(Set9SquareOptionColor, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color);
// Set a string for your menu option.
DEFINE_MENU_FN(DrawStringOption, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color, const char* chars);
// Set a nine square for your menu option.
DEFINE_MENU_FN(Draw9SquareOption, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color, const char* chars);

// NOTE: These are builders, not the FN's themselves.  Those get wrapped.

// Common ready.  Pass into ready of QueueTask().
TaskReadyCallback WaitForFrames(const uint8_t taskID, const uint16_t frames);

// Common transition.  Pass into transition of QueueTask().
TaskTransitionCallback NeverEndSelf(void);
// Common transition.  Pass into transition of QueueTask().
TaskTransitionCallback AlwaysEndSelf(void);
// Common transition.  Pass into transition of QueueTask().  Leaves if data[TASK_DATA_LENGTH - 3] is equal to value stored at data[TASK_DATA_LENGTH - 4].
TaskTransitionCallback EndIfValue(const uint8_t taskID, const uint8_t value);
// Common transition.  Pass into transition of QueueTask().  Unpauses menu input if data[TASK_DATA_LENGTH - 3] is equal to value stored at data[TASK_DATA_LENGTH - 4].
TaskTransitionCallback UnpauseMenuIfValue(const uint8_t taskID, const uint8_t value);

// Common wait task after selection on a menu
TaskMethodCallback ReenableMenu(void);
// Common wait task after selection on a menu. 
TaskMethodCallback Flash9SquareColor(const uint8_t taskID, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t defaultColor);
// Common wait task after selection on a menu. 
TaskMethodCallback FlashBoxColor(const uint8_t taskID, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t defaultColor);


#endif // FRAMEWORK_H