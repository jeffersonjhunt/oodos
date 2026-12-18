/* font.c: FONT, a command program, new in OODOS 2.9 (the font manager: hw/future/font-manager.md, sections 3, 5
 * and 7, in oodos's history; the User's Guide's chapter 3, sh-font).
 *
 *   FONT                       the installed fonts
 *   FONT family [WxH]          the console's font: the family at that size (none given: 8x16, else its tallest 8 wide);
 *                              (OODOS 2.12) the screen's columns and rows follow its cell (Gohufont 6x11: 106 x 43)
 *   FONT -L                    the fonts on the video card
 *   FONT -P family [WxH]       a font put on the card, unused, for a program to open without a disk trip
 *   FONT -C [kb]               the cache's budget: what unused fonts may hold of the card's memory, told or set
 *   FONT -I file family [licence]  a PSF2 file installed as the family's <W>x<H>.PSF (a new family with its licence)
 *   FONT -R family [WxH]       a size removed, or the whole family with its folder (never the console's font, or the
 *                              built-in OO Term 8x16)
 *
 * The fonts installed in SYSTEM:/System/Fonts: a folder for each family, a PSF2 file for each cell size
 * (<W>x<H>.PSF, made by tools/oo2font.py), the family's licence and an ABOUT.TXT beside them. A line a family, in
 * name order (letters in either case): its name, its sizes from each file's header (narrowest first; "(console)"
 * after the console's font, a * after one on the video card), and its licence, from the line of its ABOUT.TXT that
 * starts "Licence:" (else its licence's file named, or "none given"); then how many families and fonts. A .PSF whose header isn't a PSF2 font of at least 256 glyphs is said, and left out.
 *
 * The rest is the kernel's font manager, group $05 (os.h's fnt_): a family is opened, made the console's and closed
 * (the console keeps its own use of it), or opened and closed (it stays on the card, unused); -L lists FNT_HELD's
 * entries; -C is FNT_CACHE. A family's name may hold spaces ("OO Term"): the words before the size are joined.
 *
 * (oodos#64) A family's name is 1-31 characters, everywhere FONT takes one (choosing, -P, -I, -R) and in its list: the
 * most FNT_HELD keeps of a name, so the list's marks and the in-use refusals see the whole name. The kernel takes
 * FNT_NAME_MAX's 55 (a path, or a family a program opens); a folder in /System/Fonts named longer is said, and left
 * out of the list.
 *
 * (OODOS 2.12, oodos#131) A video card made before oo-2's configurable text layer (its DP_FEATURES without CELLS, as
 * the Mac app 1.4's) draws 8x16 cells alone, and the kernel refuses the console any other cell there (E_BADARG):
 * FONT says so ("this video card shows 8x16 fonts only"), picks 8x16 for a family named without a size, and its list
 * ends with a line saying so.
 *
 * (OODOS 2.9, the font manager's milestone 3) -I and -R change /System/Fonts, then FNT_FORGET the family, so that the
 * next open reads the files as they are now. -I checks the file's header as the kernel does (E_BADFONT for one it
 * wouldn't load: not a PSF2, or fewer glyphs than 256, or shorter than its glyphs) and takes the size from it; a family
 * new to the card needs its licence's file, copied beside the font under its own name, so that no font is installed
 * without its terms. Neither changes a font a program has open, or the console's: that is refused. */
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
static char fam1[NAMECAP];              /* a family given, its words joined */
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

static char lfile[LICCAP];              /* family's: its licence's file, if its ABOUT.TXT names none */

/* Family f's folder read: its sizes, in order, and its licence: its ABOUT.TXT's "Licence:" line, or else (oodos#71: a
 * family FONT -I installed, its licence's file copied beside the fonts under that file's name) "see" and the name of a
 * file there that is neither a font nor ABOUT.TXT, or else "none given". */
