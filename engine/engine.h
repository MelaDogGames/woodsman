#ifndef FRAMEWORK_H
#define FRAMEWORK_H

/*
* Used for wrapping general hardware interaction between platforms.
* It's more like a massive Framework than it is a true Wrapper, but it does Wrap quite a lot too.
*/

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define MENU_CHAR             0x4800U
#define PLAYFIELD_CHAR        0x5000U
#define SCREEN_SPRITE_START   0x03f8U
#define VIC_CHAR_TOP_LINE     51
#define VIC_CHAR_BOTTOM_LINE  250
// WARNING: Use VIC_CHAR_BOTTOM_LINE if you're trying to fill the entire screen with Playfield instead, or it will deadlock!
#define VIC_CHAR_END_FRAME_LINE 251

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

// Indicates that the max value is actually a trigger to search for the next available task slot instead of a specific one.
// NOTE: This will also set max tasks.
#define NEXT_AVAILABLE_TASK   32
// How much data is in a task's temporary memory.
#define TASK_DATA_LENGTH      4

// The only keycodes we needed for Woodsman.  Add more if you need more.
typedef enum {
    C64_KEY_RIGHT_SHIFT = 0x34,
    C64_KEY_SPACE = 0x3C
} C64KeyCode;

// For diagonals, check multiple.
typedef enum {
    C64_JOY_NONE = 0x00,
    C64_JOY_UP = 0x01,
    C64_JOY_DOWN = 0x02,
    C64_JOY_LEFT = 0x04,
    C64_JOY_RIGHT = 0x08,
    C64_JOY_FIRE = 0x10
} C64StickCode;

typedef bool TaskReadyFn(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter);
typedef void TaskMethodFn(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter);
typedef void TaskTransitionFn(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter);

// Easily spin up a callback without nasty syntax repetition.
#define TASK_READY_FN(name) bool name(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter)
// Easily spin up a callback without nasty syntax repetition.
#define TASK_METHOD_FN(name) void name(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter)
// Easily spin up a callback without nasty syntax repetition.
#define TASK_TRANSITION_FN(name) void name(uint8_t* data, const uint8_t taskID, uint16_t* frameCounter)

typedef TaskReadyFn* TaskReadyCallback;
typedef TaskMethodFn* TaskMethodCallback;
typedef TaskTransitionFn* TaskTransitionCallback;

// NOTE: Because Raylib has no interrupt callbacks during file loading (no async), we don't support IRQ loading screens.

// Play SID music.  DOES NOT SUPPORT HEADERS, PLEASE EXPORT AS PRG.
void PlaySong(const uint16_t addr);
// Stop music and SFX during loading.
void StopSID(void);

/*
* Get the next available task ID.  Useful for calling the template ready and transition functions.  
* Returns NEXT_AVAILABLE_TASK if out of slots.
* WARNING: Cache this, do not call multiple times!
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
void PlaceTask(uint8_t taskID, TaskReadyCallback ready, TaskMethodCallback method, TaskTransitionCallback transition);
/*
* Forget about the current task and shrink the pool.  Useful on self destructs for transitions (such as for one-and-done tasks).
* If you pass NEXT_AVAILABLE_TASK into TaskID, it will completely empty the pool instead.
* WARNING: DO NOT USE IN ANY NMI/IRQ
*/ 
void DestroyTask(const uint8_t taskID);
// Optional.  Store some data inside of the task to pass it like parameters without messy templating.
void InitializeTaskData(const uint8_t taskID, const uint8_t (*data)[TASK_DATA_LENGTH]);

// Turn on and off visible viewport
void SetVICCharsEnabled(bool on);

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

/* 
* Write directly to sprite registers, automatically splitting 9-bit coordinates etc.  
* Needed as wrapped just in case we multiplex with Raylib for accurate artifacting.
* All sprites are on by default.  If you want sprites off, either Poke, or point to an empty slot.
* You can manually control when sprites incur changes with this.  Saving performance the less updates you do.
* Slot starts at 0.  There is no point in splitting off updates between x and y, 
* because it would waste time to check if there's a difference between them.  Same with colour.
*/
void UpdateSprite(const uint8_t slot, const uint8_t pointer, const uint16_t x, const uint8_t y, const uint8_t color);
// Sets specifically the VIC Sprite Enable register, which only supports up to 8 slots.  That includes Raylib's emulated sprites.
void SetSpritesEnabled(const uint8_t enableMask);
// Used to restore the state after a load or save.
uint8_t GetSpritesEnabled(void);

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

// Mostly used internally, but helpful to clear everything as quick as possible.
void FillScreen(const char ch, const uint8_t color);

/*
 * Draw a string using maximum coordinate constraints.
 * You can use the size constraints to draw an image as well, but this does all one colour instead of a colour array.
 * WARNING: THE TEXT MUST BE UTF-8, NOT PETSCII.  NEEDS NULL TERMINATION.  
 * Your char rom must be UTF-8 aligned!
 */
void DrawC64String(const char* string, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Draw a box of a single colour.  Useful for updating the flashing colour of an existing String on screen.
void DrawC64ColorBox(const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
/*
 * Draw a char image using maximum coordinate constraints.
 * This one lets you define a string of colours as well, very useful for taking in C array exports from C64Studio .mapprojects
 * WARNING: THE TEXT MUST BE UTF-8, NOT PETSCII.  NEEDS NULL TERMINATION.  
 * Your char rom must be UTF-8 aligned!
 */
void DrawCharImage(const uint8_t* chars, const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
/*
 * Draw an image's colours only using maximum coordinate constraints.
 * Very useful for taking in C array exports from C64Studio .mapprojects
 * Used for flashing an existing image's colours, such as if a tile takes damage.
 */
void DrawC64ColorImage(const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Push an entire image area to swap.  Very useful for growing tiles.
void PushCharImageToSwap(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);
// Pop an entire image from swap.  Very useful for restoring the background an image got placed on.
void RestoreCharImage(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen);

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
void OnStart(void);
/* 
* REQUIRED IN MAIN_C, happens just after the Task Pool finishes ticking for this frame.
* Now is an opportune time to spawn more Tasks based on the game's state.
* NOTE: The same joystick input status will be carried over from OnUpdate.
*/
void OnUpdate(void);
/* 
* REQUIRED IN MAIN_C, happens just after line 251 IRQ on the VIC, or after Raylib finished drawing everything.
* Useful for immediately changing sprites from the previous update etc, since you don't usually want to do that mid frame.
* NOTE: Inputs for the joystick will have been polled before this.
* WARNING: This will NOT FIRE WHILST LOADING/SAVING files!
*/
void OnPostRender(void);
// REQUIRED IN MAIN_C, happens just after the while loop finally exits.  Useful for final file saves.
void OnCleanup(void);

// Common ready.  Pass into ready of QueueTask().
TaskReadyCallback WaitForFrames(const uint8_t taskID, const uint16_t frames);

// Common transition.  Pass into transition of QueueTask().
TaskTransitionCallback NeverEndSelf(void);
// Common transition.  Pass into transition of QueueTask().
TaskTransitionCallback AlwaysEndSelf(void);


#endif // FRAMEWORK_H