/* -------------- menus.c ------------- */

#include "dflat.h"
#ifdef OODOS2
/* (the OO-2's port, hw/future/edit.md) Edit's menus on oodos's D-Flat: what
   it hasn't is left out (printing, the DOS shell, the Utilities, Edit's own
   block commands and raw tabs), and File, Close's number is edit.h's */
#include "edit.h"
#define NOCALENDAR
#endif

/* --------------------- the main menu --------------------- */
DEFMENU(MainMenu)
    /* --------------- the File popdown menu ----------------*/
    POPDOWN( "~File",  PrepFileMenu, "Commands for manipulating files" )
        SELECTION( "~New",        ID_NEW,     CTRL_N, 0) /* 0.7a */
        SELECTION( "~Open...",    ID_OPEN,    CTRL_O, 0) /* 0.7a */
        SEPARATOR
        SELECTION( "~Save",       ID_SAVE,    CTRL_S, INACTIVE) /* 0.7a */
        SELECTION( "Save ~as...", ID_SAVEAS,       0, INACTIVE)
        SELECTION( "~Close",      ID_CLOSE,        0, INACTIVE)
#if 0
/*      SELECTION( "D~elete",     ID_DELETEFILE,   0, INACTIVE) */
#endif
        SEPARATOR
#ifndef OODOS2
        SELECTION( "~Print",      ID_PRINT,        0, INACTIVE)
        SELECTION( "P~rinter setup...", ID_PRINTSETUP, 0, 0)
        SEPARATOR
        SELECTION( "~DOS Shell",  ID_DOS,          0, 0)
#endif
        SELECTION( "E~xit",       ID_EXIT,     ALT_X, 0)
    ENDPOPDOWN

    /* --------------- the Edit popdown menu ----------------*/
    POPDOWN( "~Edit", PrepEditMenu, "Commands for editing files" )
#ifdef HOOKKEYB
        SELECTION( "~Undo",      ID_UNDO,  ALT_BS,    INACTIVE)
#else
        SELECTION( "~Undo",      ID_UNDO,  CTRL_Z,    INACTIVE)
#endif
#ifdef OODOS2
        /* (the OO-2's port, hw/future/undo.md) D-Flat's redo */
        SELECTION( "Red~o",      ID_REDO,  CTRL_Y,    INACTIVE)
#endif
        SEPARATOR
        SELECTION( "Cu~t",       ID_CUT,   CTRL_X, INACTIVE)
        SELECTION( "~Copy",      ID_COPY,  CTRL_C,  INACTIVE)
        /* ^-- must handle ^C / ^Break as "ignore" to use this */
        SELECTION( "~Paste",     ID_PASTE, CTRL_V, INACTIVE)
        SEPARATOR
        SELECTION( "Cl~ear",     ID_CLEAR, 0,         INACTIVE)
        SELECTION( "~Delete",    ID_DELETETEXT, DEL,  INACTIVE)
        SEPARATOR
        SELECTION( "Pa~ragraph", ID_PARAGRAPH,  ALT_P,INACTIVE)
#ifndef OODOS2
        /* new 0.7d stuff follows: */
        SELECTION( "Upc~ase Block", ID_UPCASE, 0,     INACTIVE)
        SELECTION( "Do~wncase Block", ID_DOWNCASE, 0, INACTIVE)
        SELECTION( "Stats of ~Block", ID_WORDCOUNT, 0, 0)
#endif
    ENDPOPDOWN

    /* --------------- the Search popdown menu ----------------*/
    POPDOWN( "~Search", PrepSearchMenu, "Search and replace text" )
        SELECTION( "~Find", ID_SEARCH,      CTRL_F,    INACTIVE)
       			/* *** CTRL_F added 0.7c, see also editbox.c *** */
        SELECTION( "~Next",      ID_SEARCHNEXT,  F3,   INACTIVE)
        SELECTION( "~Replace",ID_REPLACE,     0,    INACTIVE)
    ENDPOPDOWN

#ifndef OODOS2
    /* ------------ the Utilities popdown menu --------------- */
    POPDOWN( "~Utilities", NULL, "Utility programs" )
#ifndef NOCALENDAR
        SELECTION( "~Calendar",   ID_CALENDAR,     0,   0)
#endif
#if WITH_ASCIITAB
        SELECTION( "~ASCII Table",   ID_ASCIITAB,     0,   0)	/* new 0.7c */
#endif
    ENDPOPDOWN
#endif

    /* ------------- the Options popdown menu ---------------*/
    POPDOWN( "~Options", NULL, "Commands for setting editor and display options" )
        SELECTION( "~Display...",   ID_DISPLAY,     0,      0 )
        SEPARATOR
#ifdef INCLUDE_LOGGING
        SELECTION( "~Log messages", ID_LOG,     ALT_L,      0 )
        SEPARATOR
#endif
        SELECTION( "~Insert",       ID_INSERT,     INS, TOGGLE)
#ifdef OODOS2
        /* (oodos#11) Off, Soft or Hard, a cascade */
        SELECTION( "~Wrap",         ID_WRAPMENU,    0,  CASCADED)
#else
        SELECTION( "~Word wrap",    ID_WRAP,        0,  TOGGLE)
