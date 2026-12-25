/*  FreeDOS Editor

*/

/* I N C L U D E S /////////////////////////////////////////////////////// */

#include "dflat.h"

#ifdef OODOS2
/* (the OO-2's port, hw/future/edit.md) OODOS's calls; Edit's own version
   (D-Flat's is the library's): Edit 1.0, OODOS's fork of FreeDOS Edit 0.7d
   (the owner, 2026-12-10); what Edit's copy of D-Flat had and oodos's
   hasn't, done here (edit.h) */
#include "os.h"
#include "edit.h"
#undef VERSION
#define VERSION "1.0"
#define EditorProc EditDocProc /* D-Flat 20's EDITOR class has the name */
#define NOCALENDAR
#define WITH_ASCIITAB 0
static BOOL ReadOnlyMode;      /* Edit's D-Flat kept it in cfg */
#define CFG_READONLY ReadOnlyMode
static char *strupr(char *s)
{
    char *cp;
    for (cp = s; *cp; cp++)
        *cp = toupper(*cp);
    return s;
}
#endif

/* D E F I N E S ///////////////////////////////////////////////////////// */

#ifndef OODOS2
#define CFG_READONLY cfg.ReadOnlyMode
#endif

#define CHARSLINE 80
/* the largest file EDIT opens. (The OO-2's port) LoadFile reads all of it
   (LoadWhole, within LOAD_MAX, 65,520); the edit box holds MAXTEXTLEN,
   65,000, which leaves room for typing and for tabs expanded */
#define EDIT_MAX 64000UL
#define LINESPAGE 66
/* define DELFILE to create a "delete file" menu item */

/* G L O B A L S ///////////////////////////////////////////////////////// */

extern DBOX PrintSetup;
char DFlatApplication[] = "Edit";
static char Untitled[] = "Untitled";
static int wndpos, /* LineStartsAt, StartLine, */ LineCtr, CharCtr;

/* P R O T O T Y P E S /////////////////////////////////////////////////// */

int classify_args(int, char *[], char *[], char *[]);
static int MemoPadProc(WINDOW, MESSAGE, PARAM, PARAM);
static void NewFile(WINDOW,char *);
#ifdef OODOS2
static void TooLong(char *);
#endif
static void SelectFile(WINDOW);
static void PadWindow(WINDOW, char *);
static void OpenPadWindow(WINDOW, char *,char *);
static BOOL LoadFile(WINDOW);
static void PrintPad(WINDOW);
static void SaveFile(WINDOW, int);
#ifdef DELFILE
static void DeleteFile(WINDOW);
#endif
static int EditorProc(WINDOW, MESSAGE, PARAM, PARAM);
static char *NameComponent(char *);
#ifdef OODOS2
static void ShowPosition(WINDOW);
#ifdef OODOS2
static void WrapMenu(void);             /* (oodos#11) */
static void WrapWindow(WINDOW);
static void WrapWindows(WINDOW);
#endif
#endif
static int PrintSetupProc(WINDOW, MESSAGE, PARAM, PARAM);
static void FixTabMenu(void);
#ifdef OODOS2
static void AllHelp(WINDOW);            /* (oodos#9) */
#endif

/* F U N C T I O N S ///////////////////////////////////////////////////// */

int classify_args(int argc, char *rawargs[], char *fileargs[], char *optargs[])
{
    int index, jndex, kndex;
    char *argptr;

    /* skip index=0, aka argv[0]==edit.exe */
    for (index=1,jndex=0,kndex=0;index<argc;index++)
        {
        argptr = rawargs[index];
#ifdef OODOS2
        /* (the OO-2's port) on OODOS a switch starts with '-', and a word
           starting with '/' is a path from the root (the owner, 2026-12-10) */
        if (*argptr == '-')
#else
        if (*argptr == '/')
#endif
            {
            argptr++;
            optargs[kndex++] = argptr;
            } /* end if. */
        else
            {
            fileargs[jndex++] = argptr;
            } /* end else. */

        } /* end for. */

   return kndex;

} /* end classify_args. */

#ifdef OODOS2
/* (the OO-2's port) argv[0] a file in Edit's bundle (D-Flat's config.c and
   decomp.c find Edit.cfg and Edit.hlp beside it, and OPTIONS.TXT is read
   beside it here). (OODOS 2.15, oodos#213) it is oocc's argv[0], the
   program's own file by PROC_PATH: a bundle's COMMAND.816, however EDIT
   was run and from wherever. Only when that is "" (an OODOS before 2.14,
   with no PROC_PATH) is the bundle guessed, as before: EDIT.APP in the
   current folder if it is there, as the shell looks first, else in
   SYSTEM:/System/Commands. The command line's words are oocc's too; Edit
   takes the first MAXARGS - 1 of them. */
#define MAXARGS 16
static char guess[64];

static char *edit_bundle(char *argv0)
{
    struct fs_info *fi;

    if (argv0 != NULL && *argv0 != '\0')
        return argv0;
    fi = DFcalloc(1, sizeof(struct fs_info));
    if (getcwd(guess, 24) != NULL && strlen(guess) < 24)	{
        if (guess[strlen(guess)-1] != '/')
            strcat(guess, "/");
        strcat(guess, "EDIT.APP");
        fi->len = sizeof(struct fs_info);
        fi->path = guess;
        if (fs_info(fi) != 0 || fi->kind != FSK_FOLDER)
            *guess = '\0';
    }
    else
        *guess = '\0';
    free(fi);
    if (*guess == '\0')
        strcpy(guess, "SYSTEM:/System/Commands/EDIT.APP");
    strcat(guess, "/COMMAND.816");
    return guess;
}

/* (OODOS 2.9, the font manager) OPTIONS.TXT in the bundle, beside Edit.cfg
   (D-Flat's CONFIG as bytes, which can't grow): a NAME=value a line, as
   Basic's. Edit's one name is FONT, the screen's font as Options, Display's
   Font list chose it ("Spleen 8x16"), empty for the console's. Read at the
   start, before the screen is taken; a font that can't be had (gone, or its
   file spoilt) is the console's, with no word. A name not known here, or a
   line with no "=", is passed over. Written by Options, Save options, with
   Edit.cfg. */
#define OPT_MAX 512

static char *optpath(void)
{
    static char path[DFP_PATHMAX];
    char *cp;

    strcpy(path, Argv[0]);
    cp = strrchr(path, '/');
    strcpy(cp != NULL ? cp + 1 : path, "OPTIONS.TXT");
    return path;
}

static void ReadOptions(void)
{
    static char b[OPT_MAX + 1];
    FILE *fp;
    char *p, *e, *v, *n;
    unsigned len;

    if ((fp = fopen(optpath(), "rb")) == NULL)
        return;
    len = fread(b, 1, OPT_MAX, fp);
    fclose(fp);
    b[len] = '\0';
    for (p = b; *p; p = e) {
        e = p + strcspn(p, "\r\n");
        if (*e)
            *e++ = '\0';
        if ((v = strchr(p, '=')) == NULL)
            continue;
        for (n = v; n > p && (n[-1] == ' ' || n[-1] == '\t'); n--)
            ;
        *n = '\0';
        while (*p == ' ' || *p == '\t')
            p++;
        for (v++; *v == ' ' || *v == '\t'; v++)
            ;
        for (n = v + strlen(v); n > v && (n[-1] == ' ' || n[-1] == '\t'); n--)
            ;
        *n = '\0';
        if (strcmp(strupr(p), "FONT") == 0 && *v)
            dfp_font(v);
    }
}

static void SaveOptions(void)
{
    FILE *fp = fopen(optpath(), "wb");

    if (fp != NULL) {
        fprintf(fp, "FONT=%s\r\n", dfp_fontname());
        fclose(fp);
    }
}

