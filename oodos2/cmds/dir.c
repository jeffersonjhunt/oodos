/* dir.c: DIR, a command program (OODOS 2.8: hw/future/shell-programs.md, section 4; the User's Guide's chapter 3,
 * sh-dir), the shell's built-in until then.
 *
 *   DIR [path or pattern] [-W] [-O:N|S|D|T] [-D] [-S] [-P]
 *
 * With no switch the output is the built-in's: the entries in the volume's order (an OOFS folder's are in name
 * order), a folder as "NAME/" (and "bundle" at column 32 if it is one), a file as its name to column 32, its length
 * and its type; then "n files, n bytes; n folders". A path to a file gives its name and length. A pattern lists only
 * the entries that match, and the count counts them; matching nothing, it is "not found".
 *
 *   -W      names only, in columns across the 80-column screen, a folder's ending in '/'
 *   -O:x    sorted: N by name, S by size (largest first; folders, which have none, last), D by the date modified
 *           (newest first), T by type (then by name). The entries are kept in a block from MEM_ALLOC while they are
 *           sorted; past what it holds, DIR says so and lists them in the folder's order
 *   -D      a column of the date modified
 *   -S      the folders inside too, all the way down: each folder's entries under its path, the count at the end
 *   -P      a stop after each screenful (29 lines) until a key; ^C there ends it. Only when the input and the output
 *           are both the console */
#include <string.h>
#include "files.h"

#define PAGE    29u                     /* lines a screenful, the 30th for the stop */
#define COLS    80u                     /* the screen's width (the kernel's console) */

static int wide, dates, sub, paging, stopped;
static int order;                       /* 0, or 'N', 'S', 'D' or 'T' */
static unsigned lines;                  /* said since the last stop */
static unsigned long nfiles, nbytes, nfolders;
static const char *pat;                 /* the pattern (the last name of the word), or 0 */
static char path[SH_PATH];              /* the folder listed (-S adds a name a level down) */
static int headed, heads;               /* (-S) this folder's path said; folders said so far */
static unsigned width, col, pad;        /* (-W) a column's width; the next column; the spaces owed before it */
static struct fs_info de;               /* FS_READDIR's entry */

/* ---- lines, and -P's stop ---- */

static void nl(void)
{
    outnl();
    lines++;
}

/* 1 if a line may be said: after a stop if a screenful has been, 0 once ^C has ended it. */
static int room_for_line(void)
{
    static const char more[] = "-- more: a key goes on, ^C ends it --";
    int c;

    if (stopped)
        return 0;
    if (!paging || lines < PAGE)
        return 1;
    out(more);
    oflush();
    c = con_getc();
    outc('\r');
    outpad("", sizeof more - 1);
    outc('\r');
    oflush();
    lines = 0;
    if (c == 3) {
        out("^C");
        outnl();
        stopped = 1;
        return 0;
    }
    return 1;
}

/* ---- an entry's line ---- */

struct row {
    unsigned kind, bundle;
    char type[5];
    unsigned long length, modified;
    const char *name;
};

static void head(void)
{
    if (!sub || headed)
        return;
    headed = 1;
    if (heads++ && room_for_line())
        nl();
    if (room_for_line()) {
        out(path[0] ? path : ".");
        nl();
    }
}

/* A number, then spaces to width (one at least). */
static void numpad(unsigned long n, unsigned width)
{
    unsigned d = 1;
    unsigned long m = n;

    while (m >= 10UL) {
        m /= 10UL;
        d++;
    }
    outu(n);
    outpad("", d < width ? width - d : 1);
}

static void show(const struct row *r)
{
    unsigned n = slen(r->name);

    head();
    if (r->kind == FSK_FOLDER) {
        nfolders++;
    } else {
        nfiles++;
        nbytes += r->length;
    }
    if (wide) {                         /* (the spaces after a name said before the next, none at a line's end) */
        if (col == 0 && !room_for_line())
            return;
        if (col)
            outpad("", pad);
        out(r->name);
        if (r->kind == FSK_FOLDER)
            outc('/');
        pad = width - n - (r->kind == FSK_FOLDER);
        if (++col >= COLS / width) {
            nl();
            col = 0;
        }
        return;
    }
    if (!room_for_line())
        return;
    if (r->kind == FSK_FOLDER) {
        out(r->name);
        outc('/');
        if (r->bundle) {
            outpad("", n < 31 ? 31 - n : 1);
            out("bundle");
        }
        if (dates) {
            outpad("", r->bundle ? 4 : n < 41 ? 41 - n : 1);
            sh_fatdate(r->modified);
        }
    } else {
        outpad(r->name, 32);
        if (dates) {
            numpad(r->length, 10);
            sh_fatdate(r->modified);
        } else
            outu(r->length);
        if (r->type[0] && r->type[0] != ' ') {
            out("  ");
            out(r->type);
        }
    }
    nl();
}

static void row_of(struct row *r, const struct fs_info *f)
{
    r->kind = f->kind;
    r->bundle = f->kind == FSK_FOLDER && (f->flags & FSF_BUNDLE);
    memcpy(r->type, f->type, 4);
    r->type[4] = 0;
    r->length = f->length;
    r->modified = f->modified;
    r->name = f->name;
}

