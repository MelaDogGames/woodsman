#include "engine.h"

/*
* Anything that both platforms can implement one-for-one goes in here.
* Implements ENGINE_H
*/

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