/*
*   This current C file has an example for using the wrapper to create a cross platform application for C64 and PC.
*   Expand as needed to make a full game!
*/

#include "engine.h"
#include "scene_one.h"

void OnGameStart(void)
{
    // Load the menu char rom 10.chr.  Examplifies loading a shared asset between scenes.
    LoadAsset(0x10U, MENU_CHAR);

    // Fill COLOR RAM with white so that char rom 2 shows up.
    FillScreen(0x00U, C64_MCWHITE, ENTIRE_SCREEN);

    SwitchScene(&SceneOne_OnStart, &SceneOne_OnUpdate, &SceneOne_OnPostRender, &SceneOne_OnCleanup);

    // NOTE: DO NOT SAVE SO SOON AFTER LOADING, it may cause the IRQ vector to be invalidated.
}

void OnGameCleanup(void)
{
    // Don't need to do anything in here.
}

