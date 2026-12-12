/* files.c: what the file commands share (files.h; OODOS 2.8: hw/future/shell-programs.md, section 4): the command
 * line, paths and volumes, wildcards, and the question. */
#include <string.h>
#include "files.h"

const char *me = "";
char line[SH_LINE + 1];
struct fs_info fi;

static struct fs_info ee;               /* each()'s entry */
static char ep[SH_PATH];                /* each()'s path for it */
static char pdir[SH_PATH];              /* each()'s folder, as typed */
static char tp[SH_PATH];                /* a path worked on (inside, the volumes' names) */
static struct fs_info tf;
static struct fs_volinfo vi;

void start(const char *name)
{
    me = name;
    scpy(line, proc_args(), sizeof line);
}

unsigned info(const char *path, struct fs_info *f)
{
    memset(f, 0, sizeof *f);
    f->len = sizeof *f;
    f->path = path;
    return fs_info(f);
}

int need(const char *w)
{
    if (*w)
        return 0;
    say_bad(me, ": what? (HELP says how)", "");
    return 1;
}

void say_why(const char *path, const char *why)
{
    oerr(1);
    out(me);
    out(": ");
    out(path);
    out(": ");
    out(why);
    outnl();
    oerr(0);
}

int is_switch(const char *w, int quoted)
{
    return !quoted && w[0] == '-' && w[1];
}

static unsigned stream(int which)
{
    struct proc_stdio b;

    b.flags = 0;
    if (proc_stdio(&b))
        return PROC_CONSOLE;
    return which ? b.out : b.in;
}

int in_file(void)
{
    return stream(0) != PROC_CONSOLE;
}

int out_file(void)
{
    return stream(1) != PROC_CONSOLE;
}

/* ---- paths ---- */

const char *leaf(const char *p)
{
    const char *l = p;

    for (; *p; p++)
        if (*p == '/' || *p == ':')
            l = p + 1;
    return l;
}

unsigned addname(char *path, const char *name)
{
    unsigned n = slen(path), sep = n && path[n - 1] != '/' && path[n - 1] != ':';

    if (n + sep + slen(name) >= SH_PATH)
        return E_BADNAME;
    if (sep)
        path[n++] = '/';
    scpy(path + n, name, SH_PATH - n);
    return 0;
}

void folder_of(char *dir, const char *path)
{
    unsigned n = (unsigned)(leaf(path) - path);

    memcpy(dir, path, n);
    dir[n] = 0;
}

/* The volume's name a path is on, into v (32 bytes): before its ':', or the current folder's. */
static void volname(const char *p, char *v)
{
    const char *c = p;
    unsigned n = 0, len;

    while (*c && *c != ':' && *c != '/')
        c++;
    if (*c != ':') {
        if (proc_cwd(tp, sizeof tp, &len))
            tp[0] = 0;
        p = tp;
        for (c = p; *c && *c != ':'; c++)
            ;
    }
    while (p < c && n < 31)
        v[n++] = *p++;
    v[n] = 0;
}

int same_vol(const char *a, const char *b)
{
    static char va[32], vb[32];

    volname(a, va);
    volname(b, vb);
    return same(va, vb);
}

unsigned vol_flags(const char *path, unsigned *flags)
{
    char v[32];
    unsigned i, e;

    volname(path, v);
    for (i = 0; i < FS_VOLUMES; i++) {
        memset(&vi, 0, sizeof vi);
        vi.len = sizeof vi;
        vi.index = i;
        if ((e = fs_volinfo(&vi)) != 0)
            return e;
        if (same(vi.name, v)) {
            *flags = vi.flags;
            return 0;
        }
    }
    return E_NOTFOUND;
}

int inside(unsigned long id, const char *src, const char *folder)
{
    unsigned n, i;

    if (!same_vol(src, folder))
        return 0;
    scpy(tp, *folder ? folder : ".", sizeof tp);
    n = slen(tp);
    if (n > 1 && tp[n - 1] == '/' && tp[n - 2] != ':')
        tp[n - 1] = 0;                  /* "Backup/" is the folder Backup */
    for (i = 0; i < 128u; i++) {        /* up through its folders to the root */
        if (info(tp, &tf))
            return 0;
        if (tf.id == id)
            return 1;
        if (!tf.name[0] || addname(tp, ".."))
            return 0;
    }
    return 0;
}

/* ---- patterns ---- */

/* A letter in capitals: ASCII's, and Latin-1's (a grave to thorn but the division sign), as OOFS folds names. */
static int fold(int c)
{
    c &= 0xFF;
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
        c -= 32;
    return c;
}

static int glob(const char *p, const char *n)
{
    const char *sp = 0, *sn = 0;

    while (*n) {
        if (*p == '*') {
            sp = ++p;
            sn = n;
        } else if (*p && (*p == '?' || fold(*p) == fold(*n))) {
            p++;
            n++;
        } else if (sp) {
            p = sp;
            n = ++sn;
        } else
            return 0;
    }
    while (*p == '*')
        p++;
    return !*p;
}

int match(const char *pat, const char *name)
{
    static char t[SH_PATH];
    unsigned n = slen(pat);
    const char *c;

    if (glob(pat, name))
        return 1;
    if (n < 2 || pat[n - 2] != '.' || pat[n - 1] != '*')
        return 0;
    for (c = name; *c; c++)
        if (*c == '.')
            return 0;
    memcpy(t, pat, n - 2);              /* NAME.* is NAME too, as on DOS: *.* every name */
    t[n - 2] = 0;
    return glob(t, name);
}

int is_pattern(const char *w, int quoted)
{
    const char *c;

    if (quoted)
        return 0;
    for (c = leaf(w); *c; c++)
        if (*c == '*' || *c == '?')
            return info(w, &tf) != 0;   /* an entry of exactly that name is itself */
    return 0;
}

unsigned each(const char *pat, unsigned (*fn)(const char *path, struct fs_info *e), unsigned *n)
{
    const char *lf = leaf(pat);
    unsigned h, e, r = 0, m;

    *n = 0;
    folder_of(pdir, pat);
    scpy(tp, pdir[0] ? pdir : ".", sizeof tp);
    m = slen(tp);
    if (m > 1 && tp[m - 1] == '/' && tp[m - 2] != ':')
        tp[m - 1] = 0;
    if ((e = fs_open(tp, FSO_READ, &h)) != 0) {
        say_err(me, pat, e);
        return e;
    }
    for (;;) {
        memset(&ee, 0, sizeof ee);
        ee.len = sizeof ee;
        ee.handle = (uint16_t)h;
        if ((e = fs_readdir(&ee)) != 0)
            break;
        if (!match(lf, ee.name))
            continue;
        scpy(ep, pdir, sizeof ep);
        if ((r = addname(ep, ee.name)) != 0) {
            say_err(me, ee.name, r);
            break;
        }
        (*n)++;
        if ((r = fn(ep, &ee)) != 0)
            break;
    }
    fs_close(h);
    if (!r && e != E_NOTFOUND) {
        say_err(me, pat, e);
        return e;
    }
    return r;
}

/* ---- yes or no ---- */

int ask(void)
{
    int c;

    oflush();
    c = con_getc();
    if (c >= 32 && c < 127)
        outc(c);
    outnl();
    return c == 'Y' || c == 'y';
}
