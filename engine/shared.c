#include "engine.h"

/*
* Anything that both platforms can implement one-for-one goes in here.
* Implements ENGINE_H
*/

void DrawC64String(const char* string, const uint8_t color, uint8_t x, uint8_t y, uint8_t xLen, uint8_t yLen)
{
    // Strings are very malleable (sometimes).  So safety checks are needed.
    if (string == NULL)
    {
        return;
    }

    // Boundary inclusive.  Do not leave the character bounds.
    uint8_t xEnd = x + xLen;
    uint8_t yEnd = y + yLen;
    xEnd = xEnd > 39 ? 39 : xEnd;
    yEnd = yEnd > 24 ? 24 : yEnd;

    for (uint8_t yCursor = y; yCursor <= yEnd; yCursor++)
    {
        for (uint8_t xCursor = x; xCursor <= xEnd; xCursor++)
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