int main(int argc, char *argv[])
{
    WINDOW wnd;
    FILE *fp;
    static char *fileargs[MAXARGS], *optargs[MAXARGS];
    int n_options, n_files, index, help_flag=0;

    if (argc > MAXARGS)
        argc = MAXARGS;
    argv[0] = edit_bundle(argv[0]);
    Argv = argv;
#else
void main(int argc, char *argv[])
{
    WINDOW wnd;
    FILE *fp;
    char *fileargs[64], *optargs[64];
    int n_options, n_files, index, help_flag=0;
#endif

#ifdef OODOS2
    cfg.WordWrap = WRAP_OFF;    /* (oodos#11) wrapping off until Edit.cfg says otherwise */
#endif
    if (!LoadConfig()) {
        /* LoadConfig moved to early moment in 0.7b, fixes /B handling */
        cfg.ScreenLines = SCREENHEIGHT; /* use current height */
    }

    n_options = classify_args(argc, argv, fileargs, optargs);
    n_files = argc - n_options - 1; /* the (-)1 is argv[0] */

    for (index=0; index<n_options; index++)
        {
        if (optargs[index][0] == '?') help_flag=1;
        else if (optargs[index][0] == 'B' || optargs[index][0] == 'b')
            cfg.mono=1; /* "monochrome" color scheme */
        else if (optargs[index][0] == 'i' || optargs[index][0] == 'I')
            cfg.mono=2;	/* "reverse" color scheme */
        else if (optargs[index][0] == 'r' || optargs[index][0] == 'R')
#ifdef OODOS2
            ReadOnlyMode=TRUE;
#else
            CFG_READONLY=TRUE;
#endif
        else if (optargs[index][0] == 'H' || optargs[index][0] == 'h') {
            cfg.ScreenLines = (isEGA() || isVGA()) ? (isVGA() ? 50 : 43)
                : SCREENHEIGHT; /* improved in 0.7b */
            }
            /* 0.7a and before: cfg.ScreenLines = SCREENHEIGHT; */
        else
            {
#ifdef OODOS2
            printf("Invalid parameter - -%s\n", strupr(optargs[index]));
#else
            printf("Invalid parameter - /%s\n", strupr(optargs[index]));
#endif
#ifdef OODOS2
            return 1;
#else
            exit(1);
#endif
            }

        }

    if (help_flag)
        {
#ifdef OODOS2
        /* (the OO-2's port) '-' switches; no wildcards; -H has no effect */
        printf("Edit " VERSION " for OODOS, from FreeDOS Edit 0.7d.\n\n"
               "Syntax: EDIT [-B] [-I] [-R] [-?] [file(s)]\n"
               "  -B     Force monochrome mode\n"
               "  -I     Use inverse color scheme\n"
               "  -H     No effect: the screen is the terminal's size\n"
               "  -R     Open all files read-only\n"
               "  -?     Display this help message\n"
               "  [file] Specify file(s) to load: a name, a path\n"
               "         from the root (/...), or VOLUME:/...\n"
               );
#else
        printf("FreeDOS Editor    Version " VERSION ".\n\n"
               "Syntax: EDIT [/B] [/H] [/?] [file(s)]\n"
               "  /B     Force monochrome mode\n"
               "  /I     Use inverse color scheme\n"
               "  /H     Use 43/50 lines on EGA/VGA\n"
               "  /R     Open all files read-only\n"
               "  /?     Display this help message\n"
               "  [file] Specify file(s) to load.\n"
               "         Wildcards can be used here.\n"
               );
#endif
#ifdef OODOS2
        return 1;
#else
        exit(1);
#endif
        }

#ifdef OODOS2
    ReadOptions();
#endif
    if (!init_messages())
#ifdef OODOS2
        return 1;
#else
        return;
#endif

#ifdef ENABLEGLOBALARGV
    Argv = argv;
#endif

    /* (LoadConfig was called at this place in pre-0.7b versions) */

#ifdef OODOS2
#define EDITNAME "Edit "        /* (the OO-2's port) Edit 1.0 */
#else
#define EDITNAME "FreeDOS Edit "
#endif
    if (CFG_READONLY) {
        wnd = CreateWindow(APPLICATION, EDITNAME VERSION " (viewer mode)", 0, 0, -1, -1,
            &MainMenu, NULL, MemoPadProc, MOVEABLE | SIZEABLE | HASBORDER | MINMAXBOX | HASSTATUSBAR);
    } else {
        wnd = CreateWindow(APPLICATION, EDITNAME VERSION, 0, 0, -1, -1,
            &MainMenu, NULL, MemoPadProc, MOVEABLE | SIZEABLE | HASBORDER | MINMAXBOX | HASSTATUSBAR);
    }

    LoadHelpFile(DFlatApplication);
    SendMessage(wnd, SETFOCUS, TRUE, 0);

    /*  Load the files from args - if the file does not exist, open a new
        window.... */
    for (index=0;index<n_files;index++)
        {
        /*  Check if the file exists... */
        /* added by Eric: Do NOT try to open files with names */
        /* that contain wildcards, otherwise you may NewFile  */
        /* files with wildcards in their names. Sigh! 11/2002 */
        fp = NULL;
#ifdef OODOS2
        /* (the OO-2's port) no text mode */
        if (((strchr(fileargs[index],'*') == NULL)) && ((strchr(fileargs[index],'?') == NULL)) && ((fp = fopen(fileargs[index],"rb")) == NULL))
#else
        if (((strchr(fileargs[index],'*') == NULL)) && ((strchr(fileargs[index],'?') == NULL)) && ((fp = fopen(fileargs[index],"rt")) == NULL))
#endif
            {
#ifdef OODOS2
            /* (the OO-2's port) a new file by its whole path */
            /* (OODOS 2.15, oodos#238) a folder of it that isn't there
               (or is a file) said, as past 511 is, and no window opened */
            static char path[MAXPATH+1];
            int why = CreatePath(path, fileargs[index], TRUE, FALSE);
            if (!why)
                NewFile(wnd,path);
            else
                dfp_pathsaid(why, fileargs[index]);
#else
            NewFile(wnd,fileargs[index]);
#endif
            }
        else
            {
            if (fp != NULL)
                 fclose(fp);  /* don't leave open file handle [from test if exists in above if] */

            PadWindow(wnd, fileargs[index]);
            }

        }

    while (dispatch_message());
#ifdef OODOS2
    return 0;
#endif

}

/* ------ open text files and put them into editboxes ----- */
#ifdef OODOS2
/* (the OO-2's port) one file, by its whole path: OODOS has no wildcards */
static void PadWindow(WINDOW wnd, char *FileName)
{
    static char path[MAXPATH+1];

    int why = CreatePath(path, FileName, TRUE, FALSE);

    if (!why)
        OpenPadWindow(wnd, path, NULL);
    else
        dfp_pathsaid(why, FileName);    /* (oodos#238) */
}
#else
static void PadWindow(WINDOW wnd, char *FileName)
{
    int ax, criterr = 1;
    struct ffblk ff;
    char path[66];
    char *cp;

    CreatePath(path, FileName, FALSE, FALSE);
    cp = path+strlen(path);
    CreatePath(path, FileName, TRUE, FALSE);
    while (criterr == 1)
        {
        ax = findfirst(path, &ff, 0);
        criterr = TestCriticalError();
        }

    while (ax == 0 && !criterr)
        {
        strcpy(cp, ff.ff_name);
        OpenPadWindow(wnd, path,NULL);
        ax = findnext(&ff);
        }

}
#endif

/* ------- window processing module for the Edit application window ----- */
static int MemoPadProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    int rtn;

    switch (msg)
        {
        case CREATE_WINDOW:
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            if (cfg.InsertMode)
                SetCommandToggle(&MainMenu, ID_INSERT);

#ifdef OODOS2
            WrapMenu();
#else
            if (cfg.WordWrap)
                SetCommandToggle(&MainMenu, ID_WRAP);
#endif

            FixTabMenu();
            return rtn;
        case COMMAND:
	    switch ((int)p1)
                {
		case ID_NEW:
		    NewFile(wnd,NULL);
		    return TRUE;
		case ID_OPEN:
		    SelectFile(wnd);
		    return TRUE;
		case ID_SAVE:
		    SaveFile(inFocus, FALSE);
		    return TRUE;
		case ID_SAVEAS:
		    SaveFile(inFocus, TRUE);
		    return TRUE;
                case ID_CLOSE:
                    SendMessage(inFocus, CLOSE_WINDOW, 0, 0);
                    SkipApplicationControls();
                    return TRUE;
#ifdef DELFILE
                case ID_DELETEFILE:
		    DeleteFile(inFocus);
		    return TRUE;
#endif
#ifndef OODOS2
                /* (the OO-2's port) no printer */
                case ID_PRINTSETUP:
                    DialogBox(wnd, &PrintSetup, TRUE, PrintSetupProc);
                    return TRUE;
		case ID_PRINT:
		    PrintPad(inFocus);
		    return TRUE;
#endif
                case ID_EXIT: 
                    break;
#ifdef OODOS2
                /* (OODOS 2.9) OPTIONS.TXT, then D-Flat's Edit.cfg */
                case ID_SAVEOPTIONS:
                    SaveOptions();
                    break;
                /* (oodos#11) Options, Wrap: Off, Soft or Hard, in every
                   document window */
                case ID_WRAPOFF:
                case ID_WRAPSOFT:
                case ID_WRAP:
                    cfg.WordWrap = (int)p1 == ID_WRAP ? WRAP_HARD :
                        (int)p1 == ID_WRAPSOFT ? WRAP_SOFT : WRAP_OFF;
                    WrapMenu();
                    WrapWindows(wnd);
                    return TRUE;
#else
                case ID_WRAP:
                    cfg.WordWrap = GetCommandToggle(&MainMenu, ID_WRAP);
		    return TRUE;
#endif
                case ID_INSERT:
                    cfg.InsertMode = GetCommandToggle(&MainMenu, ID_INSERT);
                    return TRUE;
#ifndef OODOS2
		/* (the OO-2's port) raw tabs are Edit's D-Flat's */
		case ID_TAB0:
		    cfg.Tabs = 1; /* type-through TAB char mode -ea */
                    FixTabMenu(); /* show current value in tab menu */
		    return TRUE;
#endif
                case ID_TAB2:
                    cfg.Tabs = 2;
                    FixTabMenu(); /* show current value in tab menu */
		    return TRUE;
                case ID_TAB4:
                    cfg.Tabs = 4;
                    FixTabMenu();
		    return TRUE;
                case ID_TAB6:
                    cfg.Tabs = 6; 
                    FixTabMenu();
		    return TRUE;
                case ID_TAB8:
                    cfg.Tabs = 8;
                    FixTabMenu();
		    return TRUE;
#ifndef NOCALENDAR
                case ID_CALENDAR:
                    Calendar(wnd); 
                    return TRUE;
#endif
#if WITH_ASCIITAB			/* new 0.7c */
                case ID_ASCIITAB:
                    Asciitable(wnd); 
                    return TRUE;
#endif
#ifdef OODOS2
		case ID_ALLHELP:
		    AllHelp(wnd);
		    return TRUE;
#endif
		case ID_ABOUT:
#ifdef OODOS2
		    /* (the OO-2's port) Edit 1.0: where it came from */
		    MessageBox("About Edit",
		        "           Edit " VERSION " for OODOS\n"
		        "\n"
		        " Forked from FreeDOS Edit 0.7d, by\n"
		        " Shaun Raven, Joe Cosentino, Eric Auer,\n"
		        " Jeremy Davis and Patric Rufflar.\n"
		        "\n"
		        " Built on D-Flat, by Al Stevens, first\n"
		        " published in Dr. Dobb's Journal.\n"
		        "\n"
		        " Under the GNU GPL, version 2.");
		    return TRUE;
#else
		    {
		    char aboutMsg [] =
		               "          FreeDOS Edit           \n"
                               "          Version @              \n"
                               "                                 \n"
                               "   FreeDOS Edit is based on the  \n"
                               "   D-Flat application published  \n"
                               "   in Dr. Dobb's Journal.        \n"
                               "                                 \n"
                               "    컴컴컴컴컴컴컴컴컴컴컴컴�    \n"
                               "                                 \n"
                               "FreeDOS Edit is a clone of MS-DOS\n"
                               "editor for the FreeDOS Project   \n"
                               "Released under the GNU GPL License";
                    if (strchr(aboutMsg,'@') != NULL)
                        strncpy(strchr(aboutMsg,'@'), VERSION,
                            strlen(VERSION));
                        /* intentionally not terminating after VERSION! */
                    MessageBox("About FreeDOS Edit", aboutMsg);
                    }
		    return TRUE;
#endif
		default:
		    break;

                }
	    break;
	default:
	    break;
        }

    return DefaultWndProc(wnd, msg, p1, p2);

}

