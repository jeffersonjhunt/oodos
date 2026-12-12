/* type.c: TYPE, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-type), the shell's built-in until then, its form and messages as they were.
 *
 *   TYPE path or pattern
 *
 * A file's bytes as they are, a line ended by LF alone shown as a line; ^C stops it (checked after each 4 KB), another
 * key is dropped. A pattern (files.h) shows each file that matches under its path, a line of its own, in the folder's
 * order; the folders it matches are passed over. As a program, Break ends TYPE and not the shell. */
#include "files.h"

static char buf[4096];
static int ended;                       /* ^C was typed: no more */

/* The file at path shown: 0, or 1 if ^C ended it. */
static int show(const char *path)
{
    unsigned h, e, got, i;
    int prev = 0;

    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err(me, path, e);
        return 0;
    }
    for (;;) {
        if ((e = fs_read(h, buf, sizeof buf, &got)) != 0 || !got)
            break;
        for (i = 0; i < got; i++) {
            int c = (unsigned char)buf[i];

            if (c == '\n' && prev != '\r')
                outc('\r');                 /* a line ended by LF alone, as most text files are */
            outc(c);
            prev = c;
        }
        oflush();
        if (con_status()) {                 /* ^C stops it; another key is dropped */
            if (con_getc() == 3) {
                out("^C");
                ended = 1;
                break;
            }
        }
    }
    fs_close(h);
    if (prev != '\n')
        outnl();
    else
        oflush();
    if (e)
        say_err(me, path, e);
    return ended;
}

/* One of a pattern's matches: a file under its path; a folder passed over. */
static unsigned one(const char *path, struct fs_info *f)
{
    if (f->kind == FSK_FOLDER)
        return 0;
    out(path);
    outnl();
    return show(path);                  /* (1, ^C: no more matches) */
}

int main(void)
{
    char *a, *path;
    int q;
    unsigned n;

    start("TYPE");
    a = line;
    path = wordq(&a, &q);
    if (!need(path)) {
        if (is_pattern(path, q)) {
            if (!each(path, one, &n) && !n)
                say_err(me, path, E_NOTFOUND);
        } else
            show(path);
    }
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
