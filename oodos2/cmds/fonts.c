/* fonts.c: FONTS, a demonstration program, new in OODOS 2.9 (the font manager: hw/future/font-manager.md, section 7,
 * in oodos's history). Installed in SYSTEM:/System/Commands beside the commands, but not one of the shell's.
 *
 *   FONTS
 *
 * Every font installed in SYSTEM:/System/Fonts shown: the display taken (VID_OPEN), a 640 x 480 bitmap of a byte a
 * pixel on layer 0, and for each family, in name order, each of its sizes: its name and size in the console's font,
 * then a line of sample text in the font itself, opened by FNT_OPEN and drawn by VOP_TEXT (OODOS 2.9's video
 * interface 3: a font the program has open). When the screen is full, a key shows the next page (the font manager's
 * milestone 4, whose set takes more than a screen); after the last, a key ends it, and the display goes back to the
 * console. The fonts it opened stay on the card, unused, for the next program (FONT -L lists them). */
#include <string.h>
#include "cmd.h"

#define FONTS     "SYSTEM:/System/Fonts"
#define MAXFAM    64u                   /* as FONT's */
#define MAXSIZE   16u
#define NAMECAP   32u
#define W         640u
#define H         480u
#define LEFT      16u

static struct fs_info fe;
static char path[SH_PATH];              /* FONTS, '/' and a family (31): never cut */
static char fam[MAXFAM][NAMECAP];
static uint16_t sz[MAXFAM][MAXSIZE];    /* width high, height low */
static uint8_t nsz[MAXFAM];
static unsigned nfam, order[MAXFAM];
static unsigned surf;
static unsigned char cmd[15 + 100];

static const char sample[] = "The quick brown fox jumps over the lazy dog. 0123456789 \x01\x03\x0E\xB0\xB1\xB2\xDB";
static const uint16_t colours[3] = { 0x0FFF, 0x0FC4, 0x04CF }; /* entries 1-3: white, amber, sky */

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

static int cmpi(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) {
        a++;
        b++;
    }
    return upper((unsigned char)*a) - upper((unsigned char)*b);
}

/* "WxH" at s, its .PSF cut off: width high, height low; 0 if it isn't one. */
static unsigned cell_of(const char *s)
{
    unsigned v[2], i;

    for (i = 0; i < 2; i++) {
        v[i] = 0;
        if (*s < '0' || *s > '9')
            return 0;
        while (*s >= '0' && *s <= '9' && v[i] < 100)
            v[i] = v[i] * 10 + (unsigned)(*s++ - '0');
        if (*s++ != (i ? '.' : 'x'))
            return 0;
    }
    return v[0] && v[1] && v[0] <= 8 && v[1] <= 16 ? v[0] << 8 | v[1] : 0;
}

/* The folder at path read: its entries one by one into fe, folders (kind FSK_FOLDER) or files; f called for each. */
static void scan(unsigned kind, void (*f)(void))
{
    unsigned h;

    if (fs_open(path, FSO_READ, &h))
        return;
    for (;;) {
        memset(&fe, 0, sizeof fe);
        fe.len = sizeof fe;
        fe.handle = (uint16_t)h;
        if (fs_readdir(&fe))
            break;
        if (fe.kind == kind)
            f();
    }
    fs_close(h);
}

static void a_family(void)
{
    if (nfam < MAXFAM && fe.name_length < NAMECAP)
        scpy(fam[nfam++], fe.name, NAMECAP);
}

static void a_size(void)
{
    unsigned s = cell_of(fe.name), i, f = nfam;

    if (!s || !ends_with(fe.name, ".PSF") || nsz[f] == MAXSIZE)
        return;
    for (i = nsz[f]; i > 0 && sz[f][i - 1] > s; i--)
        sz[f][i] = sz[f][i - 1];
    sz[f][i] = (uint16_t)s;
    nsz[f]++;
}

/* The bitmap cleared to colour 0, below the title. */
static void clear(void)
{
    vid_fill(surf, 0, 40, W, H - 40, 0);
}

