/* fntt.c: the font manager's test program (OODOS 2.9, group $05: hw/future/font-manager.md, section 5), run from the
 * shell as FNTT with a word saying what to do. Each result is said on the console as "fntt: <what> <numbers>", for
 * test_oo2_font to read.
 *
 *   FNTT calls    open, find again, close, list and forget: the numbers, cells and flags each call gives, the errors
 *                 of a family not installed, a font closed twice, a forget of one in use, a console font not 8 wide,
 *                 a budget past the top; then the end with a font still open (the kernel closes it)
 *   FNTT lru      the budget made 8 KB (two unused fonts), four fonts opened and closed in turn, the card's fonts
 *                 listed: the two opened last are kept; the budget put back
 *   FNTT room     a font opened and closed (kept, unused), another kept open; the display taken and the card's memory
 *                 filled by VID_ALLOC until it refuses: the unused font given up for it, the open one not; the fonts
 *                 listed; the display given back
 *   FNTT bad      bad fonts written to /System/Fonts (Bad: not a PSF2 file; Short: a header and too few glyphs; Wide:
 *                 9 pixels wide) and opened: each error said; then removed
 *   FNTT console  Spleen 8x16 opened and made the console's, then the end without a close (the console keeps it)
 *   FNTT console family   (oodos#64) the same with that family's 8x16: a family named longer than FONT takes
 *   FNTT text     the display taken, Gohufont 8x14 drawn by VOP_TEXT and set as layer 1's tile (interface 3), and
 *                 refused as a tile layer's tiles; a key; then the same with a font not open (refused), and the display
 *                 given back
 *   FNTT each     (the font manager's milestone 4) every font in SYSTEM:/System/Fonts, found by reading its folders,
 *                 opened by its family and cell and closed: "fntt: each <W>x<H> <error> <number> <w> <h> <family>",
 *                 then "fntt: each end <fonts>"
 *   FNTT size     (OODOS 2.12, oodos#93) the terminal's size by CON_SIZE; CNM_SIZE asked for; Gohufont 6x11 made the
 *                 terminal's by CON_FONT; the size report read as keys (ESC said as ^); the size again; FNT_CONSOLE's
 *                 and CON_FONT's asks; two cells written by CON_CELLS at row 2, column 100, past the 80th
 *
 * No printf: numbers by hand. */
#include "os.h"

/* os.h's blocks are os.inc's, byte for byte: a size that differs doesn't compile. */
typedef char fni_size[sizeof(struct fnt_info) == 20 ? 1 : -1];
typedef char fob_size[sizeof(struct fnt_open) == 14 ? 1 : -1];
typedef char fhb_size[sizeof(struct fnt_held) == 42 ? 1 : -1];
typedef char csb_size[sizeof(struct con_size) == 12 ? 1 : -1]; /* ((2.14) CSB_FLAGS added) */
typedef char ccb_size[sizeof(struct con_cells) == 16 ? 1 : -1];

static char line[128];
static unsigned at;

static void put(const char *s)
{
    while (*s && at < sizeof line - 3)
        line[at++] = *s++;
}

static void num(unsigned long n)
{
    char b[12];
    int i = 0;

    put(" ");
    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        line[at++] = b[--i];
}

static void start(const char *what)
{
    at = 0;
    put("fntt: ");
    put(what);
}

static void end(void)
{
    line[at++] = '\r';
    line[at++] = '\n';
    line[at] = 0;
    con_puts(line);
}

static void say1(const char *what, unsigned long a)
{
    start(what);
    num(a);
    end();
}

/* A font opened, said: "fntt: open <name> <error> <number> <w> <h> <flags>". */
static unsigned opened(const char *name, unsigned w, unsigned h)
{
    struct fnt_open b;
    unsigned e;

    b.name = name;
    b.width = (uint8_t)w;
    b.height = (uint8_t)h;
    b.font = 0;
    b.fwidth = b.fheight = 0;
    b.flags = 0;
    e = fnt_openb(&b);
    start("open ");
    put(name);
    num(e);
    num(b.font);
    num(b.fwidth);
    num(b.fheight);
    num(b.flags);
    end();
    return e ? 0 : b.font;
}

/* The fonts on the card: "fntt: held <number> <w> <h> <users> <flags> <name>", each; then "fntt: held end <n>". */
static void held(void)
{
    struct fnt_held b;
    unsigned i, e = 0;

    for (i = 0; i < FNT_MAX; i++) {
        b.len = sizeof b;
        b.index = (uint16_t)i;
        if ((e = fnt_held(&b)) != 0)
            break;
        start("held");
        num(b.font);
        num(b.width);
        num(b.height);
        num(b.users);
        num(b.flags);
        put(" ");
        put(b.name);
        end();
    }
    start("held end");
    num(i);
    num(e);
    end();
}

