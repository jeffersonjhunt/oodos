/* dfedit.c: D-Flat on the OO-2, a small text editor (hw/future/dflat.md): one document in D-Flat's edit box, and a
 * File menu with New, Open, Save, Save As and Exit, by D-Flat's Open and Save As dialogs (fileopen.c, on OODOS's
 * folders and volumes by port/oo2dir.c). Changed text is offered for saving before New, Open and Exit. Its file
 * handling follows MemoPad's, D-Flat 20's example application; it is the base an editor like EDIT would stand on.
 *
 * A file is read with its lines' CR LF (or LF) taken as D-Flat's '\n', and written with each line ended by CR LF,
 * OODOS's text files' way. DFEDIT [path] opens a file at the start.
 *
 * File, Run ECHO gives the screen and the keyboard back, runs ECHO.816 (which echoes keys until a '.') as a child,
 * as a program that runs another does (the BASIC IDE running OOBASIC), and takes them again: D-Flat closed by the
 * port (dfp_close) and opened again (dfp_open), its windows drawn again.
 *
 * It says on COM1 (the console is COM1's alone while a program holds the display): "dfedit: at text=N" once its
 * screen is up (N its text surface, for a test to read the cells), "dfedit: opened PATH (N bytes)" and
 * "dfedit: saved PATH (N bytes)" as it reads and writes files, "dfedit: run" and "dfedit: back N" (N PROC_RUN's
 * error, 0 if it ran) around the child, and "dfedit: done" as it ends.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (oodos2/dflat/NOTICE).
 */
#include "dflat.h"
#include "os.h"

char DFlatApplication[] = "DFEdit";

static char Untitled[] = "Untitled";
static char file[MAXPATH + 1];          /* the document's whole path, "" untitled */
static char chosen[256];                /* the dialogs' name */
static WINDOW editor;

static int AppProc(WINDOW, MESSAGE, PARAM, PARAM);

DEFMENU(EditMenu)
    POPDOWN( "~File", NULL, "Open and save text files" )
        SELECTION( "~New",        ID_NEW,    0,     0 )
        SELECTION( "~Open...",    ID_OPEN,   0,     0 )
        SELECTION( "~Save",       ID_SAVE,   0,     0 )
        SELECTION( "Save ~as...", ID_SAVEAS, 0,     0 )
        SELECTION( "~Run ECHO",   ID_DOS,    0,     0 )
        SEPARATOR
        SELECTION( "E~xit",       ID_EXIT,   ALT_X, 0 )
    ENDPOPDOWN
ENDMENU

/* ---- COM1's lines ---- */

static void saynum(unsigned long n)
{
    char b[12];
    int i = 11;

    b[i] = 0;
    do {
        b[--i] = (char)('0' + (unsigned)(n % 10u));
        n /= 10u;
    } while (n && i);
    dfp_say(b + i);
}

static void sayfile(const char *what, unsigned long n)
{
    dfp_say(what);
    dfp_say(file);
    dfp_say(" (");
    saynum(n);
    dfp_say(" bytes)\r\n");
}

/* ---- the document ---- */

static const char *name_of(const char *p)
{
    const char *s = strrchr(p, '/');
    if (s == NULL)
        s = strchr(p, ':');
    return s ? s + 1 : p;
}

static void entitle(void)
{
    AddTitle(editor, *file ? name_of(file) : Untitled);
    SendMessage(editor, BORDER, 0, 0);
}

/* The dialog's name made whole: the current folder (where the dialog left it) and the name. (OODOS 2.15, oodos#229)
 * "" if that would be longer than 511 characters: refused, never cut short. */
static void whole(void)
{
    unsigned n;

    if (getcwd(file, MAXPATH) == NULL)
        *file = '\0';
    n = strlen(file);
    if (n && file[n - 1] != '/')
        file[n++] = '/';
    if (n == 0 || n + strlen(chosen) > MAXPATH - 1u)
        *file = '\0';
    else
        strcpy(file + n, chosen);
}

static BOOL load(void)
{
    FILE *fp = fopen(file, "rb");
    char *buf = NULL;
    unsigned len = 0, got, i, j;

    if (fp == NULL) {
        ErrorMessage("That file can't be opened");
        return FALSE;
    }
    for (;;) {
        if (len > MAXTEXTLEN - 512) {
            ErrorMessage("The file is too long for the editor");
            break;
        }
        buf = DFrealloc(buf, len + 513);
        got = fread(buf + len, 1, 512, fp);
        if (got == 0)
            break;
        len += got;
    }
    fclose(fp);
    for (i = j = 0; i < len; i++)       /* CR LF (or a lone CR) to '\n' */
        if (buf[i] == '\r') {
            buf[j++] = '\n';
            if (i + 1 < len && buf[i + 1] == '\n')
                i++;
        } else
            buf[j++] = buf[i];
    buf[j] = '\0';
    SendMessage(editor, SETTEXT, (PARAM)buf, 0);
    SendMessage(editor, PAINT, 0, 0);
    free(buf);
    editor->TextChanged = FALSE;
    entitle();
    sayfile("dfedit: opened ", len);
    return TRUE;
}

