/* view.c: VIEW, a command program, new in OODOS 2.14 (oodos issue 179; the User's Guide's chapter 3, sh-view): a
 * picture shown on the terminal, as a sixel image.
 *
 *   VIEW path
 *
 * The file's kind is known by its first bytes, not its name. A sixel image (ESC P first, a .SIX) is written to the
 * terminal as it is, as TYPE writes it. A BMP is converted here to a sixel image by oocc's encoder (<sixel.h>, oocc
 * issue 143): uncompressed only, at 1, 4, 8, 24 or 32 bits a pixel (32 as BI_RGB, or BI_BITFIELDS with the usual
 * masks), its rows bottom-up or top-down, its header the 12-byte OS/2 one or the 40-byte one or later. A picture with a
 * palette keeps it; one of 24 or 32 bits a pixel gets one of up to 256 colours from the encoder's quantizer
 * (sixel_quant_*, median cut on 4 bits a colour, what the screen shows). Nothing else is decoded here (PNG and JPEG
 * are the host's to convert).
 *
 * A BMP larger than the terminal is scaled down to fit it, its shape kept, by the nearest pixel (no smoothing): to the
 * terminal's width and its height less a row, for the prompt under it. A far end's cell isn't known: 8 x 16 is taken.
 * To a file (VIEW PIC.BMP > PIC.SIX) the image is written whole, at its own size, whatever the terminal.
 *
 * A terminal that doesn't draw sixel (COM1's far end that doesn't say it does) gets a line saying so, and nothing
 * else. Errors are said as the shell's are, "VIEW: PATH: why", and VIEW ends with code 0, as the other commands do.
 * ^C between bands of six rows ends the picture where it is. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sixel.h>
#include "files.h"

#define DEF_CELLW       8u      /* a far end's cell, which it doesn't say */
#define DEF_CELLH       16u
#define BAND            6u      /* a sixel band's rows */
#define MAXBAND         65529u  /* a band's indices at most: malloc's largest block, within a bank (sixel_rows) */

static unsigned fh;                     /* the file */
static const char *path;
static unsigned char hd[64];            /* the start of the file: its kind, and a BMP's headers */
static char buf[2048];                  /* a sixel file's bytes on their way */
static struct con_size z;

/* the BMP */
static unsigned long w, ht;             /* its size */
static unsigned long off;               /* where its pixels start */
static unsigned bpp;
static int topdown;
static unsigned long stride;            /* a row's bytes in the file, a multiple of 4 */
static unsigned char pal[SIXEL_MAXCOLORS * 3];
static unsigned npal;

/* the image written */
static unsigned dw, dh;                 /* its size */
static unsigned char *row;              /* a row of the file */
static unsigned *sx;                    /* each column's in the file (scaled), or 0 */
static unsigned char *rgb;              /* a row's colours, 3 bytes a pixel (24 and 32 bits) */
static unsigned char *band;             /* a band's indices */
static struct sixel_quant *q;
static struct sixel s;

static unsigned u16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static unsigned long u32(const unsigned char *p)
{
    return u16(p) | (unsigned long)u16(p + 2) << 16;
}

static void why(const char *w)
{
    say_why(path, w);
}

#define E_SHORT         0xFFFFu /* (get's: the file ends too soon) */
static unsigned gerr;                   /* get's error, for said() */

/* n bytes at the file's position `at` into b: 0, or 1 (gerr the error, E_SHORT if the file ends sooner; not said
 * yet, as an image's string may be open: said()). */
static int get(unsigned long at, void *b, unsigned n)
{
    unsigned long pos;
    unsigned got;

    if ((gerr = fs_seek(fh, (long)at, FSS_SET, &pos)) != 0 || (gerr = fs_read(fh, b, n, &got)) != 0)
        return 1;
    if (got != n) {
        gerr = E_SHORT;
        return 1;
    }
    return 0;
}

/* get's error said: 1. */
static int said(void)
{
    if (gerr == E_SHORT)
        why("a damaged picture (it ends too soon)");
    else
        say_err(me, path, gerr);
    return 1;
}

/* 1 if the terminal draws sixel images (COM1's far end asked, as the shell asks it). */
static int sixel_term(void)
{
    memset(&z, 0, sizeof z);
    if (con_size(&z) || z.len < 12)
        return 0;
    if ((z.flags & CSF_REMOTE) && !(z.flags & CSF_ANSWERED) && con_ask(&z))
        return 0;
    return (z.flags & CSF_SIXEL) != 0;
}

/* ^C typed: 1; another key is dropped. */
static int stop(void)
{
    if (con_status() && con_getc() == 3)
        return 1;
    return 0;
}

