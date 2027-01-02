#include "engine.h"

#include <string.h>

/*
* Anything that both platforms can implement one-for-one goes in here.
*/

/*----------------------------------------------------------
*   EXTERNAL FUNCTIONS
*///--------------------------------------------------------

extern void OnPlatformStart(void);
extern void OnPlatformDraw(void);
extern void OnPlatformClose(void);
extern bool ShouldGameClose(void);

/* 
* Write directly to sprite registers, automatically splitting 9-bit coordinates etc.  
* Needed as wrapped just in case we multiplex with Raylib for accurate artifacting.
* All sprites are on by default.  If you want sprites off, either Poke, or point to an empty slot.
* You can manually control when sprites incur changes with this.  Saving performance the less updates you do.
* Slot starts at 0.  There is no point in splitting off updates between x and y, 
* because it would waste time to check if there's a difference between them.  Same with colour.
* Lo and Hi were split up so the x write doesn't shift more times than needed.
*/
extern void UpdateSpriteRegistersLo(const uint8_t slot, const uint8_t pointer, const uint16_t x, const uint8_t y, const uint8_t color);
extern void UpdateSpriteRegistersHi(const uint8_t xHi);
extern uint8_t GetSpriteRegistersHi(void);

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

// Believe it or not LLVM-MOS actually optimizes this down plenty.  This would not be optimal in other compilers.
// size of each entry is 10 on 6502.
typedef struct
{
    TaskReadyCallback onReady[MAX_TASKS];
    TaskMethodCallback onMethod[MAX_TASKS];
    TaskTransitionCallback onTransition[MAX_TASKS];
    uint16_t frameCounter[MAX_TASKS];
    bool destroyDeferred[MAX_TASKS];
    // Struct of Arrays would also mean we layout the data first, then the copies.
    uint8_t data[TASK_DATA_LENGTH][MAX_TASKS];
} TaskPool;

// size of each entry is 10 on 6502.
typedef struct
{
    Fraction196 x[MAX_SPRITES];
    Fraction196 y[MAX_SPRITES];
    Fraction196 xSpeed[MAX_SPRITES];
    Fraction196 ySpeed[MAX_SPRITES];
    uint8_t pointer[MAX_SPRITES];
    uint8_t color[MAX_SPRITES];
} SmoothSprites;

// Gets torn apart into Struct of Arrays format for 6502 speed.
// size of each entry is 4 on 6502.
typedef struct
{
    uint8_t x0[MAX_AABBS];
    uint8_t x1[MAX_AABBS];
    uint8_t y0[MAX_AABBS];
    uint8_t y1[MAX_AABBS];
} AABBSweepingPool;

typedef struct
{
    void (*onEntry[MAX_MENU_OPTIONS])();
    void (*onSelected[MAX_MENU_OPTIONS])();
    void (*onLeave[MAX_MENU_OPTIONS])();
    uint8_t up[MAX_MENU_OPTIONS];
    uint8_t down[MAX_MENU_OPTIONS];
    uint8_t left[MAX_MENU_OPTIONS];
    uint8_t right[MAX_MENU_OPTIONS];
} MenuOptions;



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

SOA_POOL static SmoothSprites smoothSprites;
SOA_POOL static TaskPool taskPool;
SOA_POOL static AABBSweepingPool aabbSweepingPool;
SOA_POOL static MenuOptions menuOptions;
SOA_POOL static uint8_t aabbHitPool[MAX_AABBS];
SOA_POOL static char formattedStringBuffer[MAX_FORMATTED_STRING_SIZE];

static volatile uint8_t taskCount = 0;
static volatile bool isUpdating = false;
static volatile bool hasPendingDeletes = false;
static volatile bool hasBegunFirstScene = false;
static volatile bool clearAllDeferred = false;

static void (*onSceneUpdate)() = NULL;
static void (*onScenePostRender)() = NULL;
static void (*onSceneCleanup)() = NULL;

static volatile uint8_t aabbCount = 0;
static volatile uint8_t aabbHitCount = 0;

static volatile uint8_t menuOptionCount = 0;
static volatile uint8_t currentMenuOption = 0;
static volatile bool menuMoved = false;
static volatile bool menuActive = true;



/*----------------------------------------------------------
*   GLOBAL VARIABLES
*///--------------------------------------------------------



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

