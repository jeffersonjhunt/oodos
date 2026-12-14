/* oo2screen.c: D-Flat on the OO-2 (hw/future/dflat.md), the screen. What D-Flat's console.c did by the PC's video
 * BIOS and video.c by the PC's text memory, done on the OO-2's video card through OODOS 2.x's group $10 (the
 * Programmer's Guide, chapter 8):
 *
 * - The program holds the display (VID_OPEN) and shows its own text layer: layer 0, VLT_TEXT80, its MAP a surface of
 *   80 x 30 cells (a character, then an attribute, as the PC's text memory has them) mapped in the aperture, where
 *   D-Flat's cells are read and written; its TILE a font by its number, opened from the kernel's font manager (OODOS
 *   2.9, group $05): the console's, or the one the program chose (dfp_font, Options Display's Font list), so the
 *   program copies no font (on an OODOS before 2.9, which has no font manager, a copy of the console's font of its
 *   own, drawn by VOP_TEXT, as before).
 * - The text cursor and the mouse pointer are sprites over the text, so D-Flat writes no cell for either: sprite 0 the
 *   pointer (an arrow, or an hourglass while the program is busy: dfp_busy, watch.c), sprite 1 the cursor, drawn in
 *   the foreground colour of the cell under it and blinking, so that the character under a block shows half the time.
 * - VID_CLOSE gives the console back, and the program's end does the same however it ends.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
 *
 * Built with D-Flat (dflat.lib) or without it, by a program of its own on the port alone (HELP, oodos2/cmds/helpview.c,
 * built as the shell's commands are): so OODOS2 is set here, and dflat.h found by its path from here.
 */
#ifndef OODOS2
#define OODOS2
#endif
#include "../dflat.h"
#include "os.h"

int dfp_input_open(void);
void dfp_input_close(void);

#define ROWBYTES    (DFP_COLS * 2)
#define CELLBYTES   (DFP_ROWS * ROWBYTES)

/* The sprites' images, 256 bytes apart in one surface: the pointer, the cursor, the busy pointer. */
#define IMG_POINTER 0
#define IMG_CURSOR  1
#define IMG_BUSY    2
#define IMAGES      3
#define PAL_OUTLINE 16                  /* the pointer's outline: a palette entry made black (entry 0 is clear) */
#define PAL_WHITE   15
#define BLINK_MS    270                 /* the text cursor shown, then not, for this long each */

unsigned video_mode = 3;                /* (console.c's) colour text, 80 columns */
unsigned video_page;

static int held;                        /* the display is the program's */
static unsigned s_text, s_font, s_img;  /* its surfaces (s_font: the copy of the console's font, before 2.9 only) */
/* (OODOS 2.9) The font layer 0 shows, open by the program (0: none yet), and the one chosen by dfp_font: "Family WxH",
 * or "" for the console's. nofm: no font manager (FNT_ calls are E_NOFUNC), so the copy, font(), as before 2.9. */
static unsigned s_fnt;
static char f_want[FNT_NAME_MAX + 8];
static int nofm;
static unsigned long cells;             /* the text surface's address in the aperture */
static unsigned long img;               /* the images' */

/* The text cursor: where, its shape (the BIOS's start and end lines, 0-7), shown or not; the stack console.c kept. */
static int cur_x, cur_y, cur_shape = 0x0607, cur_hidden = 1;
static int cursorpos[MAXSAVES], cursorshape[MAXSAVES], cursorhid[MAXSAVES];
static int cs;
/* The pointer: its place in pixels, shown or not (oo2input.c moves it), and busy or not (dfp_busy). */
static int ptr_x, ptr_y, ptr_shown, ptr_busy;
/* What the sprites show now, so a change is sent once, at the next pass (dfp_sync). -1: nothing sent yet, as after
 * each dfp_open, whose display's sprites are new (forget_sprites). */
