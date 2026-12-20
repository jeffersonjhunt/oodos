/* helpview.c: HELP's full screen (OODOS 2.9: hw/future/help-system.md, milestone 2; the screens the owner chose from
 * the mockups, oodos#7): a manual reader over every book help.c found, its own, on D-Flat's port layer
 * (oodos2/dflat/port: oo2screen.c's text surface and oo2input.c's keys and mouse), not on D-Flat's windows, in the
 * colours and with the keys of D-Flat's help box.
 *
 * - The index (HELP alone, I): two panes, the books (each book, then "Words A to Z", every book's words, and "Using
 *   help"), and the chosen one's pages: its topics by title, then the pages named by a word in capitals (the
 *   system's commands, Basic's keywords) in columns. Tab moves between the panes; a letter typed jumps.
 * - A page: row 0 the book and the page's title, and its Prev and Next (Alt+P, Alt+N) or how far it is scrolled;
 *   the rows below it the page; the last row the keys. Its links (Tab, Shift+Tab, Enter or a click) go to a page of the book or of
 *   another (<BOOK/name>); a definition opens in a small box until a key. Back (Backspace, Alt+B) returns, 100 deep,
 *   across books. A page of a book other than the system's ends with links to its contents and the index.
 * - The pick list, for a word several books have (HELP DELETE), the system's book first; Esc leaves HELP.
 * - The find line (/): the words and titles that start with what is typed, listed as it is typed; Enter opens one.
 * - F1: "Using help", the system's book's page on HELP itself. Esc leaves HELP.
 *
 * A book's table and extension block are read whole the first time it is needed (one read each), and every lookup
 * is in memory from then on; a page is decoded once into a buffer and the screen drawn from a copy of its cells.
 *
 * (OODOS 2.12, oodos issue 94) The screen is the terminal's, its size the terminal's (80 x 30 at least), read again
 * when it changes (a font, the terminal's mode). A page's text is as its book has it at 80 columns; wider, its
 * paragraphs are filled again to the width, ten columns in from the right as at 80, its tables and code lines as they
 * are (reflow).
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). */
#include <string.h>
#include <stdlib.h>
#include "help.h"
#include "../dflat/keys.h"

/* ---- the port layer's calls (oodos2/dflat/port), declared here: D-Flat's headers aren't HELP's ---- */
int dfp_open(void);
void dfp_close(void);
int dfp_newsize(void);
extern int dfp_cols, dfp_rows;          /* the terminal's size (oo2screen.c) */
void dfp_toscreen(const void *bf, unsigned off, unsigned len);
void dfp_poll(void);
void dfp_idle(void);
unsigned char keyhit(void);             /* (D-Flat's BOOL: a byte) */
int getkey(void);
int button_releases(void);
void get_mouseposition(int *x, int *y);
void show_mousecursor(void);
void cursor(int x, int y);
void hidecursor(void);
void unhidecursor(void);
void beep(void);

/* oo2input.c sleeps until D-Flat's next timer (message.c's); HELP has none. */
int dfp_timer_ticks(void)
{
    return -1;
}

/* ---- the colours (D-Flat's help box's, config.c's HELPBOX, and its status bar's) and the characters (code page
 * 437) ---- */
#define A_TITLE  0x1Fu                  /* white on blue */
#define A_PAGE   0x70u                  /* black on light grey */
#define A_LINK   0x7Fu                  /* white on light grey */
#define A_SEL    0x17u                  /* light grey on blue: the chosen link */
#define A_HEAD   0x71u                  /* blue on light grey */
#define A_DIM    0x78u                  /* dark grey on light grey */
#define A_KEYS   0x30u                  /* black on cyan */
#define A_HOT    0x34u                  /* red on cyan */
#define A_BOX    0x30u
#define A_BOXSEL 0x1Fu
#define A_SHADOW 0x08u                  /* dark grey on black */

static unsigned W = 80, H = 30;         /* the screen's columns and rows: the terminal's */
#define ROWS     (H - 2u)               /* a page's rows on the screen */
#define LASTCOL  (W - 1u)
#define KEYROW   (H - 1u)               /* the keys' row */
#define BOOK_W   70u                    /* a book's lines at most (mkhelp.py's), filled again only if wider */
#define P_INDEX  0xFFu                  /* a place that is the index */
#define P_PICK   0xFEu                  /* ... the pick list */

/* ---- the screen: a copy of its cells, drawn into, then sent whole ---- */

static unsigned char *scr, *under;      /* the cells; the find line's copy of what is under it */

/* The cells for the terminal's size, now: 1, or 0 if there is no memory for them (those before kept). */
static int screen_size(void)
{
    unsigned n = (unsigned)dfp_cols * (unsigned)dfp_rows * 2u;
    unsigned char *a = malloc(n), *b = malloc(n);

    if (a == NULL || b == NULL) {
        free(a);
        free(b);
        return scr != NULL;
    }
    free(scr);
    free(under);
    scr = a;
    under = b;
    W = (unsigned)dfp_cols;
    H = (unsigned)dfp_rows;
    return 1;
}

static unsigned char *at(unsigned x, unsigned y)
{
    return scr + (y * W + x) * 2u;
}

/* Up to n characters of s at (x, y), in a. */
static void putn(unsigned x, unsigned y, const char *s, unsigned n, unsigned a)
{
    unsigned char *c = at(x, y);

    for (; n && *s && x < W; n--, x++, c += 2) {
        c[0] = (unsigned char)*s++;
        c[1] = (unsigned char)a;
    }
}

static void put(unsigned x, unsigned y, const char *s, unsigned a)
{
    putn(x, y, s, 0xFFFFu, a);
}

/* Columns x0 to x1 - 1 of row y: ch in a. */
static void fill(unsigned x0, unsigned x1, unsigned y, unsigned ch, unsigned a)
{
    unsigned char *c = at(x0, y);

    for (; x0 < x1 && x0 < W; x0++, c += 2) {
        c[0] = (unsigned char)ch;
        c[1] = (unsigned char)a;
    }
}

/* Their colour only. */
static void tint(unsigned x0, unsigned x1, unsigned y, unsigned a)
{
    unsigned char *c = at(x0, y);

    for (; x0 < x1 && x0 < W; x0++, c += 2)
        c[1] = (unsigned char)a;
}

static void flush(void)
{
    dfp_toscreen(scr, 0, W * H * 2u);
}

/* A box from (x0, y0) to (x1, y1), its title in its top edge, a blank inside. */
static void frame(unsigned x0, unsigned y0, unsigned x1, unsigned y1, unsigned a, const char *title)
{
    unsigned y, n;

    for (y = y0; y <= y1; y++)
        fill(x0, x1 + 1, y, ' ', a);
    fill(x0 + 1, x1, y0, 0xC4, a);
    fill(x0 + 1, x1, y1, 0xC4, a);
    *at(x0, y0) = 0xDA;
    *at(x1, y0) = 0xBF;
    *at(x0, y1) = 0xC0;
    *at(x1, y1) = 0xD9;
    for (y = y0 + 1; y < y1; y++) {
        *at(x0, y) = 0xB3;
        *at(x1, y) = 0xB3;
    }
    n = slen(title);
    if (n && n + 4 <= x1 - x0) {
        y = x0 + (x1 - x0 + 1 - n - 2) / 2;
        fill(y, y + n + 2, y0, ' ', a);
        put(y + 1, y0, title, a);
    }
}

/* A box's shadow: two columns at its right and a row below, darkened. */
static void shadow(unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned y;

    for (y = y0 + 1; y <= y1 + 1 && y < KEYROW; y++)
        tint(x1 + 1, x1 + 3, y, A_SHADOW);
    if (y1 + 1 < KEYROW)
        tint(x0 + 2, x1 + 3, y1 + 1, A_SHADOW);
}

/* Row 0: left at its start, right at its end. */
static void title_row(const char *left, const char *right)
{
    unsigned n = slen(right);

    fill(0, W, 0, ' ', A_TITLE);
    putn(0, 0, left, n + 3 < LASTCOL ? LASTCOL - n - 3 : 0, A_TITLE);
    put(LASTCOL - n, 0, right, A_TITLE);
}

/* The last row: each key in red, then what it does. */
static void keyline(const char *const *k)
{
    unsigned x = 1;

    fill(0, W, KEYROW, ' ', A_KEYS);
    for (; *k; k += 2) {
        put(x, KEYROW, k[0], A_HOT);
        x += slen(k[0]) + 1;
        put(x, KEYROW, k[1], A_KEYS);
        x += slen(k[1]) + 1;
    }
}

