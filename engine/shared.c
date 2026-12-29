#include "engine.h"

#include <string.h>

/*
* Anything that both platforms can implement one-for-one goes in here.
*/

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

typedef struct
{
    TaskReadyCallback onReady[NEXT_AVAILABLE_TASK];
    TaskMethodCallback onMethod[NEXT_AVAILABLE_TASK];
    TaskTransitionCallback onTransition[NEXT_AVAILABLE_TASK];
    uint16_t frameCounter[NEXT_AVAILABLE_TASK];
    uint8_t data[NEXT_AVAILABLE_TASK][TASK_DATA_LENGTH];
    bool destroyDeferred[NEXT_AVAILABLE_TASK];
} TaskPool;

static TaskPool taskPool = {0};
static uint8_t taskCount = 0;
static bool isUpdating = false;
static bool hasPendingDeletes = false;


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

// Not static; linked with extern in wrapper_xxx.c
void UpdateTasks(void)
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

uint8_t GetNextTaskSlot(void)
{
    if (taskCount >= NEXT_AVAILABLE_TASK)
    {
        return NEXT_AVAILABLE_TASK;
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

void InitializeTaskData(const uint8_t taskID, const uint8_t (*data)[TASK_DATA_LENGTH])
{
    memcpy(taskPool.data[taskID], *data, sizeof(*data));
}

void DestroyTask(const uint8_t taskID)
{
    // Erase all tasks mode (useful for scene transitions).
    if (taskID >= NEXT_AVAILABLE_TASK)
    {
        taskCount = 0;
        hasPendingDeletes = false;
        memset(&taskPool, 0x00U, sizeof(TaskPool));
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

TASK_READY_FN(WaitForFramesCallback)
{
    // silence unused parameter errors.
    (void)taskID;
    uint16_t targetFrames;
    memcpy(&targetFrames, data, sizeof(targetFrames));
    return *frameCounter >= targetFrames;
}

TaskReadyCallback WaitForFrames(const uint8_t taskID, const uint16_t frames)
{
    // Split uint16_t into bytes so >255 frames doesn't truncate
    uint8_t buf[TASK_DATA_LENGTH] = { 0 };
    memcpy(buf, &frames, sizeof(frames));
    InitializeTaskData(taskID, &buf);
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