#include "engine.h"
#include "scene_two.h"
#include "scene_one.h"

/*----------------------------------------------------------
*   INTERNAL DEFINES
*///--------------------------------------------------------

// Usually you'd wanna "compress" these by using 0 anywhere there isn't actually any pixels.

static const uint8_t pickaxe_chars[]={
    9, 10, 11, 12, 13, 14, 15, 16, 17};

static const uint8_t bow_chars[]={
    18, 19, 20, 21, 22, 23, 24, 25, 26};

static const uint8_t nine_square_eight_chars[]={
0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};


/*----------------------------------------------------------
*   INTERNAL VARIABLES
*///--------------------------------------------------------

static uint16_t amountOfTools = 0;



/*----------------------------------------------------------
*   INTERNAL FUNCTIONS
*///--------------------------------------------------------

// An example of how to extend your own menu function using the built in ones.
DEFINE_MENU_FN(Select9SquareAndWait, const uint8_t x, const uint8_t y, const uint8_t xLen, const uint8_t yLen, const uint8_t color1, const uint8_t color2, const uint8_t framesEach, const uint8_t flashCount, const uint8_t defaultColor)
{
    // Do first to reduce register spills.
    CALL_MENU_FN(Flash9SquareColorAndWait, x, y, xLen, yLen, color1, color2, framesEach, flashCount, defaultColor);

    amountOfTools++;

    NEW_FORMATTED_STRING(nextValString);
        APPEND_FORMATTED_DEC16(amountOfTools);
        DrawC64String(nextValString, C64_MCWHITE, 30, 20, 5, 1);
    END_FORMATTED_STRING;
}

BIND_MENU_OPTION(PickaxeEnter, Set9SquareOptionColor, 4, 9, 5, 5, C64_MCYELLOW);
BIND_MENU_OPTION(PickaxeSelected, Select9SquareAndWait, 4, 9, 5, 5, C64_MCWHITE, C64_MCGREEN, 6, 10, C64_MCYELLOW);
BIND_MENU_OPTION(PickaxeLeave, Set9SquareOptionColor, 4, 9, 5, 5, C64_MCRED);

BIND_MENU_OPTION(BowEnter, Set9SquareOptionColor, 24, 9, 5, 5, C64_MCYELLOW);
BIND_MENU_OPTION(BowSelected, Select9SquareAndWait, 24, 9, 5, 5, C64_MCWHITE, C64_MCGREEN, 6, 10, C64_MCYELLOW);
BIND_MENU_OPTION(BowLeave, Set9SquareOptionColor, 24, 9, 5, 5, C64_MCRED);



/*----------------------------------------------------------
*   IMPLEMENTATION OF HEADER
*///--------------------------------------------------------

void SceneTwo_OnStart(void)
{
    SetSpritesEnabled(0x00U);
    SetScreenSplit(VIC_CHAR_TOP_LINE);

    FillScreen(0x00U, C64_MCWHITE, ENTIRE_SCREEN);

    NEW_FORMATTED_STRING(exampleValString);
        APPEND_FORMATTED_TEXT("TOOLS CLICKED: ");
        APPEND_FORMATTED_DEC16(amountOfTools);
        DrawC64String(exampleValString, C64_MCWHITE, 15, 20, 17, 1);
    END_FORMATTED_STRING;

    NEW_FORMATTED_STRING(exampleFullString);
        APPEND_FORMATTED_TEXT("HEX 16: ");
        APPEND_FORMATTED_HEX16(0x12abU);
        APPEND_FORMATTED_TEXT("\n DEC 8: ");
        APPEND_FORMATTED_DEC8(34);
        APPEND_FORMATTED_TEXT("\n HEX 8: ");
        APPEND_FORMATTED_HEX8(0x5cU);
        DrawC64String(exampleFullString, C64_MCWHITE, 10, 2, 14, 3);
    END_FORMATTED_STRING;

    Draw9Square(nine_square_eight_chars, C64_MCRED, 4, 9, 5, 5);
    Draw9Square(nine_square_eight_chars, C64_MCRED, 24, 9, 5, 5);
    DrawCharImageOneColor(pickaxe_chars, C64_MCCYAN, 5, 10, 3, 3);
    DrawCharImageOneColor(bow_chars, C64_MCRED, 25, 10, 3, 3);

    // Directional connection indices are as if each AddMenuOption added to an array (which it does)
    AddMenuOption(PickaxeEnter, PickaxeSelected, PickaxeLeave, MENU_OPTION_NOWHERE, MENU_OPTION_NOWHERE, 1, 1);
    AddMenuOption(BowEnter, BowSelected, BowLeave, MENU_OPTION_NOWHERE, MENU_OPTION_NOWHERE, 0, 0);

    RefreshMenu();
    SetMenuOption(0);
    SetMenuInputActive(true);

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