static void CompactTask(const uint8_t taskID)
{
    const uint8_t topTaskID = --taskCount;

    // Task array is empty.
    if (topTaskID == taskID)
    {
        return;
    }

    taskPool.onReady[taskID] = taskPool.onReady[topTaskID];
    taskPool.onMethod[taskID] = taskPool.onMethod[topTaskID];
    taskPool.onTransition[taskID] = taskPool.onTransition[topTaskID];
    taskPool.frameCounter[taskID] = taskPool.frameCounter[topTaskID];
    taskPool.destroyDeferred[taskID] = taskPool.destroyDeferred[topTaskID];

    for (uint8_t i = 0; i < TASK_DATA_LENGTH; i++)
    {
        taskPool.data[i][taskID] = taskPool.data[i][topTaskID];
    }
}

static void UpdateTasks(void)
{
    isUpdating = true;

    // Because cleanups are deferred the task array will never shrink on a frame.
    // Thus we know for certain tasks that spawn new tasks (without swapping) will *always* place them
    // on an index outside of the old size.  So let's make sure we loop the old size, not the current.
    const uint8_t initialTaskCount = taskCount;

    for (uint8_t currentTask = 0; currentTask < initialTaskCount; currentTask++)
    {
        // Skip tasks that were killed earlier in this same frame.
        if (taskPool.destroyDeferred[currentTask])
        {
            continue;
        }

        // Thanks to initialTaskCount, we can do this without having to check if it's fresh first.
        taskPool.frameCounter[currentTask]++;
        uint16_t* frameCounter = &(taskPool.frameCounter[currentTask]);

        if (taskPool.onReady[currentTask](currentTask, frameCounter))
        {
            taskPool.onMethod[currentTask](currentTask, frameCounter);

            // Guard in case onMethod destroyed this task before onTransition ran.
            if (!taskPool.destroyDeferred[currentTask] && (taskCount > 0))
            {
                taskPool.onTransition[currentTask](currentTask, frameCounter);
            }
        }
    }

    isUpdating = false;

    // Sweep and swap-and-pop any tasks destroyed during the frame.
    if (hasPendingDeletes)
    {
        hasPendingDeletes = false;

        uint8_t i = 0;
        while (i < taskCount)
        {
            if (taskPool.destroyDeferred[i])
            {
                // Do not increment i; check the newly swapped-in task next.
                CompactTask(i);
            }
            else
            {
                i++;
            }
        }
    }
}

// Fused the sprite position changes and the VIC register updating to reduce cycles spent
static void UpdateSprites(void)
{
    uint8_t enabled = GetSpritesEnabled();
    if (!enabled) return;

    // Build hi_x from bit 0..7 using carry rotation, or keep existing bits for disabled sprites
    uint8_t old_hi = GetSpriteRegistersHi();
    uint8_t new_hi = 0;

    for (uint8_t i = 0; i < 8; i++)
    {
        new_hi >>= 1;
        if (enabled & 1)
        {
            Fraction196 sx = smoothSprites.x[i] + smoothSprites.xSpeed[i];
            Fraction196 sy = smoothSprites.y[i] + smoothSprites.ySpeed[i];
            smoothSprites.x[i] = sx;
            smoothSprites.y[i] = sy;

            uint16_t x = FRAC196_TO_VIC_X(sx);
            uint8_t  y = FRAC196_TO_VIC_Y(sy);

            if (x & 0x0100U)
                new_hi |= 0x80;

            UpdateSpriteRegistersLo(i, smoothSprites.pointer[i], (uint8_t)x, y, smoothSprites.color[i]);
        }
        else if (old_hi & 1)
        {
            new_hi |= 0x80;
        }
        enabled >>= 1;
        old_hi >>= 1;
    }

    UpdateSpriteRegistersHi(new_hi);
}