/* text at x, y in font (0 the console's), h rows high, colour fg on 0. */
static unsigned text(unsigned x, unsigned y, unsigned font, unsigned h, unsigned fg, const char *t)
{
    unsigned n = slen(t);

    if (n > sizeof cmd - 15)
        n = sizeof cmd - 15;
    memset(cmd, 0, 15);
    cmd[0] = (unsigned char)surf;
    cmd[1] = (unsigned char)(surf >> 8);
    cmd[2] = (unsigned char)x;
    cmd[3] = (unsigned char)(x >> 8);
    cmd[4] = (unsigned char)y;
    cmd[5] = (unsigned char)(y >> 8);
    cmd[6] = (unsigned char)font;
    cmd[7] = (unsigned char)(font >> 8);
    cmd[8] = (unsigned char)h;
    cmd[10] = (unsigned char)fg;
    cmd[14] = (unsigned char)n;
    memcpy(cmd + 15, t, n);
    return vid_draw(VOP_TEXT, cmd, 15 + n);
}

static void decat(char *d, unsigned v)
{
    char b[4];
    unsigned i = 0;

    do {
        b[i++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    d += slen(d);
    while (i)
        *d++ = b[--i];
    *d = 0;
}

static unsigned show(void)
{
    struct vid_surface s;
    struct vid_layer l;
    char label[NAMECAP + 8];
    unsigned e, f, i, j, w, h, font, y = 12;

    if ((e = vid_open()) != 0)
        return e;
    if ((e = vid_palset(1, 3, colours)) != 0)
        return e;
    s.width = W;
    s.height = H;
    s.format = VFMT_I8;
    s.flags = VSF_CLEAR;
    if ((e = vid_alloc(&s, &surf)) != 0)
        return e;
    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_BITMAP640;
    l.map = surf;
    l.tile = 0;
    l.hscroll = l.vscroll = 0;
    l.palofs = 0;
    if ((e = vid_layer(&l)) != 0)
        return e;
    text(LEFT, y, 0, 16, 2, "OODOS fonts: SYSTEM:/System/Fonts");
    y += 28;
    for (j = 0; j < nfam; j++) {
        f = order[j];
        for (i = 0; i < nsz[f]; i++) {
            w = sz[f][i] >> 8;
            h = sz[f][i] & 255u;
            if (y + 16 + h + 6 > H - 24) {     /* the page full: the next at a key */
                text(LEFT, H - 22, 0, 16, 2, "Any key for more");
                vid_vsync();
                con_getc();
                clear();
                y = 40;
            }
            scpy(label, fam[f], sizeof label);
            scat(label, " ", sizeof label);
            decat(label, w);
            scat(label, "x", sizeof label);
            decat(label, h);
            text(LEFT, y, 0, 16, 3, label);
            if ((e = fnt_open(fam[f], w, h, &font)) != 0) {
                scpy(label, err_word(e), sizeof label);
                text(LEFT + 8 * 24, y, 0, 16, 2, label);
                y += 22;
                continue;
            }
            text(LEFT, y + 16, font, h, 1, sample);
            fnt_close(font);            /* (drawn: the card keeps it, unused) */
            y += 16 + h + 6;
        }
    }
    text(LEFT, H - 22, 0, 16, 2, "Any key to end");
    vid_vsync();
    con_getc();
    return vid_close();
}

int main(void)
{
    unsigned f, i, e;

    scpy(path, FONTS, sizeof path);
    scan(FSK_FOLDER, a_family);
    for (f = 0; f < nfam; f++) {
        scpy(path, FONTS "/", sizeof path);
        scat(path, fam[f], sizeof path);
        i = nfam;
        nfam = f;                       /* (a_size's family) */
        scan(FSK_FILE, a_size);
        nfam = i;
        for (i = f; i > 0 && cmpi(fam[order[i - 1]], fam[f]) > 0; i--)
            order[i] = order[i - 1];
        order[i] = f;
    }
    if (!nfam) {
        say_bad("FONTS: ", FONTS, ": no fonts installed");
        oflush();
        return 0;
    }
    if ((e = show()) != 0)
        say_err("FONTS", 0, e);
    oflush();
    return 0;
}
