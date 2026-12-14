/* font.c: FONT, a command program, new in OODOS 2.9 (the font manager: hw/future/font-manager.md, sections 3, 5
 * and 7, in oodos's history; the User's Guide's chapter 3, sh-font).
 *
 *   FONT                       the installed fonts
 *   FONT family [WxH]          the console's font: the family at that size (none given: 8x16, else its tallest 8 wide)
 *   FONT -L                    the fonts on the video card
 *   FONT -P family [WxH]       a font put on the card, unused, for a program to open without a disk trip
 *   FONT -C [kb]               the cache's budget: what unused fonts may hold of the card's memory, told or set
 *
 * The fonts installed in SYSTEM:/System/Fonts: a folder for each family, a PSF2 file for each cell size
 * (<W>x<H>.PSF, made by tools/oo2font.py), the family's licence and an ABOUT.TXT beside them. A line a family, in
 * name order (letters in either case): its name, its sizes from each file's header (narrowest first; "(console)"
 * after the console's font, a * after one on the video card), and its licence, from the line of its ABOUT.TXT that
 * starts "Licence:"; then how many families and fonts. A .PSF whose header isn't a PSF2 font of at least 256 glyphs is said, and left out.
 *
 * The rest is the kernel's font manager, group $05 (os.h's fnt_): a family is opened, made the console's and closed
 * (the console keeps its own use of it), or opened and closed (it stays on the card, unused); -L lists FNT_HELD's
 * entries; -C is FNT_CACHE. A family's name may hold spaces ("OO Term"): the words before the size are joined. */
#include <string.h>
#include "cmd.h"

#define FONTS     "SYSTEM:/System/Fonts"
#define MAXFAM    64u                   /* families listed at most */
#define MAXSIZE   16u                   /* sizes a family */
#define NAMECAP   32u                   /* a family's name: 31 characters and its 0 */
#define LICCAP    40u                   /* a licence's words */

static char line[SH_LINE + 1];
static char path[SH_PATH];
static struct fs_info fe;               /* an entry of the fonts' folder */
static struct fs_info ff;               /* an entry of a family's folder */
static uint8_t head[32];                /* a PSF2 header; ABOUT.TXT read into tbuf */
static char tbuf[2048];                 /* an ABOUT.TXT, whole; a family's sizes as said */

static struct fnt_held fh;             /* a font on the card */
static char fam1[NAMECAP + 8];          /* a family given, its words joined */
static unsigned conw, conh;             /* the console's font's cell, its family in conn */
static char conn[32];

static unsigned nfam;
static char fam[MAXFAM][NAMECAP];
static char lic[MAXFAM][LICCAP];
static uint8_t nsz[MAXFAM];
static uint16_t sz[MAXFAM][MAXSIZE];    /* each size, its width high and its height low */
static unsigned order[MAXFAM];

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* <0, 0 or >0 as a comes before, with or after b, letters in either case. */
static int cmpi(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) {
        a++;
        b++;
    }
    return upper((unsigned char)*a) - upper((unsigned char)*b);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

#define FAILED  0xFFFFu                 /* readhead's: an error, said */

/* The file at path read from its start into buf, at most cap bytes: the bytes read, or FAILED. */
static unsigned readhead(void *buf, unsigned cap)
{
    unsigned h, done = 0, e;

    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err("FONT", path, e);
        return FAILED;
    }
    if ((e = fs_read(h, buf, cap, &done)) != 0) {
        say_err("FONT", path, e);
        done = FAILED;
    }
    fs_close(h);
    return done;
}

/* The font at path's size, width high and height low, or 0 if it isn't a PSF2 font of 256 glyphs or more (said). */
static unsigned psf_size(void)
{
    uint32_t w, h;
    unsigned n = readhead(head, sizeof head);

    if (n == FAILED)
        return 0;
    w = le32(head + 28);
    h = le32(head + 24);
    if (n < sizeof head || le32(head) != 0x864AB572UL || le32(head + 4) != 0 || le32(head + 16) < 256 || w < 1 || w > 255 ||
        h < 1 || h > 255 || le32(head + 20) != h * ((w + 7) / 8)) {
        say_bad("FONT: ", path, ": not a PSF2 font");
        return 0;
    }
    return (unsigned)w << 8 | (unsigned)h;
}