/* The New command. Open an empty editor window */
#ifdef OODOS2
/* (oodos#9) Help, All help...: HELP run as a child, with no word, so that it opens its index of every book on the
 * system on the whole screen (hw/future/help-system.md, section 7). The screen and the keyboard are given up for it
 * and taken again when it ends, the windows drawn again and the one in focus given it back, as Basic does for a run.
 * Nothing of the documents changes meanwhile. If the screen can't be had again, nothing is drawn (the program's end
 * gives all back). */
static void AllHelp(WINDOW wnd)
{
    WINDOW was = inFocus;
    unsigned e, code = 0, how = 0;

    dfp_close();
    e = proc_run("SYSTEM:/System/Commands/HELP.816", "", &code, &how);
    if (!dfp_open())
        return;
    SendMessage(wnd, SHOW_WINDOW, 0, 0);
    if (was != NULL)
        SendMessage(was, SETFOCUS, TRUE, 0);
    if (e)
        ErrorMessage("HELP couldn't be run");
}
#endif

static void NewFile(WINDOW wnd, char *FileName)
{
    OpenPadWindow(wnd, Untitled,FileName);
}

#ifdef OODOS2
/* (OODOS 2.15, oodos#229) a file whose whole path would be longer than OODOS's
   511 characters (or in a folder whose own path is): said, and not opened or
   saved, never cut short to name another */
static void TooLong(char *name)
{
    dfp_pathsaid(CP_TOOLONG, name);     /* (oodos#238) D-Flat's port says it, as its dialog does */
}
#endif

/* --- The Open... command. Select a file  --- */
#ifdef OODOS2
/* (the OO-2's port) a name the dialogs gave made whole, the current folder's
   (where the dialog left it): a window's file is kept by its whole path.
   (OODOS 2.15, oodos#229) FALSE, and said, if that would be longer than 511
   characters, or the current folder can't be said: never cut short. */
static BOOL WholePath(char *path, char *name)
{
    unsigned n;

    if (getcwd(path, MAXPATH) == NULL)
        *path = '\0';
    n = strlen(path);
    if (n && path[n-1] != '/')
        path[n++] = '/';
    if (n == 0 || n + strlen(name) > MAXPATH - 1u)
        {
        TooLong(name);
        return FALSE;
        }
    strcpy(path + n, name);
    return TRUE;
}
#endif

