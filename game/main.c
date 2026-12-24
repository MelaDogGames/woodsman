/*
*   This current C file has an example for using the wrapper to create a cross platform application for C64 and PC.
*   Expand as needed to make a full game!
*/


#include "wrapper.h"

uint8_t nextColor = 0;
uint8_t frames = 0;

int main(void)
{
    Start();

    EnableSprites(0xffU);

    SetBorderColor(nextColor);
    SetMulticolors(nextColor + 1, nextColor + 2, nextColor + 3, nextColor + 4, nextColor + 5);

    while (!ShouldC64Exit())
    {
        
        // Always the last step so we wait for end of inner frame.
        Render();

        frames++;
        if (frames >= 20)
        {
            nextColor += 1;
            SetBorderColor(nextColor);
            SetMulticolors(nextColor + 1, nextColor + 2, nextColor + 3, nextColor + 4, nextColor + 5);
            frames = 0;
        }
    }

    Cleanup();
    return 0;
}