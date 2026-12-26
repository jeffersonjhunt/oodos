/* vidt.c: S12b's video program (hw/future/s12b-video.md, "The tests"): group $10's calls from C, run from the shell
 * as VIDT with a word saying what to do. Each step says "vidt: <what>" on the console (COM1 alone while it holds the
 * display) and, where the test looks at the screen, waits for a key first, so the test can check the frame.
 *
 *   VIDT draw     open; a 640 x 480 I8 surface on layer 0 (bitmap 640); palette entries 1-4; FILL the whole surface
 *                 with 1 and a rectangle with 2; then, a key between each: entry 1's colour changed; a row written
 *                 through the aperture; the layer scrolled; a sprite; then closed, and its exit code 0
 *   VIDT checks   the refusals: before the open (E_NOTFOUND), a second open (E_BUSY), a child's open and call (E_BUSY),
 *                 ranges and surfaces (E_BADARG, E_NOTFOUND), each said as "vidt: NAME E"
 *   VIDT child    the child's: its open and a call needing the display, said
 *   VIDT exit     open, a surface shown ("vidt: held N"), a key, then the end without a close, its exit code 5
 *   VIDT fault    the same, then BRK
 *   VIDT spin     the same but no key: a loop until Break
 *   VIDT fload    (S12e) WORK.IMG mounted as LW:, BANDS.BIN written there (640 x 480 bytes: four bands of 120 rows,
 *                 entries 1-4), and the shown surface filled from it by VID_FLOAD (a key); then the refusals: a
 *                 length past the file, a surface not the caller's, a range past the surface, a handle not open
 *   VIDT rderr    a read error part way through a load: RDERR.BIN (64 KB, byte i = i ^ (i >> 8)) and GOOD.BIN (a
 *                 band of entry 2) written to LW:, LW: unmounted (its cache written and dropped) and mounted again;
 *                 the surface of 1 shown; a key (the test fails one of RDERR.BIN's sectors on the card); RDERR.BIN
 *                 loaded by VID_FLOAD, its error and the file's position said; a key; then GOOD.BIN loaded (a key)
 *   VIDT modes    (2.12, oodos issue 92) the card's list of screen modes said, each "vidt: mode I WxH"; the display
 *                 opened in the 800 x 600 entry, a surface the mode's size filled with 1 on layer 0 and a rectangle of
 *                 2 at its bottom right (a key); the mode changed to the 640 x 480 entry, a rectangle of 3 at that
 *                 screen's bottom right (a key); then closed
 *   VIDT bank     (2.14, oodos issue 192) a 320 x 200 I8 surface with VSF_BANK (64,000 bytes): VID_ALLOC's error said
 *                 ("vidt: bank alloc E", E_UNSUPP on a card without BANK, then closed); its pitch, number and place
 *                 in the aperture said ("vidt: bank at BANK LOW"); its first and last bytes written by a pointer's own
 *                 sums (a key); unmapped and mapped again, its place said; then more VSF_BANK surfaces mapped until
 *                 one isn't, each one's place said if not at a bank's start, the error said; a small plain surface
 *                 mapped in the room left; then closed
 *   VIDT wide     (2.14) DOOM's screen: the card's WIDE256 and BANK said; a 320 x 240 I8 surface with VSF_BANK filled
 *                 with 4, on layer 0 as a bitmap 256 with VCF_WIDE, its pitch and place said; rows 0-199 (DOOM's
 *                 320 x 200, in the bank) written by a pointer's own sums, entry 1 at x 0, 2 at 160 and 3 at 319 (a
 *                 key); then closed
 *   VIDT rect     (2.14, oodos issue 198) VID_WRITE and VID_READ: the shown 640 x 480 surface of 1; a 64 x 32
 *                 rectangle of the pattern (byte r * 37 + c * 5 + 1) written from the program's memory at (100, 50),
 *                 its result and whether the aperture shows the same said; a 48 x 16 rectangle of entry 3 written
 *                 through the aperture at (300, 200), read back by VID_READ, the same said; the surface's bottom right
 *                 16 x 8 written and read back; then the refusals: one past the surface's edge, one empty, memory not
 *                 the program's (the kernel's bank 1) and memory reaching the aperture (a key); then closed
 *   VIDT pointer  (2.14.1, oodos issue 246) the terminal's pointer shown (CON_POINTER, the arrow at 100, 100), the
 *                 display opened and closed at once, then a key ("vidt: pointer back"): the test looks at CTRL meanwhile
 *   VIDT rtime    (2.14) a measurement: a 320 x 200 I8 frame (64,000 bytes, VSF_BANK) written RT_DMA times from the
 *                 program's memory by VID_WRITE, and RT_CPU times through the aperture by a word loop, each total
 *                 said in milliseconds ("vidt: rtime dma N ms M", "vidt: rtime cpu N ms M"); then closed
 *
 * No printf (the C library kept out): numbers by hand. */