static void info(void)
{
    struct fnt_info b;
    unsigned e;

    b.len = sizeof b;
    e = fnt_info(&b);
    start("info");
    num(e);
    num(b.len);
    num(b.iface);
    num(b.held);
    num(b.inuse);
    num(b.console);
    num(b.budget);
    num(b.bytes);
    num(b.max);
    end();
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static int same_n(const char *a, const char *b, unsigned n)
{
    while (n && *a && *a == *b)
        a++, b++, n--;
    return !n;
}

static void calls(void)
{
    unsigned f, g, p, n, was = 0;

    info();
    f = opened("Gohufont", 8, 14);
    g = opened("Gohufont", 8, 14);          /* found: the same number, no FNF_LOADED */
    g = opened("gohufont", 8, 14);          /* letters in either case */
    held();
    info();
    opened("Gohufont", 0, 0);               /* 8 x 16: Gohufont hasn't it */
    opened("Nope", 0, 0);
    p = opened("SYSTEM:/System/Fonts/Spleen/8x16.PSF", 0, 0); /* a path: its own cell */
    n = opened("Gohufont", 6, 11);
    say1("console narrow", fnt_console(n, 0));
    say1("forget busy", fnt_forget("Gohufont"));
    fnt_close(n);
    say1("close", fnt_close(f));
    say1("close again", fnt_close(f));
    say1("close never", fnt_close(0x0201u + 100u));
    say1("forget", fnt_forget("Gohufont"));
    held();
    f = opened("Gohufont", 8, 14);          /* read again: FNF_LOADED */
    say1("cache ask", fnt_cache(0xFFFFu, &was));
    say1("cache was", was);
    say1("cache top", fnt_cache(FNT_CACHE_TOP + 1, 0));
    say1("close path", fnt_close(p));
    (void)g;
    con_puts("fntt: ending with a font open\r\n");
}

static void lru(void)
{
    unsigned was = 0;

    say1("cache", fnt_cache(8, &was));
    fnt_close(opened("Spleen", 8, 16));
    fnt_close(opened("VGA", 8, 16));
    fnt_close(opened("Fixed", 8, 13));
    fnt_close(opened("Gohufont", 8, 14));
    held();
    fnt_cache(was, 0);
}

static void room(void)
{
    struct vid_surface s;
    struct vid_info vi;
    unsigned v, h, e, n = 0, surf[VID_SURFACES];

    fnt_close(opened("Spleen", 8, 16));
    v = opened("VGA", 8, 16);
    held();
    say1("vid open", vid_open());
    vi.len = sizeof vi;
    vid_info(&vi);
    h = (unsigned)(vi.free / 4096u);
    if (h > 4096u)
        h = 4096u;
    while (h && n < VID_SURFACES) {
        s.len = sizeof s;
        s.width = 4096;
        s.height = h;
        s.format = VFMT_I8;
        s.flags = 0;
        e = vid_alloc(&s, &surf[n]);
        if (!e)
            n++;
        else if (e == E_NOMEM)
            h /= 2;
        else {
            say1("alloc", e);
            break;
        }
    }
    say1("surfaces", n);
    held();
    while (n)
        vid_free(surf[--n]);
    say1("vid close", vid_close());
    fnt_close(v);
}

/* A file written: path, n bytes of b. */
static void file(const char *path, const void *b, unsigned n)
{
    unsigned h, done;

    if (fs_open(path, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &h) == 0) {
        fs_write(h, b, n, &done);
        fs_close(h);
    }
}

static uint8_t buf[32 + 16 * 4];

static void bad(void)
{
    static const uint8_t head[32] = { 0x72, 0xB5, 0x4A, 0x86, 0, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0,
                                      0, 1, 0, 0, 16, 0, 0, 0, 16, 0, 0, 0, 8, 0, 0, 0 };
    unsigned i;

    fs_mkdir("SYSTEM:/System/Fonts/Bad");
    fs_mkdir("SYSTEM:/System/Fonts/Short");
    fs_mkdir("SYSTEM:/System/Fonts/Wide");
    file("SYSTEM:/System/Fonts/Bad/8x16.PSF", "not a font at all, only words", 29);
    for (i = 0; i < 32; i++)
        buf[i] = head[i];
    file("SYSTEM:/System/Fonts/Short/8x16.PSF", buf, sizeof buf); /* 4 glyphs of 256 */
    buf[28] = 9;                                                  /* 9 wide: 2 bytes a row */
    buf[20] = 32;
    file("SYSTEM:/System/Fonts/Wide/8x16.PSF", buf, sizeof buf);
    opened("Bad", 8, 16);
    opened("Short", 8, 16);
    opened("Wide", 8, 16);
    opened("Spleen", 9, 16);
    held();
    fs_delete("SYSTEM:/System/Fonts/Bad/8x16.PSF");
    fs_delete("SYSTEM:/System/Fonts/Short/8x16.PSF");
    fs_delete("SYSTEM:/System/Fonts/Wide/8x16.PSF");
    fs_delete("SYSTEM:/System/Fonts/Bad");
    fs_delete("SYSTEM:/System/Fonts/Short");
    fs_delete("SYSTEM:/System/Fonts/Wide");
}

static void console(const char *family)
{
    unsigned was = 0, f = opened(family, 8, 16);

    say1("console", fnt_console(f, &was));
    say1("console was", was);
    say1("console now", fnt_console(0xFFFFu, &was) ? 0 : was);
}

static void text(void)
{
    static unsigned char cmd[15 + 4];
    struct vid_surface s;
    struct vid_layer l;
    unsigned f, surf = 0, i;

    f = opened("Gohufont", 8, 14);
    say1("vid open", vid_open());
    s.len = sizeof s;
    s.width = 640;
    s.height = 480;
    s.format = VFMT_I8;
    s.flags = VSF_CLEAR;
    say1("alloc", vid_alloc(&s, &surf));
    for (i = 0; i < sizeof cmd; i++)
        cmd[i] = 0;
    cmd[0] = (unsigned char)surf;
    cmd[1] = (unsigned char)(surf >> 8);
    cmd[2] = 16;                            /* x 16, y 32 */
    cmd[4] = 32;
    cmd[6] = (unsigned char)f;
    cmd[7] = (unsigned char)(f >> 8);
    cmd[8] = 14;
    cmd[10] = 1;
    cmd[14] = 4;
    cmd[15] = 'A';
    cmd[16] = 'g';
    cmd[17] = '#';
    cmd[18] = 0xDB;
    say1("draw", vid_draw(VOP_TEXT, cmd, sizeof cmd));
    l.len = sizeof l;
    l.layer = 1;
    l.which = VLW_TILE;
    l.flags = 0;
    l.config = 0;
    l.map = 0;
    l.tile = f;
    l.hscroll = l.vscroll = 0;
    l.palofs = 0;
    say1("layer", vid_layer(&l));
    l.which = VLW_CONFIG | VLW_TILE;        /* a tile layer: a font isn't its tiles */
    l.config = VLT_TILE;
    say1("layer tiles", vid_layer(&l));
    l.which = VLW_TILE;
    l.config = 0;
    con_puts("fntt: drawn\r\n");
    con_getc();
    cmd[6] = 0x7F;                          /* a font the program hasn't open */
    cmd[7] = 0x02;
    say1("draw closed", vid_draw(VOP_TEXT, cmd, sizeof cmd));
    l.tile = 0x027F;
    say1("layer closed", vid_layer(&l));
    say1("vid close", vid_close());
}

/* ---- each: every installed font opened, by reading the folders, not by a list ---- */

#define EACHFAM  32u
#define EACHSIZE 16u

static char efam[EACHFAM][32];
static uint8_t ecell[EACHFAM][EACHSIZE][2];
static uint8_t ecells[EACHFAM];
static unsigned efams;
static char epath[96];
static struct fs_info ent;

/* n's digits, with no space before them (a cell's "WxH"). */
static void digits(unsigned n)
{
    char b[4];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n && i < 4);
    while (i)
        line[at++] = b[--i];
}