// Update menu now before the bottom of the screen shows up (let ai tick during screen fill).
static void UpdateMenu(void)
{
    if ((menuOptionCount == 0) || (!menuActive))
    {
        // Prevent segmentation fault.
        return;
    }

    // If the stick is still pressed on something?
    if (menuMoved)
    {
        if (!GetStickDown(C64_JOY_NONE))
        {
            // Don't allow another input until the stick is returned to zero.
            return;
        }
    }

    menuMoved = false;

    // Used for a cancel check return later.
    uint8_t nextMenuOption = MENU_OPTION_NOWHERE;
    // Then transition choices.
    if (GetStickDown(C64_JOY_UP))
    {
        nextMenuOption = menuOptions.up[currentMenuOption];
    }
    else if (GetStickDown(C64_JOY_DOWN))
    {
        nextMenuOption = menuOptions.down[currentMenuOption];
    }
    else if (GetStickDown(C64_JOY_LEFT))
    {
        nextMenuOption = menuOptions.left[currentMenuOption];
    }
    else if (GetStickDown(C64_JOY_RIGHT))
    {
        nextMenuOption = menuOptions.right[currentMenuOption];
    }

    // Doubles as a check if nothing was pressed.
    if (nextMenuOption != MENU_OPTION_NOWHERE)
    {
        menuMoved = true;
        menuOptions.onLeave[currentMenuOption]();
        currentMenuOption = nextMenuOption;
        menuOptions.onEntry[nextMenuOption]();
    }
    else if (GetStickDown(C64_JOY_FIRE))
    {
        menuMoved = true;
        // Do not allow switching at the same time as using fire.
        menuOptions.onSelected[currentMenuOption]();
    }
}



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR ENGINE
*///--------------------------------------------------------

int main(void)
{
    // Linked with extern depending on platform
    OnPlatformStart();

    // CALLBACK
    OnGameStart();

    // A good programmer has the first scene loaded in OnGameStart.
    // Linked with extern depending on the platform
    while (!ShouldGameClose())
    {
        // We always want new tasks to start next frame, not immediately.
        UpdateTasks();

        if (clearAllDeferred)
        {
            DestroyTask(MAX_TASKS);
        }

        // CALLBACK.  At this point, the sprite hardware registers are ready to build new AABB updates.  Or if you did them in post render, time to test them.
        onSceneUpdate();

        // Linked with extern depending on the platform
        OnPlatformDraw();

        // Sprite velocity changes have finished.  Update them now before the screen starts drawing.
        UpdateSprites();
        UpdateMenu();

        // CALLBACK.  Great time to render new characters before the next frame starts.  Spawn new AABBs even.
        onScenePostRender();
    }

    // Immediately cleanup.
    onSceneCleanup();

    // CALLBACK
    OnGameCleanup();

    // Linked with extern depending on the platform
    OnPlatformClose();

    // NOTE: C64 does not reach here, instead it jumps to loader.s LoaderReset
    return 0;
}

void AddMenuOption(void (*entry)(void), void (*selected)(void), void (*leave)(void), const uint8_t up, const uint8_t down, const uint8_t left, const uint8_t right)
{
    menuOptions.onEntry[menuOptionCount] = entry;
    menuOptions.onSelected[menuOptionCount] = selected;
    menuOptions.onLeave[menuOptionCount] = leave;
    menuOptions.up[menuOptionCount] = up;
    menuOptions.down[menuOptionCount] = down;
    menuOptions.left[menuOptionCount] = left;
    menuOptions.right[menuOptionCount] = right;

    menuOptionCount++;
}

void CleanMenu(void)
{
    menuOptionCount = 0;
}

void SetMenuOption(const uint8_t index)
{
    menuOptions.onEntry[index]();

    currentMenuOption = index;
}

void RefreshMenu(void)
{
    for (uint8_t i = 0; i < menuOptionCount; i++)
    {
        menuOptions.onLeave[i]();
    }
}

void SetMenuInputActive(const bool active)
{
    menuActive = active;
}

bool CheckAABBToPool(const uint8_t sweepingIndex, const uint8_t firstIndex, const uint8_t lastIndex)
{
    // Reset indexer on hit result array.
    aabbHitCount = 0;

    // Load once into registers/ZP so the inner loop never swaps index registers
    const uint8_t sweepX0 = aabbSweepingPool.x0[sweepingIndex];
    const uint8_t sweepX1 = aabbSweepingPool.x1[sweepingIndex];
    const uint8_t sweepY0 = aabbSweepingPool.y0[sweepingIndex];
    const uint8_t sweepY1 = aabbSweepingPool.y1[sweepingIndex];

    for (uint8_t i = firstIndex; i <= lastIndex; i++)
    {
        // A's right < B's left
        if (sweepX1 < aabbSweepingPool.x0[i]) 
        {
            continue; 
        }
        // B's right < A's left
        if (aabbSweepingPool.x1[i] < sweepX0) 
        {
            continue; 
        }
        // A's bottom < B's top
        if (sweepY1 < aabbSweepingPool.y0[i]) 
        {
            continue; 
        }
        // B's bottom < A's top
        if (aabbSweepingPool.y1[i] < sweepY0) 
        {
            continue; 
        }

        aabbHitPool[aabbHitCount] = i;
        aabbHitCount++;
    }

    return (aabbHitCount > 0);
}

