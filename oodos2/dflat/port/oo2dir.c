/* oo2dir.c: D-Flat on the OO-2 (hw/future/dflat.md), what D-Flat's direct.c did by DOS, for the file dialogs
 * (fileopen.c): paths split and joined, a path made whole, and the dialog's lists of files, folders and volumes, by
 * OODOS's file group (the Programmer's Guide, chapter 5) in place of findfirst and the drive letters.
 *
 * An OODOS path is VOLUME:/folder/folder/name: the volume's name ends at its ':', '/' separates the rest, and a name
 * has no extension of its own ("notes.txt" is one name; fnsplit gives ".txt" as the extension only for fileopen.c's
 * sake). Where DOS had a current drive, OODOS has a current volume and folder, a program's own (PROC_CWD, FS_CHDIR).
 * Folders are listed by FS_OPEN read-only and FS_READDIR, in the volume's name order; volumes by FS_VOLINFO.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
 */
#include "dflat.h"
#include "os.h"

static char path[MAXPATH + 2];         /* (here's: the current folder, 511 at most, its '/' and the 0) */
static char cwd[MAXPATH + 2];
static struct fs_info info;             /* 340 bytes: not on the stack */
static struct fs_volinfo vol;

/* ---- paths ---- */

static void put(char *to, const char *from, unsigned n, unsigned cap)
{
    if (to == NULL)
        return;
    if (n >= cap)
        n = cap - 1;
    memcpy(to, from, n);
    to[n] = '\0';
}

/* dir.h's fnsplit, by OODOS's rules: drive "VOLUME:" (with its ':'), dir to its last '/' (with it), name, and ext
 * from the name's last '.' (not a leading one). Each part may be NULL. */
void fnsplit(const char *p, char *drive, char *dir, char *name, char *ext)
{
    const char *c = strchr(p, ':'), *s, *dot;

    if (c != NULL) {
        put(drive, p, (unsigned)(c - p + 1), MAXDRIVE);
        p = c + 1;
    } else
        put(drive, p, 0, MAXDRIVE);
    s = strrchr(p, '/');
    if (s != NULL) {
        put(dir, p, (unsigned)(s - p + 1), MAXDIR);
        p = s + 1;
    } else
        put(dir, p, 0, MAXDIR);
    dot = strrchr(p, '.');
    if (dot == NULL || dot == p)
        dot = p + strlen(p);
    put(name, p, (unsigned)(dot - p), MAXFILE);
    put(ext, dot, strlen(dot), MAXEXT);
}

void fnmerge(char *p, const char *drive, const char *dir, const char *name, const char *ext)
{
    *p = '\0';
    if (drive)
        strcat(p, drive);
    if (dir)
        strcat(p, dir);
    if (name)
        strcat(p, name);
    if (ext)
        strcat(p, ext);
}

/* The current volume and folder ("" with none, or (oodos#229) one whose path is past 511, a folder above it renamed
 * longer), the folder ended by '/', into buf: MAXPATH + 1 bytes or more, for 511 characters, the '/' and the 0. */
static void here(char *buf)
{
    unsigned n;

    if (getcwd(buf, MAXPATH) == NULL)
        *buf = '\0';
    n = strlen(buf);
    if (n && buf[n - 1] != '/')
        strcat(buf, "/");
}

/* direct.c's CreatePath: spath (if not NULL) the whole path fspec names, its folder made whole from the current one,
 * with fspec's name (or "*") if InclName; the current folder moved to fspec's folder if Change, else left. spath is
 * MAXPATH + 1 bytes; (OODOS 2.15, oodos#229) "" if fspec's last name would take the whole path past 511 characters,
 * or the current folder can't be said (here's ""): the caller refuses it, never cut short. A folder of fspec's that
 * chdir can't go into isn't seen here: the path is then the current folder's (oodos issue 238). */
void CreatePath(char *spath, char *fspec, int InclName, int Change)
{
    static char dir[MAXPATH + 1];
    const char *nm;
    unsigned n;

    if (!Change)
        here(cwd);
    nm = strrchr(fspec, '/');
    if (nm == NULL)
        nm = strchr(fspec, ':');
    nm = nm ? nm + 1 : fspec;
    n = (unsigned)(nm - fspec);
    if (n) {
        put(dir, fspec, n, sizeof dir);
        if (n > 1 && dir[n - 1] == '/' && dir[n - 2] != ':')
            dir[n - 1] = '\0';                  /* "a/b/" to "a/b"; "/" and "V:/" as they are */
        chdir(dir);
    }
    if (spath != NULL) {
        here(spath);
        if (*spath && InclName) {
            const char *t = *nm ? nm : "*";
            if (strlen(spath) + strlen(t) > MAXPATH - 1u)
                *spath = '\0';                 /* past 511: refused */
            else
                strcat(spath, t);
        }
    }
    if (!Change && *cwd)
        chdir(cwd);
}

