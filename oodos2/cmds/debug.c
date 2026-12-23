/* debug.c: DEBUG, a command program, new in OODOS 2.14 (oodos issue 169; the User's Guide's chapter 3, sh-debug):
 * where the debug channel's lines go (group $06, DBG_CONFIG), and the level filter.
 *
 *   DEBUG                      where the lines go, the level, the lines dropped and, for a file, why it stopped
 *   DEBUG COM1 [level]         to COM1, marked (the setting at the start: COM1 INFO)
 *   DEBUG COM2 [level]         to COM2 at 115,200 baud 8-N-1; COM2 is OODOS's meanwhile
 *   DEBUG FILE name [level]    appended to the file, made if it isn't there
 *   DEBUG OFF                  nothing sent
 *   DEBUG level                the level changed, the destination kept
 *
 * A level is ERROR, WARNING (or WARN), INFO, DEBUG or TRACE, or its letter, in any case: the highest level sent. A
 * file's name is made a full path here (the kernel writes it later, from no folder of its own), and the file is
 * opened once to append, so a name that can't be written is said now. The setting lasts until the machine restarts:
 * a DEBUG line in /System/Startup sets it at each start. */
#include <string.h>
#include "cmd.h"

static char line[SH_LINE + 1];
static char path[DBG_PATH_MAX + 1];
static char full[SH_PATH];              /* (the current folder's path, then the file's) */
static struct dbg_config dc;

static const char *const levels[] = {"", "ERROR", "WARNING", "INFO", "DEBUG", "TRACE"};

/* The word's level, 1-5, or 0: its name, WARN, or its letter, in any case. */
static unsigned level_of(const char *w)
{
    unsigned i;

    if (same(w, "WARN"))
        return DBG_WARN;
    for (i = 1; i <= DBG_TRACE; i++)
        if (same(w, levels[i]) || (w[0] && !w[1] && (w[0] | 0x20) == (levels[i][0] | 0x20)))
            return i;
    return 0;
}

/* `name` as a full path in `full`: as it is if it names its volume, else from the current folder (PROC_CWD, up to
 * OODOS's 511 characters). 0, or the error: (OODOS 2.15, oodos issue 224) E_BADNAME if the whole would be longer than
 * the debug channel's file takes (DBG_PATH_MAX), checked before it is built, never cut short. */
static unsigned full_path(const char *name)
{
    const char *c = name;
    unsigned n = 0, k = 0, e;

    while (*c && *c != ':' && *c != '/')
        c++;
    if (*c != ':') {
        if ((e = proc_cwd(full, sizeof full, &n)) != 0)
            return e;
        if (*name == '/') {                     /* from the current volume's root */
            for (n = 0; full[n] && full[n] != ':'; n++)
                ;
            if (full[n] == ':')
                n++;
        } else
            k = n && full[n - 1] != '/';
    }
    if (n + k + slen(name) > DBG_PATH_MAX)
        return E_BADNAME;
    if (k)
        full[n++] = '/';
    memcpy(full + n, name, slen(name) + 1);
    return 0;
}

static void report(void)
{
    unsigned e;

    dc.dest = DBG_ASK;
    dc.path = path;
    if ((e = dbg_config(&dc)) != 0) {
        say_err("DEBUG", 0, e);
        return;
    }
    out("Debug lines go ");
    if (dc.dest == DBG_OFF)
        out("nowhere (DEBUG OFF)");
    else {
        if (dc.dest == DBG_COM1)
            out("to COM1");
        else if (dc.dest == DBG_COM2)
            out("to COM2");
        else {
            out("to the file ");
            out(path);
        }
        out(", ");
        out(levels[dc.level <= DBG_TRACE ? dc.level : 0]);
        out(" and above");
    }
    outnl();
    if (dc.dropped) {
        outu(dc.dropped);
        out(dc.dropped == 0xFFFFu ? " or more" : "");
        out(dc.dropped == 1u ? " line dropped" : " lines dropped");
        out(" since it was set, for want of room");
        outnl();
    }
    if (dc.why) {
        out("The file stopped: ");
        out(err_word(dc.why));
        out(" (");
        out(path);
        out("); the lines went to COM1");
        outnl();
    }
}

int main(void)
{
    char *a = line;
    const char *w, *name = 0, *lw;
    unsigned dest, lvl = 0, e, h;

    scpy(line, proc_args(), sizeof line);
    w = word(&a);
    if (!*w) {
        report();
        oflush();
        return 0;
    }
    if (same(w, "COM1"))
        dest = DBG_COM1;
    else if (same(w, "COM2"))
        dest = DBG_COM2;
    else if (same(w, "FILE")) {
        dest = DBG_FILE;
        name = word(&a);
        if (!*name) {
            say_bad("DEBUG: ", "FILE", " needs a file's name");
            oflush();
            return 0;
        }
    } else if (same(w, "OFF"))
        dest = DBG_OFF;
    else if ((lvl = level_of(w)) != 0) {
        dc.dest = DBG_ASK;
        dc.path = 0;
        if ((e = dbg_config(&dc)) != 0) {
            say_err("DEBUG", 0, e);
            oflush();
            return 0;
        }
        dest = dc.dest == DBG_OFF ? DBG_COM1 : dc.dest;     /* the destination kept (OFF: COM1, as at the start) */
    } else {
        say_bad("DEBUG: ", w, "? (COM1, COM2, FILE name, OFF, or a level: ERROR, WARNING, INFO, DEBUG, TRACE)");
        oflush();
        return 0;
    }
    if (dest != DBG_OFF && !lvl) {
        lw = word(&a);
        if (*lw && (lvl = level_of(lw)) == 0) {
            say_bad("DEBUG: ", lw, "? (a level: ERROR, WARNING, INFO, DEBUG or TRACE)");
            oflush();
            return 0;
        }
        if (!lvl) {                                         /* none given: the level kept */
            dc.dest = DBG_ASK;
            dc.path = 0;
            lvl = dbg_config(&dc) == 0 && dc.level ? dc.level : DBG_INFO;
        }
    }
    if (*(w = word(&a))) {
        say_bad("DEBUG: ", w, "? (DEBUG, DEBUG COM1, COM2 or FILE name, each with a level, DEBUG OFF, DEBUG level)");
        oflush();
        return 0;
    }
    dc.path = 0;
    if (name) {
        if ((e = full_path(name)) != 0 || (e = fs_open(full, FSO_WRITE | FSO_CREATE | FSO_APPEND, &h)) != 0) {
            say_err("DEBUG", name, e);
            oflush();
            return 0;
        }
        fs_close(h);
        dc.path = full;
    }
    dc.dest = dest;
    dc.level = lvl ? lvl : DBG_INFO;
    if ((e = dbg_config(&dc)) != 0) {
        if (e == E_BUSY && dest == DBG_COM2)
            say_bad("DEBUG: ", "COM2", " is in use by a program: nothing changed");
        else
            say_err("DEBUG", 0, e);
    }
    oflush();
    return 0;
}