static int shown_cx = -1, shown_cy = -1, shown_shape = -1, shown_chid = -1, shown_px = -1, shown_py = -1,
           shown_pon = -1, shown_busy = -1, shown_ccol = -1, shown_con = -1;
static unsigned long blink_at;          /* when the cursor last started a blink, shown (tm_ms) */

/* A byte of the surface mapped at `base`: by its address, so that a surface across a bank is reached (chapter 8). */
static unsigned char *at(unsigned long base, unsigned off)
{
    return (unsigned char *)(base + off);
}

static unsigned make(unsigned w, unsigned h, unsigned format, unsigned flags, unsigned *n)
{
    struct vid_surface s;

    s.width = w;
    s.height = h;
    s.format = format;
    s.flags = flags;
    return vid_alloc(&s, n);
}

/* The console's font as a font of the program's: its 256 characters drawn by VOP_TEXT (font 0, the console's) into a
 * 1-bit surface 2,048 pixels wide, a character every 8 (a row of 256 bytes, character c's row r at r * 256 + c), then
 * turned into a text layer's font (character c's row r at c * 16 + r). */
static unsigned font(void)
{
    static unsigned char cmd[15 + 128];
    unsigned glyphs, e, i, half;
    void *ap;
    unsigned long g, f;

    if ((e = make(2048, 16, VFMT_I1, VSF_CLEAR | VSF_MAPPABLE, &glyphs)) != 0)
        return e;
    for (half = 0; half < 2; half++) {
        memset(cmd, 0, sizeof cmd);
        cmd[0] = (unsigned char)glyphs;
        cmd[1] = (unsigned char)(glyphs >> 8);
        cmd[2] = 0;                     /* x: 0, then 1,024 */
        cmd[3] = (unsigned char)(half * 4);
        cmd[8] = 16;                    /* the font's height */
        cmd[10] = 1;                    /* foreground 1, background 0, opaque */
        cmd[14] = 128;
        for (i = 0; i < 128; i++)
            cmd[15 + i] = (unsigned char)(half * 128 + i);
        if ((e = vid_draw(VOP_TEXT, cmd, sizeof cmd)) != 0)
            return e;
    }
    if ((e = make(4096, 1, VFMT_I8, VSF_MAPPABLE, &s_font)) != 0)
        return e;
    if ((e = vid_map(glyphs, &ap)) != 0)
        return e;
    g = (unsigned long)ap;
    if ((e = vid_map(s_font, &ap)) != 0)
        return e;
    f = (unsigned long)ap;
    for (i = 0; i < 4096; i++)
        *at(f, i) = *at(g, (i & 15) * 256 + (i >> 4));
    vid_unmap(s_font);
    vid_free(glyphs);
    return 0;
}

/* (OODOS 2.9) "Family WxH" (or "Family", 8x16) opened: its number in *n. 0, or the error. */
static unsigned open_spec(const char *spec, unsigned *n)
{
    char fam[FNT_NAME_MAX + 1];
    const char *sp = strrchr(spec, ' ');
    unsigned w = 8, h = 16, len = 0;

    while (spec[len])                   /* (not strlen: the port's dfp_strlen, which HELP doesn't link) */
        len++;
    if (sp != NULL && sp[1] >= '1' && sp[1] <= '9') {
        w = h = 0;
        for (++sp; *sp >= '0' && *sp <= '9'; sp++)
            w = w * 10 + (unsigned)(*sp - '0');
        if (*sp == 'x' || *sp == 'X')
            for (++sp; *sp >= '0' && *sp <= '9'; sp++)
                h = h * 10 + (unsigned)(*sp - '0');
        if (*sp || !w || !h || w > 99 || h > 99)
            return E_BADARG;
        len = (unsigned)(strrchr(spec, ' ') - spec);
    }
    if (!len || len > FNT_NAME_MAX)
        return E_BADARG;
    memcpy(fam, spec, len);
    fam[len] = 0;
    if (w != 8)                         /* (a text layer's cells are 8 wide) */
        return E_BADARG;
    return fnt_open(fam, w, h, n);
}