uint8_t GetAABBHitCount(void)
{
    return aabbHitCount;
}

uint8_t GetAABBIndexFromHit(const uint8_t hitIndex)
{
    return aabbHitPool[hitIndex];
}

uint8_t AddAABBToPool(const AABB poolValue)
{
    aabbSweepingPool.x0[aabbCount] = poolValue.x0;
    aabbSweepingPool.x1[aabbCount] = poolValue.x1;
    aabbSweepingPool.y0[aabbCount] = poolValue.y0;
    aabbSweepingPool.y1[aabbCount] = poolValue.y1;

    const uint8_t newIndex = aabbCount;
    aabbCount++;
    return newIndex;
}

void UpdateAABBInPool(const AABB poolValue, const uint8_t index)
{
    aabbSweepingPool.x0[index] = poolValue.x0;
    aabbSweepingPool.x1[index] = poolValue.x1;
    aabbSweepingPool.y0[index] = poolValue.y0;
    aabbSweepingPool.y1[index] = poolValue.y1;
}

bool RemoveAABBFromPool(const uint8_t index)
{
    aabbCount--;

    if (aabbCount == 0)
    {
        return false;
    }

    aabbSweepingPool.x0[index] = aabbSweepingPool.x0[aabbCount];
    aabbSweepingPool.x1[index] = aabbSweepingPool.x1[aabbCount];
    aabbSweepingPool.y0[index] = aabbSweepingPool.y0[aabbCount];
    aabbSweepingPool.y1[index] = aabbSweepingPool.y1[aabbCount];

    return true;
}

void CleanAABBPool(void)
{
    aabbCount = 0;
}

uint8_t GetAABBPoolCount(void)
{
    return aabbCount;
}

char* NewFormattedString(void)
{
    return formattedStringBuffer;
}

// Writes 1 to 3 decimal digits (0..255) + '\0' and returns a pointer to the '\0'
char* AppendFormattedDec8(char* buf, uint8_t val)
{
    uint8_t digit = '0';
    while (val >= 100)
    {
        val -= 100;
        digit++;
    }
    if (digit != '0')
    {
        *buf++ = (char)digit;
    }

    uint8_t tens = '0';
    while (val >= 10)
    {
        val -= 10;
        tens++;
    }
    if (digit != '0' || tens != '0')
    {
        *buf++ = (char)tens;
    }

    *buf++ = (char)('0' + val);
    *buf = '\0';
    return buf;
}

// Writes 2 hex digits (00..FF) + '\0' and returns a pointer to the '\0'
char* AppendFormattedHex8(char* buf, const uint8_t val)
{
    static const char hex[] = "0123456789ABCDEF";
    buf[0] = hex[val >> 4];
    buf[1] = hex[val & 0x0F];
    buf[2] = '\0';
    return buf + 2;
}

// Writes 1 to 5 decimal digits + '\0' and returns a pointer to the '\0' for chaining
char* AppendFormattedDec16(char* buf, uint16_t val)
{
    static const uint16_t powers[4] = {10000, 1000, 100, 10};
    bool started = false;

    for (uint8_t i = 0; i < 4; i++)
    {
        uint8_t digit = '0';
        const uint16_t sub = powers[i];
        while (val >= sub)
        {
            val -= sub;
            digit++;
        }
        if (digit != '0' || started)
        {
            *buf++ = (char)digit;
            started = true;
        }
    }
    *buf++ = (char)('0' + val);
    *buf = '\0';
    return buf;
}

// Writes 4 hex chars + '\0' and returns a pointer to the '\0' for chaining
char* AppendFormattedHex16(char* buf, const uint16_t val)
{
    static const char hex[] = "0123456789ABCDEF";
    buf[0] = hex[(val >> 12) & 0x0F];
    buf[1] = hex[(val >> 8)  & 0x0F];
    buf[2] = hex[(val >> 4)  & 0x0F];
    buf[3] = hex[val & 0x0F];
    buf[4] = '\0';
    return buf + 4;
}