/* ---- a sixel file: as it is, as TYPE writes it ---- */
static void show_six(void)
{
    unsigned e, got, i;
    int prev = 0;

    if ((e = fs_seek(fh, 0, FSS_SET, 0)) != 0) {
        say_err(me, path, e);
        return;
    }
    for (;;) {
        if ((e = fs_read(fh, buf, sizeof buf, &got)) != 0 || !got)
            break;
        for (i = 0; i < got; i++) {
            int c = (unsigned char)buf[i];

            if (c == '\n' && prev != '\r')
                outc('\r');
            outc(c);
            prev = c;
        }
        oflush();
        if (stop()) {
            out("\033\\^C");            /* (the image ended, so the terminal takes text again) */
            prev = 0;
            break;
        }
    }
    if (e)
        out("\033\\");                /* (an image cut off by the error ended, so its words show) */
    if (prev != '\n')
        outnl();
    else
        oflush();
    if (e)
        say_err(me, path, e);
}

/* ---- a BMP ---- */

/* Its headers read and checked: 0, or 1 (said). */
static int bmp_head(void)
{
    unsigned long dib, comp = 0, used = 0, h, end;
    unsigned planes, pe, i;
    unsigned char *p;

    if (get(0, hd, 26))
        return said();
    off = u32(hd + 10);
    dib = u32(hd + 14);
    if (dib == 12) {                    /* OS/2's: 16-bit sizes, bottom-up, a palette of 3 bytes a colour */
        w = u16(hd + 18);
        h = u16(hd + 20);
        planes = u16(hd + 22);
        bpp = u16(hd + 24);
        topdown = 0;
        pe = 3;
    } else if (dib >= 40) {
        if (get(0, hd, 58))
            return said();
        w = u32(hd + 18);
        h = u32(hd + 22);
        planes = u16(hd + 26);
        bpp = u16(hd + 28);
        comp = u32(hd + 30);
        used = u32(hd + 46);
        topdown = (h & 0x80000000ul) != 0;
        if (topdown)
            h = 0ul - h;
        pe = 4;
    } else {
        why("a damaged picture (its header)");
        return 1;
    }
    ht = h;
    if (planes != 1 || !w || !ht || (w & 0x80000000ul)) {
        why("a damaged picture (its header)");
        return 1;
    }
    if (bpp == 32 && comp == 3) {       /* BI_BITFIELDS, as 32-bit BI_RGB's own order: masks after the 40 bytes */
        if (get(54, hd, 12))
            return said();
        if (u32(hd) == 0x00FF0000ul && u32(hd + 4) == 0x0000FF00ul && u32(hd + 8) == 0x000000FFul)
            comp = 0;
    }
    if (comp || (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32)) {
        why("a kind of BMP VIEW doesn't show (it shows 1, 4, 8, 24 and 32 bits a pixel, not compressed)");
        return 1;
    }
    if (w > 0xFFFFul || ht > 0xFFFFul || (w * bpp + 31u) / 32u * 4u > 0xFFF0ul) {
        why("too large (65,535 pixels each way at most, a row at most 64 KB)");
        return 1;
    }
    stride = (w * bpp + 31u) / 32u * 4u;
    if ((gerr = fs_seek(fh, 0, FSS_END, &end)) != 0)
        return said();
    if (off > end || (end - off) / stride < ht) {   /* (all its rows there, before any is drawn) */
        why("a damaged picture (it ends too soon)");
        return 1;
    }
    if (bpp <= 8) {                     /* the palette: BGR(x) to RGB; the indices it hasn't, black */
        npal = 1u << bpp;
        if (used && used < npal)
            npal = (unsigned)used;
        memset(pal, 0, sizeof pal);
        p = (unsigned char *)buf;
        if (get(14 + dib, p, npal * pe))
            return said();
        for (i = 0; i < npal; i++, p += pe) {
            pal[i * 3] = p[2];
            pal[i * 3 + 1] = p[1];
            pal[i * 3 + 2] = p[0];
        }
        npal = 1u << bpp;
    }
    return 0;
}

/* The image's size, dw x dh: the BMP's, or (to the terminal) scaled down to fit it, its shape kept. 0, or 1 (said). */
static int fit(int to_file)
{
    unsigned long sw, sh, x;

    dw = (unsigned)w;
    dh = (unsigned)ht;
    if (to_file)
        return 0;
    sw = (unsigned long)z.cols * (z.cellw ? z.cellw : DEF_CELLW);
    sh = (unsigned long)(z.rows > 1 ? z.rows - 1u : 1u) * (z.cellh ? z.cellh : DEF_CELLH);
    if (w <= sw && ht <= sh)
        return 0;
    if (w * sh > ht * sw) {             /* the width the limit */
        dw = (unsigned)sw;
        dh = (unsigned)(ht * sw / w);
    } else {
        dh = (unsigned)sh;
        dw = (unsigned)(w * sh / ht);
    }
    if (!dw)
        dw = 1;
    if (!dh)
        dh = 1;
    if ((sx = malloc(dw * sizeof *sx)) == 0)
        return 1;
    for (x = 0; x < dw; x++)
        sx[x] = (unsigned)(x * w / dw);
    return 0;
}

