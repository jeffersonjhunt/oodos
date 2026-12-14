/* edit.h: FreeDOS Edit on the OO-2 (hw/future/edit.md): what Edit's own copy of D-Flat added that edit.c and menus.c
 * use, and oodos's D-Flat (D-Flat 20, ../dflat/) hasn't. Only the OO-2's port includes it (OODOS2).
 *
 * Part of FreeDOS Edit's port, under the GNU GPL, version 2 (COPYING).
 */
#ifndef EDIT_H
#define EDIT_H

/* File, Close: Edit's D-Flat had it in commands.h. A menu's command is a number, given to the application window's
 * procedure (edit.c's MemoPadProc), so one past D-Flat 20's last will do: D-Flat itself never sees it. */
#define ID_CLOSE (ID_INPUTTEXT + 1)

/* (oodos#11) Options, Wrap: its cascade and its choices, Off, Soft (D-Flat's soft wrap, the line folded on the screen)
 * and Hard (D-Flat's word wrap, ID_WRAP, as Word wrap was). */
#define ID_WRAPMENU (ID_INPUTTEXT + 2)
#define ID_WRAPOFF  (ID_INPUTTEXT + 3)
#define ID_WRAPSOFT (ID_INPUTTEXT + 4)

/* (oodos#9) Help, All help...: HELP run, every book on the system in its index. */
#define ID_ALLHELP  (ID_INPUTTEXT + 5)

/* cfg.WordWrap's values: Off and Hard as FALSE and TRUE were, so an Edit.cfg saved before Soft still reads */
#define WRAP_OFF  0
#define WRAP_HARD 1
#define WRAP_SOFT 2

#endif