// Copies src into dst and returns a pointer to the new '\0'
char* AppendString(char* dst, const char* src)
{
    while (*src)
    {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

Fraction196 CreateFraction196(const int16_t whole, const uint8_t frac)
{
    const int16_t maskedFrac = (int16_t)(frac & FRAC196_MASK);
    return (Fraction196)((whole << FRAC196_SHIFT) + ((whole < 0) ? -maskedFrac : maskedFrac));
}

Fraction196 GetSpriteVelocityX(const uint8_t slot)
{
    return smoothSprites.xSpeed[slot];
}

Fraction196 GetSpriteVelocityY(const uint8_t slot)
{
    return smoothSprites.ySpeed[slot];
}

Fraction196 GetSpritePositionX(const uint8_t slot)
{
    return smoothSprites.x[slot];
}

Fraction196 GetSpritePositionY(const uint8_t slot)
{
    return smoothSprites.y[slot];
}

void SetSpriteVelocityX(const uint8_t slot, const Fraction196 xSpeed)
{
    smoothSprites.xSpeed[slot] = xSpeed;
}

void SetSpriteVelocityY(const uint8_t slot, const Fraction196 ySpeed)
{
    smoothSprites.ySpeed[slot] = ySpeed;
}

void SetSpritePositionX(const uint8_t slot, const Fraction196 x)
{
    smoothSprites.x[slot] = x;
}

void SetSpritePositionY(const uint8_t slot, const Fraction196 y)
{
    smoothSprites.y[slot] = y;
}

void SetSpritePointer(const uint8_t slot, const uint8_t pointer)
{
    smoothSprites.pointer[slot] = pointer;
}

void SetSpriteColor(const uint8_t slot, const uint8_t color)
{
    smoothSprites.color[slot] = color;
}

uint8_t GetSpritePointer(const uint8_t slot)
{
    return smoothSprites.pointer[slot];
}

uint8_t GetSpriteColor(const uint8_t slot)
{
    return smoothSprites.color[slot];
}

void SwitchScene(void (*start)(void), void (*update)(void), void (*postRender)(void), void (*cleanup)(void))
{
    if (hasBegunFirstScene)
    {
        // Clean up current scene immediately.
        onSceneCleanup();
        // Empty the pools by force
        DestroyTask(MAX_TASKS);
        CleanAABBPool();
    }

    hasBegunFirstScene = true;

    onSceneUpdate = update;
    onScenePostRender = postRender;
    onSceneCleanup = cleanup;

    // Force halt until end of frame.
    OnPlatformDraw();

    // Start new scene.
    start();
}

uint8_t GetNextTaskSlot(void)
{
    // Can still return MAX_TASKS or more.
    return taskCount;
}

// Usually, taskID is gotten from GetNextTaskSlot.
void PlaceTask(const uint8_t taskID, TaskReadyCallback ready, TaskMethodCallback method, TaskTransitionCallback transition)
{
    // Reduces developers having to check.
    if (taskID >= MAX_TASKS)
    { 
        return;
    }

    taskPool.onReady[taskID] = ready;
    taskPool.onMethod[taskID] = method;
    taskPool.onTransition[taskID] = transition;
    taskPool.frameCounter[taskID] = 0;
    taskPool.destroyDeferred[taskID] = false;

    taskCount++;

    return;
}

void SetTaskData(const uint8_t taskID, const uint8_t value, const uint8_t index)
{
    // Just in case spawning lots, don't write out of bounds.  Saves programmer checking this too.
    if (taskID >= MAX_TASKS)
    {
        return;
    }

    taskPool.data[index][taskID] = value;
}

uint8_t GetTaskData(const uint8_t taskID, const uint8_t index)
{
    return taskPool.data[index][taskID];
}

void DestroyTask(const uint8_t taskID)
{
    // Erase all tasks mode (useful for scene transitions).
    if (taskID >= MAX_TASKS)
    {
        // Just in case a task called this.  Rare, but possible.
        if (isUpdating)
        {
            clearAllDeferred = true;
        }
        else
        {
            // Forget without resetting underlying data.
            taskCount = 0;
            hasPendingDeletes = false;
        }
        return;
    }

    if (taskCount == 0 || taskID >= taskCount)
    {
        return;
    }

    if (isUpdating)
    {
        // Defer swap-and-pop until UpdateTasks finishes iterating.
        taskPool.destroyDeferred[taskID] = true;
        hasPendingDeletes = true;
    }
    else
    {
        // Safe to swap-and-pop immediately outside of UpdateTasks.
        CompactTask(taskID);
    }
}

void DrawC64String(const char* string, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            // Dereference once into a local variable to avoid repeated pointer lookups.
            const char ch = *string;

            if (ch == '\0')
            {
                return;
            }

            // Advance the pointer unconditionally now that we know we aren't at '\0'.
            string++;

            if (ch == '\n')
            {
                break;
            }

            SetChar(ch, xCursor, yCursor);
            SetColor(color, xCursor, yCursor);
        }
    }

    // If you reached here without all text shown, you need to adjust your box size.
}