static void family(unsigned f)
{
    unsigned h, e, s, i;

    lfile[0] = 0;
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
        if (!ends_with(ff.name, ".PSF")) {
            if (!lfile[0])
                scpy(lfile, ff.name, sizeof lfile);
            continue;
        }
        if ((s = psf_size()) == 0)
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
    if (!lic[f][0]) {
        scpy(lic[f], lfile[0] ? "see " : "none given", LICCAP);
        scat(lic[f], lfile, LICCAP);
    }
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

/* (oodos#66) A name refused as a family's: two lines, each within 80 columns whatever the name (said to its 31st
 * character, then "..."): "FONT: name: what", and under it what a family's name may be. */
static void bad_name(const char *name, const char *what)
{
    char nm[NAMECAP + 3];

    scpy(nm, name, NAMECAP);
    if (slen(name) >= NAMECAP)
        scat(nm, "...", sizeof nm);
    say_bad("FONT: ", nm, what);
    say_bad("  (a family's name is 1-31 characters, with no / or :)", "", "");
}

static int card;                        /* 1: a video card, and conn, conw and conh the console's font */

#define VIDEO_F_CELLS 0x10u             /* oo-2's DP_FEATURES byte 2 bit 4: the configurable text layer (VID_INFO's) */

/* (OODOS 2.12, oodos#131) 0 if the video card draws text in 8x16 cells alone (one without CELLS); else 1, no card
 * included (nothing to refuse for). */
static int any_cell(void)
{
    static struct vid_info vi;

    vi.len = sizeof vi;
    return vid_info(&vi) || !(vi.flags & VIF_CARD) || (vi.vfeatures & VIDEO_F_CELLS);
}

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

#define COLS 79u                        /* the list's lines at most (the 80-column screen's, as VER's) */

/* The next piece of the sizes at s that fits in room columns, cut where two spaces part two sizes (one size alone,
   however long, if none fits); its length, and *next where the rest starts (0 at the end). */
static unsigned piece(const char *s, unsigned room, const char **next)
{
    unsigned n = 0, i;

    for (i = 0; s[i]; i++)
        if (s[i] == ' ' && s[i + 1] == ' ') {
            if (n && i > room)
                break;
            n = i;
        }
    if (!s[i] && (i <= room || !n))
        n = i;
    *next = s[n] ? s + n + 2 : 0;
    return n;
}

static void list(void)
{
    unsigned h, e, f, i, j, n, wname = 8, wsizes = 7, wlic = 0, fonts = 0;
    const char *at;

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
        if (fe.name_length >= NAMECAP) {
            bad_name(fe.name, ": not listed");
            continue;
        }
        if (nfam == MAXFAM) {
            say_bad("FONT: ", fe.name, ": more families than are listed");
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
        if (slen(lic[f]) > wlic)
            wlic = slen(lic[f]);
        fonts += nsz[f];
    }
    if (wname + wsizes + wlic > COLS && wname + 7 + wlic < COLS)
        wsizes = COLS - wname - wlic;  /* (a family with many sizes: its sizes go on over the next lines) */
    outpad("Family", wname);
    outpad("Sizes", wsizes);
    out("Licence");
    outnl();
    for (j = 0; j < nfam; j++) {
        f = order[j];
        outpad(fam[f], wname);
        sizes(f, tbuf);
        n = piece(tbuf, wsizes - 2, &at);
        tbuf[n] = 0;
        if (lic[f][0]) {
            outpad(tbuf, wsizes);
            out(lic[f]);
        } else
            out(tbuf);
        outnl();
        while (at) {                            /* the rest of its sizes, under the first */
            const char *rest = at;

            outpad("", wname);
            n = piece(rest, wsizes - 2, &at);
            for (i = 0; i < n; i++)
                outc(rest[i]);
            outnl();
        }
    }
    outu(nfam);
    out(nfam == 1 ? " family, " : " families, ");
    outu(fonts);
    out(fonts == 1 ? " font" : " fonts");
    if (card)
        out("; * on the card");
    outnl();
    if (!any_cell()) {
        out("This video card shows 8x16 fonts only.");
        outnl();
    }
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
        if (slen(fam1) + (fam1[0] ? 1 : 0) + slen(v) >= NAMECAP) {
            scpy(tbuf, fam1, sizeof tbuf);       /* (the name as given, said to its 31st character) */
            if (fam1[0])
                scat(tbuf, " ", sizeof tbuf);
            scat(tbuf, v, sizeof tbuf);
            bad_name(tbuf, ": not a family's name");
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
        h = any_cell() ? tallest8() : 16;
        if (!h)
            h = 16;
    }
    named(w, h);
    if ((e = fnt_open(fam1, w, h, &f)) != 0) {
        if (e == E_NOTFOUND)
            say_bad("FONT: ", tbuf, ": not installed (FONT lists the fonts)");
        else if (e == E_UNSUPP)
            say_bad("FONT: ", tbuf, ": larger than the card's text cell, 8x16");
        else
            say_err("FONT", tbuf, e);
        return;
    }
    if (console && (e = con_font(f, 0)) != 0) {     /* (OODOS 2.12) any cell: the screen's size follows it */
        if (e == E_BADARG && !any_cell())
            say_bad("FONT: ", tbuf, ": this video card shows 8x16 fonts only");
        else if (e == E_BADARG)
            say_bad("FONT: ", tbuf, ": too small for the screen's cells, 4x4 at least");
        else
            say_err("FONT", tbuf, e);
    }
    fnt_close(f);
}

static uint16_t maybe[FNT_MAX];         /* in_use's fonts that may be fam1's: the number, */
static uint16_t maycell[FNT_MAX];       /* and the cell, width high and height low */

/* 1 if fh's name, cut to 31 characters by FNT_HELD, is fam1's whole, or starts fam1 (letters in either case). */
static int starts_fam1(void)
{
    unsigned i;

    for (i = 0; fh.name[i]; i++)
        if (upper(fh.name[i]) != upper(fam1[i]))
            return 0;
    return !fam1[i] || i == NAMECAP - 1;
}

/* (OODOS 2.9) The family fam1's font at w x h (w 0: any of its sizes) on the card and in use: a program has it open,
 * or it is the console's. 1 and its words into tbuf if so.
 *
 * (oodos#62) FNT_HELD keeps 31 characters of a name, and a program may open a family named longer (FNT_NAME_MAX; FONT
 * takes 31, oodos#64): a font in use whose held name is 31 characters that fam1 is may be fam1's, or a longer family's
 * that starts the same. The kernel keeps the
 * whole name, so an FNT_OPEN of fam1 at that cell finds that font itself on the card (its number) if it is fam1's.
 * Those are asked once the entries are all read, as an open may load a copy and give up an unused font (moving
 * FNT_HELD's entries; a font in use keeps its number). An open that fails but for E_NOTFOUND (fam1 has no file at
 * that cell, so isn't on the card there) is taken as fam1's: refused in doubt. */
static int in_use(unsigned w, unsigned h)
{
    static struct fnt_open fo;
    unsigned i, n = 0, e;

    for (i = 0; i < FNT_MAX; i++) {
        fh.len = sizeof fh;
        fh.index = (uint16_t)i;
        if (fnt_held(&fh))
            break;
        if (!(fh.flags & FHF_PATH) && starts_fam1() && (!w || (fh.width == w && fh.height == h)) &&
            (fh.users || (fh.flags & (FHF_CONSOLE | FHF_BUILTIN)))) {
            if (slen(fh.name) < NAMECAP - 1) {  /* (the whole name: fam1's) */
                named(fh.width, fh.height);
                return 1;
            }
            maybe[n] = fh.font;
            maycell[n++] = (uint16_t)(fh.width << 8 | fh.height);
        }
    }
    for (i = 0; i < n; i++) {
        fo.len = sizeof fo;
        fo.name = fam1;
        fo.width = (uint8_t)(maycell[i] >> 8);
        fo.height = (uint8_t)maycell[i];
        if ((e = fnt_openb(&fo)) == 0)
            fnt_close(fo.font);         /* (a copy loaded stays unused; -I and -R forget fam1's after) */
        if (e ? e != E_NOTFOUND : fo.font == maybe[i]) {
            named(maycell[i] >> 8, maycell[i] & 255u);
            return 1;
        }
    }
    return 0;
}

/* (OODOS 2.9) tbuf's font in use, so not changed (`what`, "not removed"): two lines, each within 80 columns for any
 * family FONT takes (the first 51 at most, with 31 characters and a size of 5; one line was 81 with a family of 4). */
static void in_use_said(const char *what)
{
    say_bad("FONT: ", tbuf, ": in use");
    say_bad("  (the console's, a program's or the built-in); ", what, "");
}

/* (OODOS 2.9) The file at path checked as the kernel loads a font (a PSF2 header, version 0, at least 256 glyphs of
 * height x its rows' bytes, the file long enough for them): 0 and its cell in *w and *h, or E_BADFONT, or the error
 * reading it. */
static unsigned check_psf(unsigned *w, unsigned *h)
{
    static struct fs_info fi;
    uint32_t hl, n, g;
    unsigned e, k = 0, f;

    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = path;
    if ((e = fs_info(&fi)) != 0)
        return e;
    if (fi.kind != FSK_FILE)
        return E_ISDIR;
    if ((e = fs_open(path, FSO_READ, &f)) != 0)
        return e;
    e = fs_read(f, head, sizeof head, &k);
    fs_close(f);
    if (e)
        return e;
    if (k < sizeof head)
        return E_BADFONT;
    hl = le32(head + 8);
    n = le32(head + 16);
    g = le32(head + 20);
    *h = (unsigned)le32(head + 24);
    *w = (unsigned)le32(head + 28);
    if (le32(head) != 0x864AB572UL || le32(head + 4) != 0 || hl < 32 || hl > 4096 || n < 256 || *w < 1 ||
        *w > 255 || *h < 1 || *h > 255 || g != (uint32_t)*h * ((*w + 7) / 8) || fi.length < hl + 256 * g)
        return E_BADFONT;
    return 0;
}

/* (OODOS 2.9) The file at `from` copied to `to`, made or replaced. 0, or the error (said). */
static unsigned copy_file(const char *from, const char *to)
{
    unsigned s, d, e, k, put;

    if ((e = fs_open(from, FSO_READ, &s)) != 0) {
        say_err("FONT", from, e);
        return e;
    }
    if ((e = fs_open(to, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &d)) != 0) {
        fs_close(s);
        say_err("FONT", to, e);
        return e;
    }
    for (;;) {
        if ((e = fs_read(s, tbuf, sizeof tbuf, &k)) != 0 || !k)
            break;
        if ((e = fs_write(d, tbuf, k, &put)) != 0)
            break;
    }
    fs_close(s);
    if (fs_close(d) && !e)
        e = E_IO;
    if (e)
        say_err("FONT", to, e);
    return e;
}

/* (OODOS 2.9) The name at the end of a path: after its last / or :. */
static const char *leaf(const char *p)
{
    const char *l = p;

    for (; *p; p++)
        if (*p == '/' || *p == ':')
            l = p + 1;
    return l;
}

static char src[SH_PATH];               /* -I's file */
static char licf[SH_PATH];              /* -I's licence's file */

/* (OODOS 2.9) FONT -I file family [licence]: the font file installed in /System/Fonts/family as <W>x<H>.PSF, its
 * size from its header. The last word is the licence's file if it holds a '.', ':' or '/' (a family's name holds none). */
static void install(char *a)
{
    char *v, *last;
    unsigned w, h, e;
    int newfam;

    v = word(&a);
    if (!*v) {
        say_bad("FONT: -I ", "", "takes a font's file and a family (FONT -I file family [licence])");
        return;
    }
    scpy(src, v, sizeof src);
    licf[0] = 0;
    /* The words left: the family's, and perhaps the licence's file last. */
    last = 0;
    for (v = a; *v; v++)
        if (*v == ' ' && v[1] && v[1] != ' ')
            last = v + 1;
    if (last && (strchr(last, '.') || strchr(last, ':') || strchr(last, '/'))) {
        scpy(licf, last, sizeof licf);
        while (last > a && last[-1] == ' ')
            last--;
        *last = 0;
    }
    if (!family_words(a, &w, &h))
        return;
    if (w) {
        say_bad("FONT: -I ", "", "takes its size from the file: FONT -I file family [licence]");
        return;
    }
    if (slen(fam1) >= NAMECAP || strchr(fam1, '/') || strchr(fam1, ':')) {
        bad_name(fam1, ": not a family's name");
        return;
    }
    scpy(path, src, sizeof path);
    if ((e = check_psf(&w, &h)) != 0) {
        say_err("FONT", src, e);
        return;
    }
    if (licf[0]) {
        scpy(path, licf, sizeof path);
        memset(&ff, 0, sizeof ff);
        ff.len = sizeof ff;
        ff.path = path;
        if ((e = fs_info(&ff)) != 0 || ff.kind != FSK_FILE) {
            say_err("FONT", licf, e ? e : E_ISDIR);
            return;
        }
    }
    scpy(path, FONTS "/", sizeof path);
    scat(path, fam1, sizeof path);
    memset(&ff, 0, sizeof ff);
    ff.len = sizeof ff;
    ff.path = path;
    newfam = fs_info(&ff) != 0;
    if (!newfam && ff.kind != FSK_FOLDER) {
        say_err("FONT", path, E_NOTDIR);
        return;
    }
    if (newfam && !licf[0]) {
        say_bad("FONT: ", fam1, ": a new family needs its licence (FONT -I file family licence-file)");
        return;
    }
    if (in_use(w, h)) {
        in_use_said("not replaced");
        return;
    }
    if (newfam && (e = fs_mkdir(path)) != 0) {
        say_err("FONT", path, e);
        return;
    }
    scat(path, "/", sizeof path);
    cell(path + slen(path), w, h);
    scat(path, ".PSF", sizeof path);
    if (copy_file(src, path))
        return;
    if (licf[0]) {
        scpy(path, FONTS "/", sizeof path);
        scat(path, fam1, sizeof path);
        scat(path, "/", sizeof path);
        scat(path, leaf(licf), sizeof path);
        if (copy_file(licf, path))
            return;
    }
    fnt_forget(fam1);                       /* (E_BUSY: another size in use, which stays as it was) */
    named(w, h);
    out("Installed ");
    out(tbuf);
    outnl();
}

/* (OODOS 2.9) FONT -R family [WxH]: a size's file removed, or every file in the family's folder and the folder. */
static void remove_font(char *a)
{
    unsigned w, h, e, d;

    if (!family_words(a, &w, &h))
        return;
    scpy(path, FONTS "/", sizeof path);
    scat(path, fam1, sizeof path);
    memset(&ff, 0, sizeof ff);
    ff.len = sizeof ff;
    ff.path = path;
    if (fs_info(&ff) || ff.kind != FSK_FOLDER) {
        say_bad("FONT: ", fam1, ": not installed (FONT lists the fonts)");
        return;
    }
    if (in_use(w, h)) {
        in_use_said("not removed");
        return;
    }
    if (w) {
        named(w, h);
        scat(path, "/", sizeof path);
        cell(path + slen(path), w, h);
        scat(path, ".PSF", sizeof path);
        if ((e = fs_delete(path)) != 0) {
            if (e == E_NOTFOUND)
                say_bad("FONT: ", tbuf, ": not installed (FONT lists the fonts)");
            else
                say_err("FONT", path, e);
            return;
        }
    } else {
        /* Every file, a name at a time from the folder's first (each read afresh, as each delete changes it), then
           the folder. */
        for (;;) {
            if ((e = fs_open(path, FSO_READ, &d)) != 0)
                break;
            do {
                memset(&ff, 0, sizeof ff);
                ff.len = sizeof ff;
                ff.handle = (uint16_t)d;
                e = fs_readdir(&ff);
            } while (!e && ff.kind != FSK_FILE);
            fs_close(d);
            if (e)
                break;
            scat(path, "/", sizeof path);
            scat(path, ff.name, sizeof path);
            e = fs_delete(path);
            path[slen(path) - slen(ff.name) - 1] = 0;
            if (e) {
                say_err("FONT", ff.name, e);
                return;
            }
        }
        if ((e = fs_delete(path)) != 0) {
            say_err("FONT", path, e);
            return;
        }
        scpy(tbuf, fam1, sizeof tbuf);
    }
    fnt_forget(fam1);                       /* (E_BUSY: another size in use, which stays as it was) */
    out("Removed ");
    out(tbuf);
    outnl();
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
        case 'i':
            install(a);
            break;
        case 'r':
            remove_font(a);
            break;
        default:
            say_bad("FONT: ", word(&w), "? (-L, -P, -C, -I or -R)");
        }
    } else
        choose(a, 1);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
