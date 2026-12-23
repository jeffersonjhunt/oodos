/* help.c: HELP, a command program (OODOS 2.8: hw/future/help-system.md, milestone 1; the User's Guide's chapter 3,
 * sh-help), the shell's built-in until then: the books' pages. From OODOS 2.9 (milestone 2) on the full screen,
 * helpview.c's viewer, when it can have it; as text otherwise.
 *
 *   HELP                   the index of every book (as text: the system's book's contents, then the books' names)
 *   HELP word              the page the word finds, in any book; several: a list to pick one from
 *   HELP book/word         the page in that book, never asking
 *   -T                     text, whatever the console (a terminal on COM1)
 *
 * A book is a .HLP file (oodos2/dflat/mkhelp.py has the format): SYSTEM:/System/Help/OODOS.HLP, the system's, made
 * from the User's Guide; any other .HLP there; and each bundle's NAME.HLP (EDIT.APP/EDIT.HLP), in the folders PATH
 * names, in order, where the shell finds programs (OODOS 2.15, oodos issue 214: path.c; an entry written twice read
 * once, `.` too when the current folder is written in full before it). They are looked for each time HELP runs: no
 * index to go stale. A book's extension block gives its name, its first page, its pages' titles and
 * the words that find them; a book made without one is still read, its name the file's and each page found by its
 * name.
 *
 * A word is looked up in every book's words in either case, and is a book's name for its first page. One page: it
 * is shown. Several: a list, the system's book first. None: the pages' titles that hold the word; still none,
 * "HELP: WORD: no help found (HELP alone shows every book)", as text, whatever the console.
 *
 * The full screen (helpview.c) when HELP's input and output are both the console, it has the console (not a job in
 * the background), -T isn't given and there is a video card to hold. Otherwise text: a page is its title, an empty
 * line, then its text, the links shown as their text; a list a line for each, "HELP BOOK/WORD" and the page's title.
 * On the console it stops after each screenful until a key, as DIR -P does (files.c). */
#include <string.h>
#include "help.h"

#define POOL    1536u                   /* the books' paths */

struct book books[BOOKS];
unsigned nbooks;
static char pool[POOL];
static unsigned pooled;
struct pick picks[PICKS];
unsigned npicks;
char text[TEXT];
static char lookfor[SH_LINE + 1];       /* the word asked for */
static char dir[PATH_BUF], path[PATH_BUF];     /* (OODOS 2.15) as long as a path may be */
static struct fs_info de;
static union {
    struct proc_list b;
    char room[4 + 64 * sizeof(struct proc_entry)];
} pl;

/* ---- one file read at a time, through a buffer: kept open, and its buffer kept, until another is read (a book is
 * opened once, not for each thing read of it: an open costs as much as reading a page's index) ---- */

unsigned fh, rn, rp, rerr;
static int is_open;
static unsigned long rat;               /* the file's place of rb[0] */
unsigned char rb[256];
static char opened[PATH_BUF];

static void r_shut(void)
{
    if (is_open)
        fs_close(fh);
    is_open = 0;
}

int r_open(const char *p)
{
    rerr = 0;
    if (is_open && strcmp(opened, p) == 0)
        return 1;
    r_shut();
    rn = rp = 0;
    rat = 0;
    if (fs_open(p, FSO_READ, &fh))
        return 0;
    scpy(opened, p, sizeof opened);
    is_open = 1;
    return 1;
}

void r_seek(unsigned long at)
{
    unsigned long got;

    if (at >= rat && at < rat + rn) {   /* (already in the buffer) */
        rp = (unsigned)(at - rat);
        return;
    }
    rn = rp = 0;
    rat = at;
    if (fs_seek(fh, (long)at, FSS_SET, &got))
        rerr = 1;
}

static unsigned long r_tell(void)
{
    return rat + rp;
}

int r_byte(void)
{
    if (rp >= rn) {
        rat += rn;
        rp = 0;
        if (rerr || fs_read(fh, rb, sizeof rb, &rn) || !rn) {
            rerr = 1;
            rn = 0;
            return -1;
        }
    }
    return rb[rp++];
}

unsigned r_u16(void)
{
    unsigned lo = (unsigned)R_BYTE() & 255u;

    return lo | ((unsigned)R_BYTE() & 255u) << 8;
}