#include "os.h"

#define W 640u
#define H 480u
#define RECT_X 100u
#define RECT_Y 50u
#define RECT_W 64u
#define RECT_H 32u
#define ROW 300u                        /* the row the aperture step writes */
#define SCROLL 100u                     /* the scroll step's HSCROLL */
#define SPR_X 300u                      /* the sprite's place, full resolution */
#define SPR_Y 200u

/* os.h's blocks are os.inc's, byte for byte (VIN_SIZE and the rest): a size that differs doesn't compile. */
typedef char vin_size[sizeof(struct vid_info) == 24 ? 1 : -1];
typedef char vsb_size[sizeof(struct vid_surface) == 16 ? 1 : -1];
typedef char vpb_size[sizeof(struct vid_range) == 10 ? 1 : -1];
typedef char vlb_size[sizeof(struct vid_layer) == 20 ? 1 : -1];
typedef char vdb_size[sizeof(struct vid_display) == 10 ? 1 : -1];
typedef char vwb_size[sizeof(struct vid_draw) == 10 ? 1 : -1];
typedef char vfb_size[sizeof(struct vid_fload) == 16 ? 1 : -1];
typedef char vmb_size[sizeof(struct vid_mode) == 40 ? 1 : -1];
typedef char vrb_size[sizeof(struct vid_rect) == 18 ? 1 : -1];

#define BAND (W * 120ul)                /* (S12e) BANDS.BIN: a band's bytes */
#define PIECE 4096u
static uint8_t piece[PIECE];

static const uint16_t colours[4] = { 0x0F00, 0x00F0, 0x000F, 0x0FF0 }; /* entries 1-4: red, green, blue, yellow */
static const uint16_t newone = 0x0F0F;                                /* entry 1, changed: magenta */

static void putn(unsigned n)
{
    char b[6];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        con_putc(b[--i]);
}

static void say(const char *what)
{
    con_puts("vidt: ");
    con_puts(what);
    con_puts("\r\n");
}