/* (OODOS 2.9) The console's font opened by the program: its number in *n. 0, or the error (E_NOFUNC: no font
 * manager). The console's font found among FNT_HELD's by its number, and opened by its family and cell (or its path);
 * failing that, the built-in. */
static unsigned open_console(unsigned *n)
{
    static struct fnt_held fh;
    unsigned c, i, e;

    if ((e = fnt_console(0xFFFFu, &c)) != 0)
        return e;
    for (i = 0; i < FNT_MAX; i++) {
        fh.len = sizeof fh;
        fh.index = (uint16_t)i;
        if (fnt_held(&fh))
            break;
        if (fh.font == c) {
            if ((fh.flags & FHF_PATH ? fnt_open(fh.name, 0, 0, n) : fnt_open(fh.name, fh.width, fh.height, n)) == 0)
                return 0;
            break;
        }
    }
    return fnt_open("OO Term", 8, 16, n);
}

/* (OODOS 2.9) The font layer 0 is to show, open by the program, in *n: the one chosen (f_want), or if it can't be
 * had (a file gone or spoilt since it was chosen), the console's, the choice forgotten, with no word to the user. 0, or
 * the error (E_NOFUNC: no font manager). */
static unsigned want(unsigned *n)
{
    if (f_want[0]) {
        if (open_spec(f_want, n) == 0)
            return 0;
        f_want[0] = 0;
    }
    return open_console(n);
}

/* (OODOS 2.9) Font n shown on layer 0 (the display held), and the one shown before closed. */
static unsigned show_font(unsigned n)
{
    struct vid_layer l;
    unsigned e = 0;

    if (held) {
        memset(&l, 0, sizeof l);        /* (VID_LAYER checks every field, those it doesn't write too) */
        l.which = VLW_TILE;
        l.tile = n;
        e = vid_layer(&l);
    }
    if (e) {
        if (n != s_fnt)
            fnt_close(n);
        return e;
    }
    if (s_fnt && s_fnt != n)
        fnt_close(s_fnt);
    s_fnt = n;
    return 0;
}

/* (OODOS 2.9) The font the screen shows: spec "Family WxH" (or "Family", its 8x16), or NULL or "" for the console's
 * (as it is at each dfp_open: a FONT typed meanwhile at the prompt is followed). Shown at once if the display is held,
 * else at the next dfp_open. 0, or the error, and nothing changed: E_NOTFOUND (not installed), E_BADFONT, E_BADARG (not
 * 8 wide, or not a size), E_NOFUNC (no font manager: an OODOS before 2.9). */
unsigned dfp_font(const char *spec)
{
    unsigned e, n;

    if (nofm)
        return E_NOFUNC;
    if (spec != NULL && *spec) {
        if (memchr(spec, 0, sizeof f_want) == NULL)
            return E_BADARG;
        e = open_spec(spec, &n);
    } else
        e = open_console(&n);
    if (e == E_NOFUNC)
        nofm = 1;
    if (e || (e = show_font(n)) != 0)
        return e;
    strcpy(f_want, spec != NULL ? spec : "");
    return 0;
}

/* (OODOS 2.9) The font chosen by dfp_font: "Family WxH", or "" for the console's. */
const char *dfp_fontname(void)
{
    return f_want;
}

/* The pointer: an arrow 8 x 16, white with a black edge ('#' the edge, 'o' white). */
static const char arrow[16][9] = {
    "#.......", "##......", "#o#.....", "#oo#....", "#ooo#...", "#oooo#..", "#ooooo#.", "#oooooo#",
    "#oooo###", "#o#oo#..", "##.#oo#.", "#..#oo#.", "....#oo#", "....#oo#", ".....##.", "........",
};

/* The busy pointer: an hourglass 16 x 16, white with a black edge and black sand, as the arrow's colours. Its middle
 * is the pointer's place. */