/* ---- the folder's entries, read ---- */

/* Each entry of path that matches, fn(it): 0, or the error (said). fn returns 0 to go on, 1 to stop. */
static unsigned scan(int (*fn)(const struct fs_info *f))
{
    unsigned h, e;

    if ((e = fs_open(path[0] ? path : ".", FSO_READ, &h)) != 0) {
        say_err(me, path[0] ? path : ".", e);
        return e;
    }
    for (;;) {
        memset(&de, 0, sizeof de);
        de.len = sizeof de;
        de.handle = (uint16_t)h;
        if ((e = fs_readdir(&de)) != 0)
            break;
        if (pat && !match(pat, de.name))
            continue;
        if (fn(&de))
            break;
    }
    fs_close(h);
    if (e && e != E_NOTFOUND) {
        say_err(me, path[0] ? path : ".", e);
        return e;
    }
    return 0;
}

static int widest(const struct fs_info *f)
{
    unsigned n = slen(f->name) + (f->kind == FSK_FOLDER) + 2;

    if (n > width)
        width = n;
    return 0;
}

static int shown(const struct fs_info *f)
{
    struct row r;

    row_of(&r, f);
    show(&r);
    return stopped;
}

/* ---- -O: the entries kept and sorted ---- */

/* A record: its length (2 bytes), kind, bundle, type (4), length (4), modified (4), then the name and its 0. The
 * records go up from the block's start, an index of their offsets down from its end. */
#define R_HEAD  16u
static char *room;                      /* the block (0: none to be had) */
static unsigned long roomsz;
static unsigned nrec, used;
static int full;                        /* a record didn't fit */
static int said_full;

static unsigned short *index_of(void)
{
    return (unsigned short *)(room + (unsigned)(roomsz - 2UL * nrec));
}

static int kept(const struct fs_info *f)
{
    unsigned n = slen(f->name) + 1, sz = R_HEAD + n;
    char *p;

    if ((unsigned long)used + sz + 2UL * (nrec + 1) > roomsz) {
        full = 1;
        return 1;
    }
    p = room + used;
    p[0] = (char)sz;
    p[1] = (char)(sz >> 8);
    p[2] = (char)f->kind;
    p[3] = (char)(f->kind == FSK_FOLDER && (f->flags & FSF_BUNDLE));
    memcpy(p + 4, f->type, 4);
    memcpy(p + 8, &f->length, 4);
    memcpy(p + 12, &f->modified, 4);
    memcpy(p + R_HEAD, f->name, n);
    nrec++;
    index_of()[0] = (unsigned short)used;
    used += sz;
    return 0;
}

static int fold(int c)
{
    c &= 0xFF;
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
        c -= 32;
    return c;
}

static int by_name(const char *a, const char *b)
{
    while (*a && fold(*a) == fold(*b)) {
        a++;
        b++;
    }
    return fold(*a) - fold(*b);
}

/* < 0 if the record at offset a comes before the one at b. */
static int cmp(unsigned a, unsigned b)
{
    const char *p = room + a, *q = room + b;
    unsigned long x, y;
    int t;

    if (order == 'S' || order == 'D') {
        memcpy(&x, p + (order == 'S' ? 8 : 12), 4);
        memcpy(&y, q + (order == 'S' ? 8 : 12), 4);
        if (order == 'S') {
            if (p[2] == FSK_FOLDER)
                x = 0;
            if (q[2] == FSK_FOLDER)
                y = 0;
        }
        if (x != y)
            return x > y ? -1 : 1;
    } else if (order == 'T') {
        if (p[2] != q[2])
            return p[2] == FSK_FOLDER ? -1 : 1;
        if ((t = memcmp(p + 4, q + 4, 4)) != 0)
            return t;
    }
    return by_name(p + R_HEAD, q + R_HEAD);
}

/* The index sorted (a heap sort: no more room needed, n log n). */
static void sift(unsigned short *ix, unsigned i, unsigned n)
{
    unsigned c;
    unsigned short v = ix[i];

    for (; (c = 2u * i + 1u) < n; i = c) {
        if (c + 1u < n && cmp(ix[c], ix[c + 1u]) < 0)
            c++;
        if (cmp(v, ix[c]) >= 0)
            break;
        ix[i] = ix[c];
    }
    ix[i] = v;
}

static void sort(void)
{
    unsigned short *ix = index_of(), v;
    unsigned i, n = nrec;

    for (i = n / 2u; i-- > 0;)
        sift(ix, i, n);
    while (n > 1u) {
        n--;
        v = ix[0];
        ix[0] = ix[n];
        ix[n] = v;
        sift(ix, 0, n);
    }
}

static void show_kept(void)
{
    unsigned short *ix = index_of();
    unsigned i;
    const char *p;
    struct row r;

    for (i = 0; i < nrec && !stopped; i++) {
        p = room + ix[i];
        r.kind = (unsigned char)p[2];
        r.bundle = (unsigned char)p[3];
        memcpy(r.type, p + 4, 4);
        r.type[4] = 0;
        memcpy(&r.length, p + 8, 4);
        memcpy(&r.modified, p + 12, 4);
        r.name = p + R_HEAD;
        show(&r);
    }
}