/* The file's row for the image's row y (its row scaled, counted from the top) into row: 0, or 1 (gerr). */
static int get_row(unsigned y)
{
    unsigned long r = dh == ht ? y : (unsigned long)y * ht / dh;

    if (!topdown)
        r = ht - 1u - r;
    return get(off + r * stride, row, (unsigned)stride);
}

/* The row's pixels as indices (1, 4, 8 bits) into out, or as RGB (24, 32) into rgb. */
static void pixels(unsigned char *out)
{
    unsigned x, c;
    const unsigned char *p;
    unsigned char *o = rgb;

    for (x = 0; x < dw; x++) {
        c = sx ? sx[x] : x;
        switch (bpp) {
        case 1:
            out[x] = (unsigned char)(row[c >> 3] >> (7u - (c & 7u)) & 1u);
            break;
        case 4:
            out[x] = (unsigned char)(row[c >> 1] >> (c & 1u ? 0u : 4u) & 15u);
            break;
        case 8:
            out[x] = row[c];
            break;
        default:
            p = row + c * (bpp >> 3);   /* B, G, R (and x) */
            *o++ = p[2];
            *o++ = p[1];
            *o++ = p[0];
        }
    }
}

static void show_bmp(int to_file)
{
    unsigned y, n, k;

    if (fit(to_file))
        goto nomem;
    if ((unsigned long)dw * BAND > MAXBAND) {
        why("too wide to convert (10,921 pixels at most)");
        return;
    }
    if ((row = malloc((unsigned)stride)) == 0 || (band = malloc(dw * BAND)) == 0)
        goto nomem;
    if (bpp > 8) {                      /* a palette made for it: every row counted, then mapped as it's written */
        if ((rgb = malloc(dw * 3u)) == 0 || (q = malloc(sizeof *q)) == 0)
            goto nomem;
        sixel_quant_start(q);
        for (y = 0; y < dh; y++) {
            if (get_row(y)) {
                said();
                return;
            }
            pixels(0);
            sixel_quant_add888(q, rgb, dw);
        }
        npal = sixel_quant_palette(q, pal, SIXEL_MAXCOLORS);
    }
    oflush();
    if (sixel_begin(&s, stdout, dw, dh, pal, npal))
        return;
    for (y = 0; y < dh; y += n) {
        n = dh - y < BAND ? dh - y : BAND;
        for (k = 0; k < n; k++) {
            if (get_row(y + k)) {
                sixel_end(&s);
                outnl();
                said();
                return;
            }
            if (bpp > 8) {
                pixels(0);
                sixel_quant_map888(q, rgb, band + k * dw, dw);
            } else
                pixels(band + k * dw);
        }
        if (sixel_rows(&s, band, n))
            break;
        if (stop()) {
            sixel_end(&s);
            out("^C");
            outnl();
            return;
        }
    }
    sixel_end(&s);
    outnl();
    return;
nomem:
    say_err(me, path, E_NOMEM);
}

int main(void)
{
    char *a, *more;
    unsigned e, got;
    int q2, to_file, six;

    start("VIEW");
    a = line;
    path = wordq(&a, &q2);
    if (need(path))
        return 0;
    more = word(&a);
    if (*more) {
        say_bad("VIEW: ", more, "? (VIEW path)");
        return 0;
    }
    if ((e = fs_open(path, FSO_READ, &fh)) != 0) {
        say_err(me, path, e);
        return 0;
    }
    if ((e = fs_read(fh, hd, 2, &got)) != 0)
        say_err(me, path, e);
    else {
        six = got >= 2 && hd[0] == 0x1B && hd[1] == 'P';
        if (!six && !(got >= 2 && hd[0] == 'B' && hd[1] == 'M'))
            why("not a picture VIEW shows (a sixel image or a BMP)");
        else if (six || !bmp_head()) {
            to_file = out_file();
            if (!to_file && !sixel_term())
                say_bad(me, ": this terminal doesn't draw sixel images", "");
            else if (six)
                show_six();
            else
                show_bmp(to_file);
        }
    }
    fs_close(fh);
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