static void SelectFile(WINDOW wnd)
{
#ifdef OODOS2
    static char FileName[MAXPATH+1], name[256];

    if (OpenFileDialogBox("*", name) && WholePath(FileName, name))
        {
#else
    char FileName[64];

    if (OpenFileDialogBox("*.*", FileName))
        {
#endif
        /* See if the document is already in a window */
	WINDOW wnd1 = FirstWindow(wnd);

        while (wnd1 != NULL)
            {
	    if (stricmp(FileName, wnd1->extension) == 0)
                {
		SendMessage(wnd1, SETFOCUS, TRUE, 0);
		SendMessage(wnd1, RESTORE, 0, 0);
		return;
                }

            wnd1 = NextWindow(wnd1);
            }

        OpenPadWindow(wnd, FileName,NULL);
        }

}

/* --- open a document window and load a file --- */
static void OpenPadWindow(WINDOW wnd, char *FileName,char *NewFileName)
{
    static WINDOW wnd1 = NULL;
    WINDOW wwnd;
#ifdef OODOS2
    /* (the OO-2's port) OODOS's FS_INFO for stat() */
    static struct fs_info sb;
#define st_size length
#else
    struct stat sb;
#endif
    char *Fname = FileName, *ermsg;
/*	char *Fnewname = NewFileName; */ /* ??? why is this here, not used */

    if (strcmp(FileName, Untitled))
        {
#ifdef OODOS2
	sb.len = sizeof sb;
	sb.handle = 0;
	sb.path = FileName;
	if (fs_info(&sb) != 0 || sb.kind != FSK_FILE)
#else
	if (stat(FileName, &sb))
#endif
            {
	    ermsg = DFmalloc(strlen(FileName)+20);
	    strcpy(ermsg, "No such file:\n");
	    strcat(ermsg, FileName);
	    ErrorMessage(ermsg);
	    free(ermsg);
	    return;
            }

	Fname = NameComponent(FileName);

        /* check file size */
        if (sb.st_size > EDIT_MAX)
            {
            ermsg = DFmalloc(strlen(FileName)+100); /* alloc fixed 0.7a */
	    strcpy(ermsg, "File too large for this version of Edit:\n");
	    strcat(ermsg, FileName);
	    ErrorMessage(ermsg);
	    free(ermsg);
	    return;
            }

        } /* actual filename given */

#ifdef OODOS2
    /* (the OO-2's port) busy: the hourglass, and the status bar says why */
    wwnd = WatchIconMessage(NewFileName == NULL && strcmp(FileName, Untitled)
        ? "Loading..." : "Busy...");
#else
    wwnd = WatchIcon();
#endif
    wndpos += 2;
    if (NewFileName != NULL)
        Fname = NameComponent(NewFileName);

    if (wndpos == 20)
        wndpos = 2;

    wnd1 = CreateWindow(EDITBOX,
		Fname,
		(wndpos-1)*2, wndpos, 10, 40,
		NULL, wnd, EditorProc,
		SHADOW     |
		MINMAXBOX  |
		CONTROLBOX |
		VSCROLLBAR |
		HSCROLLBAR |
		MOVEABLE   |
		HASBORDER  |
		SIZEABLE   |
                MULTILINE);

    if (CFG_READONLY)		/* new feature in 0.7b */
        AddAttribute(wnd1, READONLY);
        /* needed because ReadOnlyMode must not make ALL text */
        /* entry fields read only, only EDITBOXes become r/o! */

    /* suggested code change to ix saveas bug -
       contrib: James Sandys-Lumsdaine 

    OLD CODE SEGMENT! 

    if (strcmp(FileName, Untitled))    {
	wnd1->extension = DFmalloc(strlen(FileName)+1);
	strcpy(wnd1->extension, FileName);
	LoadFile(wnd1);
    }

    NEW CODE SEGMENT!
    */

    if (NewFileName != NULL)
        {
	/* Either a command line new file or one that's on the 
	disk to load - Either way, must set the extension
	to the given filename */

	wnd1->extension = DFmalloc(strlen(NewFileName) + 1);
	strcpy(wnd1->extension,NewFileName);
        }
#ifdef OODOS2
    /* (the OO-2's port) an untitled window has no file: nothing copied to
       its extension, which is NULL (DOS let the copy go to address 0) */
    else if (!strcmp(FileName,Untitled))
        SendMessage(wnd1, SETTEXT, (PARAM) "", 0);
#endif
    else
        {
        if (strcmp(FileName,Untitled))
            wnd1->extension = DFmalloc(strlen(FileName)+1);

	strcpy(wnd1->extension, FileName);
#ifdef OODOS2
	/* (the OO-2's port) a file not loaded whole: no window left with
	   part of it, or none of it, to be saved over the file */
	if (!LoadFile(wnd1))
	    {
	    SendMessage(wnd1, CLOSE_WINDOW, 0, 0);
	    SendMessage(wwnd, CLOSE_WINDOW, 0, 0);
	    return;
	    }
#else
	LoadFile(wnd1); /* Only load if not a new file */
#endif
        }

    SendMessage(wwnd, CLOSE_WINDOW, 0, 0);
    SendMessage(wnd1, SETFOCUS, TRUE, 0);
    SendMessage(wnd1, MAXIMIZE, 0, 0); 

}

#ifdef OODOS2
/* (the OO-2's port) the load's buffer grown by doubling, not by each line's
   1 KB: a realloc copies what was read so far, so a line at a time cost the
   square of the file's size. Its size is kept in *cap; 0 if `need` is more
   than the 16-bit size can hold */
#define LOAD_MAX 0xFFF0U
static char *LoadRoom(char *Buf, unsigned int *cap, unsigned long need)
{
    unsigned long c;
    if (need <= *cap)
        return Buf;
    if (need > LOAD_MAX)
        return NULL;
    c = *cap ? (unsigned long)*cap * 2 : 4096UL;
    if (c < need)
        c = need;
    if (c > LOAD_MAX)
        c = LOAD_MAX;
    *cap = (unsigned int)c;
    return DFrealloc(Buf, *cap);
}

/* (the OO-2's port) the file read whole, at once, then taken a line at a
   time as fgets would give it: fgets cost about 2 ms a line. Up to EDIT_MAX
   bytes, and one more to know the file is larger (grown since its size was
   checked): LOAD_OK, or LOAD_LARGE or LOAD_ERROR, never part of it unsaid.
   (Through 2.7 it asked for 4 KB more each time, which LOAD_MAX refused past
   61,440 bytes, and stopped there saying nothing.) */
#define LOAD_OK    0
#define LOAD_LARGE 1
#define LOAD_ERROR 2
static char *LoadText;
static unsigned int LoadLen, LoadAt;

static int LoadWhole(FILE *fp)
{
    unsigned int cap = 0, n, want;
    char *grown;
    LoadText = NULL;
    LoadLen = LoadAt = 0;
    for (;;)
        {
        want = 4096;
        if ((unsigned long)LoadLen+want > EDIT_MAX+1)
            want = (unsigned int)(EDIT_MAX+1 - LoadLen);
        if ((grown = LoadRoom(LoadText, &cap, (unsigned long)LoadLen+want)) == NULL)
            return LOAD_LARGE;	/* (not reached: EDIT_MAX+1 is within LOAD_MAX) */
        LoadText = grown;
        n = fread(LoadText+LoadLen, 1, want, fp);
        LoadLen += n;
        if (LoadLen > EDIT_MAX)
            return LOAD_LARGE;
        if (n < want)
            return ferror(fp) ? LOAD_ERROR : LOAD_OK;
        }
}

/* (the OO-2's port) why a file wasn't loaded, said with its name */
static void LoadFailed(WINDOW wnd, const char *why)
{
    char *ermsg = DFmalloc(strlen(wnd->extension)+strlen(why)+4);
    strcpy(ermsg, why);
    strcat(ermsg, ":\n");
    strcat(ermsg, wnd->extension);
    ErrorMessage(ermsg);
    free(ermsg);
}

static char *LoadGets(char *dst, unsigned int max)
{
    unsigned int n = LoadLen - LoadAt;
    char *nl;
    if (n == 0)
        return NULL;
    if (n > max-1)
        n = max-1;
    if ((nl = memchr(LoadText+LoadAt, '\n', n)) != NULL)
        n = (unsigned int)(nl - (LoadText+LoadAt)) + 1;
    memcpy(dst, LoadText+LoadAt, n);
    dst[n] = '\0';
    LoadAt += n;
    return dst;
}
#endif

/* --- Load the notepad file into the editor text buffer --- */
/* (the OO-2's port) FALSE if the file wasn't loaded whole: what went wrong
   said, and nothing put in the window */
static BOOL LoadFile(WINDOW wnd)
{
    char *Buf = NULL;
    unsigned int recptr = 0;
    FILE *fp;
#ifdef OODOS2
    unsigned int cap = 0;   /* (the OO-2's port) Buf's size */
    unsigned int lines = 0;
    char *grown;
    int loaded;
    BOOL toolarge = FALSE;  /* (more than the window holds, tabs expanded) */
#endif

    if (!strcmp(wnd->extension, Untitled))
    {
      SendMessage(wnd, SETTEXT, (PARAM) "", 0); /* fill with empty string */
      /* could show a messagebox of some kind here */
      return TRUE;
    } /* not a real file load */

#ifdef OODOS2
    /* (the OO-2's port) OODOS has no text mode: the CRs dropped below */
    if ((fp = fopen(wnd->extension, "rb")) != NULL)
#else
    if ((fp = fopen(wnd->extension, "rt")) != NULL) /* why "t"ext mode? */
#endif
    {
        /* (could use ExpandTabs() here alternatively!?) */
        int expandTabs = -1;
        int theColumn = 0;
        unsigned int i;
        unsigned int rmax;
#ifdef OODOS2
        if ((loaded = LoadWhole(fp)) != LOAD_OK)
            {
            fclose(fp);
            free(LoadText);
            LoadText = NULL;
            LoadFailed(wnd, loaded == LOAD_LARGE
                ? "File too large for this version of Edit"
                : "Could not read the whole file");
            return FALSE;
            }
        while (LoadAt < LoadLen)
#else
        while (!feof(fp))
#endif
        {
#ifdef OODOS2
            /* (the OO-2's port) messages let flow every 16 lines, not each
               one; the buffer grown by doubling (LoadRoom) */
            if ((lines++ & 15) == 0)
                handshake();
            rmax = 1024;
            if ((grown = LoadRoom(Buf, &cap, (unsigned long)recptr+rmax)) == NULL)
                {
                toolarge = TRUE;	/* (no more fits in 64 KB: only
                                           when tabs were expanded) */
                break;
                }
            Buf = grown;
            LoadGets(Buf+recptr, 512);		/* (no area to clear: the
                                                   tabs' expansion below
                                                   reads to the line's 0) */
#else
            handshake();			/* let messages flow */
            rmax = 1024;
            Buf = DFrealloc(Buf, recptr+rmax);	/* inflate buffer */
            memset(Buf+recptr, 0, rmax);	/* clear new area */
            fgets(Buf+recptr, 512, fp);		/* read more data */
#endif
#ifdef OODOS2
            {   /* a line's CR LF, or a lone CR, to LF */
                char *cr;
                while ((cr = strchr(Buf+recptr, '\r')) != NULL)
                    {
                    if (cr[1] == '\n' || cr[1] == '\0')
                        memmove(cr, cr+1, strlen(cr+1)+1);
                    else
                        *cr = '\n';
                    }
            }
#endif
            if ( (expandTabs == -1) && (cfg.Tabs > 1) &&
                 (strchr(Buf+recptr,'\t') != NULL) )
            {
                char tMsg[200];
                sprintf(tMsg,"Tabs detected in\n%s\nExpand them at tab width %d?",
                    (strlen(wnd->extension)>120) ? "file" : wnd->extension,
                    cfg.Tabs);
                expandTabs = (YesNoBox(tMsg))
                   ? 1 : 0;
            }
#ifdef OODOS2
            /* (the OO-2's port) a line with no tab to expand: only its
               column kept, not each character looked at */
            if (expandTabs != 1 || strchr(Buf+recptr, '\t') == NULL)
            {
                char *nl = strrchr(Buf+recptr, '\n');
                theColumn = nl ? (int)strlen(nl+1)
                               : theColumn + (int)strlen(Buf+recptr);
            }
            else
#endif
            for (i=0; Buf[recptr+i]; i++)
            {
                switch (Buf[recptr+i])
                {
                    case '\r':
                    case '\n':
                        theColumn = 0;
                        break;
                    /* backspace intentionally not handled */
                    case '\t':
                        if (expandTabs == 1)
                        {
	                    if ((strlen(Buf+recptr)+cfg.Tabs+8 /* 5 */) >= rmax)
	                    /* changed extra offset from 5 to 8 for 0.7b */
        	            {
                	        rmax += 512;
#ifdef OODOS2
	                        if ((grown = LoadRoom(Buf, &cap, (unsigned long)recptr+rmax)) == NULL)
	                        {
	                            toolarge = TRUE;	/* (no more fits) */
	                            break;
	                        }
	                        Buf = grown;
#else
	                        Buf = DFrealloc(Buf, recptr+rmax);
        	                memset(Buf+recptr+rmax-512, 0, 512);
#endif
                	    };
                            {   /* limit scope of j */
                                int j = cfg.Tabs - (theColumn % cfg.Tabs);
                                /* move by dist. to next tab, pad with ' ' */
/* BROKEN 0.7a version:
                                strcpy(Buf+recptr+i+j, Buf+recptr+i+1);
 */ /* Fixed 0.7b version: */
#ifdef OODOS2
				/* (the OO-2's port) the rest of the line moved,
				   its 0 with it, not the whole 1 KB area */
				memmove(Buf+recptr+i+j, Buf+recptr+i+1,
				    strlen(Buf+recptr+i+1)+1);
#else
				memmove(Buf+recptr+i+j, Buf+recptr+i+1, rmax-i-j);
#endif
/* end of 0.7b fix */
                                /* ... +1 as we do not copy the \t itself */
                                memset(Buf+recptr+i, ' ', j);
                                theColumn += j;
                                i += j; /* do not read padding again */
                                i--;	/* because of i++ in the loop */
                            };
                        } else
                            theColumn++; /* do not expand */
                        break;
                    default:
                        theColumn++;
                } /* switch */
            } /* for */
#ifdef OODOS2
            if (toolarge)
                break;
#endif
            recptr += strlen(Buf+recptr);	/* add read-len */
        } /* while not eof */

	fclose(fp);
#ifdef OODOS2
        free(LoadText);
        LoadText = NULL;
        /* (the text, tabs expanded, more than the edit box holds: its
           SETTEXT would refuse it, leaving the window empty) */
        if (toolarge || recptr > wnd->MaxTextLength)
            {
            free(Buf);
            LoadFailed(wnd, "File too large for this version of Edit\n"
                            "once its tabs are expanded");
            return FALSE;
            }
        if (Buf == NULL)	/* (an empty file: no line was read) */
            Buf = DFcalloc(1, 1);
#endif
        if (Buf != NULL)
        {
            SendMessage(wnd, SETTEXT, (PARAM) Buf, 0); /* paste read text */
            free(Buf); /* buffer no longer needed */
        }
        /* else ran out of memory? */

    }
    else
    {
        char fMsg[200];
        sprintf(fMsg,"Could not load %s",
                    (strlen(wnd->extension)>120) ? "file" : wnd->extension);
        ErrorMessage(fMsg);
        return FALSE;
    }
    return TRUE;
}

#ifndef OODOS2
/* ------- print a character -------- */
static void PrintChar(FILE *prn, int c)
{
    int i;
    if (c == '\n' || CharCtr == cfg.RightMargin)
        {
        fputs("\r\n", prn);
        LineCtr++;
        if (LineCtr == cfg.BottomMargin)
            {
            fputc('\f', prn);
            for (i = 0; i < cfg.TopMargin; i++)
                fputc('\n', prn);

            LineCtr = cfg.TopMargin;
            }

        CharCtr = 0;
        if (c == '\n')
            return;

        }

    if (CharCtr == 0)
        {
        for (i = 0; i < cfg.LeftMargin; i++)
            {
            fputc(' ', prn);
            CharCtr++;
            }

	}

    CharCtr++;
    fputc(c, prn);

}

/* --- print the current notepad --- */
static void PrintPad(WINDOW wnd)
{
	if (*cfg.PrinterPort)   {
		FILE *prn;
		if ((prn = fopen(cfg.PrinterPort, "wt")) != NULL)       {
			long percent;
			BOOL KeepPrinting = TRUE;
		    unsigned char *text = GetText(wnd);
			unsigned oldpct = 100, cct = 0, len = strlen(text);
			/* the ONLY place where slidebox is used right now: */
			WINDOW swnd = SliderBox(20, GetTitle(wnd), "Printing");
		/* ------- print the notepad text --------- */
			LineCtr = CharCtr = 0;
			while (KeepPrinting && *text)   {
				PrintChar(prn, *text++);
				percent = ((long) ++cct * 100) / len;
				if ((int) percent != oldpct)    {
					oldpct = (int) percent;
					KeepPrinting = SendMessage(swnd, PAINT, 0, oldpct);
				}
		}
			if (KeepPrinting)
				/* ---- user did not cancel ---- */
				if (oldpct < 100)
					SendMessage(swnd, PAINT, 0, 100);
			/* ------- follow with a form feed? --------- */
			if (YesNoBox("Form Feed?"))
			fputc('\f', prn);
			fclose(prn);
		}
		else
			ErrorMessage("Cannot open printer file");
	}
	else
		ErrorMessage("No printer selected");
}
#endif

#ifdef OODOS2
/* (the OO-2's port) the text written to the file open at SaveHandle, each
   line ended by CR LF, the last too: 1 if all was written, else 0 (as
   fwrite's one item). The lines are gathered in a buffer with room for the
   whole text, up to 32 KB (D-Flat's dfp_crlf), which FS_WRITE writes when it
   is full and at the end: one write, or a few for a large file. Through
   stdio each line was a write of its own (fopen's stream is line-buffered),
   some 0.12 s each, so 200 lines took 25 s to save (OODOS 2.7). With no
   memory for the buffer, a smaller one */
static unsigned SaveHandle;
static char SaveSmall[256];

static int SaveOut(char *buf, unsigned n)
{
    unsigned done;

    return fs_write(SaveHandle, buf, n, &done) == 0 && done == n;
}

static size_t WriteText(char *t)
{
    unsigned long r;
    unsigned len, cap, n = 0;
    char *buf, last;
    int ok = 1;

    if (t == NULL)
        return 1;
    len = strlen(t);
    last = len != 0 ? t[len - 1] : '\n';
    /* at most twice the text (every character a line's end), and the last
       line's CR LF */
    r = 2ul * len + 2;
    cap = r > 32767 ? 32767 : (unsigned) r;
    while ((buf = malloc(cap)) == NULL && cap > sizeof SaveSmall)
        cap /= 2;
    if (buf == NULL)
        {
        buf = SaveSmall;
        cap = sizeof SaveSmall;
        }
    while (ok && *t)
        {
        r = dfp_crlf(buf + n, t, cap - n);
        n += (unsigned) r;
        t += (unsigned) (r >> 16);
        if (*t || cap - n < 2)
            {
            ok = SaveOut(buf, n);
            n = 0;
            }
        }
    if (ok && last != '\n')
        {
        buf[n++] = '\r';               /* the last line, without its LF */
        buf[n++] = '\n';
        }
    if (ok && n != 0)
        ok = SaveOut(buf, n);
    if (buf != SaveSmall)
        free(buf);
    return ok ? 1 : 0;
}
#endif

/* ---------- save a file to disk ------------ */
static void SaveFile(WINDOW wnd, int Saveas)
{
#ifndef OODOS2
    FILE *fp;
#endif

    if (wnd->extension == NULL || Saveas) /* ask for new name? */
        {
#ifdef OODOS2
        static char FileName[MAXPATH+1], name[256];

	FileName[0] = 0;
	trySaveAgain:	/* moved label up in 0.7c */

        if (SaveAsDialogBox("*", NULL, name))
            {
            if (!WholePath(FileName, name))
                return;
#else
        char FileName[64];

	FileName[0] = 0;
	trySaveAgain:	/* moved label up in 0.7c */

        if (SaveAsDialogBox("*.*", NULL, FileName))
            {
#endif
            if (wnd->extension != NULL)
                free(wnd->extension);

            wnd->extension = DFmalloc(strlen(FileName)+1);
            strcpy(wnd->extension, FileName);
            AddTitle(wnd, NameComponent(FileName));
            SendMessage(wnd, BORDER, 0, 0);
            }
        else
            {
#ifdef OODOS2
            /* (OODOS 2.15, oodos#240) cancelled: back to the document as it
               was, quietly; the user chose it, and a box ate the next key */
            return;
#else
            ErrorMessage("No name given - not saved.");
            return; /* abort if no name provided by user */
#endif
            }
        }

    if (wnd->extension != NULL)	/* if there is a filename for the window */
        {
        WINDOW mwnd;
        /* trySaveAgain: */
        mwnd = MomentaryMessage("Saving...");

#ifdef OODOS2
        /* (the OO-2's port) each line written with CR LF, the last too:
           OODOS's text files' way, with no text mode to do it; the file
           opened and written by OODOS's calls, in one write (WriteText) */
        if (fs_open(wnd->extension, FSO_WRITE | FSO_CREATE | FSO_TRUNC,
                    &SaveHandle) == 0)
            {
            size_t howmuch = WriteText((char *) GetText(wnd));
            if (fs_close(SaveHandle) != 0)
                howmuch = 0;
#else
        if ((fp = fopen(wnd->extension, "wt")) != NULL)
            {
            /* could use CollapseTabs() here if user wants us to do so!? */
            size_t howmuch = strlen(GetText(wnd));
            howmuch = fwrite(GetText(wnd), howmuch, 1, fp); /* ONE item, SIZE howmuch */
            fclose(fp);
#endif
            SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
            if (howmuch != 1) /* ONE item actually written? */
                {
                if (YesNoBox("Ran out of disk space while saving. Try again?"))
                    {
                    Saveas = 1;	/* 0.7c: ask user for a new place for next try */
                    goto trySaveAgain;
                    }
                }
            else
#ifdef OODOS2
                {
                /* (the OO-2's port) the status line's "*" taken off now:
                   it was redrawn only when the cursor next moved, so a
                   save by Ctrl+S left it showing the text changed */
                wnd->TextChanged = FALSE;
                if (wnd == inFocus)
                    ShowPosition(wnd);
                }
#else
                wnd->TextChanged = FALSE;	/* give up */
#endif
            }
        else
            {
            char fMsg[200];
            SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
            sprintf(fMsg,"Could not save %s, try again?",
                    (strlen(wnd->extension)>120) ? "file" : wnd->extension);
            if (YesNoBox(fMsg))
                {
                Saveas = 1;	/* 0.7c: ask user for a new place for next try */
                goto trySaveAgain;
                }
            }
        } /* if any file loaded */
}

/* -------- delete a file ------------ */
#ifdef DELFILE
static void DeleteFile(WINDOW wnd)
{
    if (wnd->extension != NULL)    {
	if (strcmp(wnd->extension, Untitled))    {
	    char *fn = NameComponent(wnd->extension);
	    if (fn != NULL)    {
		char msg[150];
		sprintf(msg, "Delete %s?", (strlen(fn)>100) ? "file" : fn);
		if (YesNoBox(msg)) {
		    unlink(wnd->extension);
		    SendMessage(wnd, CLOSE_WINDOW, 0, 0);
		}
	    }
	}
    }
}
#endif

#ifdef OODOS2
/* (the OO-2's port) n in decimal at p, right-aligned in width columns, as
   sprintf's %Nd does for n >= 0; the end returned. oocc's sprintf took some
   6 ms of the machine's time for the status line, on every key */
static char *PutNumber(char *p, unsigned n, int width)
{
    char d[6];
    int i = 0;
    do {
        d[i++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    while (width-- > i)
        *p++ = ' ';
    while (i)
        *p++ = d[--i];
    return p;
}
#endif

#ifdef OODOS2
/* ------ (oodos#11) Options, Wrap: the one of three in use checked ------ */
static void WrapMenu(void)
{
    ClearCommandToggle(&MainMenu, ID_WRAPOFF);
    ClearCommandToggle(&MainMenu, ID_WRAPSOFT);
    ClearCommandToggle(&MainMenu, ID_WRAP);
    SetCommandToggle(&MainMenu, cfg.WordWrap == WRAP_SOFT ? ID_WRAPSOFT :
        cfg.WordWrap == WRAP_OFF ? ID_WRAPOFF : ID_WRAP);
}

/* ------ (oodos#11) a document window wrapped as Options, Wrap says: hard,
   D-Flat's word wrap as you type; soft, its lines folded on the screen ------ */
static void WrapWindow(WINDOW wnd)
{
    wnd->WordWrapMode = cfg.WordWrap == WRAP_HARD;
    SoftSet(wnd, cfg.WordWrap == WRAP_SOFT);
}

/* ------ (oodos#11) ... every document window, drawn again ------ */
static void WrapWindows(WINDOW app)
{
    WINDOW wnd;
    for (wnd = FirstWindow(app); wnd != NULL; wnd = NextWindow(wnd))
        if (GetClass(wnd) == EDITBOX && isMultiLine(wnd))
            {
            BOOL was = wnd->SoftWrap;
            WrapWindow(wnd);
            if (was != wnd->SoftWrap && isVisible(wnd))
                {
                SendMessage(wnd, BORDER, 0, 0);
                SendMessage(wnd, PAINT, 0, 0);
                }
            }
    if (inFocus != NULL && GetClass(inFocus) == EDITBOX)
        ShowPosition(inFocus);
}
#endif

/* ------ display the row and column in the statusbar ------ */
static void ShowPosition(WINDOW wnd)
{
    /* This is where we place the "INS" display */
    char status[56], *InsModeText;
#ifdef OODOS2
    int line = wnd->CurrLine, col = wnd->CurrCol;
    if (wnd->SoftWrap)
        SoftCursorLine(wnd, &line, &col);   /* (oodos#11) the text's, not the screen's */
#endif
    if (wnd->InsertMode)
        {
        InsModeText = "INS ";           /* Not on */
        }
    else
        {
        InsModeText = "OVER";           /* "Insert" (Overtype!?) is on */
        }

#ifdef OODOS2
    if (line >= 0 && col >= 0 && line < 32767 && col < 32767)
        {
        /* (the OO-2's port) the same text as the sprintf below */
        char *p = status;
        *p++ = (CFG_READONLY) ? 'R' : (wnd->TextChanged ? '*' : ' ');
        *p++ = ' ';
        if (WindowWidth(wnd) < 50)
            {
            *p++ = InsModeText[0];
            strcpy(p, " Li:");
            p = PutNumber(p + 4, line+1, 0);
            strcpy(p, " Co:");
            p = PutNumber(p + 4, col+1, 0);
            }
        else
            {
            strcpy(p, InsModeText);
            p += 4;
            strcpy(p, "  Line: ");
            p = PutNumber(p + 8, line+1, 4);
            strcpy(p, "  Col: ");
            p = PutNumber(p + 7, col+1, 3);
            *p++ = ' ';
            }
        /* (oodos#11) the wrapping, at the status bar's right (statbar.c's
           text after a tab) */
        if (cfg.WordWrap == WRAP_SOFT)
            strcpy(p, "\tWrap: soft");
        else if (cfg.WordWrap == WRAP_HARD)
            strcpy(p, "\tWrap: hard");
        else
            *p = '\0';
        }
    else
#endif
    if (WindowWidth(wnd) < 50) /* auto-condense new in EDIT 0.7 */
        {
        sprintf(status, "%c %c Li:%d Co:%d", 
            (CFG_READONLY) ? 'R' : (wnd->TextChanged ? '*' : ' '),
            InsModeText[0], (wnd->CurrLine)+1, (wnd->CurrCol)+1);
            /* 1-based column / row are nicer for humans (EDIT 0.7b) */
            /* new flag char R for readonly added 0.7b */
        }
    else
        sprintf(status, "%c %4s  Line: %4d  Col: %3d ",
            (CFG_READONLY) ? 'R' : (wnd->TextChanged ? '*' : ' '),
            InsModeText, (wnd->CurrLine)+1, (wnd->CurrCol)+1);
            /* 1-based column / row are nicer for humans (EDIT 0.7b) */
            /* new flag char R for readonly added 0.7b */
    SendMessage(GetParent(wnd), ADDSTATUS, (PARAM) status, 0);

}

/* ----- window processing module for the editboxes ----- */
static int EditorProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    int rtn;
    switch (msg)    {
	case SETFOCUS:
			if ((int)p1)    {
				wnd->InsertMode = GetCommandToggle(&MainMenu, ID_INSERT);
#ifdef OODOS2
				WrapWindow(wnd);	/* (oodos#11) */
#else
				wnd->WordWrapMode = GetCommandToggle(&MainMenu, ID_WRAP);
#endif
			}
	    rtn = DefaultWndProc(wnd, msg, p1, p2);
	    if ((int)p1 == FALSE)
		SendMessage(GetParent(wnd), ADDSTATUS, 0, 0);
	    else 
		ShowPosition(wnd);
	    return rtn;
	case KEYBOARD_CURSOR:
	    rtn = DefaultWndProc(wnd, msg, p1, p2);
	    ShowPosition(wnd);
	    return rtn;
	case COMMAND:
	    if (CFG_READONLY && TestAttribute(wnd, READONLY)) {
    	    	/* read only mode added 0.7b */
	        switch ((int)p1) {
	            case ID_REPLACE:
	            case ID_CUT:
	            case ID_PASTE:
	            case ID_DELETETEXT:
	            case ID_CLEAR:
	            case ID_PARAGRAPH:
	                beep();
	                return TRUE;	/* consume event */
	        }
	    }
		switch ((int) p1)       {
			case ID_SEARCH:
				SearchText(wnd);
				return TRUE;
			case ID_REPLACE:
				ReplaceText(wnd);
				return TRUE;
			case ID_SEARCHNEXT:
				SearchNext(wnd);
				return TRUE;
			case ID_CUT:
				CopyToClipboard(wnd);
				SendMessage(wnd, COMMAND, ID_DELETETEXT, 0);
				SendMessage(wnd, PAINT, 0, 0);
				return TRUE;
			case ID_COPY:
				CopyToClipboard(wnd);
				ClearTextBlock(wnd);
				SendMessage(wnd, PAINT, 0, 0);
				return TRUE;
			case ID_PASTE:
				PasteFromClipboard(wnd);
				SendMessage(wnd, PAINT, 0, 0);
				return TRUE;
			case ID_DELETETEXT:
			case ID_CLEAR:
				rtn = DefaultWndProc(wnd, msg, p1, p2);
				SendMessage(wnd, PAINT, 0, 0);
				return rtn;
			case ID_HELP:
				DisplayHelp(wnd, "MEMOPADDOC");
				return TRUE;
#ifdef OODOS2
			case ID_WRAPOFF:
			case ID_WRAPSOFT:
#endif
			case ID_WRAP:
				SendMessage(GetParent(wnd), COMMAND, p1, 0);
#ifndef OODOS2
				wnd->WordWrapMode = cfg.WordWrap;
#endif
				return TRUE;
			case ID_INSERT:
				SendMessage(GetParent(wnd), COMMAND, ID_INSERT, 0);
				wnd->InsertMode = cfg.InsertMode;
				SendMessage(NULL, SHOW_CURSOR, wnd->InsertMode, 0);
				return TRUE;
			default:
				break;
	    	} 	/* end of switch int p1 */
	    break;	/* end of case COMMAND  */
	case CLOSE_WINDOW:
	    if (wnd->TextChanged)
            {
            char *cp;
            BOOL saveAsFlag = 0;
            cp = DFmalloc(75+strlen(GetTitle(wnd)));
            strcpy(cp, "             The file\n            '");
            strcat(cp, GetTitle(wnd));
            strcat(cp, "'\nhas not been saved yet.  Save it now?");

            saveAsOnClose:
            SendMessage(wnd, SETFOCUS, TRUE, 0);
            if (YesNoBox(cp)) {            
                SendMessage(GetParent(wnd), COMMAND,
                    (saveAsFlag ? ID_SAVEAS : ID_SAVE), 0);
                if (wnd->TextChanged) { /* still unsaved changes? */
                  ErrorMessage("File could not be saved! Try to save elsewhere.");
                  saveAsFlag = 1;
                  goto saveAsOnClose; /* do not let user leave yet */
                } /* still unsaved */
            } /* user selected "yes", save before closing window */
            free(cp);
            } /* modified file - suggested to save */

        wndpos = 0;
	    if (wnd->extension != NULL)
            {
            free(wnd->extension);
            wnd->extension = NULL;
            }
	    break;
	default:
	    break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* -- point to the name component of a file specification -- */
static char *NameComponent(char *FileName)
{
    char *Fname;
#ifdef OODOS2
    /* (the OO-2's port) OODOS's paths separate by '/' */
    if ((Fname = strrchr(FileName, '/')) == NULL)
#else
    if ((Fname = strrchr(FileName, '\\')) == NULL)
#endif
	if ((Fname = strrchr(FileName, ':')) == NULL)
	    Fname = FileName-1;
    return Fname + 1;
}

#ifndef OODOS2
static char *ports[] = {
	"Lpt1", "Lpt2", "Lpt3",
	"Com1", "Com2", "Com3", "Com4",
	 NULL
};

static int PrintSetupProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
	int rtn, i = 0, mar;
	char marg[10];
	WINDOW cwnd;
    switch (msg)    {
		case CREATE_WINDOW:
		    rtn = DefaultWndProc(wnd, msg, p1, p2);
			PutItemText(wnd, ID_PRINTERPORT, cfg.PrinterPort);
			while (ports[i] != NULL)
				PutComboListText(wnd, ID_PRINTERPORT, ports[i++]);
			for (mar = CHARSLINE; mar >= 0; --mar)  {
				sprintf(marg, "%3d", mar);
				PutItemText(wnd, ID_LEFTMARGIN, marg);
				PutItemText(wnd, ID_RIGHTMARGIN, marg);
			}
			for (mar = LINESPAGE; mar >= 0; --mar)  {
				sprintf(marg, "%3d", mar);
				PutItemText(wnd, ID_TOPMARGIN, marg);
				PutItemText(wnd, ID_BOTTOMMARGIN, marg);
			}
			cwnd = ControlWindow(&PrintSetup, ID_LEFTMARGIN);
			SendMessage(cwnd, LB_SETSELECTION,
				CHARSLINE-cfg.LeftMargin, 0);
			cwnd = ControlWindow(&PrintSetup, ID_RIGHTMARGIN);
			SendMessage(cwnd, LB_SETSELECTION,
				CHARSLINE-cfg.RightMargin, 0);
			cwnd = ControlWindow(&PrintSetup, ID_TOPMARGIN);
			SendMessage(cwnd, LB_SETSELECTION,
				LINESPAGE-cfg.TopMargin, 0);
			cwnd = ControlWindow(&PrintSetup, ID_BOTTOMMARGIN);
			SendMessage(cwnd, LB_SETSELECTION,
				LINESPAGE-cfg.BottomMargin, 0);
			return rtn;
		case COMMAND:
			if ((int) p1 == ID_OK && (int) p2 == 0) {
				GetItemText(wnd, ID_PRINTERPORT, cfg.PrinterPort, 4);
				cwnd = ControlWindow(&PrintSetup, ID_LEFTMARGIN);
				cfg.LeftMargin = CHARSLINE -
					SendMessage(cwnd, LB_CURRENTSELECTION, 0, 0);
				cwnd = ControlWindow(&PrintSetup, ID_RIGHTMARGIN);
				cfg.RightMargin = CHARSLINE -
					SendMessage(cwnd, LB_CURRENTSELECTION, 0, 0);
				cwnd = ControlWindow(&PrintSetup, ID_TOPMARGIN);
				cfg.TopMargin = LINESPAGE -
					SendMessage(cwnd, LB_CURRENTSELECTION, 0, 0);
				cwnd = ControlWindow(&PrintSetup, ID_BOTTOMMARGIN);
				cfg.BottomMargin = LINESPAGE -
					SendMessage(cwnd, LB_CURRENTSELECTION, 0, 0);
			}
			break;
	default:
	    break;
	}
    return DefaultWndProc(wnd, msg, p1, p2);
}
#endif

static void FixTabMenu(void)
{
	char *cp = GetCommandText(&MainMenu, ID_TABS);
	if (cp != NULL) {
		cp = strchr(cp, '(');
		if (cp != NULL) {
			*(cp+1) = (cfg.Tabs>1) ? (cfg.Tabs + '0') : '-';
			if (GetClass(inFocus) == POPDOWNMENU)
				SendMessage(inFocus, PAINT, 0, 0);
		}
	}
}

/* Prep....Menu are called to activate drop-downs in the main menu bar */
void PrepFileMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&MainMenu, ID_SAVE);
    DeactivateCommand(&MainMenu, ID_SAVEAS);
    DeactivateCommand(&MainMenu, ID_CLOSE);
/*  DeactivateCommand(&MainMenu, ID_DELETEFILE); */
#ifndef OODOS2
    DeactivateCommand(&MainMenu, ID_PRINT);
#endif

    if (CFG_READONLY) {		/* new in 0.7b */
        DeactivateCommand(&MainMenu, ID_NEW);
#ifndef OODOS2
        DeactivateCommand(&MainMenu, ID_DOS); /* make viewer mode "safe" */
#endif
    }

    if (wnd != NULL && GetClass(wnd) == EDITBOX)
        {
        if (isMultiLine(wnd))
            {
            if (!CFG_READONLY) {	/* new in 0.7b */
                ActivateCommand(&MainMenu, ID_SAVE);
                ActivateCommand(&MainMenu, ID_SAVEAS);
            }
            ActivateCommand(&MainMenu, ID_CLOSE);
/*          ActivateCommand(&MainMenu, ID_DELETEFILE);  */
#ifndef OODOS2
            ActivateCommand(&MainMenu, ID_PRINT);
#endif
            }

	}

}

void PrepSearchMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&MainMenu, ID_SEARCH);
    DeactivateCommand(&MainMenu, ID_REPLACE);
    DeactivateCommand(&MainMenu, ID_SEARCHNEXT);

    if (wnd != NULL && GetClass(wnd) == EDITBOX) {
	if (isMultiLine(wnd))   {
	    ActivateCommand(&MainMenu, ID_SEARCH);
            if (!CFG_READONLY) {	/* new in 0.7b */
	        ActivateCommand(&MainMenu, ID_REPLACE);
	    }
	    ActivateCommand(&MainMenu, ID_SEARCHNEXT);
	}
    }
}

void PrepEditMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&MainMenu, ID_CUT);
    DeactivateCommand(&MainMenu, ID_COPY);
    DeactivateCommand(&MainMenu, ID_CLEAR);
    DeactivateCommand(&MainMenu, ID_DELETETEXT);
    DeactivateCommand(&MainMenu, ID_PARAGRAPH);
    DeactivateCommand(&MainMenu, ID_PASTE);
    DeactivateCommand(&MainMenu, ID_UNDO);
