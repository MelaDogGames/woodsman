#include "engine.h"
#include "scene_two.h"
#include "scene_one.h"

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------



/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------



/*----------------------------------------------------------
*   IMPLEMENTATION OF HEADER
*///--------------------------------------------------------

void SceneTwo_OnStart(void)
{
    SetSpritesEnabled(0x00U);
    SetScreenSplit(VIC_CHAR_TOP_LINE);

    FillScreen(0x00U, C64_MCWHITE, ENTIRE_SCREEN);

    NEW_FORMATTED_STRING(exampleValString);
        APPEND_FORMATTED_TEXT("HERE'S HEX: ");
        APPEND_FORMATTED_HEX16(0x1234U);
        APPEND_FORMATTED_TEXT(" AND DEC: ");
        APPEND_FORMATTED_DEC8(7);
        DrawC64String(exampleValString, C64_MCWHITE, 2, 20, 35, 2);
    END_FORMATTED_STRING;

    SetVICCharsEnabled(true);

    // TODO: Spawn a menu in here.
}

void SceneTwo_OnUpdate(void)
{
    if (GetC64KeyDown(C64_KEY_SPACE))
    {
        RequestC64Exit();
    }
}

void SceneTwo_OnPostRender(void)
{
    // Do nothing for now, until menu is implemented.
}

void SceneTwo_OnCleanup(void)
{
    // Do nothing for now, until menu is implemented.
}