static void cat(char *d, const char *t)
{
    while (*d)
        d++;
    while (*t)
        *d++ = *t++;
    *d = 0;
}

/* "WxH.PSF" at t: 1, and w and h. */
static int cell_name(const char *t, uint8_t *wh)
{
    unsigned i, v;

    for (i = 0; i < 2; i++) {
        if (*t < '0' || *t > '9')
            return 0;
        for (v = 0; *t >= '0' && *t <= '9'; t++)
            v = v * 10u + (unsigned)(*t - '0');
        if (v == 0 || v > 99 || *t++ != (i ? '.' : 'x'))
            return 0;
        wh[i] = (uint8_t)v;
    }
    return (t[0] == 'P' || t[0] == 'p') && (t[1] == 'S' || t[1] == 's') && (t[2] == 'F' || t[2] == 'f') && !t[3];
}

/* The folder at epath's entries of kind: each a family (f < 0) or a font of family f. */
static void entries(unsigned kind, int f)
{
    unsigned h;

    if (fs_open(epath, FSO_READ, &h)) {
        start("each cannot read ");
        put(epath);
        end();
        return;
    }
    for (;;) {
        ent.len = sizeof ent;
        ent.handle = (uint16_t)h;
        ent.path = 0;
        if (fs_readdir(&ent))
            break;
        if (ent.kind != kind)
            continue;
        if (f < 0) {
            if (efams < EACHFAM && ent.name_length < sizeof efam[0]) {
                efam[efams][0] = 0;
                cat(efam[efams++], ent.name);
            }
        } else if (ecells[f] < EACHSIZE && cell_name(ent.name, ecell[f][ecells[f]]))
            ecells[f]++;
    }
    fs_close(h);
}