static const char *const page_keys[] = {
    "Tab", "Link", "Enter", "Go", "Bksp", "Back", "I", "Index", "/", "Find", "Alt+P/N", "Prev/Next", "Esc", "Quit", 0
};
static const char *const index_keys[] = {
    "\x18\x19", "Move", "Tab", "Pane", "Enter", "Open", "/", "Find", "F1", "Using help", "Esc", "Quit", 0
};
static const char *const pick_keys[] = { "\x18\x19", "Choose", "Enter", "Open", "Esc", "Leave HELP", 0 };

/* ---- strings ---- */

static char lft[96], rgt[96];

static int up(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* 1 if s (n characters) starts with p (pn), in either case. */
static int starts(const char *s, unsigned n, const char *p, unsigned pn)
{
    unsigned i;

    if (pn > n)
        return 0;
    for (i = 0; i < pn; i++)
        if (up((unsigned char)s[i]) != up((unsigned char)p[i]))
            return 0;
    return 1;
}

/* a (an characters) against b (bn), in capitals: below 0, 0 or above. */
static int cmpn(const char *a, unsigned an, const char *b, unsigned bn)
{
    unsigned i;
    int x, y;

    for (i = 0; i < an && i < bn; i++) {
        x = up((unsigned char)a[i]);
        y = up((unsigned char)b[i]);
        if (x != y)
            return x - y;
    }
    return an < bn ? -1 : an > bn;
}

/* n characters of s added to d (cap its size). */
static void catn(char *d, const char *s, unsigned n, unsigned cap)
{
    unsigned k = slen(d);

    while (n-- && *s && k + 1 < cap)
        d[k++] = *s++;
    d[k] = 0;
}

static void catu(char *d, unsigned v, unsigned cap)
{
    char t[6];
    unsigned i = 0;

    do
        t[i++] = (char)('0' + v % 10u);
    while ((v /= 10u) != 0);
    while (i) {
        t[5] = t[--i];
        catn(d, t + 5, 1, cap);
    }
}

/* A title's short form: up to its first ": " (DIR's "DIR: a folder's entries" is DIR). */
static unsigned short_len(const char *s, unsigned n)
{
    unsigned i;

    for (i = 0; i + 1 < n; i++)
        if (s[i] == ':' && s[i + 1] == ' ')
            return i;
    return n;
}

/* Where what a title says starts, past a command's or keyword's name and ": " ("DELETE: delete a file..."). */
static unsigned title_rest(const char *s, unsigned n)
{
    unsigned k = short_len(s, n), i;

    if (k == n)
        return 0;
    for (i = 0; i < k; i++)
        if (!(s[i] >= 'A' && s[i] <= 'Z') && !(s[i] >= '0' && s[i] <= '9') && s[i] != ' ' && s[i] != '$' &&
            s[i] != '#')
            return 0;
    return k + 2;
}

/* ---- the books, in memory: each one's table and block, read whole the first time it is needed ---- */

struct vb {
    unsigned char *tab;                 /* the table, from its count */
    unsigned *ent;                      /* each page's entry: its place in tab */
    unsigned char *blk;                 /* the extension block (0: none) */
    unsigned char state;                /* 0 not read, 1 read, 2 not to be read */
};
static struct vb vbs[BOOKS];

static unsigned u16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static unsigned long u32(const unsigned char *p)
{
    return u16(p) | (unsigned long)u16(p + 2) << 16;
}

/* A string's length as the table and block keep it (-1 none: 0). */
static unsigned slen16(const unsigned char *p)
{
    unsigned n = u16(p);

    return n > 0x7FFFu ? 0 : n;
}

/* The bytes a string takes: its length, its characters and their 0. */
static unsigned skip(const unsigned char *p)
{
    unsigned n = slen16(p);

    return n ? n + 3 : 2;
}

static int is_sys(unsigned b)
{
    return b < nbooks && same(books[b].path, HELPDIR "/OODOS.HLP");
}

/* Book b read: 1, or 0 if it can't be (not a help file, or no memory). */
static int load(unsigned b)
{
    struct book *k = &books[b];
    struct vb *v = &vbs[b];
    unsigned long end, n;
    unsigned i, at;

    if (v->state)
        return v->state == 1;
    v->state = 2;
    end = k->block ? k->block : k->length - 4;
    n = end - k->table;
    if (end <= k->table || n > 0xF000ul || (v->tab = malloc((unsigned)n)) == 0 ||
        (v->ent = malloc(2u * k->pages)) == 0 || !r_open(k->path) || !r_read(k->table, v->tab, (unsigned)n) ||
        u16(v->tab) != k->pages)
        return 0;
    for (i = 0, at = 2; i < k->pages; i++) {
        v->ent[i] = at;
        if (at + 4 > n)
            return 0;
        at += skip(v->tab + at);
        at += skip(v->tab + at);
        at += 14;
        if (at > n)
            return 0;
    }
    if (k->block) {
        n = k->length - 12 - k->block;
        if (n > 0xF000ul || (v->blk = malloc((unsigned)n)) == 0 || !r_read(k->block, v->blk, (unsigned)n))
            return 0;
    }
    v->state = 1;
    return 1;
}

static void load_all(void)
{
    unsigned b;

    for (b = 0; b < nbooks; b++)
        load(b);
}

/* Page p's numbers in the table: its place (4), its bit (2), its height (2), width (2), next (2) and previous (2). */
static const unsigned char *nums(unsigned b, unsigned p)
{
    const unsigned char *e = vbs[b].tab + vbs[b].ent[p];

    e += skip(e);
    return e + skip(e);
}

static const char *name_of(unsigned b, unsigned p, unsigned *n)
{
    const unsigned char *e = vbs[b].tab + vbs[b].ent[p];

    *n = slen16(e);
    return (const char *)e + 2;
}

/* Page p's title, from the block; its name in a book without one. */
static const char *title_of_page(unsigned b, unsigned p, unsigned *n)
{
    const unsigned char *t;
    struct book *k = &books[b];

    if (!vbs[b].blk)
        return name_of(b, p, n);
    t = vbs[b].blk + (unsigned)(u32(vbs[b].blk + (unsigned)(k->recs - k->block) + 12u * p + 8u) - k->block);
    *n = slen16(t);
    return (const char *)t + 2;
}

/* Page p's next (at 10) or previous (at 12), or -1. */
static int chain(unsigned b, unsigned p, unsigned at)
{
    unsigned q = u16(nums(b, p) + at);

    return q < books[b].pages ? (int)q : -1;
}

/* The page of book b named s (n characters): either case, and '?' in a page's name any character, as D-Flat's
 * FindHelp. -1 if none. */
static int find_name(unsigned b, const char *s, unsigned n)
{
    unsigned p, i, m;
    const char *t;

    if (!load(b))
        return -1;
    for (p = 0; p < books[b].pages; p++) {
        t = name_of(b, p, &m);
        if (m != n)
            continue;
        for (i = 0; i < n; i++)
            if (t[i] != '?' && up((unsigned char)t[i]) != up((unsigned char)s[i]))
                break;
        if (i == n)
            return (int)p;
    }
    return -1;
}

/* The words of book b's bucket for c (mkhelp.py's bucket()): where they start and end in its block. */
static const unsigned char *bucket(unsigned b, int c, const unsigned char **end)
{
    struct book *k = &books[b];
    const unsigned char *q = vbs[b].blk + (unsigned)(k->buckets - k->block);

    c = up(c);
    c = c < 'A' ? 0 : c <= 'Z' ? c - '@' : 27;
    *end = vbs[b].blk + (unsigned)(u32(q + 4u * (unsigned)c + 4u) - k->block);
    return vbs[b].blk + (unsigned)(u32(q + 4u * (unsigned)c) - k->block);
}

/* The page word w finds in book b, or -1. */
static int word_page(unsigned b, const char *w)
{
    const unsigned char *p, *end;
    unsigned n = slen(w);

    if (!load(b))
        return -1;
    if (!vbs[b].blk)
        return find_name(b, w, n);
    for (p = bucket(b, (unsigned char)w[0], &end); p < end; p += skip(p) + 2)
        if (!cmpn((const char *)p + 2, slen16(p), w, n))
            return (int)u16(p + skip(p));
    return -1;
}

/* ---- a page: decoded once, its lines shown as the help box shows them, its links found ---- */

#define PG_BYTES 6144u
#define PG_LINES 192u
#define LINKS    64u
#define L_PAGE   0                      /* a link: to a page by its name */
#define L_DEF    1                      /* a definition: the page in a box */
#define L_START  2                      /* the book's contents */
#define L_INDEX  3                      /* the index */

struct link {
    unsigned line;
    unsigned char col, len, kind, tolen;
    unsigned to;                        /* its page's name, in tg */
};

static char pg[PG_BYTES];
static unsigned pgused, nlines;
static unsigned pgoff[PG_LINES];
static unsigned char pglen[PG_LINES], pghead[PG_LINES];
static struct link links[LINKS];
static unsigned nlinks;
static char tg[1024];
static unsigned tgused;

/* Where HELP is: a book's page (book, page, how far scrolled, the chosen link), or the index, or the pick list. */
struct place {
    unsigned char book;
    unsigned page, top;
    int sel;
};
static struct place here;
#define BACKS 100u
static struct place back[BACKS];        /* Back's places, a ring: the oldest dropped past 100 */
static unsigned nback, back_at;

static void add_link(unsigned col, unsigned len, unsigned kind, const char *to, unsigned tolen)
{
    struct link *l;

    if (nlinks >= LINKS || !len || tgused + tolen > sizeof tg)
        return;
    l = &links[nlinks++];
    l->line = nlines;
    l->col = (unsigned char)col;
    l->len = (unsigned char)len;
    l->kind = (unsigned char)kind;
    l->to = tgused;
    l->tolen = (unsigned char)tolen;
    memcpy(tg + tgused, to, tolen);
    tgused += tolen;
}

/* A line as shown added to the page. */
static void add_shown(const char *s, unsigned n)
{
    if (nlines >= PG_LINES || pgused + n > PG_BYTES)
        return;
    pgoff[nlines] = pgused;
    pglen[nlines] = (unsigned char)n;
    pghead[nlines] = 0;
    memcpy(pg + pgused, s, n);
    pgused += n;
    nlines++;
}

/* A line of the page (decode's fn): its marks taken out and its links kept. 0 when the page is full. */
static int page_line(char *s)
{
    static char d[80];
    unsigned col = 0, start, kind;
    char *t;

    if (nlines + 4 >= PG_LINES || pgused + 80u > PG_BYTES)
        return 0;
    while (*s) {
        if (s[0] == '[' && (s[1] == '.' || s[1] == '*') && s[2]) {     /* "[..text]<name>", "[**text]<name>" */
            kind = s[1] == '*' ? L_DEF : L_PAGE;
            s += 3;
            start = col;
            while (*s && *s != ']') {
                if (col < 79u)
                    d[col++] = *s;
                s++;
            }
            if (*s == ']')
                s++;
            t = s;
            if (*s == '<') {
                t = ++s;
                while (*s && *s != '>')
                    s++;
            }
            if (nlines)                 /* (none in the title) */
                add_link(start, col - start, kind, t, (unsigned)(s - t));
            if (*s == '>')
                s++;
        } else {
            if (col < 79u)
                d[col++] = *s;
            s++;
        }
    }
    while (col && d[col - 1] == ' ')
        col--;
    add_shown(d, col);
    if (nlines == 1)
        add_shown("", 0);               /* (an empty line after the title, as HELP's text has) */
    return 1;
}

/* 1 if line i is a heading: a word or three on a line of their own, alone after an empty line and before text
 * ("Forms", "Errors" in the system's pages), or the title. */
static int heading(unsigned i)
{
    const char *s = pg + pgoff[i];
    unsigned n = pglen[i], k, words = 1;

    if (i == 0)
        return 1;
    if (i < 2 || !n || n > 30u || !((s[0] | 32) >= 'a' && (s[0] | 32) <= 'z') || i + 1 >= nlines ||
        !pglen[i + 1] || (i > 2 && pglen[i - 1]))
        return 0;
    for (k = 0; k < n; k++) {
        if (strchr(".,:;()!?=[]", s[k]))
            return 0;
        if (s[k] == ' ')
            words++;
    }
    for (k = 0; k < nlinks; k++)
        if (links[k].line == i)
            return 0;
    return words <= 3;
}

/* ---- a page's paragraphs filled again to the screen's width (2.12) ---- */

/* A book's lines are filled to BOOK_W columns (mkhelp.py's limit): a line of text broke there because its next line's
 * first word didn't fit. So line i runs on into line i + 1 when both are text (neither empty nor starting with a
 * blank, as a table's rows, a list's run-on lines and a folded code line do) and i's length, a blank and i + 1's first
 * word pass BOOK_W. The title (line 0) and the line after it are left as they are. */
static int runs_on(unsigned i)
{
    const char *a = pg + pgoff[i], *b;
    unsigned n = pglen[i], m, k;

    if (i < 2 || i + 1 >= nlines || !n || a[0] == ' ')
        return 0;
    b = pg + pgoff[i + 1];
    m = pglen[i + 1];
    if (!m || b[0] == ' ')
        return 0;
    for (k = 0; k < m && b[k] != ' '; k++)
        ;
    return n + 1 + k > BOOK_W;
}

static char rf_pg[PG_BYTES];            /* the lines filled again, then copied back to pg */
static unsigned rf_off[PG_LINES];
static unsigned char rf_len[PG_LINES];
static char rf_para[1024];              /* a paragraph's lines, joined by a blank */
static unsigned rf_pos[LINKS];          /* a link's place in rf_para */
static unsigned rf_new[LINKS];          /* its line, filled again */
static unsigned char rf_done[LINKS];    /* 0 not yet, 1 in the paragraph being filled, 2 placed */
static unsigned rf_n, rf_used;

static void rf_line(const char *t, unsigned n)
{
    if (rf_n >= PG_LINES || rf_used + n > PG_BYTES)
        return;
    rf_off[rf_n] = rf_used;
    rf_len[rf_n] = (unsigned char)n;
    memcpy(rf_pg + rf_used, t, n);
    rf_used += n;
    rf_n++;
}

/* 1 if place k of the paragraph is inside one of its links (a link isn't broken across lines). */
static int in_link(unsigned k)
{
    unsigned i;

    for (i = 0; i < nlinks; i++)
        if (rf_done[i] == 1 && k > rf_pos[i] && k < rf_pos[i] + links[i].len)
            return 1;
    return 0;
}

/* The page's paragraphs filled to w columns, their links moved with their words; nothing changes at BOOK_W or less,
 * or for a page with no paragraph that runs on. */
static void reflow(unsigned w)
{
    unsigned i, e, k, p, at, brk, n = 0;

    if (w <= BOOK_W)
        return;
    rf_n = rf_used = 0;
    memset(rf_done, 0, sizeof rf_done);
    for (i = 0; i < nlines; i = e + 1) {
        for (e = i, p = 0; runs_on(e); e++)
            p += pglen[e] + 1u;
        p += pglen[e];
        if (e == i || p > sizeof rf_para) {         /* a line as it is, or lines too many to join */
            for (k = i; k <= e; k++) {
                for (n = 0; n < nlinks; n++)
                    if (!rf_done[n] && links[n].line == k) {
                        rf_new[n] = rf_n;
                        rf_done[n] = 2;
                    }
                rf_line(pg + pgoff[k], pglen[k]);
            }
            continue;
        }
        for (k = i, p = 0; k <= e; k++) {           /* joined, each link's place in the whole */
            for (n = 0; n < nlinks; n++)
                if (!rf_done[n] && links[n].line == k) {
                    rf_pos[n] = p + links[n].col;
                    rf_done[n] = 1;
                }
            memcpy(rf_para + p, pg + pgoff[k], pglen[k]);
            p += pglen[k];
            if (k < e)
                rf_para[p++] = ' ';
        }
        for (at = 0; at < p;) {                     /* then broken at the last blank that fits */
            brk = p;
            if (p - at > w) {
                for (brk = at + w; brk > at && (rf_para[brk] != ' ' || in_link(brk)); brk--)
                    ;
                if (brk == at)                      /* (a word wider than the line: broken at its end) */
                    for (brk = at + w; brk < p && rf_para[brk] != ' '; brk++)
                        ;
            }
            if (brk - at > 255u)
                brk = at + 255u;
            for (n = 0; n < nlinks; n++)
                if (rf_done[n] == 1 && rf_pos[n] >= at && rf_pos[n] < brk) {
                    links[n].col = (unsigned char)(rf_pos[n] - at);
                    rf_new[n] = rf_n;
                    rf_done[n] = 2;
                }
            rf_line(rf_para + at, brk - at);
            for (at = brk; at < p && rf_para[at] == ' '; at++)
                ;
        }
    }
    for (n = 0; n < nlinks; n++)
        if (rf_done[n] == 2)
            links[n].line = rf_new[n];
    memcpy(pg, rf_pg, rf_used);
    memcpy(pgoff, rf_off, rf_n * sizeof rf_off[0]);
    memcpy(pglen, rf_len, rf_n);
    pgused = rf_used;
    nlines = rf_n;
}

/* Book b's page p decoded into the page: 1, or 0 if it can't be read. */
static int open_page(unsigned b, unsigned p)
{
    const unsigned char *e;
    unsigned i;

    if (b >= nbooks || !load(b) || p >= books[b].pages)
        return 0;
    e = nums(b, p);
    nlines = pgused = nlinks = tgused = 0;
    if (!decode(b, u32(e), u16(e + 4), u16(e + 6), page_line) || !nlines) {
        nlines = pgused = nlinks = 0;
        add_shown("(This page can't be read.)", 26);
    }
    reflow(W - 10u);                    /* (at 80 columns, 70: as the book has it) */
    while (nlines > 2 && !pglen[nlines - 1])
        nlines--;
    if (is_sys(b) && p == books[b].start && nlines > 2) {
        /* The system's contents, laid out as the index's pane (oodos#45): no title (row 0 names it Contents); its
         * headings Topics, each chapter's number and title, and Commands, the lines that don't start with a blank
         * or have a chapter's number after two. */
        nlines -= 2;
        for (i = 0; i < nlines; i++) {
            pgoff[i] = pgoff[i + 2];
            pglen[i] = pglen[i + 2];
            pghead[i] = pglen[i] > 3u && (pg[pgoff[i]] != ' ' || (pg[pgoff[i] + 2] >= '1' &&
                                                                  pg[pgoff[i] + 2] <= '9'));
        }
        for (i = 0; i < nlinks; i++)
            links[i].line -= 2;
    } else
        for (i = 0; i < nlines; i++)
            pghead[i] = (unsigned char)heading(i);
    if (!is_sys(b)) {                   /* a book's page links to its contents and to every book's index */
        add_shown("", 0);
        add_shown("", 0);
        lft[0] = 0;
        catn(lft, books[b].name, NAME, sizeof lft);
        catn(lft, "'s contents    All help", 24, sizeof lft);
        i = slen(books[b].name) + 11;
        add_link(0, i, L_START, "", 0);
        add_link(i + 4, 8, L_INDEX, "", 0);
        add_shown(lft, slen(lft));
    }
    here.book = (unsigned char)b;
    here.page = p;
    here.top = 0;
    here.sel = -1;
    return 1;
}

/* ---- the places: going, Back ---- */

static void push(void)
{
    back[(back_at + nback) % BACKS] = here;
    if (nback < BACKS)
        nback++;
    else
        back_at = (back_at + 1) % BACKS;
}

/* Back to the place before: 0 if there is none. */
static int go_back(void)
{
    struct place p;

    if (!nback)
        return 0;
    nback--;
    p = back[(back_at + nback) % BACKS];
    if (p.book < P_PICK && !open_page(p.book, p.page))
        return 0;
    here = p;
    return 1;
}

static void go(unsigned b, int p)
{
    struct place was;

    was = here;
    if (p < 0) {
        beep();
        return;
    }
    push();
    if (!open_page(b, (unsigned)p)) {
        nback--;
        if (was.book < P_PICK)
            open_page(was.book, was.page);
        here = was;
        beep();
    }
}

static void go_index(void)
{
    push();
    here.book = P_INDEX;
}

/* F1: the system's book's page on HELP itself. */
static void using_help(void)
{
    go(0, is_sys(0) ? word_page(0, "USING HELP") : -1);
}

/* ---- the events: a key, or a click (the left button let go) at a cell ---- */

static unsigned max_top(void);

#define EV_KEY   1
#define EV_CLICK 2
#define EV_SIZE  3                      /* the screen's size changed: drawn again (ev_key 0) */
static int ev_key, ev_x, ev_y;

static int event(void)
{
    for (;;) {
        dfp_poll();
        if (dfp_newsize()) {
            ev_key = 0;
            screen_size();
            if (here.book < nbooks && open_page(here.book, here.page)) {
                if (here.top > max_top())
                    here.top = max_top();
                if (here.sel >= (int)nlinks)
                    here.sel = -1;
            }
            return EV_SIZE;
        }
        if (keyhit()) {
            ev_key = getkey();
            return EV_KEY;
        }
        if (button_releases()) {
            get_mouseposition(&ev_x, &ev_y);
            return EV_CLICK;
        }
        dfp_idle();
    }
}

/* ---- the definition's box ---- */

#define DEF_LINES 18u
static char dl[DEF_LINES][72];
static unsigned char dlen[DEF_LINES];
static unsigned ndl;

static int def_line(char *s)
{
    unsigned n;

    if (ndl >= DEF_LINES)
        return 0;
    show(s);
    n = slen(s);
    if (n > 70u)
        n = 70u;
    memcpy(dl[ndl], s, n);
    dlen[ndl++] = (unsigned char)n;
    return 1;
}

/* Link l's definition, a box below its line (or above) until a key or a click. */
static void define(const struct link *l, unsigned b, int p, unsigned row)
{
    const unsigned char *e;
    unsigned i, w = 13, h, x0, y0;
    static char title[32];

    if (p < 0) {
        beep();
        return;
    }
    e = nums(b, (unsigned)p);
    ndl = 0;
    if (!decode(b, u32(e), u16(e + 4), u16(e + 6), def_line)) {
        beep();
        return;
    }
    while (ndl > 1 && !dlen[ndl - 1])
        ndl--;
    title[0] = 0;
    catn(title, pg + pgoff[l->line] + l->col, l->len < 30u ? l->len : 30u, sizeof title);
    if (slen(title) + 2 > w)
        w = slen(title) + 2;
    for (i = 0; i < ndl; i++)          /* (a definition has no title line: D-Flat's help box shows it all) */
        if (dlen[i] > w)
            w = dlen[i];
    w += 4;                             /* the box: its edges and a blank each side */
    h = ndl + 5;                        /* its edges, the text, a blank, "Any key: back", a blank */
    x0 = (W - w) / 2;
    y0 = row + 1;
    if (y0 + h - 1 > ROWS)
        y0 = row > h ? row - h : 1;
    frame(x0, y0, x0 + w - 1, y0 + h - 1, A_BOX, title);
    for (i = 0; i < ndl; i++)
        putn(x0 + 2, y0 + 1 + i, dl[i], dlen[i], A_BOX);
    put(x0 + (w - 13) / 2, y0 + ndl + 2, "Any key: back", A_BOX);
    shadow(x0, y0, x0 + w - 1, y0 + h - 1);
    flush();
    event();
}

/* ---- the find line ---- */

#define MATCHES  64u
#define FIND_MAX 29u
struct match {
    unsigned char book, len;
    unsigned page;
    const char *lab;
};
static struct match mt[MATCHES];
static unsigned nmt;
static char finding[FIND_MAX + 1];

static void add_match(unsigned b, unsigned p, const char *lab, unsigned n)
{
    unsigned i, j;

    for (i = 0; i < nmt; i++)
        if (mt[i].book == b && mt[i].page == p)
            return;
    if (nmt >= MATCHES)
        return;
    for (i = nmt; i > 0 && cmpn(mt[i - 1].lab, mt[i - 1].len, lab, n) > 0; i--)    /* by the word, A to Z; a word in
                                                                       several books in the books' order */
        ;
    for (j = nmt; j > i; j--)
        mt[j] = mt[j - 1];
    mt[i].book = (unsigned char)b;
    mt[i].page = p;
    mt[i].lab = lab;
    mt[i].len = (unsigned char)(n < 255u ? n : 255u);
    nmt++;
}

/* The words, then the titles, that start with what is typed. */
static void matches(void)
{
    unsigned b, p, n, f = slen(finding);
    const unsigned char *w, *end;
    const char *t;

    nmt = 0;
    if (!f)
        return;
    for (b = 0; b < nbooks; b++) {
        if (vbs[b].state != 1)
            continue;
        if (vbs[b].blk) {
            for (w = bucket(b, (unsigned char)finding[0], &end); w < end; w += skip(w) + 2)
                if (starts((const char *)w + 2, slen16(w), finding, f))
                    add_match(b, u16(w + skip(w)), (const char *)w + 2, slen16(w));
        } else
            for (p = 0; p < books[b].pages; p++) {
                t = name_of(b, p, &n);
                if (starts(t, n, finding, f))
                    add_match(b, p, t, n);
            }
    }
    for (b = 0; b < nbooks; b++)
        if (vbs[b].state == 1)
            for (p = 0; p < books[b].pages; p++) {
                t = title_of_page(b, p, &n);
                n = short_len(t, n);
                if (starts(t, n, finding, f))
                    add_match(b, p, t, n);
            }
}

/* A match's line: its word, its book, then what its title says, cut to the width w with "..." at its end: a long
 * word (a title matched) can fill the width before its book, so the whole line is cut, not only its title. */
static void match_line(char *d, unsigned cap, const struct match *m, unsigned w)
{
    unsigned n, r;
    const char *t;

    if (cap > w + 2u)
        cap = w + 2u;    /* one past the width says the line was longer */
    d[0] = 0;
    catn(d, m->lab, m->len, cap);
    do
        catn(d, " ", 1, cap);
    while (slen(d) < 9u && slen(d) + 1u < cap);
    catn(d, books[m->book].name, NAME, cap);
    do
        catn(d, " ", 1, cap);
    while (slen(d) < 16u && slen(d) + 1u < cap);
    t = title_of_page(m->book, m->page, &n);
    r = title_rest(t, n);
    catn(d, t + r, n - r, cap);
    if (slen(d) > w) {
        d[w > 3u ? w - 3u : 0] = 0;
        catn(d, "...", w < 3u ? w : 3u, cap);
    }
}

/* The find line on the last row, its matches in a box above it, as typed: Enter opens one, Esc goes back (and a
 * change of the screen's size). */
static void find(void)
{
    static char row[64];
    unsigned sel = 0, top = 0, i, n, f;
    int e, k;

    load_all();
    memcpy(under, scr, W * H * 2u);
    finding[0] = 0;
    nmt = 0;
    for (;;) {
        memcpy(scr, under, W * H * 2u);
        f = slen(finding);
        if (f) {
            if (sel >= nmt)
                sel = nmt ? nmt - 1 : 0;
            if (sel < top)
                top = sel;
            if (sel >= top + 7u)
                top = sel - 6u;
            row[0] = 0;
            if (nmt) {
                catu(row, nmt, sizeof row);
                catn(row, nmt == 1 ? " match" : " matches", 8, sizeof row);
            } else
                catn(row, "no matches", 10, sizeof row);
            frame(0, ROWS - 8u, 44, ROWS, A_BOX, row);
            for (i = 0; i < 7u && top + i < nmt; i++) {
                n = top + i == sel ? A_BOXSEL : A_BOX;
                fill(1, 44, ROWS - 7u + i, ' ', n);
                match_line(row, sizeof row, &mt[top + i], 42);
                put(2, ROWS - 7u + i, row, n);
            }
        }
        fill(0, W, KEYROW, ' ', A_KEYS);
        put(1, KEYROW, "Find:", A_HOT);
        put(7, KEYROW, finding, A_KEYS);
        put(W - 24u, KEYROW, "Enter Go   Esc Cancel", A_KEYS);
        cursor((int)(7 + f), (int)KEYROW);
        unhidecursor();
        flush();
        e = event();
        if (e == EV_SIZE)
            break;
        if (e == EV_CLICK) {
            if (ev_y >= (int)ROWS - 7 && ev_y <= (int)ROWS - 1 && ev_x >= 1 && ev_x <= 43 &&
                top + (unsigned)ev_y - (ROWS - 7u) < nmt && f) {
                sel = top + (unsigned)ev_y - (ROWS - 7u);
                k = '\r';
            } else
                continue;
        } else
            k = ev_key;
        if (k == ESC)
            break;
        if (k == '\r') {
            if (!nmt || !f) {
                beep();
                continue;
            }
            hidecursor();
            go(mt[sel].book, (int)mt[sel].page);
            return;
        }
        if (k == UP) {
            if (sel)
                sel--;
        } else if (k == DN) {
            if (sel + 1 < nmt)
                sel++;
        } else if (k == RUBOUT) {
            if (f) {
                finding[f - 1] = 0;
                matches();
                sel = top = 0;
            }
        } else if (k >= ' ' && k < 0x7F && f < FIND_MAX) {
            finding[f] = (char)k;
            finding[f + 1] = 0;
            matches();
            sel = top = 0;
        }
    }
    hidecursor();
}

/* ---- a page on the screen ---- */

static unsigned prev_x0, prev_x1, next_x0, next_x1;    /* where row 0 names the Prev and Next pages */

static unsigned max_top(void)
{
    return nlines > ROWS ? nlines - ROWS : 0;
}

static int capital(unsigned b, unsigned p);

/* A page's short name for row 0's Prev and Next, added to d (`most` characters at most): a command's or keyword's
 * name; else its title's short form, without a leading "The " and a closing " Command" (EDIT's "The Cut Command",
 * Cut, as the screens show it). */
static void cat_short(char *d, unsigned b, unsigned p, unsigned most)
{
    unsigned n;
    const char *t;

    if (capital(b, p))
        t = name_of(b, p, &n);
    else {
        t = title_of_page(b, p, &n);
        n = short_len(t, n);
        if (n > 4u && starts(t, n, "The ", 4)) {
            t += 4;
            n -= 4;
        }
        if (n > 8u && cmpn(t + n - 8, 8, " Command", 8) == 0)
            n -= 8;
    }
    catn(d, t, n < most ? n : most, sizeof rgt);
}

static void draw_page(void)
{
    unsigned y, i, b = here.book, top = here.top;
    int pv = chain(b, here.page, 12), nx = chain(b, here.page, 10);
    const struct link *l;

    scpy(lft, " HELP  \x10  ", sizeof lft);
    catn(lft, books[b].name, NAME, sizeof lft);
    catn(lft, "  \x10  ", 5, sizeof lft);
    if (is_sys(b) && here.page == books[b].start)       /* (its title is the book's: "OODOS: the topics...") */
        catn(lft, "Contents", 8, sizeof lft);
    else
        catn(lft, pg + pgoff[0], short_len(pg + pgoff[0], pglen[0]), sizeof lft);
    rgt[0] = 0;
    if (nlines > ROWS) {
        catn(rgt, "lines ", 6, sizeof rgt);
        catu(rgt, top + 1, sizeof rgt);
        catn(rgt, "-", 1, sizeof rgt);
        catu(rgt, top + ROWS, sizeof rgt);
        catn(rgt, " of ", 4, sizeof rgt);
        catu(rgt, nlines, sizeof rgt);
    }
    prev_x0 = prev_x1 = next_x0 = next_x1 = 0;
    if (pv >= 0) {
        if (rgt[0])
            catn(rgt, "   ", 3, sizeof rgt);
        prev_x0 = slen(rgt);
        catn(rgt, "\x11 ", 2, sizeof rgt);
        cat_short(rgt, b, (unsigned)pv, 16);
        prev_x1 = slen(rgt);
    }
    if (nx >= 0) {
        if (rgt[0])
            catn(rgt, "   ", 3, sizeof rgt);
        next_x0 = slen(rgt);
        cat_short(rgt, b, (unsigned)nx, 16);
        catn(rgt, " \x10", 2, sizeof rgt);
        next_x1 = slen(rgt);
    }
    y = LASTCOL - slen(rgt);
    prev_x0 += y;
    prev_x1 += y;
    next_x0 += y;
    next_x1 += y;
    title_row(lft, rgt);
    for (y = 1; y <= ROWS; y++) {
        fill(0, W, y, ' ', A_PAGE);
        i = top + y - 1;
        if (i < nlines)
            putn(1, y, pg + pgoff[i], pglen[i], pghead[i] ? A_HEAD : A_PAGE);
    }
    for (i = 0; i < nlinks; i++) {
        l = &links[i];
        if (l->line >= top && l->line < top + ROWS)
            tint(1 + l->col, 1 + l->col + l->len, 1 + l->line - top, (int)i == here.sel ? A_SEL : A_LINK);
    }
    if (nlines > ROWS) {                /* the scroll bar */
        *at(LASTCOL, 1) = 0x1E;
        *at(LASTCOL, ROWS) = 0x1F;
        for (y = 2; y < ROWS; y++)
            *at(LASTCOL, y) = 0xB0;
        *at(LASTCOL, 2 + (unsigned)((unsigned long)top * (ROWS - 3) / (nlines - ROWS))) = 0xDB;
    }
    keyline(page_keys);
    flush();
}

static int visible(int i)
{
    return i >= 0 && links[i].line >= here.top && links[i].line < here.top + ROWS;
}

/* Tab (d 1) or Shift+Tab (d -1): the next or previous link, from the one chosen, or from what is shown. */
static void tab(int d)
{
    int i = here.sel, n = (int)nlinks;

    if (!n)
        return;
    if (visible(i))
        i = (i + d + n) % n;
    else if (d > 0) {
        for (i = 0; i < n && links[i].line < here.top; i++)
            ;
        if (i == n)
            i = 0;
    } else {
        for (i = n - 1; i >= 0 && links[i].line >= here.top + ROWS; i--)
            ;
        if (i < 0)
            i = n - 1;
    }
    here.sel = i;
    if (links[i].line < here.top)
        here.top = links[i].line;
    if (links[i].line >= here.top + ROWS)
        here.top = links[i].line - ROWS + 1;
}

/* Link i followed. */
static void follow(int i)
{
    const struct link *l;
    const char *t, *slash;
    unsigned b = here.book, n, j;
    int p;

    if (i < 0 || i >= (int)nlinks) {
        beep();
        return;
    }
    l = &links[i];
    if (l->kind == L_INDEX) {
        go_index();
        return;
    }
    if (l->kind == L_START) {
        go(b, (int)books[b].start);
        return;
    }
    t = tg + l->to;
    n = l->tolen;
    slash = memchr(t, '/', n);
    if (slash) {                        /* <BOOK/name>: a page of another book */
        for (j = 0; j < nbooks; j++)
            if (!cmpn(books[j].name, slen(books[j].name), t, (unsigned)(slash - t)))
                break;
        if (j == nbooks) {
            beep();
            return;
        }
        b = j;
        n -= (unsigned)(slash - t) + 1;
        t = slash + 1;
    }
    p = find_name(b, t, n);
    if (l->kind == L_DEF)
        define(l, b, p, 1 + l->line - here.top);
    else
        go(b, p);
}

/* A click on the page: a link, the scroll bar, or Prev or Next on row 0. */
static void page_click(void)
{
    unsigned x = (unsigned)ev_x, y = (unsigned)ev_y, line, i;
    const struct link *l;

    if (y == 0) {
        if (prev_x1 && x >= prev_x0 && x < prev_x1)
            go(here.book, chain(here.book, here.page, 12));
        else if (next_x1 && x >= next_x0 && x < next_x1)
            go(here.book, chain(here.book, here.page, 10));
        return;
    }
    if (y > ROWS)
        return;
    if (x == LASTCOL && nlines > ROWS) {
        if (y == 1)
            here.top = here.top ? here.top - 1 : 0;
        else if (y == ROWS)
            here.top = here.top < max_top() ? here.top + 1 : here.top;
        else if (y < 2 + here.top * (ROWS - 3) / (nlines - ROWS))
            here.top = here.top > ROWS ? here.top - ROWS : 0;
        else
            here.top = here.top + ROWS < max_top() ? here.top + ROWS : max_top();
        return;
    }
    line = here.top + y - 1;
    for (i = 0; i < nlinks; i++) {
        l = &links[i];
        if (l->line == line && x >= 1u + l->col && x < 1u + l->col + l->len) {
            here.sel = (int)i;
            follow((int)i);
            return;
        }
    }
}

/* A page: drawn, then a key or a click. 0 to leave HELP. */
static int page_step(void)
{
    unsigned m = max_top();
    int k;

    draw_page();
    if (event() == EV_CLICK) {
        page_click();
        return 1;
    }
    k = ev_key;
    switch (k) {
    case UP:
        if (here.top)
            here.top--;
        break;
    case DN:
        if (here.top < m)
            here.top++;
        break;
    case PGUP:
        here.top = here.top > ROWS ? here.top - ROWS : 0;
        break;
    case PGDN:
        here.top = here.top + ROWS < m ? here.top + ROWS : m;
        break;
    case HOME:
        here.top = 0;
        break;
    case END:
        here.top = m;
        break;
    case '\t':
        tab(1);
        break;
    case SHIFT_HT:
        tab(-1);
        break;
    case '\r':
        if (visible(here.sel))
            follow(here.sel);
        else
            beep();
        break;
    case RUBOUT:
    case ALT_B:
        if (!go_back())
            beep();
        break;
    case ALT_P:
        go(here.book, chain(here.book, here.page, 12));
        break;
    case ALT_N:
        go(here.book, chain(here.book, here.page, 10));
        break;
    case 'i':
    case 'I':
        go_index();
        break;
    case '/':
        find();
        break;
    case F1:
        using_help();
        break;
    case ESC:
        return 0;
    }
    return 1;
}

/* ---- the pick list: the pages a word found in several books ---- */

static const char *picked;              /* the word */
static unsigned pk_sel;
static unsigned char pk_row[PICKS];     /* each one's first row on the screen (0: not shown) */

/* The text of pick i's title past its name (DELETE's "delete a file, ..."), and its length. */
static const char *pick_title(unsigned i, unsigned *n)
{
    const char *t;
    unsigned r;

    if (!load(picks[i].book)) {
        *n = 0;
        return "";
    }
    t = title_of_page(picks[i].book, picks[i].page, n);
    r = title_rest(t, *n);
    *n -= r;
    return t + r;
}

/* The rows a title of n characters takes in w columns, broken at blanks; drawn from (x, y) if draw, its first row in
 * a1 and the rest in a2. */
static unsigned wrap(const char *t, unsigned n, unsigned w, unsigned x, unsigned y, unsigned a1, unsigned a2, int draw)
{
    unsigned rows = 0, k;

    while (n) {
        k = n;
        if (k > w) {
            for (k = w; k && t[k] != ' '; k--)
                ;
            if (!k)
                k = w;
        }
        if (draw)
            putn(x, y + rows, t, k, rows ? a2 : a1);
        rows++;
        t += k;
        n -= k;
        while (n && *t == ' ')
            t++, n--;
    }
    return rows ? rows : 1;
}

static void draw_pick(void)
{
    static char word[32], row[40];
    unsigned i, n, h = 4, y, y0, a, roomy = 1;
    const char *t;

    for (i = 0, t = picked; *t && i + 1 < sizeof word; i++)    /* the word, in capitals */
        word[i] = (char)up((unsigned char)*t++);
    word[i] = 0;
    for (i = 0; i < npicks; i++) {
        t = pick_title(i, &n);
        h += wrap(t, n, 38, 0, 0, 0, 0, 0) + 1;
    }
    if (h > ROWS) {                     /* too many for a blank between: a line each */
        roomy = 0;
        h = npicks + 4 < ROWS ? npicks + 4 : ROWS;
    }
    scpy(lft, " HELP  \x10  ", sizeof lft);
    catn(lft, word, 40, sizeof lft);
    rgt[0] = 0;
    catu(rgt, npicks, sizeof rgt);
    catn(rgt, " pages match", 12, sizeof rgt);
    title_row(lft, rgt);
    for (y = 1; y <= ROWS; y++)
        fill(0, W, y, 0xB0, A_DIM);
    y0 = (ROWS - h) / 2;
    lft[0] = 0;
    catn(lft, word, 30, sizeof lft);
    catn(lft, " is in ", 7, sizeof lft);
    catu(lft, npicks, sizeof lft);
    catn(lft, " books", 6, sizeof lft);
    frame(10, y0, 69, y0 + h - 1, A_PAGE, lft);
    y = y0 + 2;
    for (i = 0; i < npicks; i++) {
        pk_row[i] = 0;
        if (y + 2 > y0 + h - 1)
            continue;
        a = i == pk_sel ? A_SEL : A_PAGE;
        pk_row[i] = (unsigned char)y;
        fill(11, 69, y, ' ', a);
        row[0] = 0;
        catn(row, word, 10, sizeof row);
        while (slen(row) < 11u)
            catn(row, " ", 1, sizeof row);
        catn(row, books[picks[i].book].name, 7, sizeof row);
        while (slen(row) < 19u)
            catn(row, " ", 1, sizeof row);
        put(12, y, row, a);
        t = pick_title(i, &n);
        if (roomy)
            y += wrap(t, n, 38, 31, y, a, A_PAGE, 1) + 1;
        else {
            putn(31, y, t, n < 38u ? n : 38u, a);
            y++;
        }
    }
    put(12, y0 + h - 2, "Enter: open    \x18\x19: choose    Esc: leave HELP", A_DIM);
    shadow(10, y0, 69, y0 + h - 1);
    keyline(pick_keys);
    flush();
}

static int pick_step(void)
{
    unsigned i;

    draw_pick();
    if (event() == EV_CLICK) {
        for (i = 0; i < npicks; i++)
            if (pk_row[i] && (unsigned)ev_y == pk_row[i] && ev_x >= 11 && ev_x <= 68) {
                pk_sel = i;
                go(picks[i].book, (int)picks[i].page);
            }
        return 1;
    }
    switch (ev_key) {
    case UP:
        if (pk_sel)
            pk_sel--;
        break;
    case DN:
        if (pk_sel + 1 < npicks)
            pk_sel++;
        break;
    case '\r':
        go(picks[pk_sel].book, (int)picks[pk_sel].page);
        break;
    case RUBOUT:
    case ALT_B:
        if (!go_back())
            beep();
        break;
    case ESC:
        return 0;
    }
    return 1;
}

/* ---- the index: the books on the left, the chosen one's pages on the right ---- */

#define ITEMS 640u
struct item {
    const char *lab;
    unsigned char len, book, x, aside;  /* aside: the book's name after it (Words A to Z) */
    unsigned char cut;                  /* 1: longer than its column, shown cut with "..." at the column's edge */
    unsigned page, vrow;
};
static struct item items[ITEMS];
static unsigned nitems, vrows;
static unsigned head1 = 0xFFFFu, head2 = 0xFFFFu, note = 0xFFFFu;  /* the rows of the headings and the note */
static const char *head2_text;
static unsigned ix_left, ix_pane, ix_sel, ix_top, ix_built = 0xFFFFu;
static char jump[16];

static const char *const known[] = { "OODOS", "the system", "EDIT", "the editor", "BASIC", "the IDE", 0 };

/* What the index says a book is (the books the card carries), or "". */
static const char *about(unsigned b)
{
    const char *const *k;

    for (k = known; *k; k += 2)
        if (same(books[b].name, k[0]))
            return k[1];
    return "";
}

/* An item, its label n characters, in a column `w` wide: a longer label is cut to w - 3 and "..." shown after it. */
static void add_item(unsigned b, unsigned p, const char *lab, unsigned n, unsigned w, unsigned x, unsigned vrow)
{
    struct item *it;

    if (nitems >= ITEMS)
        return;
    it = &items[nitems++];
    it->lab = lab;
    it->len = (unsigned char)n;
    it->book = (unsigned char)b;
    it->page = p;
    it->x = (unsigned char)x;
    it->vrow = vrow;
    it->aside = 0;
    it->cut = n > w;
    if (it->cut)
        it->len = (unsigned char)(w - 3);
}

/* 1 if page p is named by a word in capitals, its title starting with it (DIR, PRINT, LINE INPUT): a command or a
 * keyword, in the columns. */
static int capital(unsigned b, unsigned p)
{
    unsigned n, m, i;
    const char *s = name_of(b, p, &n), *t;

    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (!(s[i] >= 'A' && s[i] <= 'Z') && !(s[i] >= '0' && s[i] <= '9') && s[i] != '$' && s[i] != '#' &&
            s[i] != ' ')
            return 0;
    t = title_of_page(b, p, &m);
    return starts(t, m, s, n) && (m == n || t[n] == ':' || t[n] == ' ');
}

/* The right pane's items for book b: its topics by their short titles, two columns; then the pages named by a word
 * in capitals, four columns (the system's commands five, from OODOS 2.14). The system's book's first page, its
 * contents, isn't one: the pane is its contents (oodos#45); another book's is, as "Contents". */
static void build_book(unsigned b)
{
    unsigned p, n, nt = 0, ng = 0, rows, cols, gap, i = 0, v = 0, skip_p = is_sys(b) ? books[b].start : 0xFFFFu;
    const char *t;

    if (!load(b))
        return;
    for (p = 0; p < books[b].pages; p++)
        if (capital(b, p))
            ng++;
        else if (p != skip_p)
            nt++;
    if (nt) {
        head1 = v++;
        rows = (nt + 1) / 2;
        for (p = 0; p < books[b].pages; p++) {
            if (capital(b, p) || p == skip_p)
                continue;
            if (p == books[b].start)
                t = "Contents", n = 8;
            else {
                t = title_of_page(b, p, &n);
                n = short_len(t, n);
            }
            add_item(b, p, t, n, 26, 25 + 27 * (i / rows), v + i % rows);
            i++;
        }
        v += rows + 1;
    }
    if (ng) {
        head2 = v++;
        head2_text = is_sys(b) ? "Commands" : "Keywords";
        cols = is_sys(b) ? 5u : 4u;             /* (oodos#169: the commands five, 11 apart; four took 9 rows) */
        gap = is_sys(b) ? 11u : 13u;
        rows = (ng + cols - 1) / cols;
        for (p = 0, i = 0; p < books[b].pages; p++) {
            if (!capital(b, p))
                continue;
            t = name_of(b, p, &n);
            add_item(b, p, t, n, gap - 1, 25 + gap * (i / rows), v + i % rows);
            i++;
        }
        v += rows + 1;
    }
    note = v++;
    vrows = v;
}

/* Every book's words, A to Z, two columns, each with its book: the books' own orders merged. */
static void build_words(void)
{
    static const unsigned char *wp[BOOKS], *we[BOOKS];
    unsigned b, best, n = 0, rows, i;
    const unsigned char *end;

    load_all();
    for (b = 0; b < nbooks; b++) {
        wp[b] = we[b] = 0;
        if (vbs[b].state == 1 && vbs[b].blk) {
            wp[b] = bucket(b, 0, &end);         /* (the first bucket's start) */
            bucket(b, 0x7F, &end);              /* (the last's end) */
            we[b] = end;
        }
    }
    for (;;) {
        best = BOOKS;
        for (b = 0; b < nbooks; b++)
            if (wp[b] && wp[b] < we[b] &&
                (best == BOOKS || cmpn((const char *)wp[b] + 2, slen16(wp[b]), (const char *)wp[best] + 2,
                                       slen16(wp[best])) < 0))
                best = b;
        if (best == BOOKS || nitems >= ITEMS)
            break;
        add_item(best, u16(wp[best] + skip(wp[best])), (const char *)wp[best] + 2,
                 slen16(wp[best]), 13, 0, 0);
        items[nitems - 1].aside = 1;
        wp[best] += skip(wp[best]) + 2;
        n++;
    }
    rows = (n + 1) / 2;
    for (i = 0; i < n; i++) {
        items[i].x = (unsigned char)(25 + 27 * (i / rows));
        items[i].vrow = i % rows;
    }
    vrows = rows;
}

static void build_right(void)
{
    if (ix_built == ix_left)
        return;
    ix_built = ix_left;
    nitems = vrows = 0;
    head1 = head2 = note = 0xFFFFu;
    if (ix_left < nbooks)
        build_book(ix_left);
    else if (ix_left == nbooks)
        build_words();
    ix_sel = ix_top = 0;
}

/* The left pane's rows: the books, two apart while they fit, then a line, Words A to Z and Using help. */
static unsigned book_row(unsigned i)
{
    return nbooks <= 10u ? 3 + 2 * i : 3 + i;
}

static unsigned left_row(unsigned i)
{
    unsigned last = book_row(nbooks ? nbooks - 1 : 0);

    if (i < nbooks)
        return book_row(i);
    return nbooks <= 10u ? last + 4 + 2 * (i - nbooks) : last + 3 + (i - nbooks);
}

static unsigned left_items(void)
{
    unsigned n = nbooks + 2;

    while (n > nbooks && left_row(n - 1) > ROWS - 1)   /* (more books than the pane holds: the last cut) */
        n--;
    return n;
}

/* The rows the right pane shows its items in, and where its jump line is. */
static unsigned shown_rows(void)
{
    return vrows + 2 <= ROWS - 2u ? vrows : ROWS - 4u;
}

static void draw_index(void)
{
    unsigned i, y, a, n = left_items(), vis;
    const struct item *it;
    static char row[40];

    build_right();
    vis = shown_rows();
    scpy(rgt, "", sizeof rgt);
    catu(rgt, nbooks, sizeof rgt);
    catn(rgt, nbooks == 1 ? " book" : " books", 6, sizeof rgt);
    title_row(" HELP  \x10  Index", rgt);
    frame(0, 1, 21, ROWS, A_PAGE, "Books");
    for (i = 0; i < n && i < nbooks; i++) {
        y = left_row(i);
        a = i == ix_left ? A_SEL : A_PAGE;
        if (i == ix_left)
            fill(1, 21, y, ' ', A_SEL);
        putn(2, y, books[i].name, 6, i == ix_left ? A_SEL : A_LINK);
        putn(9, y, about(i), 12, a);
    }
    if (n > nbooks) {
        fill(1, 21, left_row(nbooks) - 1, 0xC4, A_DIM);
        for (i = nbooks; i < n; i++) {
            y = left_row(i);
            if (i == ix_left)
                fill(1, 21, y, ' ', A_SEL);
            put(2, y, i == nbooks ? "Words A to Z" : "Using help", i == ix_left ? A_SEL : A_LINK);
        }
    }
    if (ix_left < nbooks) {
        rgt[0] = 0;
        catn(rgt, books[ix_left].name, NAME, sizeof rgt);
        if (*about(ix_left)) {
            catn(rgt, ": ", 2, sizeof rgt);
            catn(rgt, about(ix_left), 20, sizeof rgt);
            catn(rgt, "'s book", 7, sizeof rgt);
        }
    } else
        scpy(rgt, ix_left == nbooks ? "Words A to Z" : "Using help", sizeof rgt);
    frame(22, 1, LASTCOL, ROWS, A_PAGE, rgt);
    /* (the selection kept in sight) */
    if (nitems && ix_sel < nitems) {
        it = &items[ix_sel];
        if (it->vrow < ix_top)
            ix_top = it->vrow;
        if (it->vrow >= ix_top + vis)
            ix_top = it->vrow - vis + 1;
    }
    if (head1 >= ix_top && head1 < ix_top + vis)
        put(24, 2 + head1 - ix_top, "Topics", A_HEAD);
    if (head2 >= ix_top && head2 < ix_top + vis)
        put(24, 2 + head2 - ix_top, head2_text, A_HEAD);
    if (note >= ix_top && note < ix_top + vis) {
        if (is_sys(ix_left))
            put(24, 2 + note - ix_top, "Made from the User's Guide, chapters 1-4.", A_DIM);
        else
            put(24, 2 + note - ix_top, books[ix_left].path, A_DIM);
    }
    if (ix_left == nbooks + 1)
        put(24, 2, "Enter opens the page on HELP itself (F1 on any page).", A_DIM);
    for (i = 0; i < nitems; i++) {
        it = &items[i];
        if (it->vrow < ix_top || it->vrow >= ix_top + vis)
            continue;
        y = 2 + it->vrow - ix_top;
        a = ix_pane && i == ix_sel ? A_SEL : A_LINK;
        putn(it->x, y, it->lab, it->len, a);
        if (it->cut)
            put(it->x + it->len, y, "...", a);
        if (it->aside)
            put(it->x + 14, y, books[it->book].name, A_PAGE);
    }
    if (vrows > vis) {                  /* the right pane's scroll bar, in its edge */
        *at(LASTCOL, 2) = 0x1E;
        *at(LASTCOL, 1 + vis) = 0x1F;
    }
    y = vrows + 2 <= ROWS - 2u ? 2 + vrows + 1 : ROWS - 1u;
    if (ix_left < nbooks + 1) {
        scpy(row, "Type a word to jump: ", sizeof row);
        put(24, y, row, A_PAGE);
        put(45, y, jump, A_PAGE);
        cursor((int)(45 + slen(jump)), (int)y);
        unhidecursor();
    } else
        hidecursor();
    keyline(index_keys);
    flush();
}

/* The first item from the start whose label starts with the jump's letters, chosen: 1, or 0 if none does. */
static int do_jump(void)
{
    unsigned i, n = slen(jump);

    for (i = 0; i < nitems; i++)
        if (starts(items[i].lab, items[i].len, jump, n)) {
            ix_sel = i;
            ix_pane = 1;
            return 1;
        }
    return 0;
}

static void open_item(void)
{
    if (ix_sel < nitems) {
        jump[0] = 0;
        hidecursor();
        go(items[ix_sel].book, (int)items[ix_sel].page);
    }
}

/* The item in the same row, a column to the left (d -1) or right (1), if any. */
static void sideways(int d)
{
    unsigned i;
    const struct item *it = &items[ix_sel];

    for (i = 0; i < nitems; i++)
        if (items[i].vrow == it->vrow &&
            (d < 0 ? items[i].x < it->x && (i == ix_sel || items[i].x + 27u >= it->x) :
                     items[i].x > it->x && items[i].x <= it->x + 27u)) {
            ix_sel = i;
            return;
        }
    if (d < 0)
        ix_pane = 0;
}

static void choose_left(unsigned i)
{
    ix_left = i;
    jump[0] = 0;
}

static int index_step(void)
{
    unsigned n = left_items(), i;
    int k;

    draw_index();
    if (event() == EV_CLICK) {
        if (ev_x >= 1 && ev_x <= 20) {
            for (i = 0; i < n; i++)
                if ((unsigned)ev_y == left_row(i)) {
                    choose_left(i);
                    ix_pane = 0;
                    if (i == nbooks + 1) {
                        hidecursor();
                        using_help();
                    }
                }
        } else if (ev_x >= 23 && ev_x < (int)LASTCOL)
            for (i = 0; i < nitems; i++)
                if ((unsigned)ev_y == 2 + items[i].vrow - ix_top && items[i].vrow >= ix_top &&
                    (unsigned)ev_x >= items[i].x && (unsigned)ev_x < items[i].x + items[i].len) {
                    ix_sel = i;
                    ix_pane = 1;
                    open_item();
                    break;
                }
        return 1;
    }
    k = ev_key;
    switch (k) {
    case '\t':
    case SHIFT_HT:
        ix_pane = !ix_pane && nitems;
        break;
    case UP:
        if (!ix_pane) {
            if (ix_left)
                choose_left(ix_left - 1);
        } else if (ix_sel)
            ix_sel--;
        break;
    case DN:
        if (!ix_pane) {
            if (ix_left + 1 < n)
                choose_left(ix_left + 1);
        } else if (ix_sel + 1 < nitems)
            ix_sel++;
        break;
    case FWD:
        if (!ix_pane)
            ix_pane = nitems != 0;
        else
            sideways(1);
        break;
    case BS:
        if (ix_pane)
            sideways(-1);
        break;
    case PGUP:
        if (ix_pane)
            ix_sel = ix_sel > 20u ? ix_sel - 20u : 0;
        break;
    case PGDN:
        if (ix_pane && nitems)
            ix_sel = ix_sel + 20u < nitems ? ix_sel + 20u : nitems - 1;
        break;
    case HOME:
        if (ix_pane)
            ix_sel = 0;
        break;
    case END:
        if (ix_pane && nitems)
            ix_sel = nitems - 1;
        break;
    case '\r':
        if (ix_pane)
            open_item();
        else if (ix_left == nbooks + 1) {
            hidecursor();
            using_help();
        } else
            ix_pane = nitems != 0;
        break;
    case RUBOUT:
        if ((i = slen(jump)) != 0) {
            jump[i - 1] = 0;
            if (i > 1)
                do_jump();
        } else if (!go_back())
            beep();
        break;
    case ALT_B:
        if (!go_back())
            beep();
        break;
    case '/':
        hidecursor();
        find();
        break;
    case F1:
        hidecursor();
        using_help();
        break;
    case ESC:
        return 0;
    default:
        i = slen(jump);
        if (k > ' ' && k < 0x7F && i + 1 < sizeof jump && ix_left <= nbooks) {
            jump[i] = (char)k;
            jump[i + 1] = 0;
            if (!do_jump()) {
                jump[i] = 0;
                beep();
            }
        } else if (k == ' ' && i && i + 1 < sizeof jump) {
            jump[i] = ' ';
            jump[i + 1] = 0;
        }
    }
    if (here.book != P_INDEX)
        hidecursor();
    return 1;
}

/* ---- HELP on the full screen ---- */

int view(unsigned what, const char *w)
{
    int going = 1;

    picked = w;
    if (what == V_PAGE) {               /* (the page read before the screen is taken: if it can't be, text) */
        if (!open_page(picks[0].book, picks[0].page))
            return 0;
    } else if (what == V_PICK) {
        here.book = P_PICK;
        pk_sel = 0;
    } else {
        here.book = P_INDEX;
        if (!nbooks || !load(0))
            return 0;
    }
    if (!dfp_open())
        return 0;
    if (!screen_size()) {
        dfp_close();
        return 0;
    }
    if (what == V_PAGE)                 /* (filled again to the screen's width) */
        open_page(picks[0].book, picks[0].page);
    hidecursor();
    show_mousecursor();
    while (going) {
        if (here.book == P_INDEX)
            going = index_step();
        else if (here.book == P_PICK)
            going = pick_step();
        else
            going = page_step();
    }
    hidecursor();
    dfp_close();
    return 1;
}