/* ---- a folder ---- */

static unsigned list(void)
{
    unsigned e;

    headed = 0;
    col = 0;
    if (order && room) {
        nrec = used = 0;
        full = 0;
        if ((e = scan(kept)) != 0)
            return e;
        if (!full) {
            sort();
            if (wide) {
                unsigned i;
                width = 0;
                for (i = 0; i < nrec; i++) {
                    const char *p = room + index_of()[i];
                    unsigned n = slen(p + R_HEAD) + (p[2] == FSK_FOLDER) + 2;
                    if (n > width)
                        width = n;
                }
            }
            show_kept();
            goto done;
        }
    }
    if (order && !said_full) {
        said_full = 1;
        say_bad(me, ": too many entries to sort in the memory there is: in the folder's order", "");
    }
    if (wide) {
        width = 0;
        if ((e = scan(widest)) != 0)
            return e;
    }
    if ((e = scan(shown)) != 0)
        return e;
done:
    if (wide && col && !stopped)
        nl();
    return 0;
}

/* -S: the folder, then each folder in it, all the way down. */
static unsigned walk(void)
{
    unsigned h, e, n = slen(path);

    if ((e = list()) != 0 || !sub)
        return e;
    if (fs_open(path[0] ? path : ".", FSO_READ, &h))
        return 0;
    while (!stopped) {
        memset(&de, 0, sizeof de);
        de.len = sizeof de;
        de.handle = (uint16_t)h;
        if (fs_readdir(&de))
            break;
        if (de.kind != FSK_FOLDER)
            continue;
        if (addname(path, de.name)) {
            say_err(me, de.name, E_BADNAME);
            continue;
        }
        walk();
        path[n] = 0;
    }
    fs_close(h);
    return 0;
}

static void counted(void)
{
    if (stopped || !room_for_line())
        return;
    outu(nfiles);
    out(nfiles == 1 ? " file, " : " files, ");
    outu(nbytes);
    out(" bytes; ");
    outu(nfolders);
    out(nfolders == 1 ? " folder" : " folders");
    nl();
}

int main(void)
{
    char *a, *w, *word0 = 0, *v;
    int q, q0 = 0;
    unsigned e, n;
    struct row r;

    start("DIR");
    a = line;
    for (;;) {                          /* the switches, in either case; the first other word is the path */
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (!is_switch(w, q)) {
            if (!word0) {
                word0 = w;
                q0 = q;
            }
            continue;
        }
        v = w + 1;
        if (same(v, "W"))
            wide = 1;
        else if (same(v, "D"))
            dates = 1;
        else if (same(v, "S"))
            sub = 1;
        else if (same(v, "P"))
            paging = 1;
        else if ((v[0] == 'O' || v[0] == 'o') && v[1] == ':' && v[2] && !v[3]
                 && (v[2] == 'N' || v[2] == 'S' || v[2] == 'D' || v[2] == 'T'
                     || v[2] == 'n' || v[2] == 's' || v[2] == 'd' || v[2] == 't'))
            order = v[2] & ~32;
        else {
            say_bad("DIR: ", w, "? (-W, -O:N, -O:S, -O:D, -O:T, -D, -S or -P)");
            goto done;
        }
    }
    if (paging && (in_file() || out_file()))
        paging = 0;
    if (!word0)
        word0 = "";
    if (is_pattern(word0, q0)) {
        pat = leaf(word0);
        folder_of(path, word0);
        n = slen(path);
        if (n > 1 && path[n - 1] == '/' && path[n - 2] != ':')
            path[n - 1] = 0;
    } else {
        scpy(path, *word0 ? word0 : ".", sizeof path);
        if ((e = info(path, &fi)) != 0) {
            say_err(me, path, e);
            goto done;
        }
        if (fi.kind == FSK_FILE) {      /* a file: its name and length */
            outpad(fi.name, 32);
            if (dates) {
                row_of(&r, &fi);
                numpad(r.length, 10);
                sh_fatdate(r.modified);
            } else
                outu(fi.length);
            outnl();
            goto done;
        }
        if (!*word0)
            path[0] = 0;
    }
    if (sub && !path[0] && proc_cwd(path, sizeof path, &n))
        path[0] = 0;                    /* (-S: the current folder's path, for its heading) */
    if (order) {
        unsigned pages;
        void *b;

        for (pages = MEM_BANK; pages >= 4u; pages /= 2u)
            if (!mem_alloc(pages, 0, 0, &b)) {
                room = (char *)b;
                roomsz = (unsigned long)pages * MEM_PAGE;
                break;
            }
    }
    if (walk())
        goto done;
    if (pat && !nfiles && !nfolders) {
        say_err(me, word0, E_NOTFOUND);
        goto done;
    }
    if (sub && !stopped && room_for_line())
        nl();
    counted();
done:
    if (room)
        mem_free(room);
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
