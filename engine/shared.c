#include "engine.h"

#include <string.h>

/*
* Anything that both platforms can implement one-for-one goes in here.
*/

/*----------------------------------------------------------
*   LINKED FUNCTIONS
*///--------------------------------------------------------

extern void OnPlatformStart(void);
extern void OnPlatformDraw(void);
extern void OnPlatformClose(void);
extern bool ShouldGameClose(void);



/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

// Maybe for sprite multiplexing in the future...
#define MAX_SPRITES 8

typedef struct
{
    TaskReadyCallback onReady[MAX_TASKS];
    TaskMethodCallback onMethod[MAX_TASKS];
    TaskTransitionCallback onTransition[MAX_TASKS];
    uint16_t frameCounter[MAX_TASKS];
    uint8_t data[MAX_TASKS][TASK_DATA_LENGTH];
    bool destroyDeferred[MAX_TASKS];
} TaskPool;



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

static TaskPool taskPool = {0};
static uint8_t taskCount = 0;
static bool isUpdating = false;
static bool hasPendingDeletes = false;
static bool hasBegunFirstScene = false;

static void (*onSceneStart)() = NULL;
static void (*onSceneUpdate)() = NULL;
static void (*onScenePostRender)() = NULL;
static void (*onSceneCleanup)() = NULL;



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

static void CompactTask(const uint8_t taskID)
{
    const uint8_t topTaskID = --taskCount;

    if (topTaskID == taskID)
    {
        return;
    }

    taskPool.onReady[taskID] = taskPool.onReady[topTaskID];
    taskPool.onMethod[taskID] = taskPool.onMethod[topTaskID];
    taskPool.onTransition[taskID] = taskPool.onTransition[topTaskID];
    taskPool.frameCounter[taskID] = taskPool.frameCounter[topTaskID];
    memcpy(taskPool.data[taskID], taskPool.data[topTaskID], TASK_DATA_LENGTH);
    taskPool.destroyDeferred[taskID] = taskPool.destroyDeferred[topTaskID];
}

static void UpdateTasks(void)
{
    isUpdating = true;

    // We must guarantee that only tasks that existed this frame will get their timers incremented.
    // Tasks that spawn mid task update will not increment.
    for (uint8_t currentTask = 0; currentTask < taskCount; currentTask++)
    {
        taskPool.frameCounter[currentTask]++;
    }

    for (uint8_t currentTask = 0; currentTask < taskCount; currentTask++)
    {
        // Skip tasks that were killed earlier in this same frame.
        if (taskPool.destroyDeferred[currentTask])
        {
            continue;
        }

        // If the task is fresh during task update, do not tick until next frame.
        if (taskPool.frameCounter[currentTask] == 0)
        {
            continue;
        }

        uint16_t* frameCounter = &(taskPool.frameCounter[currentTask]);

        // Cache
        uint8_t* data = taskPool.data[currentTask];

        if (taskPool.onReady[currentTask](data, currentTask, frameCounter))
        {
            taskPool.onMethod[currentTask](data, currentTask, frameCounter);

            // Guard in case onMethod destroyed this task before onTransition ran.
            if (!taskPool.destroyDeferred[currentTask] && (taskCount > 0))
            {
                taskPool.onTransition[currentTask](data, currentTask, frameCounter);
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



/*----------------------------------------------------------
*   FUNCTION IMPLEMENTATION FOR ENGINE
*///--------------------------------------------------------

void SwitchScene(void (*start)(void), void (*update)(void), void (*postRender)(void), void (*cleanup)(void))
{
    if (hasBegunFirstScene)
    {
        // Clean up current scene immediately.
        onSceneCleanup();
        // Empty the pool
        DestroyTask(MAX_TASKS);
    }

    hasBegunFirstScene = true;

    onSceneStart = start;
    onSceneUpdate = update;
    onScenePostRender = postRender;
    onSceneCleanup = cleanup;

    // Linked with extern depending on platform
    // Force a render step to halt until the end of frame.
    OnPlatformDraw();

    // Start new scene.
    onSceneStart();
}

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

        // CALLBACK
        onSceneUpdate();

        // Linked with extern depending on the platform
        OnPlatformDraw();

        // CALLBACK
        onScenePostRender();
    }

    // Immediately cleanup.
    onSceneCleanup();

    // CALLBACK
    OnGameCleanup();

    // Linked with extern depending on the platform
    OnPlatformClose();

    // NOTE: Doesn't get here on C64 probably, since it's supposed to jump to KERNAL Warm Start instead.
    return 0;
}

uint8_t GetNextTaskSlot(void)
{
    if (taskCount >= MAX_TASKS)
    {
        return MAX_TASKS;
    }

    return taskCount;
}

// Usually, taskID is gotten from GetNextTaskSlot.
void PlaceTask(uint8_t taskID, TaskReadyCallback ready, TaskMethodCallback method, TaskTransitionCallback transition)
{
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
    taskPool.data[taskID][index] = value;
}

void DestroyTask(const uint8_t taskID)
{
    // Erase all tasks mode (useful for scene transitions).
    if (taskID >= MAX_TASKS)
    {
        // Forget without resetting underlying data.
        taskCount = 0;
        hasPendingDeletes = false;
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

static TASK_READY_FN(WaitForFramesCallback)
{
    // silence unused parameter errors.
    (void)taskID;
    uint16_t targetFrames = (uint16_t)data[TASK_DATA_LENGTH - 2] | ((uint16_t)data[TASK_DATA_LENGTH - 1] << 8);
    return *frameCounter >= targetFrames;
}

TaskReadyCallback WaitForFrames(const uint8_t taskID, const uint16_t frames)
{
    // Split uint16_t into bytes so >255 frames doesn't truncate
    uint8_t lo = (uint8_t)(frames & 0xffU);
    uint8_t hi = (uint8_t)((frames >> 8) & 0xffU);
    // Let's put the data at the right side of the array so programmers have an easier time adding other data alongside.
    SetTaskData(taskID, lo, TASK_DATA_LENGTH - 2);
    SetTaskData(taskID, hi, TASK_DATA_LENGTH - 1);
    return WaitForFramesCallback;
}

static TASK_TRANSITION_FN(NeverEndSelfCallback)
{
    // silence unused parameter errors.
    (void)taskID;
    (void)data;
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
    (void)data;
    (void)frameCounter;
    DestroyTask(taskID);
}

TaskTransitionCallback AlwaysEndSelf(void)
{
    return AlwaysEndSelfCallback;
}