/* The licence named in path (an ABOUT.TXT, its first 2 KB), its "Licence:" line's words, into d. */
static void licence(char *d)
{
    unsigned n = readhead(tbuf, sizeof tbuf - 1), i = 0, k;

    if (n == FAILED)
        return;
    tbuf[n] = 0;
    while (i < n) {
        if (n - i >= 8 && memcmp(tbuf + i, "Licence:", 8) == 0) {
            i += 8;
            while (tbuf[i] == ' ')
                i++;
            for (k = 0; k < LICCAP - 1 && tbuf[i] && tbuf[i] != '\r' && tbuf[i] != '\n'; k++)
                d[k] = tbuf[i++];
            d[k] = 0;
            return;
        }
        while (i < n && tbuf[i] != '\n')
            i++;
        i++;
    }
}

/* Family f's folder read: its sizes, in order, and its licence. */
static void family(unsigned f)
{
    unsigned h, e, s, i;

    scpy(path, FONTS "/", sizeof path);
    scat(path, fam[f], sizeof path);
    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err("FONT", path, e);
        return;
    }
    for (;;) {
        memset(&ff, 0, sizeof ff);
        ff.len = sizeof ff;
        ff.handle = (uint16_t)h;
        if ((e = fs_readdir(&ff)) != 0)
            break;
        if (ff.kind != FSK_FILE)
            continue;
        scpy(path, FONTS "/", sizeof path);
        scat(path, fam[f], sizeof path);
        scat(path, "/", sizeof path);
        scat(path, ff.name, sizeof path);
        if (same(ff.name, "ABOUT.TXT")) {
            licence(lic[f]);
            continue;
        }
        if (!ends_with(ff.name, ".PSF") || (s = psf_size()) == 0)
            continue;
        if (nsz[f] == MAXSIZE) {
            say_bad("FONT: ", path, ": more sizes than are listed");
            continue;
        }
        for (i = nsz[f]; i > 0 && sz[f][i - 1] > s; i--)    /* (in order: narrowest, then shortest, first) */
            sz[f][i] = sz[f][i - 1];
        sz[f][i] = (uint16_t)s;
        nsz[f]++;
    }
    fs_close(h);
    if (e != E_NOTFOUND)
        say_err("FONT", fam[f], e);
}

/* 1 if the font family name at w x h is on the video card (FNT_HELD's entries; none without a card). */
static int on_card(const char *name, unsigned w, unsigned h)
{
    unsigned i;

    for (i = 0; i < FNT_MAX; i++) {
        fh.len = sizeof fh;
        fh.index = (uint16_t)i;
        if (fnt_held(&fh))
            return 0;
        if (!(fh.flags & FHF_PATH) && fh.width == w && fh.height == h && same(fh.name, name))
            return 1;
    }
    return 0;
}

/* conn, conw and conh: the console's font's family and cell; 0 if there is no video card. */
static int console_font(void)
{
    unsigned i;

    for (i = 0; i < FNT_MAX; i++) {
        fh.len = sizeof fh;
        fh.index = (uint16_t)i;
        if (fnt_held(&fh))
            return 0;
        if (fh.flags & FHF_CONSOLE) {
            scpy(conn, fh.name, sizeof conn);
            conw = fh.width;
            conh = fh.height;
            return 1;
        }
    }
    return 0;
}

/* v in decimal at d + *k. */
static void dec(char *d, unsigned *k, unsigned v)
{
    if (v >= 100)
        d[(*k)++] = (char)('0' + v / 100);
    if (v >= 10)
        d[(*k)++] = (char)('0' + v / 10 % 10);
    d[(*k)++] = (char)('0' + v % 10);
}

/* "WxH" into d. */
static void cell(char *d, unsigned w, unsigned h)
{
    unsigned k = 0;

    dec(d, &k, w);
    d[k++] = 'x';
    dec(d, &k, h);
    d[k] = 0;
}

static int card;                        /* 1: a video card, and conn, conw and conh the console's font */

/* Family f's sizes as the list says them, into d: "6x11  8x14 (console)*" (a * on the card). */
static void sizes(unsigned f, char *d)
{
    unsigned i, k = 0, w, h;

    for (i = 0; i < nsz[f]; i++) {
        if (i) {
            d[k++] = ' ';
            d[k++] = ' ';
        }
        w = sz[f][i] >> 8;
        h = sz[f][i] & 255u;
        dec(d, &k, w);
        d[k++] = 'x';
        dec(d, &k, h);
        if (card && w == conw && h == conh && same(fam[f], conn)) {
            scpy(d + k, " (console)", 12);
            k += 10;
        }
        if (card && on_card(fam[f], w, h))
            d[k++] = '*';
    }
    d[k] = 0;
}

