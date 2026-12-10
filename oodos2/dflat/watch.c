/* ----------- watch.c ----------- */

#include "dflat.h"

#ifdef OODOS2
/* (the OO-2's port, hw/future/dflat.md) Busy, without a window on the screen. D-Flat's watch was a small box at the
 * mouse's place whose hand turned on each clock tick; it wrote over whatever was under it, a dialog's buttons among
 * them. Here WatchIcon() starts "busy" and closing the window it returns ends it, as before, so a program calls it as
 * it did. Meanwhile:
 *
 * - the mouse's pointer is an hourglass (the port's dfp_busy), and the arrow again when done;
 * - the application's status bar, if it has one, says "Busy..." (or what WatchIconMessage was given); what the
 *   program gives it meanwhile is kept, and shown when done (else it is cleared);
 * - the window is never shown: nothing is drawn over a window or a dialog;
 * - as D-Flat's watch did, it holds the keyboard and the mouse, so what is typed or clicked meanwhile goes nowhere;
 * - a modal dialog shows the arrow while it waits, and the hourglass comes back after it (dialbox.c).
 *
 * This part is oodos's own (MIT), in D-Flat's file, whose original follows it. */

static int busy;                        /* WatchIcons open */
static char doing[41];                  /* what the status bar says meanwhile */
static char said[81];                   /* what the program last gave the status bar meanwhile, for after */
static BOOL own;                        /* the status bar's message is this file's */

static void status(const char *msg)
{
    if (ApplicationWindow != NULL)  {
        own = TRUE;
        SendMessage(ApplicationWindow, ADDSTATUS, (PARAM) msg, 0);
        own = FALSE;
    }
}

/* applicat.c's ADDSTATUS: while busy, what the program says is kept for when it is done, and the busy text stays. */
PARAM WatchStatus(PARAM p1)
{
    if (busy == 0 || own)
        return p1;
    said[0] = '\0';
    if (p1)
        strncat(said, (char *) p1, sizeof said - 1);
    return (PARAM) doing;
}

int WatchIconProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;

    switch (msg)    {
        case CREATE_WINDOW:
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            SendMessage(wnd, CAPTURE_MOUSE, 0, 0);
            SendMessage(wnd, CAPTURE_KEYBOARD, 0, 0);
            if (busy++ == 0)
                dfp_busy(TRUE);
            return rtn;
        case PAINT:
        case BORDER:
        case SHOW_WINDOW:
        case MOUSE_MOVED:
        case KEYBOARD:
        case LEFT_BUTTON:
        case BUTTON_RELEASED:
            return TRUE;
        case CLOSE_WINDOW:
            SendMessage(wnd, RELEASE_MOUSE, 0, 0);
            SendMessage(wnd, RELEASE_KEYBOARD, 0, 0);
            if (busy > 0 && --busy == 0)    {
                dfp_busy(FALSE);
                status(said);
            }
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* Busy, saying `msg` in the status bar. */
WINDOW WatchIconMessage(const char *msg)
{
    WINDOW wnd;

    if (busy == 0)
        said[0] = '\0';
    doing[0] = '\0';
    strncat(doing, msg, sizeof doing - 1);
    wnd = CreateWindow(NORMAL, NULL, 0, 0, 1, 1, NULL, NULL, WatchIconProc, 0);
    status(doing);
    return wnd;
}

WINDOW WatchIcon(void)
{
    return WatchIconMessage("Busy...");
}

#else
int WatchIconProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn, i;
	static int tick = 0;
	static char *hands[] = {
		" À ", " Ú ", " ¿ ", " Ù "
	};
    switch (msg)    {
        case CREATE_WINDOW:
			tick = 0;
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            SendMessage(wnd, CAPTURE_MOUSE, 0, 0);
            SendMessage(wnd, HIDE_MOUSE, 0, 0);
            SendMessage(wnd, CAPTURE_KEYBOARD, 0, 0);
            SendMessage(wnd, CAPTURE_CLOCK, 0, 0);
            return rtn;
		case CLOCKTICK:
			++tick;
			tick &= 3;
			SendMessage(wnd->PrevClock, msg, p1, p2);
			/* (fall through and paint) */
        case PAINT:
            SetStandardColor(wnd);
            writeline(wnd, hands[tick], 1, 1, FALSE);
            return TRUE;
        case BORDER:
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            writeline(wnd, "Í", 2, 0, FALSE);
            return rtn;
        case MOUSE_MOVED:
            SendMessage(wnd, HIDE_WINDOW, 0, 0);
            SendMessage(wnd, MOVE, p1, p2);
            SendMessage(wnd, SHOW_WINDOW, 0, 0);
            return TRUE;
        case CLOSE_WINDOW:
            SendMessage(wnd, RELEASE_CLOCK, 0, 0);
            SendMessage(wnd, RELEASE_MOUSE, 0, 0);
            SendMessage(wnd, RELEASE_KEYBOARD, 0, 0);
            SendMessage(wnd, SHOW_MOUSE, 0, 0);
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

WINDOW WatchIcon(void)
{
    int mx, my;
    WINDOW wnd;
    SendMessage(NULL, CURRENT_MOUSE_CURSOR,
                        (PARAM) &mx, (PARAM) &my);
    wnd = CreateWindow(
                    BOX,
                    NULL,
                    mx, my, 3, 5,
                    NULL,NULL,
                    WatchIconProc,
                    VISIBLE | HASBORDER | SHADOW | SAVESELF);
    return wnd;
}
#endif