/* ---- the lists ---- */

/* A name against a pattern of '*' and '?', case aside ("*.*" is everything, as on DOS). */
static BOOL match(const char *pat, const char *s)
{
    if (strcmp(pat, "*.*") == 0)
        return TRUE;
    while (*pat) {
        if (*pat == '*') {
            while (*pat == '*')
                pat++;
            if (!*pat)
                return TRUE;
            for (; *s; s++)
                if (match(pat, s))
                    return TRUE;
            return FALSE;
        }
        if (!*s || (*pat != '?' && tolower((unsigned char)*pat) != tolower((unsigned char)*s)))
            return FALSE;
        pat++;
        s++;
    }
    return *s == '\0';
}

static WINDOW listbox(WINDOW wnd, enum commands id)
{
    CTLWINDOW *ct = FindCommand(wnd->extension, id, LISTBOX);
    if (ct == NULL)
        return NULL;
    SendMessage(ct->wnd, CLEARTEXT, 0, 0);
    return ct->wnd;
}

/* The current folder's files that fspec's name matches, or its folders (".." first, but at a root). */
static BOOL BuildList(WINDOW wnd, char *fspec, BOOL dirs)
{
    WINDOW lwnd = listbox(wnd, dirs ? ID_DIRECTORY : ID_FILES);
    const char *pat;
    unsigned h, n;

    if (lwnd == NULL)
        return TRUE;
    pat = strrchr(fspec, '/');
    if (pat == NULL)
        pat = strchr(fspec, ':');
    pat = pat ? pat + 1 : fspec;
    if (!*pat)
        pat = "*";
    here(path);
    n = strlen(path);
    if (n > 1 && path[n - 2] != ':') {
        path[n - 1] = '\0';                     /* a folder by its name, not "name/" */
        if (dirs)
            SendMessage(lwnd, ADDTEXT, (PARAM)"..", 0);
    }
    if (!*path || fs_open(path, FSO_READ, &h)) {
        SendMessage(lwnd, SHOW_WINDOW, 0, 0);
        return FALSE;
    }
    for (;;) {
        info.len = sizeof info;
        info.handle = h;
        info.path = NULL;
        if (fs_readdir(&info))
            break;
        if (dirs ? info.kind == FSK_FOLDER : (info.kind != FSK_FOLDER && match(pat, info.name)))
            SendMessage(lwnd, ADDTEXT, (PARAM)info.name, 0);
    }
    fs_close(h);
    SendMessage(lwnd, SHOW_WINDOW, 0, 0);
    return TRUE;
}

BOOL BuildFileList(WINDOW wnd, char *fspec)
{
    return BuildList(wnd, fspec, FALSE);
}

void BuildDirectoryList(WINDOW wnd)
{
    BuildList(wnd, "*", TRUE);
}

/* The drives' list: the mounted volumes, each as "NAME:". */
void BuildDriveList(WINDOW wnd)
{
    WINDOW lwnd = listbox(wnd, ID_DRIVE);
    unsigned i;

    if (lwnd == NULL)
        return;
    for (i = 0; i < 8; i++) {
        vol.len = sizeof vol;
        vol.index = i;
        if (fs_volinfo(&vol))
            break;
        strcpy(path, vol.name);
        strcat(path, ":");
        SendMessage(lwnd, ADDTEXT, (PARAM)path, 0);
    }
    SendMessage(lwnd, SHOW_WINDOW, 0, 0);
}

/* The current volume and folder, as the dialog's path line. */
void BuildPathDisplay(WINDOW wnd)
{
    CTLWINDOW *ct = FindCommand(wnd->extension, ID_PATH, TEXT);
    unsigned n;

    if (ct == NULL)
        return;
    here(path);
    n = strlen(path);
    if (n > 1 && path[n - 2] != ':')
        path[n - 1] = '\0';                     /* "V:/a/b/" shown as "V:/a/b"; "V:/" as it is */
    SendMessage(ct->wnd, SETTEXT, (PARAM)path, 0);
    SendMessage(ct->wnd, PAINT, 0, 0);
}

/* A name the dialog was given that is a folder (fileopen.c: it is moved into, as a name ending in '/' is). */
BOOL dfp_isfolder(const char *p)
{
    info.len = sizeof info;
    info.handle = 0;
    info.path = p;
    return fs_info(&info) == 0 && info.kind == FSK_FOLDER;
}