static void list(void)
{
    unsigned h, e, f, i, j, wname = 8, wsizes = 7, fonts = 0;

    if ((e = fs_open(FONTS, FSO_READ, &h)) != 0) {
        say_err("FONT", FONTS, e);
        return;
    }
    for (;;) {
        memset(&fe, 0, sizeof fe);
        fe.len = sizeof fe;
        fe.handle = (uint16_t)h;
        if ((e = fs_readdir(&fe)) != 0)
            break;
        if (fe.kind != FSK_FOLDER)
            continue;
        if (nfam == MAXFAM || fe.name_length >= NAMECAP) {
            say_bad("FONT: ", fe.name, nfam == MAXFAM ? ": more families than are listed" : ": a name too long");
            continue;
        }
        scpy(fam[nfam], fe.name, NAMECAP);
        nfam++;
    }
    fs_close(h);
    if (e != E_NOTFOUND) {
        say_err("FONT", FONTS, e);
        return;
    }
    for (f = 0; f < nfam; f++) {
        family(f);
        for (i = f; i > 0 && cmpi(fam[order[i - 1]], fam[f]) > 0; i--)
            order[i] = order[i - 1];
        order[i] = f;
    }
    card = console_font();
    for (f = 0; f < nfam; f++) {                /* the columns' widths */
        if (slen(fam[f]) + 2 > wname)
            wname = slen(fam[f]) + 2;
        sizes(f, tbuf);
        if (slen(tbuf) + 2 > wsizes)
            wsizes = slen(tbuf) + 2;
        fonts += nsz[f];
    }
    outpad("Family", wname);
    outpad("Sizes", wsizes);
    out("Licence");
    outnl();
    for (j = 0; j < nfam; j++) {
        f = order[j];
        outpad(fam[f], wname);
        sizes(f, tbuf);
        if (lic[f][0]) {
            outpad(tbuf, wsizes);
            out(lic[f]);
        } else
            out(tbuf);
        outnl();
    }
    outu(nfam);
    out(nfam == 1 ? " family, " : " families, ");
    outu(fonts);
    out(fonts == 1 ? " font" : " fonts");
    if (card)
        out("; * on the card");
    outnl();
}

/* "WxH" at s: 1 and *w, *h if it is one (1-99 each). */
static int is_cell(const char *s, unsigned *w, unsigned *h)
{
    unsigned v[2], i;

    for (i = 0; i < 2; i++) {
        if (*s < '0' || *s > '9')
            return 0;
        v[i] = 0;
        while (*s >= '0' && *s <= '9' && v[i] < 100)
            v[i] = v[i] * 10 + (unsigned)(*s++ - '0');
        if (!v[i] || v[i] > 99 || *s != (i ? 0 : 'x') && !(i == 0 && *s == 'X'))
            return 0;
        s++;
    }
    *w = v[0];
    *h = v[1];
    return 1;
}

/* The family's 8-wide sizes: 16 high if it has it, else its tallest up to 16; 0 if none. */
static unsigned tallest8(void)
{
    unsigned h, e, best = 0, w, t;

    scpy(path, FONTS "/", sizeof path);
    scat(path, fam1, sizeof path);
    if (fs_open(path, FSO_READ, &h))
        return 0;
    for (;;) {
        memset(&ff, 0, sizeof ff);
        ff.len = sizeof ff;
        ff.handle = (uint16_t)h;
        if ((e = fs_readdir(&ff)) != 0)
            break;
        if (ff.kind != FSK_FILE || !ends_with(ff.name, ".PSF"))
            continue;
        ff.name[slen(ff.name) - 4] = 0;
        if (is_cell(ff.name, &w, &t) && w == 8 && t <= 16 && t > best)
            best = t;
    }
    fs_close(h);
    return best;
}

/* The words at a: a family, its words joined by a space, into fam1, and the size after them, if one is given (else
 * 0 and 0). 0 if no family is named, or it is too long (said). */
static int family_words(char *a, unsigned *w, unsigned *h)
{
    char *v;
    unsigned cw, ch;

    fam1[0] = 0;
    *w = *h = 0;
    for (;;) {
        v = word(&a);
        if (!*v)
            break;
        if (fam1[0] && is_cell(v, &cw, &ch)) {
            *w = cw;
            *h = ch;
            v = word(&a);
            if (*v) {
                say_bad("FONT: ", v, "? (the size comes last)");
                return 0;
            }
            break;
        }
        if (slen(fam1) + slen(v) + 1 > FNT_NAME_MAX || slen(fam1) + slen(v) + 2 > sizeof fam1) {
            say_bad("FONT: ", v, ": the family's name is too long");
            return 0;
        }
        if (fam1[0])
            scat(fam1, " ", sizeof fam1);
        scat(fam1, v, sizeof fam1);
    }
    if (!fam1[0]) {
        say_bad("FONT: ", "", "a family? (FONT alone lists them)");
        return 0;
    }
    return 1;
}