static const char hourglass[16][17] = {
    "################",
    "#oooooooooooooo#",
    "################",
    ".#oooooooooooo#.",
    ".#oo########oo#.",
    "..#oo######oo#..",
    "...#oo####oo#...",
    "....#oo##oo#....",
    "....#oo##oo#....",
    "...#ooo##ooo#...",
    "..#oooo##oooo#..",
    ".#ooo######ooo#.",
    ".#o##########o#.",
    "################",
    "#oooooooooooooo#",
    "################",
};

static unsigned char pen(char c)
{
    return (unsigned char)(c == '#' ? PAL_OUTLINE : c == 'o' ? PAL_WHITE : 0);
}

/* The cursor's image: its shape (the BIOS's start and end lines, 0-7, two pixel rows each) in colour `c`. */
static void draw_cursor_image(unsigned c)
{
    unsigned r, x, top = ((cur_shape >> 8) & 7) * 2, bot = (cur_shape & 7) * 2 + 1;

    for (r = 0; r < 16; r++)
        for (x = 0; x < 8; x++)
            *at(img, IMG_CURSOR * 256 + r * 8 + x) = (unsigned char)(r >= top && r <= bot ? c : 0);
}

/* The sprites' images, drawn once, and the display's sprites shown from them at each open (the palette and the sprite
 * table being the open's). */
static unsigned images(void)
{
    unsigned e, r, x, fresh = s_img == 0;
    void *ap;
    struct vid_display d;
    static const uint16_t black = 0x000;

    if (fresh && (e = make(256, IMAGES, VFMT_I8, VSF_CLEAR | VSF_MAPPABLE, &s_img)) != 0)
        return e;
    if ((e = vid_map(s_img, &ap)) != 0)
        return e;
    img = (unsigned long)ap;
    if (fresh) {
        for (r = 0; r < 16; r++)
            for (x = 0; x < 8; x++)
                *at(img, IMG_POINTER * 256 + r * 8 + x) = pen(arrow[r][x]);
        for (r = 0; r < 16; r++)
            for (x = 0; x < 16; x++)
                *at(img, IMG_BUSY * 256 + r * 16 + x) = pen(hourglass[r][x]);
        draw_cursor_image(PAL_WHITE);
    }
    if ((e = vid_palset(PAL_OUTLINE, 1, &black)) != 0)
        return e;
    d.which = VDW_SPRITES | VDW_SPRIMG | VDW_BORDER;
    d.flags = VDF_SPRITES | VDF_FULL;
    d.border = 0;
    d.sprimg = s_img;
    return vid_display(&d);
}

/* Sprite n: image `image` at (x, y) in pixels, 8 x 16 (or 16 x 16, `wide`), in front of both layers, or off. */
static void sprite(unsigned n, unsigned image, int x, int y, int on, int wide)
{
    uint16_t e[4];

    e[0] = (uint16_t)(image | 0x8000u);         /* 8 bits a pixel */
    e[1] = (uint16_t)((unsigned)x | 0x8000u);   /* FULL: 1 x 1 pixels in 640 x 480 */
    e[2] = (uint16_t)y;
    e[3] = (uint16_t)((on ? 0x400Cu : 0x4000u) | (wide ? 0x1000u : 0)); /* depth 3 (front) or 0 (off); 8 (or 16)
                                                                           wide, 16 high */
    vid_sprites(n, 1, e);
}

/* Nothing sent to the sprites yet: the next dfp_sync sends the cursor (its image too) and the pointer as they are, its
 * blink starting shown. A display opened again (dfp_close, a child run, dfp_open) has new sprites, all off, and a new
 * image surface; what the last display's sprites showed says nothing of them. */
static void forget_sprites(void)
{
    shown_cx = shown_cy = shown_shape = shown_chid = shown_px = shown_py = -1;
    shown_pon = shown_busy = shown_ccol = shown_con = -1;
}

