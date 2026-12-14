/* ---------------- commands.h ----------------- */

/*
 * Command values sent as the first parameter
 * in the COMMAND message
 *
 * Add application-specific commands to this enum
 */

#ifndef COMMANDS_H
#define COMMANDS_H

enum commands {
    /* --------------- File menu ---------------- */
    ID_OPEN,
    ID_NEW,
    ID_SAVE,
    ID_SAVEAS,
    ID_DELETEFILE,
    ID_PRINT,
    ID_PRINTSETUP,
    ID_DOS,
    ID_EXIT,
    /* --------------- Edit menu ---------------- */
    ID_UNDO,
    ID_CUT,
    ID_COPY,
    ID_PASTE,
    ID_PARAGRAPH,
    ID_CLEAR,
    ID_DELETETEXT,
    /* --------------- Search Menu -------------- */
    ID_SEARCH,
    ID_REPLACE,
    ID_SEARCHNEXT,
	/* --------------- Utilities Menu ------------- */
	ID_CALENDAR,
	ID_BARCHART,
    /* -------------- Options menu -------------- */
    ID_INSERT,
    ID_WRAP,
    ID_LOG,
    ID_TABS,
    ID_DISPLAY,
    ID_SAVEOPTIONS,
    /* --------------- Window menu -------------- */
    ID_CLOSEALL,
    ID_WINDOW,
	ID_MOREWINDOWS,
    /* --------------- Help menu ---------------- */
    ID_HELPHELP,
    ID_EXTHELP,
    ID_KEYSHELP,
    ID_HELPINDEX,
    ID_ABOUT,
    /* --------------- System menu -------------- */
#ifdef INCLUDE_RESTORE
    ID_SYSRESTORE,
#endif
    ID_SYSMOVE,
    ID_SYSSIZE,
#ifdef INCLUDE_MINIMIZE
    ID_SYSMINIMIZE,
#endif
#ifdef INCLUDE_MAXIMIZE
    ID_SYSMAXIMIZE,
#endif
    ID_SYSCLOSE,
    /* ---- FileOpen and SaveAs dialog boxes ---- */
    ID_FILENAME,
    ID_FILES,
    ID_DIRECTORY,
    ID_DRIVE,
    ID_PATH,
    /* ----- Search and Replace dialog boxes ---- */
    ID_SEARCHFOR,
    ID_REPLACEWITH,
    ID_MATCHCASE,
    ID_REPLACEALL,
    /* ----------- Windows dialog box ----------- */
    ID_WINDOWLIST,
    /* --------- generic command buttons -------- */
    ID_OK,
    ID_CANCEL,
    ID_HELP,
    /* -------------- TabStops menu ------------- */
    ID_TAB2,
    ID_TAB4,
    ID_TAB6,
    ID_TAB8,
    /* ------------ Display dialog box ---------- */
    ID_BORDER,
    ID_TITLE,
    ID_STATUSBAR,
    ID_TEXTURE,
	ID_SNOWY,
    ID_COLOR,
    ID_MONO,
    ID_REVERSE,
    ID_25LINES,
    ID_43LINES,
    ID_50LINES,
    /* ------------- Log dialog box ------------- */
    ID_LOGLIST,
    ID_LOGGING,
    /* ------------ HelpBox dialog box ---------- */
    ID_HELPTEXT,
    ID_BACK,
    ID_PREV,
    ID_NEXT,
	/* ---------- Print Select dialog box --------- */
	ID_PRINTERPORT,
	ID_LEFTMARGIN,
	ID_RIGHTMARGIN,
	ID_TOPMARGIN,
	ID_BOTTOMMARGIN,
	/* ----------- InputBox dialog box ------------ */
	ID_INPUTTEXT
#ifdef OODOS2
	/* (the OO-2's port, hw/future/undo.md) Edit, Redo: after the last, so no
	   other command's number moves, and well past it, as programs number
	   their own commands from ID_INPUTTEXT + 1 (EDIT's File, Close; Basic's
	   Run and the rest) */
	, ID_REDO = ID_INPUTTEXT + 64
	/* (the OO-2's port) the Search Text and Replace Text dialogs' "Wrap
	   around" box, after Redo for the same reason */
	, ID_WRAPAROUND
	/* (the OO-2's port, hw/future/dflat-compare.md) the Window menu's Tile
	   side by side, Tile stacked and Cascade (arrange.c), after the same */
	, ID_TILESIDE
	, ID_TILESTACK
	, ID_CASCADE
	/* (the OO-2's port, hw/future/dflat-compare.md) the Window menu's
	   Compare and the commands while comparing (compare.c), and the Compare
	   dialog's controls, after the same */
	, ID_COMPARE
	, ID_NEXTDIFF
	, ID_PREVDIFF
	, ID_ENDCOMPARE
	, ID_COMPARELIST
	, ID_COMPAREFILE
	, ID_IGNOREBLANKS
	, ID_IGNORECASE
	/* (the OO-2's port, hw/future/dflat-compare.md, milestone C) the
	   Window menu's Copy to the right and Copy to the left, after the same */
	, ID_COPYTORIGHT
	, ID_COPYTOLEFT
	/* (the OO-2's port, hw/future/dflat-compare.md, milestone D) the Compare
	   dialog's box for the program's key (Basic's: Match lines by number),
	   after the same */
	, ID_COMPAREKEY
	/* (the OO-2's port, OODOS 2.9, the font manager) the Display dialog's
	   Font list (fontlist.c), after the same */
	, ID_FONTLIST
#endif
};

#endif