/* "FAMILY WxH" into tbuf, for a message. */
static void named(unsigned w, unsigned h)
{
    scpy(tbuf, fam1, sizeof tbuf);
    scat(tbuf, " ", sizeof tbuf);
    cell(tbuf + slen(tbuf), w, h);
}

/* FONT family [WxH] (console 1), or FONT -P family [WxH] (console 0). */
static void choose(char *a, int console)
{
    unsigned w, h, f, e;

    if (!family_words(a, &w, &h))
        return;
    if (!w) {
        w = 8;
        h = tallest8();
        if (!h)
            h = 16;
    }
    named(w, h);
    if (console && w != 8) {
        say_bad("FONT: ", tbuf, ": the console needs a font 8 wide");
        return;
    }
    if ((e = fnt_open(fam1, w, h, &f)) != 0) {
        if (e == E_NOTFOUND)
            say_bad("FONT: ", tbuf, ": not installed (FONT lists the fonts)");
        else if (e == E_UNSUPP)
            say_bad("FONT: ", tbuf, ": larger than the card's text cell, 8x16");
        else
            say_err("FONT", tbuf, e);
        return;
    }
    if (console && (e = fnt_console(f, 0)) != 0)
        say_err("FONT", tbuf, e);
    fnt_close(f);
}

/* FONT -L: the fonts on the video card. */
static void held(void)
{
    struct fnt_info fi;
    unsigned i, e;

    fi.len = sizeof fi;
    if ((e = fnt_info(&fi)) != 0) {
        say_err("FONT", 0, e);
        return;
    }
    if (!fi.held) {
        out("No fonts: no video card");
        outnl();
        return;
    }
    outpad("Font", 7);
    outpad("Family", 34);
    outpad("Size", 6);
    out("Users");
    outnl();
    for (i = 0; i < FNT_MAX; i++) {
        fh.len = sizeof fh;
        fh.index = (uint16_t)i;
        if (fnt_held(&fh))
            break;
        outc('$');
        tbuf[0] = "0123456789ABCDEF"[fh.font >> 12 & 15];
        tbuf[1] = "0123456789ABCDEF"[fh.font >> 8 & 15];
        tbuf[2] = "0123456789ABCDEF"[fh.font >> 4 & 15];
        tbuf[3] = "0123456789ABCDEF"[fh.font & 15];
        tbuf[4] = 0;
        outpad(tbuf, 6);
        outpad(fh.name, 34);
        cell(tbuf, fh.width, fh.height);
        outpad(tbuf, 6);
        outu(fh.users);
        if (fh.flags & FHF_CONSOLE)
            out(" console");
        if (fh.flags & FHF_BUILTIN)
            out(" built-in");
        outnl();
    }
    outu(fi.held);
    out(fi.held == 1 ? " font, " : " fonts, ");
    outu(fi.bytes / 1024);
    out(" KB of card memory; ");
    outu(fi.inuse);
    out(" in use; the cache keeps ");
    outu(fi.budget / 1024);
    out(" KB unused");
    outnl();
}

/* FONT -C [kb]: the cache's budget, told, or set and the one before told. */
static void cache(char *a)
{
    char *v = word(&a);
    unsigned long kb = 0;
    unsigned was, e;

    if (!*v) {
        if ((e = fnt_cache(0xFFFFu, &was)) != 0) {
            say_err("FONT", 0, e);
            return;
        }
    } else {
        while (*v >= '0' && *v <= '9' && kb <= FNT_CACHE_TOP)
            kb = kb * 10 + (unsigned)(*v++ - '0');
        if (*v || kb > FNT_CACHE_TOP || *word(&a)) {
            say_bad("FONT: -C ", "", "takes a size in KB, 0-2048");
            return;
        }
        if ((e = fnt_cache((unsigned)kb, &was)) != 0) {
            say_err("FONT", 0, e);
            return;
        }
        was = (unsigned)kb;
    }
    out("Font cache: ");
    outu(was);
    out(" KB");
    outnl();
}

int main(void)
{
    char *a = line;
    char *w;

    scpy(line, proc_args(), sizeof line);
    w = a;
    while (*w == ' ')
        w++;
    if (!*w)
        list();
    else if (w[0] == '-' && w[1] && (w[2] == ' ' || !w[2])) {
        a = w + 2;
        switch (w[1] | 32) {
        case 'l':
            if (*word(&a))
                say_bad("FONT: -L ", "", "takes nothing more");
            else
                held();
            break;
        case 'p':
            choose(a, 0);
            break;
        case 'c':
            cache(a);
            break;
        default:
            say_bad("FONT: ", word(&w), "? (-L, -P or -C)");
        }
    } else
        choose(a, 1);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