#ifdef OODOS2
    DeactivateCommand(&MainMenu, ID_REDO);  /* (the OO-2's port, hw/future/undo.md) */
#endif
#ifndef OODOS2
    /* (the OO-2's port) these three are Edit's D-Flat's */
    DeactivateCommand(&MainMenu, ID_UPCASE);	/* new in 0.7d */
    DeactivateCommand(&MainMenu, ID_DOWNCASE);	/* new in 0.7d */
    ActivateCommand(&MainMenu, ID_WORDCOUNT);	/* new in 0.7d */
#endif
    if (wnd != NULL && GetClass(wnd) == EDITBOX) {
	if (isMultiLine(wnd) &&
	    (!CFG_READONLY)) {	/* new mode in 0.7b */

	    if (TextBlockMarked(wnd))       {
		ActivateCommand(&MainMenu, ID_CUT);
		ActivateCommand(&MainMenu, ID_COPY);
		ActivateCommand(&MainMenu, ID_CLEAR);
		ActivateCommand(&MainMenu, ID_DELETETEXT);
#ifndef OODOS2
                ActivateCommand(&MainMenu, ID_UPCASE); /* new in 0.7d */
                ActivateCommand(&MainMenu, ID_DOWNCASE); /* new in 0.7d */
#endif
	    }
	    ActivateCommand(&MainMenu, ID_PARAGRAPH);
	    if (!TestAttribute(wnd, READONLY) &&
		Clipboard != NULL)
		ActivateCommand(&MainMenu, ID_PASTE);
#ifdef OODOS2
	    /* (the OO-2's port, hw/future/undo.md) D-Flat's undo of many steps, and redo */
	    if (CanUndo(wnd))
		ActivateCommand(&MainMenu, ID_UNDO);
	    if (CanRedo(wnd))
		ActivateCommand(&MainMenu, ID_REDO);
#else
	    if (wnd->DeletedText != NULL)
		ActivateCommand(&MainMenu, ID_UNDO);
#endif
	} /* editable non-empty EDITBOX */
    }
}
