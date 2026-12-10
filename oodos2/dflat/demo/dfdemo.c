/* dfdemo.c: D-Flat on the OO-2, its first demo (hw/future/dflat.md). An application window with a menu bar, two
 * pull-down menus, and a dialog box with a button; the keyboard and the mouse both work, and File, Exit (or Alt+X)
 * ends it with the console given back.
 *
 * It says two things on COM1 (the console is COM1's alone while a program holds the display): "dfdemo: at text=N"
 * once the screen is up (N the text surface's number, for the test to read its cells), and "dfdemo: done" as it ends.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (oodos2/dflat/NOTICE).
 */
#include "dflat.h"

char DFlatApplication[] = "DFDemo";

static int DemoProc(WINDOW, MESSAGE, PARAM, PARAM);

DEFMENU(DemoMenu)
    POPDOWN( "~File", NULL, "Leave the demo" )
        SELECTION( "E~xit",     ID_EXIT,  ALT_X, 0 )
    ENDPOPDOWN
    POPDOWN( "~Help", NULL, "About this demo" )
        SELECTION( "~About...", ID_ABOUT, 0,     0 )
    ENDPOPDOWN
ENDMENU

DIALOGBOX( AboutDB )
    DB_TITLE( "About", -1, -1, 9, 40 )
    CONTROL( TEXT,   "D-Flat on the OO-2",       10, 1, 1, 18, 0 )
    CONTROL( TEXT,   "by Al Stevens, from Dr. Dobb's",  4, 3, 1, 30, 0 )
    CONTROL( BUTTON, "   ~OK   ",                14, 5, 1,  9, ID_OK )
ENDDB

/* COM1's line, by OODOS's console. */
static void say(const char *s)
{
    dfp_say(s);
}

static void saynum(const char *s, unsigned n)
{
    char b[8];
    int i = 7;

    b[i] = 0;
    do {
        b[--i] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n && i);
    say(s);
    say(b + i);
    say("\r\n");
}

int main(void)
{
    WINDOW wnd;

    if (!init_messages())
        return 1;
    wnd = CreateWindow(APPLICATION, "D-Flat on the OO-2", 0, 0, -1, -1, &DemoMenu, NULL, DemoProc,
                       MOVEABLE | SIZEABLE | HASBORDER);
    SendMessage(wnd, SETFOCUS, TRUE, 0);
    saynum("dfdemo: at text=", dfp_text_surface());
    while (dispatch_message())
        ;
    say("dfdemo: done\r\n");
    return 0;
}

static int DemoProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND && (int)p1 == ID_ABOUT) {
        DialogBox(wnd, &AboutDB, TRUE, NULL);
        return TRUE;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}