#endif
        SELECTION( "~Tabs ( )",     ID_TABS,        0,  CASCADED)
        SEPARATOR
        SELECTION( "~Save options", ID_SAVEOPTIONS, 0,      0 )
    ENDPOPDOWN

    /* --------------- the Window popdown menu --------------*/
    POPDOWN( "~Window", PrepWindowMenu, "Select/close document windows" )
#ifdef OODOS2
        /* (the OO-2's port, hw/future/dflat-compare.md) D-Flat's arranging
           commands (Cascade by A: C is Close all's); D-Flat finds the slots
           below by their commands */
        SELECTION(  "Tile ~side by side", ID_TILESIDE, SHIFT_F4, 0)
        SELECTION(  "Tile s~tacked",      ID_TILESTACK,       0, 0)
        SELECTION(  "C~ascade",           ID_CASCADE,         0, 0)
        SEPARATOR
        /* (the OO-2's port, hw/future/dflat-compare.md) D-Flat's Compare,
           and its commands while comparing */
        SELECTION(  "Co~mpare...",          ID_COMPARE,         0, 0)
        SELECTION(  "~Next difference",     ID_NEXTDIFF,   ALT_DN, 0)
        SELECTION(  "~Previous difference", ID_PREVDIFF,   ALT_UP, 0)
        /* (milestone C) the current difference copied across */
        SELECTION(  "Copy to the ~right",   ID_COPYTORIGHT, ALT_SHIFT_RIGHT, 0)
        SELECTION(  "Copy to the ~left",    ID_COPYTOLEFT,  ALT_SHIFT_LEFT,  0)
        SELECTION(  "~End compare",         ID_ENDCOMPARE,      0, 0)
        SEPARATOR
#endif
        SELECTION(  NULL,  ID_CLOSEALL, 0, 0)
        SEPARATOR
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
#ifdef OODOS2
        /* (the OO-2's port) More Windows by O: Compare takes M, as in Basic */
        SELECTION(  "M~ore Windows...", ID_MOREWINDOWS, 0, 0)
#else
        SELECTION(  "~More Windows...", ID_MOREWINDOWS, 0, 0)
#endif
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
    ENDPOPDOWN

    /* --------------- the Help popdown menu ----------------*/
    POPDOWN( "~Help", NULL, "Get help...really." )
        SELECTION(  "~Help for help...",  ID_HELPHELP,  0, 0 )
        SELECTION(  "~Extended help...",  ID_EXTHELP,   0, 0 )
        SELECTION(  "~Keys help...",      ID_KEYSHELP,  0, 0 )
        SELECTION(  "Help ~index...",     ID_HELPINDEX, 0, 0 )
#ifdef OODOS2
        /* (oodos#9) HELP, every book on the system */
        SELECTION(  "A~ll help...",       ID_ALLHELP,   0, 0 )
#endif
        SEPARATOR
        SELECTION(  "~About...",          ID_ABOUT,     0, 0 )
    ENDPOPDOWN

#ifdef OODOS2
	/* ----- (oodos#11) cascaded pulldown from Wrap above: one of three ----- */
	CASCADED_POPDOWN( ID_WRAPMENU, NULL )
		SELECTION( "~Off",                ID_WRAPOFF,  0, TOGGLE)
		SELECTION( "~Soft (folded)",      ID_WRAPSOFT, 0, TOGGLE)
		SELECTION( "~Hard (as you type)", ID_WRAP,     0, TOGGLE)
    ENDPOPDOWN

#endif
	/* ----- cascaded pulldown from Tabs... above ----- */
	CASCADED_POPDOWN( ID_TABS, NULL )
#ifndef OODOS2
		SELECTION( "raw tabs ~0", ID_TAB0, 0, 0) /* -ea */
#endif
		SELECTION( "tab size ~2", ID_TAB2, 0, 0)
		SELECTION( "tab size ~4", ID_TAB4, 0, 0)
		SELECTION( "tab size ~6", ID_TAB6, 0, 0)
		SELECTION( "tab size ~8", ID_TAB8, 0, 0)
    ENDPOPDOWN

ENDMENU

#ifndef OODOS2
/* (the OO-2's port) the System Menu is the library's, D-Flat 20's */
/* ------------- the System Menu --------------------- */
DEFMENU(SystemMenu)
    POPDOWN("System Menu", NULL, NULL)
#ifdef INCLUDE_RESTORE
        SELECTION("~Restore",  ID_SYSRESTORE,  0,         0 )
#endif
        SELECTION("~Move",     ID_SYSMOVE,     0,         0 )
        SELECTION("~Size",     ID_SYSSIZE,     0,         0 )
#ifdef INCLUDE_MINIMIZE
        SELECTION("Mi~nimize", ID_SYSMINIMIZE, 0,         0 )
#endif
#ifdef INCLUDE_MAXIMIZE
        SELECTION("Ma~ximize", ID_SYSMAXIMIZE, 0,         0 )
#endif
        SEPARATOR
        SELECTION("~Close",    ID_SYSCLOSE,    CTRL_F4,   0 )
    ENDPOPDOWN
ENDMENU
#endif
