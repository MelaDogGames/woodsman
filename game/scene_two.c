#include "engine.h"
#include "scene_two.h"
#include "scene_one.h"

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

// Usually you'd wanna "compress" these by using 0 anywhere there isn't actually any pixels.

const uint8_t pickaxe_chars[]={
    9, 10, 11, 12, 13, 14, 15, 16, 17};

const uint8_t bow_chars[]={
    18, 19, 20, 21, 22, 23, 24, 25, 26};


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

    DrawCharImageOneColor(pickaxe_chars, C64_MCCYAN, 5, 10, 3, 3);
    DrawCharImageOneColor(bow_chars, C64_MCRED, 25, 10, 3, 3);

    // TODO: Spawn a menu in here.

    SetVICCharsEnabled(true);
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