/* A failed open's surfaces freed (while the display is held), so that none half made is kept. */
static void free_surfaces(void)
{
    if (s_text)
        vid_free(s_text);
    if (s_font)
        vid_free(s_font);
    if (s_img)
        vid_free(s_img);
    s_text = s_font = s_img = 0;
}

/* The display taken, and shown from the program's surfaces: the font, the cells and the sprites' images, made at the
 * first open and kept from then on (VID_CLOSE keeps a program's surfaces, unmapped, for its next VID_OPEN; the
 * program's end frees them). So a program that gives the display up to run another (dfp_close, PROC_RUN, dfp_open)
 * comes back to its screen as it left it, at once: making the font again from the console's, the images, and setting
 * every cell blank before the program repainted them was some 300 ms of each return (OODOS 2.7). They hold some
 * 5.6 KB of the card's 8 MB, and 2 of its 32 surfaces, while the other program runs. (OODOS 2.9) The font is the font
 * manager's, open by the program (want): the console's as it is now, or the one chosen; no copy is made, but before
 * 2.9 (font(): some 167 ms of each program's first screen, 4 KB more and a third surface). */
int dfp_open(void)
{
    struct vid_layer l;
    void *ap;
    unsigned i, fresh = s_text == 0, f = 0, e;

    if (held)
        return 1;
    if (vid_open())
        return 0;
    held = 1;
    forget_sprites();
    if (!nofm) {
        if ((e = want(&f)) == E_NOFUNC)
            nofm = 1;
        else if (e) {
            dfp_close();
            return 0;
        }
    }
    if ((nofm && !s_font && font()) ||
        (fresh && make(ROWBYTES, DFP_ROWS, VFMT_I8, VSF_CLEAR | VSF_MAPPABLE, &s_text)) || vid_map(s_text, &ap) ||
        images()) {
        free_surfaces();
        dfp_close();
        return 0;
    }
    cells = (unsigned long)ap;
    if (fresh)
        for (i = 0; i < CELLBYTES; i += 2)
            dfp_putcell(i, 0x0720);
    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_TEXT80;
    l.map = s_text;
    l.tile = nofm ? s_font : f;
    l.hscroll = l.vscroll = l.palofs = 0;
    if (vid_layer(&l) || !dfp_input_open()) {
        free_surfaces();
        dfp_close();
        return 0;
    }
    if (!nofm) {                        /* (f open, and shown: the one before, if another, closed) */
        if (s_fnt && s_fnt != f)
            fnt_close(s_fnt);
        s_fnt = f;
    }
    return 1;
}

/* The display and the input given back; the surfaces kept, for the next dfp_open (the program's end frees them). */
void dfp_close(void)
{
    dfp_input_close();
    if (held) {
        vid_close();
        held = 0;
    }
}

/* What the sprites show brought up to date, once a pass (oo2input.c's dfp_poll): D-Flat moves the cursor and hides
 * and shows the pointer around every write, and only where they end up matters. */