static BOOL save(BOOL as)
{
    FILE *fp;
    const char *t, *e;
    unsigned long n = 0;
    BOOL ok = TRUE;

    if (as || !*file) {
        if (!SaveAsDialogBox(*file ? (char *)name_of(file) : "*", "*", chosen))
            return FALSE;
        whole();
        entitle();
    }
    if ((fp = fopen(file, "wb")) == NULL) {
        ErrorMessage("That file can't be written");
        return FALSE;
    }
    t = (const char *)GetText(editor);
    while (t != NULL && *t && ok) {     /* each line with CR LF */
        e = strchr(t, '\n');
        if (e == NULL)
            e = t + strlen(t);
        if (fwrite(t, 1, (unsigned)(e - t), fp) != (unsigned)(e - t))
            ok = FALSE;
        n += (unsigned long)(e - t);
        if (fwrite("\r\n", 1, 2, fp) != 2)  /* the last line's too: the edit box keeps no '\n' after it */
            ok = FALSE;
        n += 2;
        t = *e ? e + 1 : e;
    }
    if (fclose(fp) != 0)
        ok = FALSE;
    if (!ok) {
        ErrorMessage("The file wasn't all written");
        return FALSE;
    }
    editor->TextChanged = FALSE;
    sayfile("dfedit: saved ", n);
    return TRUE;
}

/* Changed text offered for saving: FALSE if it should be kept and wasn't saved (the Save As cancelled). */
static BOOL keep_or_save(void)
{
    if (!editor->TextChanged)
        return TRUE;
    if (!YesNoBox("The text has changed.\nSave it?"))
        return TRUE;
    return save(FALSE);
}

static void new_file(void)
{
    if (!keep_or_save())
        return;
    *file = '\0';
    SendMessage(editor, CLEARTEXT, 0, 0);
    SendMessage(editor, PAINT, 0, 0);
    editor->TextChanged = FALSE;
    entitle();
}

static void open_file(void)
{
    if (!keep_or_save())
        return;
    if (OpenFileDialogBox("*", chosen)) {
        whole();
        load();
    }
}

/* ---- a child ---- */

/* ECHO.816 run with the console, and the screen taken again: the new screen's cells are blank, so the windows are
 * drawn again. The cursor and the pointer are where they were, and the port shows them again by itself. */
static void run_child(WINDOW wnd)
{
    unsigned code = 0, how = 0, e;

    dfp_say("dfedit: run\r\n");
    dfp_close();
    e = proc_run("SYSTEM:/System/Commands/ECHO.816", "", &code, &how);
    if (!dfp_open())
        exit(1);                        /* (no screen to come back to: the program's end gives all back) */
    SendMessage(wnd, SHOW_WINDOW, 0, 0);
    dfp_say("dfedit: back ");
    saynum(e);
    dfp_say("\r\n");
}

/* ---- the windows ---- */

static int AppProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (msg == COMMAND) {
        switch ((int)p1) {
        case ID_NEW:
            new_file();
            break;
        case ID_OPEN:
            open_file();
            break;
        case ID_SAVE:
            save(FALSE);
            break;
        case ID_SAVEAS:
            save(TRUE);
            break;
        case ID_DOS:
            run_child(wnd);
            break;
        case ID_EXIT:
            if (!keep_or_save())
                return TRUE;
            return DefaultWndProc(wnd, msg, p1, p2);
        default:
            return DefaultWndProc(wnd, msg, p1, p2);
        }
        if (editor != NULL)
            SendMessage(editor, SETFOCUS, TRUE, 0);
        return TRUE;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

int main(void)
{
    WINDOW wnd;
    const char *args;

    if (!init_messages())
        return 1;
    wnd = CreateWindow(APPLICATION, "D-Flat Editor", 0, 0, -1, -1, &EditMenu, NULL, AppProc,
                       MOVEABLE | SIZEABLE | HASBORDER);
    editor = CreateWindow(EDITBOX, Untitled, 1, 2, SCREENHEIGHT - 3, SCREENWIDTH - 2, NULL, wnd, NULL,
                          HASBORDER | MULTILINE | VSCROLLBAR);
    SendMessage(editor, SETFOCUS, TRUE, 0);
    dfp_say("dfedit: at text=");
    saynum(dfp_text_surface());
    dfp_say("\r\n");
    args = proc_args();
    while (*args == ' ')
        args++;
    if (*args) {
        strncpy(file, args, MAXPATH);
        load();
    }
    while (dispatch_message())
        ;
    dfp_say("dfedit: done\r\n");
    return 0;
}
