/* font.c: FONT, a command program, new in OODOS 2.9 (the font manager's milestone 1: hw/future/font-manager.md,
 * sections 3 and 7, in oodos's history; the User's Guide's chapter 3, sh-font).
 *
 *   FONT
 *
 * The fonts installed in SYSTEM:/System/Fonts: a folder for each family, a PSF2 file for each cell size
 * (<W>x<H>.PSF, made by tools/oo2font.py), the family's licence and an ABOUT.TXT beside them. A line a family, in
 * name order (letters in either case): its name, its sizes from each file's header (narrowest first), and its licence,
 * from the line of its ABOUT.TXT that starts "Licence:"; then how many families and fonts. A .PSF whose header isn't
 * a PSF2 font of at least 256 glyphs is said, and left out. It only lists: choosing the console's font, and the fonts
 * the video card holds, come with the kernel's font manager (milestone 2). */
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

/* Family f's sizes as the list says them, into d: "6x11  8x14". */
static void sizes(unsigned f, char *d)
{
    unsigned i, k = 0, v, p;

    for (i = 0; i < nsz[f]; i++) {
        if (i) {
            d[k++] = ' ';
            d[k++] = ' ';
        }
        for (p = 0; p < 2; p++) {
            v = p ? sz[f][i] & 255u : sz[f][i] >> 8;
            if (v >= 100)
                d[k++] = (char)('0' + v / 100);
            if (v >= 10)
                d[k++] = (char)('0' + v / 10 % 10);
            d[k++] = (char)('0' + v % 10);
            if (!p)
                d[k++] = 'x';
        }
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
    outnl();
}

int main(void)
{
    char *a = line;
    const char *w;

    scpy(line, proc_args(), sizeof line);
    w = word(&a);
    if (*w)
        say_bad("FONT: ", w, "? (FONT alone lists the fonts)");
    else
        list();
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