void dfp_sync(void)
{
    int in, col, on;
    unsigned long now;

    if (!held)
        return;
    /* The cursor: in the foreground colour of the cell under it (black as the palette's black entry, 0 being clear),
     * its image redrawn when that colour or the shape changes; blinking, its depth switched every BLINK_MS, and shown
     * at once when it moves, changes or comes back. */
    in = cur_x >= 0 && cur_y >= 0 && cur_x < DFP_COLS && cur_y < DFP_ROWS;
    col = in ? (int)((dfp_getcell(vad(cur_x, cur_y)) >> 8) & 0x0F) : PAL_WHITE;
    if (col == 0)
        col = PAL_OUTLINE;
    now = tm_ms();
    if (cur_shape != shown_shape || col != shown_ccol) {
        draw_cursor_image((unsigned)col);
        if (cur_shape != shown_shape)
            blink_at = now;
        shown_shape = cur_shape;
        shown_ccol = col;
    }
    if (cur_x != shown_cx || cur_y != shown_cy || cur_hidden != shown_chid)
        blink_at = now;
    /* (now - blink_at) / BLINK_MS, even or odd: the 32-bit division only once the blink is past its second phase */
    on = now - blink_at < BLINK_MS ? 1 : now - blink_at < 2 * BLINK_MS ? 0 : ((now - blink_at) / BLINK_MS) % 2 == 0;
    on = on && !cur_hidden && in;
    if (cur_x != shown_cx || cur_y != shown_cy || on != shown_con) {
        sprite(1, IMG_CURSOR, cur_x * 8, cur_y * 16, on, 0);
        shown_cx = cur_x;
        shown_cy = cur_y;
        shown_con = on;
    }
    shown_chid = cur_hidden;
    if (ptr_x != shown_px || ptr_y != shown_py || ptr_shown != shown_pon || ptr_busy != shown_busy) {
        if (ptr_busy)
            sprite(0, IMG_BUSY, ptr_x > 7 ? ptr_x - 7 : 0, ptr_y > 7 ? ptr_y - 7 : 0, ptr_shown, 1);
        else
            sprite(0, IMG_POINTER, ptr_x, ptr_y, ptr_shown, 0);
        shown_px = ptr_x;
        shown_py = ptr_y;
        shown_pon = ptr_shown;
        shown_busy = ptr_busy;
    }
}

/* (hw/future/input-wait.md) The milliseconds until the cursor's blink next changes, as dfp_sync last showed it: for
 * oo2input.c's dfp_idle, which sleeps no longer. ~0 if it doesn't blink (hidden, off the screen, the display not held). */
unsigned long dfp_blink_ms(void)
{
    if (!held || cur_hidden || cur_x < 0 || cur_y < 0 || cur_x >= DFP_COLS || cur_y >= DFP_ROWS)
        return ~0UL;
    return BLINK_MS - (tm_ms() - blink_at) % BLINK_MS;
}

/* Busy or not: the pointer's image, shown at once. */
int dfp_busy(int on)
{
    int was = ptr_busy;

    ptr_busy = on != 0;
    dfp_sync();
    return was;
}

void dfp_pointer(int x, int y, int shown)
{
    ptr_x = x;
    ptr_y = y;
    ptr_shown = shown;
}

unsigned dfp_text_surface(void)
{
    return s_text;
}

void dfp_say(const char *s)
{
    con_puts(s);
}

/* ---- the cells ---- */

unsigned dfp_getcell(unsigned off)
{
    if (!held || off >= CELLBYTES)
        return 0x0720;
    return *at(cells, off) | (unsigned)*at(cells, off + 1) << 8;
}

void dfp_putcell(unsigned off, unsigned c)
{
    if (held && off < CELLBYTES) {
        *at(cells, off) = (unsigned char)c;
        *at(cells, off + 1) = (unsigned char)(c >> 8);
    }
}

/* A run of cells, as video.c's movedata: within one bank by memcpy, else a byte at a time. */
void dfp_toscreen(const void *bf, unsigned off, unsigned len)
{
    const unsigned char *b = bf;
    unsigned long a = cells + off;

    if (!held || off >= CELLBYTES)
        return;
    if (len > CELLBYTES - off)
        len = CELLBYTES - off;
    if ((a >> 16) == ((a + len - 1) >> 16))
        memcpy(at(cells, off), b, len);
    else
        while (len--)
            *at(cells, off++) = *b++;
}

void dfp_fromscreen(void *bf, unsigned off, unsigned len)
{
    unsigned char *b = bf;
    unsigned long a = cells + off;

    if (!held || off >= CELLBYTES)
        return;
    if (len > CELLBYTES - off)
        len = CELLBYTES - off;
    if ((a >> 16) == ((a + len - 1) >> 16))
        memcpy(b, at(cells, off), len);
    else
        while (len--)
            *b++ = *at(cells, off++);
}