void DrawCharImageOneColor(const uint8_t* chars, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            SetChar(*chars, xCursor, yCursor);
            SetColor(color, xCursor, yCursor);

            // Advance the pointer unconditionally.
            chars++;
        }
    }

    // If you reached here without all text shown, you need to adjust your box size.
}

void DrawC64ColorBox(const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            SetColor(color, xCursor, yCursor);
        }
    }

    // If you reached here without all text shown, you need to adjust your box size.
}

void DrawCharImage(const uint8_t* chars, const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    // We need to advance in the chars string by the amount crossed over the boundary
    // This is unlike DrawC64String which has to carry on to the next line.
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t boundaryBleedPerX = xEnd - xCapped;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            SetChar(*chars, xCursor, yCursor);
            SetColor(*colors, xCursor, yCursor);

            // Advance the pointer instead of doing maths with arrays.
            chars++;
            colors++;
        }

        // Skip chars outside the row boundary.
        chars += boundaryBleedPerX;
        colors += boundaryBleedPerX;
    }
    // NOTE: the y boundary doesn't need calculated because the for loop has already ended.

    // If you reached here without all text shown, you need to adjust your box size.
}

void DrawC64ColorImage(const uint8_t* colors, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    // We need to advance in the chars string by the amount crossed over the boundary
    // This is unlike DrawC64String which has to carry on to the next line.
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t boundaryBleedPerX = xEnd - xCapped;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            SetColor(*colors, xCursor, yCursor);

            // Advance the pointer instead of doing maths with arrays.
            colors++;
        }

        // Skip chars outside the row boundary.
        colors += boundaryBleedPerX;
    }
    // NOTE: the y boundary doesn't need calculated because the for loop has already ended.

    // If you reached here without all text shown, you need to adjust your box size.
}

void PushCharImageToSwap(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            PushCharToSwap(xCursor, yCursor);
        }
    }
}

void RestoreCharImage(const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Boundary inclusive.  Do not leave the character bounds.
    const uint8_t xEnd = x + xLen;
    const uint8_t yEnd = y + yLen;
    const uint8_t xCapped = xEnd > 40 ? 40 : xEnd;
    const uint8_t yCapped = yEnd > 25 ? 25 : yEnd;

    for (uint8_t yCursor = y; yCursor < yCapped; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor < xCapped; xCursor++)
        {
            RestoreChar(xCursor, yCursor);
        }
    }
}

// Note again: no centers!
void Draw9Square(const uint8_t* eightChars, const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Don't waste time writing to similar corners.
    const uint8_t xCorner = x + xLen - 1;
    const uint8_t yCorner = y + yLen - 1;

    SetChar(eightChars[EIGHT_CHARS_TOP_LEFT], x, y);
    SetChar(eightChars[EIGHT_CHARS_TOP_RIGHT], xCorner, y);
    SetChar(eightChars[EIGHT_CHARS_BOTTOM_LEFT], x, yCorner);
    SetChar(eightChars[EIGHT_CHARS_BOTTOM_RIGHT], xCorner, yCorner);
    SetColor(color, x, y);
    SetColor(color, xCorner, y);
    SetColor(color, x, yCorner);
    SetColor(color, xCorner, yCorner);

    for (uint8_t xCursor = x + 1; xCursor <= xCorner; xCursor++)
    {
        SetChar(eightChars[EIGHT_CHARS_TOP], xCursor, y);
        SetChar(eightChars[EIGHT_CHARS_BOTTOM], xCursor, yCorner);
        SetColor(color, xCursor, yCorner);
        SetColor(color, xCursor, y);
    }

    for (uint8_t yCursor = y + 1; yCursor <= yCorner; yCursor++)
    {
        SetChar(eightChars[EIGHT_CHARS_LEFT], x, yCursor);
        SetChar(eightChars[EIGHT_CHARS_RIGHT], xCorner, yCursor);
        SetColor(color, xCorner, yCursor);
        SetColor(color, x, yCursor);
    }
}