static void each(void)
{
    struct fnt_open b;
    unsigned f, i, e, n = 0;

    epath[0] = 0;
    cat(epath, "SYSTEM:/System/Fonts");
    entries(FSK_FOLDER, -1);
    for (f = 0; f < efams; f++) {
        epath[0] = 0;
        cat(epath, "SYSTEM:/System/Fonts/");
        cat(epath, efam[f]);
        entries(FSK_FILE, (int)f);
        for (i = 0; i < ecells[f]; i++) {
            b.name = efam[f];
            b.width = ecell[f][i][0];
            b.height = ecell[f][i][1];
            b.font = 0;
            b.fwidth = b.fheight = 0;
            b.flags = 0;
            e = fnt_openb(&b);
            start("each ");
            digits(ecell[f][i][0]);
            put("x");
            digits(ecell[f][i][1]);
            num(e);
            num(b.font);
            num(b.fwidth);
            num(b.fheight);
            put(" ");
            put(efam[f]);
            end();
            if (!e)
                fnt_close(b.font);
            n++;
        }
    }
    say1("each end", n);
}

/* ---- size: (OODOS 2.12) the terminal's size follows its font ---- */

/* CON_SIZE: "fntt: <what> <error> <len> <cols> <rows> <cellw> <cellh> <font>". */
static void sized(const char *what)
{
    struct con_size z;
    unsigned e;

    z.cols = z.rows = z.font = 0;
    z.cellw = z.cellh = 0;
    e = con_size(&z);
    start(what);
    num(e);
    num(z.len);
    num(z.cols);
    num(z.rows);
    num(z.cellw);
    num(z.cellh);
    num(z.font);
    end();
}

static void size(void)
{
    static const uint8_t two[4] = { 'H', 0x1E, 'I', 0x1E };
    struct con_cells c;
    unsigned f, was = 0, e, n;
    int k;

    sized("size");
    say1("mode", con_mode(CNM_SIZE, 0));
    f = opened("Gohufont", 6, 11);
    e = con_font(f, &was);
    start("con font");
    num(e);
    num(was);
    end();
    fnt_close(f);                           /* (the terminal keeps its own use) */
    start("report ");
    for (n = 0; n < 16; n++) {
        k = con_getc();
        put(k == 0x1B ? "^" : k == 't' ? "t" : k == ';' ? ";" : k == '[' ? "[" : "");
        if (k >= '0' && k <= '9') {
            char d[2];
            d[0] = (char)k;
            d[1] = 0;
            put(d);
        }
        if (k == 't')
            break;
    }
    end();
    sized("size now");
    e = fnt_console(0xFFFF, &was);
    start("console ask");
    num(e);
    num(was);
    end();
    e = con_font(0xFFFF, &was);
    start("con font ask");
    num(e);
    num(was);
    end();
    c.len = sizeof c;
    c.col = 100;
    c.row = 2;
    c.w = 2;
    c.h = 1;
    c.cells = two;
    c.pitch = 0;
    say1("cells", con_cells(&c));
}

int main(void)
{
    const char *a = proc_args();

    while (*a == ' ')
        a++;
    if (same(a, "calls"))
        calls();
    else if (same(a, "lru"))
        lru();
    else if (same(a, "room"))
        room();
    else if (same(a, "bad"))
        bad();
    else if (same(a, "console"))
        console("Spleen");
    else if (same_n(a, "console ", 8))
        console(a + 8);
    else if (same(a, "text"))
        text();
    else if (same(a, "each"))
        each();
    else if (same(a, "size"))
        size();
    else
        con_puts("fntt: calls, lru, room, bad, console, text, each or size\r\n");
    con_puts("fntt: done\r\n");
    return 0;
}