static unsigned long r_u32(void)
{
    unsigned long lo = r_u16();

    return lo | (unsigned long)r_u16() << 16;
}

/* n bytes from the file's place `at` into dst, by the file's own reads, the buffer left for the next r_seek: 1, or 0
 * if they aren't all there. */
int r_read(unsigned long at, void *dst, unsigned n)
{
    unsigned long got;
    unsigned done;
    unsigned char *d = dst;

    rn = rp = 0;                        /* (the buffer, emptied: the next r_seek seeks) */
    rat = at + n;
    if (fs_seek(fh, (long)at, FSS_SET, &got))
        return 0;
    while (n) {
        if (fs_read(fh, d, n, &done) || !done)
            return 0;
        d += done;
        n -= done;
    }
    return 1;
}

/* A string as the table and the block keep one: its length (2), its bytes and a 0 if it has any. Up to cap - 1 of
 * them into s (s 0: passed over); the length. */
static unsigned r_str(char *s, unsigned cap)
{
    unsigned n = r_u16(), i;
    int c;

    if (n > 0x7FFFu)                    /* (-1: none) */
        n = 0;
    if (!s) {
        if (n)
            r_seek(r_tell() + n + 1);
        return n;
    }
    for (i = 0; i < n; i++) {
        c = R_BYTE();
        if (i + 1 < cap)
            s[i] = (char)c;
    }
    if (n)
        R_BYTE();
    s[n < cap ? n : cap - 1] = 0;
    return n;
}

/* ---- the books ---- */

static const char *keep(const char *s)
{
    unsigned n = slen(s) + 1;
    char *k;

    if (pooled + n > POOL)
        return 0;
    k = pool + pooled;
    memcpy(k, s, n);
    pooled += n;
    return k;
}

/* The book at p, its block read, added: 1, or 0 if it isn't one. */
static int add_book(const char *p)
{
    struct book *b;
    unsigned i;
    unsigned long length, at;
    char mark[4];

    if (nbooks >= BOOKS || !r_open(p))
        return 0;
    b = &books[nbooks];
    memset(b, 0, sizeof *b);
    if (fs_seek(fh, 0, FSS_END, &length) || length < 16)   /* (its length, without a second look by its path) */
        goto no;
    r_seek(length - 12);
    at = r_u32();
    for (i = 0; i < 4; i++)
        mark[i] = (char)r_byte();
    b->table = r_u32();
    b->length = length;
    if (memcmp(mark, "HELP", 4) == 0) {         /* the block, version 1 or later: its head, and nothing more */
        b->block = at;
        r_seek(at);
        if (r_u16() < 1)
            goto none;
        b->start = r_u16();
        b->pages = r_u16();
        r_u16();
        b->recs = r_u32();
        b->titles = r_u32();
        r_str(b->name, sizeof b->name);
        b->buckets = r_tell();
        if (rerr || b->start >= b->pages || !b->name[0])
            goto none;
    } else {
none:
        b->recs = b->titles = b->buckets = b->block = 0;
        b->start = 0;
        r_seek(b->table);
        b->pages = r_u16();
        scpy(b->name, leaf(p), sizeof b->name);  /* the file's name, less its extension */
        for (i = 0; b->name[i]; i++)
            if (b->name[i] == '.')
                b->name[i] = 0;
    }
    if (rerr || !b->pages || b->pages > 0x7FFFu)
        goto no;
    if ((b->path = keep(p)) == 0)
        return 0;
    nbooks++;
    return 1;
no:
    return 0;
}

/* Each bundle in folder d: its book, NAME.APP/NAME.HLP. */
static void bundles(const char *d)
{
    unsigned h, n, k;
    char *dot;

    if (fs_open(d, FSO_READ, &h))
        return;
    for (;;) {
        memset(&de, 0, sizeof de);
        de.len = sizeof de;
        de.handle = (uint16_t)h;
        if (fs_readdir(&de))
            break;
        if (de.kind != FSK_FOLDER || !(de.flags & FSF_BUNDLE))
            continue;
        n = slen(d);                        /* (OODOS 2.15) d, '/', NAME.APP, '/', NAME, ".HLP": within PATH_BUF, */
        k = n && d[n - 1] != '/' && d[n - 1] != ':';    /* (not files.c's addname: the whole is checked first) */
        if (n + k + 2 * slen(de.name) + 6 >= sizeof path)
            continue;
        scpy(path, d, sizeof path);
        if (k)
            path[n++] = '/';
        scpy(path + n, de.name, sizeof path - n);
        if ((dot = strchr(de.name, '.')) != 0)
            *dot = 0;
        n = slen(path);
        path[n] = '/';
        scpy(path + n + 1, de.name, sizeof path - n - 1);
        scat(path, ".HLP", sizeof path);
        add_book(path);
    }
    fs_close(h);
}

