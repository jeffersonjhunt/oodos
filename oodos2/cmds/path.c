/* path.c: PATH, the folders the shell looks in for a program typed by name (OOShell 22, OODOS 2.15, oodos issue 214;
 * the design, the oocs wiki's "oodos-path", section 2): its value read, split into its entries and an entry joined
 * with a name, as the shell's search, its Tab and WHICH, and HELP's books all read it, so that its rules are written
 * once. In a file of its own, beside cmd.c, so that only the programs that read PATH (the shell and HELP) carry it.
 *
 * The value is split at each ';'; the spaces at either end of an entry are dropped, and an empty entry is passed over
 * by its reader. An entry names a folder, as any path does, read when it is used: so a relative one (`.`, `BIN`,
 * `../BIN`, `/BIN`, `TOOLS:BIN`) is read from the current folder at that moment. `.` joined with a name is the bare
 * name. A path the join builds may be as long as OODOS's own, 511 characters (PATH_BUF); an entry too long for one
 * with the name and `.APP` is never cut short: the join refuses it. The value is read in place, never copied: the
 * shell holds nothing of it between commands. */
#include <string.h>
#include "cmd.h"

#define PATH_PAGES ((ENV_VALUE_MAX + MEM_PAGE) / MEM_PAGE)     /* PATH's value and its 0, in whole pages */

char *path_get(unsigned *e)
{
    void *b;
    unsigned n;

    if ((*e = mem_alloc(PATH_PAGES, 0, 0, &b)) != 0)
        return 0;
    if (proc_envget("PATH", (char *)b, PATH_PAGES * MEM_PAGE, &n)) {    /* not set (or a kernel before 2.14) */
        mem_free(b);
        return 0;
    }
    return (char *)b;
}

static int blank(int c)
{
    return c == ' ' || c == '\t';
}

int path_next(const char **p, const char **s, unsigned *n)
{
    const char *a = *p, *t;

    if (!a)
        return 0;
    for (t = a; *t && *t != ';'; t++)
        ;
    *p = *t ? t + 1 : 0;
    while (a < t && blank(*a))
        a++;
    while (t > a && blank(t[-1]))
        t--;
    *s = a;
    *n = (unsigned)(t - a);
    return 1;
}

int path_empty(const char *v)
{
    const char *s;
    unsigned n;

    while (path_next(&v, &s, &n))
        if (n)
            return 0;
    return 1;
}

int path_join(char *d, const char *s, unsigned m, const char *name, const char *tail)
{
    unsigned k = slen(name), n;

    if (m == 1 && s[0] == '.')
        m = 0;                              /* the current folder: the bare name */
    n = m + (m && s[m - 1] != '/' && s[m - 1] != ':');     /* the entry and its '/', if it needs one */
    if (n + k + 4 >= PATH_BUF)              /* with ".APP": too long, never cut short */
        return 0;
    memcpy(d, s, m);
    if (n > m)
        d[m] = '/';
    memcpy(d + n, name, k);
    scpy(d + n + k, tail, PATH_BUF - n - k);
    return 1;
}