void Draw9SquareColor(const uint8_t color, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen)
{
    // Don't waste time writing to similar corners.
    const uint8_t xCorner = x + xLen - 1;
    const uint8_t yCorner = y + yLen - 1;

    SetColor(color, x, y);
    SetColor(color, xCorner, y);
    SetColor(color, x, yCorner);
    SetColor(color, xCorner, yCorner);

    for (uint8_t xCursor = x + 1; xCursor <= xCorner; xCursor++)
    {
        SetColor(color, xCursor, y);
        SetColor(color, xCursor, yCorner);
    }

    for (uint8_t yCursor = y + 1; yCursor <= yCorner; yCursor++)
    {
        SetColor(color, x, yCursor);
        SetColor(color, xCorner, yCursor);
    }
}

DEFINE_MENU_FN(SetStringOptionColor, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color)
{
    DrawC64ColorBox(color, x, y, length, height);
}

DEFINE_MENU_FN(Set9SquareOptionColor, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color)
{
    Draw9SquareColor(color, x, y, length, height);
}

DEFINE_MENU_FN(DrawStringOption, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color, const char* chars)
{
    DrawC64String(chars, color, x, y, length, height);
}

DEFINE_MENU_FN(Draw9SquareOption, const uint8_t x, const uint8_t y, const uint8_t length, const uint8_t height, const uint8_t color, const char* chars)
{
    Draw9Square((uint8_t*)chars, color, x, y, length, height);
}

static TASK_READY_FN(WaitForFramesCallback)
{
    // silence unused parameter errors.
    (void)taskID;
    uint16_t targetFrames = (uint16_t)GetTaskData(taskID, TASK_DATA_FRAMECOUNT_LO) | ((uint16_t)GetTaskData(taskID, TASK_DATA_FRAMECOUNT_HI) << 8);
    return *frameCounter >= targetFrames;
}

TaskReadyCallback WaitForFrames(const uint8_t taskID, const uint16_t frames)
{
    // Split uint16_t into bytes so >255 frames doesn't truncate
    uint8_t lo = (uint8_t)(frames & 0xffU);
    uint8_t hi = (uint8_t)((frames >> 8) & 0xffU);
    // Let's put the data at the right side of the array so programmers have an easier time adding other data alongside.
    SetTaskData(taskID, lo, TASK_DATA_FRAMECOUNT_LO);
    SetTaskData(taskID, hi, TASK_DATA_FRAMECOUNT_HI);
    return WaitForFramesCallback;
}

static TASK_TRANSITION_FN(NeverEndSelfCallback)
{
    // silence unused parameter errors.
    (void)taskID;
    // Reset the counter so WaitForFrames has to count again.
    *frameCounter = 0;
}

TaskTransitionCallback NeverEndSelf(void)
{
    return NeverEndSelfCallback;
}

static TASK_TRANSITION_FN(AlwaysEndSelfCallback)
{
    // silence unused parameter errors.
    (void)frameCounter;
    DestroyTask(taskID);
}

TaskTransitionCallback AlwaysEndSelf(void)
{
    return AlwaysEndSelfCallback;
}

static TASK_TRANSITION_FN(EndIfValueCallback)
{
    if (GetTaskData(taskID, TASK_DATA_VALUE_CURRENT) == GetTaskData(taskID, TASK_DATA_VALUE_REQUIRED))
    {
        DestroyTask(taskID);
    }
    else
    {
        *frameCounter = 0;
    }
}

TaskTransitionCallback EndIfValue(const uint8_t taskID, const uint8_t value)
{
    // Sit right next to frame counter for WaitForFrames.
    SetTaskData(taskID, 0, TASK_DATA_VALUE_CURRENT);
    SetTaskData(taskID, value, TASK_DATA_VALUE_REQUIRED);
    return EndIfValueCallback;
}

static TASK_TRANSITION_FN(UnpauseMenuIfValueCallback)
{
    if (GetTaskData(taskID, TASK_DATA_VALUE_CURRENT) == GetTaskData(taskID, TASK_DATA_VALUE_REQUIRED))
    {
        SetMenuInputActive(true);
        DestroyTask(taskID);
    }
    else
    { 
        *frameCounter = 0;
    }
}

TaskTransitionCallback UnpauseMenuIfValue(const uint8_t taskID, const uint8_t value)
{
    // Sit right next to frame counter for WaitForFrames.
    SetTaskData(taskID, 0, TASK_DATA_VALUE_CURRENT);
    SetTaskData(taskID, value, TASK_DATA_VALUE_REQUIRED);
    return UnpauseMenuIfValueCallback;
}

