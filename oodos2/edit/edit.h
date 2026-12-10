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

#endif