/* As the video BIOS's scroll by a line: the rectangle's rows moved up (or down), the row left blank in `attr`. When
 * the surface is in one bank, as it nearly always is, each row is one memcpy and the blank row another (a cell at a
 * time, this was some 16 ms of an edit box's scroll by a line). */
void dfp_scroll(int lf, int tp, int rt, int bt, int up, int attr)
{
    static unsigned char row[ROWBYTES];
    unsigned w = (unsigned)(rt - lf + 1) * 2;
    int y, x;

    if (lf < 0 || tp < 0 || rt >= DFP_COLS || bt >= DFP_ROWS || lf > rt || tp > bt)
        return;
    if (!held)
        return;
    if ((cells >> 16) == ((cells + CELLBYTES - 1) >> 16)) {
        unsigned char *p;

        if (up)
            for (p = at(cells, vad(lf, tp)), y = tp; y < bt; y++, p += ROWBYTES)
                memcpy(p, p + ROWBYTES, w);
        else
            for (p = at(cells, vad(lf, bt)), y = bt; y > tp; y--, p -= ROWBYTES)
                memcpy(p, p - ROWBYTES, w);
        for (x = 0; x < (int)w; x += 2) {
            row[x] = ' ';
            row[x + 1] = (unsigned char)attr;
        }
        memcpy(at(cells, vad(lf, up ? bt : tp)), row, w);
        return;
    }
    if (up)
        for (y = tp; y < bt; y++) {
            dfp_fromscreen(row, vad(lf, y + 1), w);
            dfp_toscreen(row, vad(lf, y), w);
        }
    else
        for (y = bt; y > tp; y--) {
            dfp_fromscreen(row, vad(lf, y - 1), w);
            dfp_toscreen(row, vad(lf, y), w);
        }
    for (x = lf; x <= rt; x++)
        dfp_putcell(vad(x, up ? bt : tp), ' ' | (unsigned)attr << 8);
}

/* ---- console.c's calls: the cursor, the video mode, the screen ---- */

void clearscreen(void)
{
    unsigned i;

    cursor(0, 0);
    for (i = 0; i < CELLBYTES; i += 2)
        dfp_putcell(i, 0x0720);
}

void SwapCursorStack(void)
{
    if (cs > 1) {
        swap(cursorpos[cs - 2], cursorpos[cs - 1]);
        swap(cursorshape[cs - 2], cursorshape[cs - 1]);
        swap(cursorhid[cs - 2], cursorhid[cs - 1]);
    }
}

void videomode(void)
{
    video_mode = 3;
    video_page = 0;
}

void cursor(int x, int y)
{
    cur_x = x;
    cur_y = y;
}

void curr_cursor(int *x, int *y)
{
    *x = cur_x;
    *y = cur_y;
}

void savecursor(void)
{
    if (cs < MAXSAVES) {
        cursorpos[cs] = (cur_y << 8) | cur_x;
        cursorshape[cs] = cur_shape;
        cursorhid[cs] = cur_hidden;
        cs++;
    }
}

void restorecursor(void)
{
    if (cs) {
        --cs;
        cur_x = cursorpos[cs] & 0xff;
        cur_y = cursorpos[cs] >> 8;
        cur_shape = cursorshape[cs];
        cur_hidden = cursorhid[cs];
    }
}

void normalcursor(void)
{
    set_cursor_type(0x0607);
}

void hidecursor(void)
{
    cur_hidden = 1;
}

void unhidecursor(void)
{
    cur_hidden = 0;
}

void set_cursor_type(unsigned t)
{
    cur_shape = (int)(t & 0x0707);
    if (t & (HIDECURSOR << 8))
        cur_hidden = 1;
}

/* No EGA or VGA line modes: the console is 30 rows, and stays so. */
BOOL isEGA(void)
{
    return FALSE;
}

BOOL isVGA(void)
{
    return FALSE;
}

void Set25(void)
{
}

void Set43(void)
{
}

void Set50(void)
{
}