/* (OODOS 2.15) PATH's entry (*s, *n) as HELP reads it: the current folder's path (dir) for `.`, else its text without
 * a '/' at its end, its length in *n. 0 if it is empty (or `.` with no current folder). */
static int entry_as(const char **s, unsigned *n)
{
    const char *t = *s;
    unsigned k = *n;

    if (!k)
        return 0;
    if (k == 1 && t[0] == '.') {
        if (!dir[0])
            return 0;
        *s = dir;
        *n = slen(dir);
        return 1;
    }
    if (k > 1 && t[k - 1] == '/' && t[k - 2] != ':' && t[k - 2] != '/')
        *n = k - 1;
    return 1;
}

static int up(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* Every book: the help area's (OODOS.HLP first), then the bundles' in each of PATH's folders, in order, an entry
 * written twice (by its text, `.` as the current folder's path) read once. Each is read where it is, in PATH's own
 * block, 0-ended there while its folder is read, so that an entry as long as a path may be needs no copy. */
static void find_books(void)
{
    unsigned h, n, e, k, i;
    char *pv, *d, c;
    const char *v, *s, *u, *t;

    add_book(HELPDIR "/OODOS.HLP");
    if (!fs_open(HELPDIR, FSO_READ, &h)) {
        for (;;) {
            memset(&de, 0, sizeof de);
            de.len = sizeof de;
            de.handle = (uint16_t)h;
            if (fs_readdir(&de))
                break;
            if (de.kind != FSK_FILE || !ends_with(de.name, ".HLP") || same(de.name, "OODOS.HLP"))
                continue;
            scpy(path, HELPDIR "/", sizeof path);
            scat(path, de.name, sizeof path);
            add_book(path);
        }
        fs_close(h);
    }
    if (proc_cwd(dir, sizeof dir, &n) == 0) {
        n = slen(dir);
        if (n > 1 && dir[n - 1] == '/' && dir[n - 2] != ':')
            dir[n - 1] = 0;
    } else
        dir[0] = 0;
    if ((pv = path_get(&e)) == 0)
        return;
    for (v = pv; path_next(&v, &s, &n); ) {
        d = (char *)s;
        if (!entry_as(&s, &n))
            continue;
        for (u = pv; path_next(&u, &t, &k) && t != d; ) {   /* an entry before it, the same text: read already */
            if (!entry_as(&t, &k) || k != n)
                continue;
            for (i = 0; i < n && up(t[i]) == up(s[i]); i++)
                ;
            if (i == n)
                break;
        }
        if (t != d)
            continue;
        if (s == dir)
            bundles(dir);
        else {
            c = d[n];
            d[n] = 0;
            bundles(d);
            d[n] = c;                       /* (the value as it was: the entries after it read again from pv) */
        }
    }
    mem_free(pv);
}

/* ---- finding pages ---- */

void pick(unsigned b, unsigned page, int named)
{
    unsigned i;

    for (i = 0; i < npicks; i++)
        if (picks[i].book == b && picks[i].page == page)
            return;
    if (npicks < PICKS) {
        picks[npicks].book = (unsigned char)b;
        picks[npicks].page = page;
        picks[npicks].named = (unsigned char)named;
        npicks++;
    }
}

/* 1 if s holds w, in either case, as a word of its own (not inside a longer one). */
static int holds(const char *s, const char *w)
{
    unsigned n = slen(w), i;
    const char *p;
    int a, c;

    if (!n)
        return 0;
    for (p = s; *p; p++) {
        if (p > s && ((p[-1] | 32) >= 'a' && (p[-1] | 32) <= 'z'))
            continue;
        for (i = 0; i < n && p[i]; i++) {
            a = p[i];
            c = w[i];
            if (a >= 'a' && a <= 'z')
                a -= 32;
            if (c >= 'a' && c <= 'z')
                c -= 32;
            if (a != c)
                break;
        }
        if (i == n && !((p[n] | 32) >= 'a' && (p[n] | 32) <= 'z'))
            return 1;
    }
    return 0;
}

/* a's order against b's, in capitals: below 0, 0 or above, as strcmp. */
int order(const char *a, const char *b)
{
    int x, y;

    for (;; a++, b++) {
        x = (unsigned char)*a;
        y = (unsigned char)*b;
        if (x >= 'a' && x <= 'z')
            x -= 32;
        if (y >= 'a' && y <= 'z')
            y -= 32;
        if (x != y || !x)
            return x - y;
    }
}

/* Book b's pages found by w: by its words (a page's name, in a book without them), or (titles 1) its titles. The
 * words are in the order of their capitals, so the look ends at the first past w. */
void look(unsigned b, const char *w, int titles)
{
    struct book *k = &books[b];
    unsigned i, page;
    unsigned long from, to;
    int c;

    if (!r_open(k->path))
        return;
    if (titles && k->titles) {
        r_seek(k->titles);
        for (i = 0; i < k->pages && !rerr; i++) {
            r_str(text, sizeof text);
            if (holds(text, w))
                pick(b, i, 1);
        }
    } else if (!titles && k->buckets) {
        c = (unsigned char)w[0];            /* w's bucket: its first capital's (mkhelp.py's bucket()) */
        if (c >= 'a' && c <= 'z')
            c -= 32;
        c = c < 'A' ? 0 : c <= 'Z' ? c - '@' : 27;
        r_seek(k->buckets + 4u * (unsigned)c);
        from = r_u32();
        to = r_u32();
        r_seek(from);
        while (r_tell() < to && !rerr) {
            r_str(text, sizeof text);
            page = r_u16();
            if ((c = order(text, w)) > 0)
                break;
            if (!c && page < k->pages)
                pick(b, page, 0);
        }
    } else if (!titles) {
        r_seek(k->table + 2);
        for (i = 0; i < k->pages && !rerr; i++) {
            r_str(text, sizeof text);
            r_str(0, 0);
            r_u32();
            r_u32();
            r_u32();
            r_u16();
            if (same(text, w))
                pick(b, i, 1);
        }
    }
}

/* Book b's page's name (names 1) or title into text: from the block, or its table. */
static void title_of(unsigned b, unsigned page, int names)
{
    struct book *k = &books[b];
    unsigned i;

    text[0] = 0;
    if (!r_open(k->path))
        return;
    if (k->recs && !names) {
        r_seek(k->recs + 12ul * page + 8u);
        r_seek(r_u32());
        r_str(text, sizeof text);
    } else {
        r_seek(k->table + 2);
        for (i = 0; i <= page && !rerr; i++) {
            r_str(text, NAME);
            r_str(0, 0);
            r_u32();
            r_u32();
            r_u32();
            r_u16();
        }
    }
}

/* ---- a page, as text ---- */

static unsigned kid0[512], kid1[512];   /* the Huffman tree's inner nodes' two branches, by node (256 up) */

/* A line of the page with its links' marks taken out, as the help box shows it, and its blanks at the end. */
void show(char *s)
{
    char *d = s, *p = s;
    unsigned n;

    while (*p) {
        if (p[0] == '[' && (p[1] == '.' || p[1] == '*') && p[2]) {
            p += 3;                         /* "[..text]<name>": the text */
            while (*p && *p != ']')
                *d++ = *p++;
            if (*p == ']')
                p++;
            if (*p == '<')
                while (*p && *p++ != '>')
                    ;
        } else
            *d++ = *p++;
    }
    *d = 0;
    for (n = slen(s); n && s[n - 1] == ' '; n--)
        s[n - 1] = 0;
}

/* A line said, the stop after a screenful kept: 0 once ^C ended it. A line wider than the screen takes its rows. */
static int say(const char *s)
{
    unsigned n = slen(s);

    if (!room_for_line())
        return 0;
    out(s);
    pnl();
    for (; n > scr_cols(); n -= scr_cols())
        plines++;
    return 1;
}

/* The tree's book (decode reads a book's tree once, until another book's page is read). */
static unsigned tree_of = BOOKS;
static unsigned root;

int decode(unsigned b, unsigned long place, unsigned bit, unsigned height, int (*fn)(char *line))
{
    struct book *k = &books[b];
    unsigned i, nodes, got, cur = 0, h, left;
    int c;

    if (!r_open(k->path))
        return 0;
    if (tree_of != b) {
        tree_of = BOOKS;
        r_seek(2);
        nodes = r_u16();
        root = r_u16();
        for (i = 256; i < nodes && i < 512u; i++) {
            kid0[i] = r_u16();
            kid1[i] = r_u16();
            if (kid0[i] >= nodes || kid1[i] >= nodes)
                break;
        }
        if (rerr || nodes < 257u || nodes > 511u || i < nodes || root < 256u || root >= nodes)
            return 0;
        tree_of = b;
    }
    r_seek(place);
    left = 0;                               /* the bits of cur not yet taken, its highest first */
    if (bit < 8u) {
        cur = ((unsigned)R_BYTE() << bit) & 255u;
        left = 8u - bit;
    }
    for (i = 0; i <= height && !rerr; i++) {
        got = 0;
        for (;;) {                          /* decomp.c's GetHelpLine: the tree walked a bit at a time */
            h = root;
            do {
                if (!left) {
                    if ((c = R_BYTE()) < 0)
                        return 1;
                    cur = (unsigned)c;
                    left = 8;
                }
                h = cur & 0x80u ? kid0[h] : kid1[h];
                cur <<= 1;
                left--;
            } while (h > 255u);
            if (h == '\n')
                break;
            if (h != '\r' && got + 1 < sizeof text)
                text[got++] = (char)h;
        }
        text[got] = 0;
        if (!fn(text))
            break;
    }
    return 1;
}

static unsigned said;                   /* lines said of the page */
static int gap = 1;                     /* 1: an empty line after the title (not the contents': one screen) */

/* A line of a page said as text (decode's fn): 0 once ^C ended it. */
static int say_line(char *s)
{
    show(s);
    if (!say(s))
        return 0;
    if (said++ == 0 && gap && !say(""))     /* (after the title) */
        return 0;
    return !stopped;
}

/* Book b's page: its title, an empty line, its text. */
static void page_of(unsigned b, unsigned page)
{
    struct book *k = &books[b];
    unsigned i, bit = 8, height = 0;
    unsigned long place = 0;

    if (!r_open(k->path)) {
        say_err("HELP", k->path, E_NOTFOUND);
        return;
    }
    if (k->recs) {                          /* the page's record */
        r_seek(k->recs + 12ul * page);
        place = r_u32();
        bit = r_u16();
        height = r_u16();
    } else {
        r_seek(k->table + 2);
        for (i = 0; i <= page && !rerr; i++) {
            r_str(0, 0);
            r_str(0, 0);
            place = r_u32();
            bit = r_u16();
            height = r_u16();
            r_u16();
            r_u32();
        }
    }
    said = 0;
    if (!decode(b, place, bit, height, say_line))
        say_why(k->path, "not a help file");
}

/* ---- HELP ---- */

/* 1 if HELP has the console (it isn't a job in the background). */
static int foreground(void)
{
    unsigned id, parent, n, i;

    pl.b.len = sizeof pl;
    if (!proc_self(&id, &parent) && !proc_list(&pl.b, &n))
        for (i = 0; i < pl.b.count; i++)
            if (pl.b.e[i].id == id)
                return (pl.b.e[i].flags & PLF_FG) != 0;
    return 1;
}

/* HELP alone: the system's book's first page, its contents (its title, then straight on: one screen), then the
 * books' names on one line. */
static void contents(void)
{
    unsigned i;

    if (nbooks && same(books[0].path, HELPDIR "/OODOS.HLP")) {
        gap = 0;
        page_of(0, books[0].start);
        gap = 1;
        if (!say(""))
            return;
    }
    scpy(text, "Books: ", sizeof text);
    for (i = 0; i < nbooks; i++) {
        if (i)
            scat(text, ", ", sizeof text);
        scat(text, books[i].name, sizeof text);
    }
    scat(text, " (HELP word looks in each; HELP book/word in one)", sizeof text);
    say(text);
}

/* 1 if pick i is to be listed by its page's name: found other than by the word in its book, or a page the word
 * finds in its book already listed (HELP book/word shows the first). */
static int by_name(unsigned i)
{
    unsigned j;

    if (picks[i].named)
        return 1;
    for (j = 0; j < i; j++)
        if (picks[j].book == picks[i].book)
            return 1;
    return 0;
}

/* The pages found, a line each, to pick one by: its book/word form (the word, or the page's name), then its title,
 * cut to the screen's width. */
static void pick_list(const char *w)
{
    unsigned i, n, pad = 0;

    for (i = 0; i < npicks; i++) {      /* the widest book/word form */
        n = slen(books[picks[i].book].name) + 1;
        if (by_name(i)) {
            title_of(picks[i].book, picks[i].page, 1);
            n += slen(text);
        } else
            n += slen(w);
        if (n > pad)
            pad = n;
    }
    scpy(path, w, sizeof path);
    scat(path, ": several pages; HELP book/word for one:", sizeof path);
    if (!say(path))
        return;
    for (i = 0; i < npicks; i++) {
        scpy(path, "  ", sizeof path);
        scat(path, books[picks[i].book].name, sizeof path);
        scat(path, "/", sizeof path);
        if (by_name(i)) {
            title_of(picks[i].book, picks[i].page, 1);
            scat(path, text, sizeof path);
        } else
            scat(path, w, sizeof path);
        while (slen(path) < pad + 4u)
            scat(path, " ", sizeof path);
        title_of(picks[i].book, picks[i].page, 0);
        show(text);
        scat(path, text, sizeof path);
        path[79] = 0;                   /* (a line of the screen) */
        if (!say(path))
            return;
    }
}

int main(void)
{
    char *a, *w, *slash;
    int q, full, text_only = 0;
    unsigned i, only = BOOKS;

    start("HELP");
    a = line;
    lookfor[0] = 0;
    for (;;) {                          /* the switches; the other words, joined by a space, are the word */
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (is_switch(w, q)) {
            if (!same(w + 1, "T")) {
                say_bad("HELP: ", w, "? (-T)");
                goto done;
            }
            text_only = 1;
            continue;
        }
        if (lookfor[0])
            scat(lookfor, " ", sizeof lookfor);
        scat(lookfor, w, sizeof lookfor);
    }
    paging = !in_file() && !out_file() && foreground();
    full = paging && !text_only;        /* (the full screen, if the display is to be had: view says) */
    find_books();
    if (!lookfor[0]) {
        if (!nbooks)
            say_why("SYSTEM:/System/Help", "no help found (no books there or in the bundles)");
        else if (!full || !view(V_INDEX, lookfor))
            contents();
        goto done;
    }
    w = lookfor;
    if ((slash = strchr(lookfor, '/')) != 0) {     /* book/word: that book only, if there is one of that name */
        *slash = 0;
        for (i = 0; i < nbooks; i++)
            if (same(books[i].name, lookfor)) {
                only = i;
                break;
            }
        if (only < BOOKS)
            w = slash + 1;
        else
            *slash = '/';
    }
    for (i = 0; i < nbooks; i++) {
        if (only < BOOKS && i != only)
            continue;
        if (only >= BOOKS && same(books[i].name, w))   /* (a book's name: its first page) */
            pick(i, books[i].start, 1);
        look(i, w, 0);
    }
    if (!npicks && only < BOOKS) {      /* book/word: a page's name too */
        for (i = 0; i < books[only].pages && !npicks; i++) {
            title_of(only, i, 1);
            if (same(text, w))
                pick(only, i, 1);
        }
    }
    if (!npicks) {
        for (i = 0; i < nbooks; i++)
            if (only >= BOOKS || i == only)
                look(i, w, 1);
    }
    if (!npicks) {
        scpy(path, lookfor, sizeof path);
        if (only < BOOKS) {
            scat(path, "/", sizeof path);
            scat(path, w, sizeof path);
        }
        say_why(path, "no help found (HELP alone shows every book)");
    } else if (npicks == 1 || only < BOOKS) {
        if (!full || !view(V_PAGE, w))
            page_of(picks[0].book, picks[0].page);
    } else if (!full || !view(V_PICK, w))
        pick_list(w);
done:
    r_shut();
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