static void sayn(const char *what, unsigned n)
{
    con_puts("vidt: ");
    con_puts(what);
    con_putc(' ');
    putn(n);
    con_puts("\r\n");
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* Stop with the error: said, and the program's end with code 1. */
static void check(const char *what, unsigned e)
{
    if (e) {
        sayn(what, e);
        os_exit(1);
    }
}

/* A key, after `what` is said: the test looks at the frame meanwhile. */
static void wait_key(const char *what)
{
    say(what);
    con_getc();
}

static unsigned surface(unsigned w, unsigned h, unsigned format, unsigned flags)
{
    struct vid_surface s;
    unsigned n;

    s.width = w;
    s.height = h;
    s.format = format;
    s.flags = flags;
    check("alloc", vid_alloc(&s, &n));
    return n;
}

/* Layer 0 a bitmap 640 of surface `s`, shown, its scroll `x`. */
static void show(unsigned s, unsigned x)
{
    struct vid_layer l;

    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_BITMAP640;
    l.map = s;
    l.tile = 0;
    l.hscroll = x;
    l.vscroll = 0;
    l.palofs = 0;
    check("layer", vid_layer(&l));
}

/* Open, a surface filled with 1 on layer 0, its colours set. */
static unsigned start(void)
{
    unsigned s;

    check("open", vid_open());
    check("palset", vid_palset(1, 4, colours));
    s = surface(W, H, VFMT_I8, VSF_CLEAR | VSF_MAPPABLE);
    check("fill", vid_fill(s, 0, 0, W, H, 1));
    show(s, 0);
    check("vsync", vid_vsync());
    return s;
}

static void draw(void)
{
    unsigned s, img, i;
    uint16_t got[4];
    unsigned long at;
    void *ap;
    uint16_t spr[4];
    struct vid_display d;

    s = start();
    check("rect", vid_fill(s, RECT_X, RECT_Y, RECT_W, RECT_H, 2));
    check("palget", vid_palget(1, 4, got));
    for (i = 0; i < 4; i++)
        if (got[i] != colours[i])
            sayn("palget differs at", i + 1);
    check("vsync", vid_vsync());
    wait_key("filled");

    check("palset", vid_palset(1, 1, &newone));
    check("vsync", vid_vsync());
    wait_key("palette");

    check("map", vid_map(s, &ap));
    at = (unsigned long)ap + (unsigned long)ROW * W; /* (the surface crosses banks: an address, not a pointer's sum) */
    for (i = 0; i < W; i++)
        *(unsigned char *)(at + i) = 3;
    check("vsync", vid_vsync());
    wait_key("aperture");

    show(s, SCROLL);
    check("vsync", vid_vsync());
    wait_key("scrolled");

    img = surface(256, 1, VFMT_I8, 0);  /* one 16 x 16 image at 8 bits a pixel: 256 bytes */
    check("fill", vid_fill(img, 0, 0, 256, 1, 4));
    spr[0] = 0x8000u;                   /* the image at 0, 8 bits a pixel */
    spr[1] = SPR_X | 0x8000u;           /* X, and FULL: 1 x 1 pixels */
    spr[2] = SPR_Y;
    spr[3] = 0x500Cu;                   /* depth 3 (in front); 16 wide, 16 high */
    check("sprites", vid_sprites(0, 1, spr));
    d.which = VDW_SPRITES | VDW_SPRIMG | VDW_BORDER;
    d.flags = VDF_SPRITES | VDF_FULL;
    d.border = 0;
    d.sprimg = img;
    check("display", vid_display(&d));
    check("vsync", vid_vsync());
    wait_key("sprite");

    check("close", vid_close());
    say("closed");
}

static void checks(void)
{
    struct vid_info v;
    struct vid_layer l;
    unsigned s, code, how;
    uint16_t pal[2];

    v.len = sizeof v;
    check("info", vid_info(&v));
    sayn("flags", v.flags);
    sayn("before alloc", os_call(VID_ALLOC, 0, 0, 0));
    sayn("before close", vid_close());
    check("open", vid_open());
    sayn("second open", vid_open());
    v.len = sizeof v;
    check("info", vid_info(&v));
    sayn("open flags", v.flags);
    check("proc", proc_run("SYSTEM:/System/Commands/VIDT.816", "child", &code, &how));
    sayn("child code", code);
    sayn("palette past 256", vid_palset(255, 2, pal));
    sayn("palette none", vid_palset(0, 0, pal));
    sayn("free not mine", vid_free(VID_SURF_FIRST + 31u));
    sayn("free not a surface", vid_free(0x0042u));
    l.layer = 2;
    l.which = 0;
    sayn("layer 2", vid_layer(&l));
    l.layer = 0;
    l.which = VLW_MAP;
    l.config = 0;
    l.map = 0x0042u;                    /* the console's text: the kernel's, not the program's */
    l.hscroll = l.vscroll = l.palofs = 0;
    sayn("layer kernel's", vid_layer(&l));
    s = surface(8, 8, VFMT_I8, 0);
    sayn("map plain", vid_map(s, 0));   /* not made VSF_MAPPABLE: the card moves it into the run */
    sayn("draw unknown", vid_draw(0x45u, 0, 0));
    sayn("fill short", vid_draw(VOP_FILL, &s, 1));
    sayn("fill", vid_fill(s, 0, 0, 8, 8, 1));
    check("free", vid_free(s));
    sayn("free again", vid_free(s));
    check("close", vid_close());
    sayn("closed alloc", os_call(VID_ALLOC, 0, 0, 0));
    say("checks done");
}

/* (S12e) BANDS.BIN on LW:, then the surface shown filled from it. */
static void fload(void)
{
    struct fs_mount m;
    unsigned s, fh, k, done, v;
    unsigned long i, n;

    m.len = sizeof m;
    m.flags = 0;
    m.path = "WORK.IMG";
    m.name = "LW";
    m.user = 0;
    m.format = 0;
    check("mount", fs_mount(&m, &v));
    check("create", fs_open("LW:BANDS.BIN", FSO_WRITE | FSO_CREATE | FSO_TRUNC, &fh));
    for (i = 0; i < W * (unsigned long)H; i += k) {
        k = W * (unsigned long)H - i > PIECE ? PIECE : (unsigned)(W * (unsigned long)H - i);
        for (done = 0; done < k; done++)
            piece[done] = (uint8_t)(1u + (unsigned)((i + done) / BAND));
        check("write", fs_write(fh, piece, k, &done));
    }
    check("close file", fs_close(fh));
    s = start();
    check("open file", fs_open("LW:BANDS.BIN", FSO_READ, &fh));
    check("fload", vid_fload(s, fh, 0, 0, &n));
    sayn("loaded kb", (unsigned)(n >> 10));
    sayn("surface", s);
    check("vsync", vid_vsync());
    wait_key("bands");
    check("seek", fs_seek(fh, 0, FSS_SET, &i));
    sayn("past the file", vid_fload(s, fh, 0, W * (unsigned long)H + 1u, &n));
    sayn("not a surface", vid_fload(0x0042u, fh, 0, 16, &n));
    sayn("past the surface", vid_fload(s, fh, W * (unsigned long)H - 8u, 16, &n));
    check("close file", fs_close(fh));
    sayn("not open", vid_fload(s, fh, 0, 16, &n));
    check("close", vid_close());
    say("fload done");
}

/* (S12e) The file made anew: n bytes, byte i (i ^ (i >> 8)) if band is 0, else band. */
static void put_file(const char *p, unsigned long n, unsigned band)
{
    unsigned fh, k, done;
    unsigned long i;

    check("create", fs_open(p, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &fh));
    for (i = 0; i < n; i += k) {
        k = n - i > PIECE ? PIECE : (unsigned)(n - i);
        for (done = 0; done < k; done++)
            piece[done] = band ? (uint8_t)band : (uint8_t)((i + done) ^ ((i + done) >> 8));
        check("write", fs_write(fh, piece, k, &done));
    }
    check("close file", fs_close(fh));
}

/* (S12e) A read error part way through a load: RDERR.BIN's sectors aren't in the cache, so the one the test fails
 * is read from the card. */
static void rderr(void)
{
    struct fs_mount m;
    unsigned s, fh, v;
    unsigned long n, pos;

    m.len = sizeof m;
    m.flags = 0;
    m.path = "WORK.IMG";
    m.name = "LW";
    m.user = 0;
    m.format = 0;
    check("mount", fs_mount(&m, &v));
    put_file("LW:RDERR.BIN", 65536ul, 0);
    put_file("LW:GOOD.BIN", BAND, 2);
    check("unmount", fs_unmount("LW"));
    check("mount again", fs_mount(&m, &v));
    s = start();
    sayn("surface", s);
    wait_key("rderr ready");
    check("open file", fs_open("LW:RDERR.BIN", FSO_READ, &fh));
    sayn("rderr load", vid_fload(s, fh, 0, 0, &n));
    check("seek", fs_seek(fh, 0, FSS_CUR, &pos));
    sayn("rderr position kb", (unsigned)(pos >> 10));
    check("close file", fs_close(fh));
    wait_key("rderr failed");
    check("open file", fs_open("LW:GOOD.BIN", FSO_READ, &fh));
    sayn("rderr after", vid_fload(s, fh, 0, 0, &n));
    check("close file", fs_close(fh));
    check("vsync", vid_vsync());
    wait_key("rderr good");
    check("close", vid_close());
    say("rderr done");
}

/* (2.12) The entry of the card's list that is w x h: said and the end with code 1 if there is none. */
static unsigned mode_of(unsigned w, unsigned h)
{
    struct vid_mode m;
    unsigned i, n = 1;

    for (i = 0; i < n; i++) {
        check("mode", vid_mode(i, &m));
        n = m.count;
        if (m.width == w && m.height == h)
            return i;
    }
    say("no such mode");
    os_exit(1);
    return 0;
}

/* (2.12) The list said; the display opened at 800 x 600, drawn, changed to 640 x 480, drawn, closed. */
static void modes(void)
{
    struct vid_mode m;
    unsigned i, n = 1, big, small, s, was;

    for (i = 0; i < n; i++) {
        check("mode", vid_mode(i, &m));
        n = m.count;
        con_puts("vidt: mode ");
        putn(i);
        con_putc(' ');
        putn(m.width);
        con_putc('x');
        putn(m.height);
        con_puts("\r\n");
    }
    big = mode_of(800, 600);
    small = mode_of(640, 480);
    check("open", vid_openm(big));
    check("mode", vid_mode(VSM_CURRENT, &m));
    sayn("shown", m.index);
    check("palset", vid_palset(1, 4, colours));
    s = surface(m.width, m.height, VFMT_I8, VSF_CLEAR);
    check("fill", vid_fill(s, 0, 0, m.width, m.height, 1));
    check("rect", vid_fill(s, m.width - RECT_W, m.height - RECT_H, RECT_W, RECT_H, 2));
    show(s, 0);
    check("vsync", vid_vsync());
    check("vsync", vid_vsync());
    wait_key("big");

    check("screen", vid_screen(small, &was));
    sayn("was", was);
    check("mode", vid_mode(VSM_CURRENT, &m));
    check("rect", vid_fill(s, m.width - RECT_W, m.height - RECT_H, RECT_W, RECT_H, 3));
    check("vsync", vid_vsync());
    check("vsync", vid_vsync());
    wait_key("small");

    check("close", vid_close());
    say("closed");
}

/* (2.14) "vidt: WHAT BANK LOW": an aperture address, its bank and its low 16 bits. */
static void say_at(const char *what, void *ap)
{
    const unsigned long a = (unsigned long)ap;

    con_puts("vidt: ");
    con_puts(what);
    con_putc(' ');
    putn((unsigned)(a >> 16));
    con_putc(' ');
    putn((unsigned)(a & 0xFFFFu));
    con_puts("\r\n");
}

/* (2.14, oodos issue 192) VSF_BANK: placed at a bank's start, kept there, and E_APERTURE with no bank's start free. */
static void bank(void)
{
    struct vid_surface b;
    unsigned s, t, e, i;
    void *ap;
    unsigned char *p;

    check("open", vid_open());
    b.width = 320;
    b.height = 200;
    b.format = VFMT_I8;
    b.flags = VSF_BANK | VSF_CLEAR;
    e = vid_alloc(&b, &s);
    sayn("bank alloc", e);
    if (!e) {
        sayn("bank pitch", b.pitch);
        sayn("bank surface", s);
        check("map", vid_map(s, &ap));
        say_at("bank at", ap);
        p = (unsigned char *)ap;
        p[0] = 0x5A;
        p[63999u] = 0xA5;               /* its last byte, by a pointer's own sum: it never leaves the bank */
        wait_key("bank written");

        check("unmap", vid_unmap(s));
        check("map", vid_map(s, &ap));
        say_at("bank again", ap);

        for (i = 0; i < 9; i++) {       /* 8 banks in the aperture: one of these won't map */
            b.flags = VSF_BANK;
            check("alloc", vid_alloc(&b, &t));
            e = vid_map(t, &ap);
            if (e)
                break;
            if ((unsigned long)ap & 0xFFFFul)
                say_at("bank misplaced", ap);
        }
        sayn("bank full", e);
        t = surface(16, 16, VFMT_I8, 0);
        sayn("bank plain", vid_map(t, &ap)); /* the room left between them, at no bank's start */
    }
    check("close", vid_close());
    say("closed");
}

/* (2.14) DOOM's screen: 320 x 240 at a byte a pixel, doubled to 640 x 480 by bitmap 256's WIDE, in one bank. */
static void wide(void)
{
    struct vid_info v;
    struct vid_surface b;
    struct vid_layer l;
    unsigned s, y;
    void *ap;
    unsigned char *row;

    v.len = sizeof v;
    check("info", vid_info(&v));
    sayn("wide features", v.vfeatures & (VFE_WIDE256 | VFE_BANK));
    check("open", vid_open());
    check("palset", vid_palset(1, 4, colours));
    b.width = 320;
    b.height = 240;
    b.format = VFMT_I8;
    b.flags = VSF_BANK;
    check("alloc", vid_alloc(&b, &s));
    sayn("wide pitch", b.pitch);
    check("fill", vid_fill(s, 0, 0, 320, 240, 4));
    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_BITMAP256 | VCF_WIDE;
    l.map = s;
    l.tile = 0;
    l.hscroll = 0;
    l.vscroll = 0;
    l.palofs = 0;
    check("layer", vid_layer(&l));
    check("map", vid_map(s, &ap));
    say_at("wide at", ap);
    for (y = 0; y < 200; y++) {         /* rows exactly 320 bytes apart, by a pointer's own sums */
        row = (unsigned char *)ap + y * 320u;
        row[0] = 1;
        row[160] = 2;
        row[319] = 3;
    }
    check("vsync", vid_vsync());
    check("vsync", vid_vsync());
    wait_key("wide");

    check("close", vid_close());
    say("closed");
}

/* (2.14, oodos issue 198) The rectangle's pattern: byte (r, c). */
#define RW 64u
#define RH 32u
static uint8_t rbuf[RW * RH];
static uint8_t rback[RW * RH];

static uint8_t pattern(unsigned r, unsigned c)
{
    return (uint8_t)(r * 37u + c * 5u + 1u);
}

/* The w x h rectangle at (x, y) of a mapped 640-wide I8 surface the same as buf's rows: said as "vidt: WHAT same", or
 * "vidt: WHAT differs at N" (the first byte that isn't). */
static void same_as(const char *what, unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *buf)
{
    void *ap;
    unsigned r, c;
    unsigned long row;

    check("map", vid_map(s, &ap));
    for (r = 0; r < h; r++) {
        row = (unsigned long)ap + (unsigned long)(y + r) * W + x;
        for (c = 0; c < w; c++)
            if (*(unsigned char *)(row + c) != buf[r * w + c]) {
                con_puts("vidt: ");
                con_puts(what);
                con_puts(" differs at ");
                putn(r * w + c);
                con_puts("\r\n");
                return;
            }
    }
    con_puts("vidt: ");
    con_puts(what);
    con_puts(" same\r\n");
}

static void rect(void)
{
    unsigned s, r, c;
    void *ap;
    unsigned long row;

    s = start();
    sayn("rect surface", s);
    for (r = 0; r < RH; r++)
        for (c = 0; c < RW; c++)
            rbuf[r * RW + c] = pattern(r, c);
    sayn("rect write", vid_write(s, RECT_X, RECT_Y, RW, RH, rbuf));
    same_as("rect aperture", s, RECT_X, RECT_Y, RW, RH, rbuf);

    check("map", vid_map(s, &ap));      /* 48 x 16 of entry 3 through the aperture, then read back by the call */
    for (r = 0; r < 16; r++) {
        row = (unsigned long)ap + (unsigned long)(200u + r) * W + 300u;
        for (c = 0; c < 48; c++)
            *(unsigned char *)(row + c) = 3;
    }
    for (r = 0; r < 16 * 48; r++)
        rback[r] = 0;
    sayn("rect read", vid_read(s, 300, 200, 48, 16, rback));
    same_as("rect read", s, 300, 200, 48, 16, rback);

    for (r = 0; r < 16 * 8; r++)        /* the bottom right corner: written, then read back */
        rbuf[r] = (uint8_t)(r + 2u);
    sayn("rect edge", vid_write(s, W - 16u, H - 8u, 16, 8, rbuf));
    for (r = 0; r < 16 * 8; r++)
        rback[r] = 0;
    sayn("rect edge read", vid_read(s, W - 16u, H - 8u, 16, 8, rback));
    for (r = 0; r < 16 * 8 && rback[r] == rbuf[r]; r++)
        ;
    sayn("rect edge same", r == 16 * 8);

    sayn("rect past", vid_write(s, W - 15u, H - 8u, 16, 8, rbuf));
    sayn("rect below", vid_read(s, 0, H - 7u, 16, 8, rback));
    sayn("rect empty", vid_write(s, 0, 0, 0, 8, rbuf));
    sayn("rect not mine", vid_read(s, 0, 0, 16, 8, (void *)0x010800ul));
    sayn("rect aperture end", vid_write(s, 0, 0, 16, 8, (void *)0xEFFFF8ul));
    check("vsync", vid_vsync());
    wait_key("rect done");
    check("close", vid_close());
    say("closed");
}

/* (2.14) The measurement: a 320 x 200 I8 frame from the program's memory, by VID_WRITE and by aperture stores. */
#define RT_DMA 16u
#define RT_CPU 2u
static void rtime(void)
{
    struct vid_surface b;
    unsigned s, i, k;
    void *ap, *mem;
    uint16_t *from, *to;
    unsigned long t;

    check("open", vid_open());
    b.width = 320;
    b.height = 200;
    b.format = VFMT_I8;
    b.flags = VSF_BANK;
    check("alloc", vid_alloc(&b, &s));
    check("memory", mem_alloc(250, 0, 0, &mem)); /* 64,000 bytes in one bank */
    from = (uint16_t *)mem;
    for (i = 0; i < 32000u; i++)
        from[i] = (uint16_t)i;
    t = tm_ms();
    for (k = 0; k < RT_DMA; k++)
        check("write", vid_write(s, 0, 0, 320, 200, mem));
    t = tm_ms() - t;
    con_puts("vidt: rtime dma ");
    putn(RT_DMA);
    con_puts(" ms ");
    putn((unsigned)t);
    con_puts("\r\n");
    check("map", vid_map(s, &ap));
    to = (uint16_t *)ap;
    t = tm_ms();
    for (k = 0; k < RT_CPU; k++)
        for (i = 0; i < 32000u; i++)
            to[i] = from[i];
    t = tm_ms() - t;
    con_puts("vidt: rtime cpu ");
    putn(RT_CPU);
    con_puts(" ms ");
    putn((unsigned)t);
    con_puts("\r\n");
    check("free", mem_free(mem));
    check("close", vid_close());
    say("closed");
}

static void child(void)
{
    sayn("child open", vid_open());
    sayn("child alloc", os_call(VID_ALLOC, 0, 0, 0));
    os_exit(7);
}

int main(void)
{
    const char *a = proc_args();
    unsigned s;

    if (same(a, "draw"))
        draw();
    else if (same(a, "checks"))
        checks();
    else if (same(a, "child"))
        child();
    else if (same(a, "fload"))
        fload();
    else if (same(a, "rderr"))
        rderr();
    else if (same(a, "modes"))
        modes();
    else if (same(a, "bank"))
        bank();
    else if (same(a, "wide"))
        wide();
    else if (same(a, "rect"))
        rect();
    else if (same(a, "rtime"))
        rtime();
    else if (same(a, "pointer")) {
        check("pointer", con_pointer(100, 100, CPS_ARROW));
        check("open", vid_open());
        check("close", vid_close());
        wait_key("pointer back");
    }
    else if (same(a, "exit") || same(a, "fault") || same(a, "spin")) {
        s = start();
        sayn("held", s);
        if (!same(a, "spin"))
            con_getc();                 /* the test looks at the frame meanwhile */
        if (same(a, "exit"))
            os_exit(5);
        if (same(a, "fault")) {
            static const unsigned char brk[2] = { 0, 0 };
            ((void (*)(void))(unsigned long)brk)(); /* (through an integer: code isn't data) */
        }
        for (;;)
            ;
    } else
        say("draw, checks, fload, rderr, modes, bank, wide, rect, rtime, pointer, exit, fault or spin");
    return 0;
}