static TASK_METHOD_FN(ReenableMenuCallback)
{
    // silence unused parameter errors.
    (void)frameCounter;
    (void)taskID;
    SetMenuInputActive(true);
}

TaskMethodCallback ReenableMenu(void)
{
    return ReenableMenuCallback;
}

static TASK_METHOD_FN(Flash9SquareColorCallback)
{
    (void)frameCounter;

    // Toggle flash state (1 <-> 0)
    const uint8_t flashState = GetTaskData(taskID, 6) ^ 1U;
    SetTaskData(taskID, flashState, 6);

    // Pick the color first so Draw9SquareColor is only called once
    uint8_t color = flashState ? GetTaskData(taskID, 5) : GetTaskData(taskID, 4);

    const uint8_t nextValue = GetTaskData(taskID, TASK_DATA_VALUE_CURRENT) + 1;
    SetTaskData(taskID, nextValue, TASK_DATA_VALUE_CURRENT);

    if (nextValue == GetTaskData(taskID, TASK_DATA_VALUE_REQUIRED))
    {
        color = GetTaskData(taskID, 7);
    }

    Draw9SquareColor(color, GetTaskData(taskID, 0), GetTaskData(taskID, 1), GetTaskData(taskID, 2), GetTaskData(taskID, 3));
}

TaskMethodCallback Flash9SquareColor(const uint8_t taskID, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t defaultColor)
{
    // More optimal than it looks.
    SetTaskData(taskID, x, 0);
    SetTaskData(taskID, y, 1);
    SetTaskData(taskID, xLen, 2);
    SetTaskData(taskID, yLen, 3);
    SetTaskData(taskID, color1, 4);
    SetTaskData(taskID, color2, 5);
    SetTaskData(taskID, 0, 6);   // "Current color switch"
    SetTaskData(taskID, defaultColor, 7);
    return Flash9SquareColorCallback;
}

DEFINE_MENU_FN(Flash9SquareColorAndWait, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t framesEach, const uint8_t flashCount, const uint8_t defaultColor)
{
    SetMenuInputActive(false);
    NEW_TASK(WaitForFrames(_task_id, framesEach), Flash9SquareColor(_task_id, x, y, xLen, yLen, color1, color2, defaultColor), UnpauseMenuIfValue(_task_id, flashCount))
    END_NEW_TASK
}

static TASK_METHOD_FN(FlashBoxColorCallback)
{
    (void)frameCounter;

    // Toggle flash state (1 <-> 0)
    const uint8_t flashState = GetTaskData(taskID, 6) ^ 1U;
    SetTaskData(taskID, flashState, 6);

    // Pick the color first so Draw9SquareColor is only called once
    uint8_t color = flashState ? GetTaskData(taskID, 5) : GetTaskData(taskID, 4);

    const uint8_t nextValue = GetTaskData(taskID, TASK_DATA_VALUE_CURRENT) + 1;
    SetTaskData(taskID, nextValue, TASK_DATA_VALUE_CURRENT);

    if (nextValue == GetTaskData(taskID, TASK_DATA_VALUE_REQUIRED))
    {
        color = GetTaskData(taskID, 7);
    }

    DrawC64ColorBox(color, GetTaskData(taskID, 0), GetTaskData(taskID, 1), GetTaskData(taskID, 2), GetTaskData(taskID, 3));
}

TaskMethodCallback FlashBoxColor(const uint8_t taskID, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t defaultColor)
{
    // More optimal than it looks.
    SetTaskData(taskID, x, 0);
    SetTaskData(taskID, y, 1);
    SetTaskData(taskID, xLen, 2);
    SetTaskData(taskID, yLen, 3);
    SetTaskData(taskID, color1, 4);
    SetTaskData(taskID, color2, 5);
    SetTaskData(taskID, 0, 6);   // "Current color switch"
    SetTaskData(taskID, defaultColor, 7);
    return FlashBoxColorCallback;
}

DEFINE_MENU_FN(FlashBoxColorAndWait, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t framesEach, const uint8_t flashCount, const uint8_t defaultColor)
{
    SetMenuInputActive(false);
    NEW_TASK(WaitForFrames(_task_id, framesEach), FlashBoxColor(_task_id, x, y, xLen, yLen, color1, color2, defaultColor), UnpauseMenuIfValue(_task_id, flashCount))
    END_NEW_TASK
}