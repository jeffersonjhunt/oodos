/* oo2screen.c: D-Flat on the OO-2 (hw/future/dflat.md), the screen. What D-Flat's console.c did by the PC's video
 * BIOS and video.c by the PC's text memory, done (OODOS 2.12, oodos issue 94; the plan: the oocs wiki's
 * "oodos-terminals", T3) on the program's terminal, terminal 0, through OODOS 2.x's console group (the Programmer's
 * Guide, chapter 3, group $01), not by taking the display:
 *
 * - The program's screen is the terminal's second screen (ESC [ ? 1049 h), so the lines at the prompt are there as
 *   they were when it ends (ESC [ ? 1049 l). Its size is the terminal's (CON_SIZE), read at the start and again when
 *   the terminal reports a change (CON_MODE's CNM_SIZE): SCREENWIDTH and SCREENHEIGHT are dfp_cols and dfp_rows,
 *   and a change is told to D-Flat (dfp_newsize) for a new layout. A screen under 80 x 30 isn't taken.
 * - D-Flat's cells (a character, then an attribute, as the PC's text memory has them) are a copy in the program's
 *   memory, which D-Flat reads and writes; what it changes is sent to the terminal once a pass (dfp_sync), by
 *   CON_CELLS: each run of rows with changes, one rectangle (a typed character: its line and the status line, two).
 * - The text cursor is the terminal's, set by escape codes once a pass: its shape (ESC [ n SP q: insert a block,
 *   overtype an underline, which the terminal draws as a sprite in the colour of the text under it), its place, and
 *   shown or hidden (ESC [ ? 25 h and l), which blinks it: shown and hidden every BLINK_MS, shown at once when it
 *   moves or changes (the terminal has no clock to blink by). The mouse's pointer is the terminal's too
 *   (CON_POINTER): an arrow, or an hourglass while the program is busy (dfp_busy, watch.c).
 * - The font is the terminal's: one the program chose (dfp_font, Options Display's Font list) is made the terminal's
 *   (CON_FONT) while the program has the screen, the console's given back when it gives the screen up.
 * - dfp_close gives everything back, and the end of the program does too, however it ends (the terminal's reset at
 *   the end of its foreground program), but for a font it chose, which stays if it ends without dfp_close.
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
void dfp_input_size(void);

unsigned video_mode = 3;                /* (console.c's) colour text, 80 columns */
unsigned video_page;

/* SCREENWIDTH and SCREENHEIGHT (system.h), and a cell's pixels: the terminal's, from CON_SIZE. */
int dfp_cols = DFP_MINCOLS, dfp_rows = DFP_MINROWS, dfp_cellw = 8, dfp_cellh = 16;

static int held;                        /* the terminal's second screen is the program's */
static unsigned char *cells;            /* D-Flat's cells: dfp_cols x dfp_rows, 2 bytes each, a block of pages */
static unsigned char rx0[DFP_MAXROWS], rx1[DFP_MAXROWS]; /* each row's cells changed and not yet sent: rx0-rx1 */
static int dirty;                       /* some are (rx0 > rx1: none in that row) */
static int newsize;                     /* the size changed, and D-Flat not yet told (dfp_newsize) */
static unsigned was_mode;               /* CON_MODE's bits before dfp_open */

/* The font: the one chosen by dfp_font ("Family WxH", or "" for the console's), open by the program while it is the
 * terminal's (s_fnt), and the console's own, open by the program to give it back (c_fnt); 0: none open. */
static char f_want[FNT_NAME_MAX + 8];
static unsigned s_fnt, c_fnt;

/* The text cursor: where, its shape (the BIOS's start and end lines: 0x0106 a block, insert; 0x0607 an underline,
 * overtype), shown or not; the stack console.c kept. */
static int cur_x, cur_y, cur_shape = 0x0607, cur_hidden = 1;
static int cursorpos[MAXSAVES], cursorshape[MAXSAVES], cursorhid[MAXSAVES];
static int cs;
/* The pointer: its place in pixels, shown or not (oo2input.c moves it), and busy or not (dfp_busy). */
static int ptr_x, ptr_y, ptr_shown, ptr_busy;
/* What the terminal was last told, so a change is sent once, at the next pass (dfp_sync). -1: nothing told yet, as
 * after each dfp_open. */
static int shown_cx = -1, shown_cy = -1, shown_chid = -1, shown_px = -1, shown_py = -1, shown_pshape = -1;
static int shown_shape = -1, shown_con = -1;
#define BLINK_MS    270                 /* the text cursor shown, then not, for this long each */
static unsigned long blink_at;          /* when the cursor last started a blink, shown (tm_ms) */

/* ---- the size ---- */

/* Row y's columns x0 to x1 changed. */
static void mark_row(unsigned y, unsigned x0, unsigned x1)
{
    if (rx0[y] > rx1[y]) {
        rx0[y] = (unsigned char)x0;
        rx1[y] = (unsigned char)x1;
    } else {
        if (x0 < rx0[y])
            rx0[y] = (unsigned char)x0;
        if (x1 > rx1[y])
            rx1[y] = (unsigned char)x1;
    }
    dirty = 1;
}

/* The cells changed: from byte offset `off`, `len` bytes (a run across rows: each row's part). */
static void mark(unsigned off, unsigned len)
{
    unsigned pitch = (unsigned)dfp_cols * 2, end = off + len - 1, y, y0 = off / pitch, y1 = end / pitch;

    if (y0 == y1) {
        mark_row(y0, (off - y0 * pitch) >> 1, (end - y1 * pitch) >> 1);
        return;
    }
    mark_row(y0, (off - y0 * pitch) >> 1, (unsigned)dfp_cols - 1);
    for (y = y0 + 1; y < y1; y++)
        mark_row(y, 0, (unsigned)dfp_cols - 1);
    mark_row(y1, 0, (end - y1 * pitch) >> 1);
}

static void mark_all(void)
{
    unsigned y;

    for (y = 0; y < (unsigned)dfp_rows; y++) {
        rx0[y] = 0;
        rx1[y] = (unsigned char)(dfp_cols - 1);
    }
    dirty = 1;
}

/* Nothing changed: each row's span empty. */
static void clean(void)
{
    unsigned y;

    for (y = 0; y < DFP_MAXROWS; y++) {
        rx0[y] = 1;
        rx1[y] = 0;
    }
    dirty = 0;
}

/* The terminal's size read (CON_SIZE): a new size gets new cells, the old ones' top left kept, the rest blank; D-Flat
 * is told at its next pass (dfp_newsize), unless these are the first. 1, or 0 if there is no screen or no memory for
 * the cells (they stay as they were). */
static int resize(void)
{
    struct con_size z;
    unsigned c, r, x, y, n, o;
    unsigned char *p;
    void *a;

    if (con_size(&z) || !z.cellw)
        return 0;
    dfp_cellw = z.cellw;
    dfp_cellh = z.cellh;
    c = z.cols < DFP_MINCOLS ? DFP_MINCOLS : z.cols > DFP_MAXCOLS ? DFP_MAXCOLS : z.cols;    /* (smaller: the */
    r = z.rows < DFP_MINROWS ? DFP_MINROWS : z.rows > DFP_MAXROWS ? DFP_MAXROWS : z.rows;    /*  rest cut off) */
    if (cells != NULL && c == (unsigned)dfp_cols && r == (unsigned)dfp_rows)
        return 1;
    if (mem_alloc((c * r * 2 + MEM_PAGE - 1) / MEM_PAGE, 0, 0, &a))
        return 0;
    p = a;
    for (y = 0, n = 0; y < r; y++)
        for (x = 0; x < c; x++, n += 2)
            if (cells != NULL && x < (unsigned)dfp_cols && y < (unsigned)dfp_rows) {
                o = (y * (unsigned)dfp_cols + x) * 2;
                p[n] = cells[o];
                p[n + 1] = cells[o + 1];
            } else {
                p[n] = ' ';
                p[n + 1] = 0x07;
            }
    if (cells != NULL) {
        mem_free(cells);
        newsize = 1;
    }
    cells = p;
    dfp_cols = (int)c;
    dfp_rows = (int)r;
    dfp_input_size();
    mark_all();
    return 1;
}

/* 1 if the size changed since the last call (D-Flat lays its windows out again: message.c; HELP its screen). */
int dfp_newsize(void)
{
    int n = newsize;

    newsize = 0;
    return n;
}

/* (oo2input.c's dfp_poll, once a pass) The terminal's report of a new size (CNM_SIZE: ESC [ 8 ; rows ; cols t in the
 * console's input) taken, with anything else there (COM1's keys, which D-Flat doesn't read), and the size read again. */
void dfp_sizecheck(void)
{
    unsigned n = 0;

    if (!held || !con_status())
        return;
    while (n++ < 64 && con_status())
        con_getc();
    resize();
}

/* ---- the font ---- */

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
    return fnt_open(fam, w, h, n);
}

/* The terminal's font opened by the program, so that it can be given back (CON_FONT takes a font the caller has
 * open): its number in *n. Found among FNT_HELD's by its number, and opened by its family and cell (or its path);
 * failing that, the built-in. 0, or the error. */
static unsigned open_console(unsigned *n)
{
    static struct fnt_held fh;
    unsigned c, i, e;

    if ((e = con_font(0xFFFFu, &c)) != 0)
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

/* The console's font given back to the terminal, if the program made another its, and the fonts it opened for it
 * closed. */
static void give_font(void)
{
    if (c_fnt) {
        con_font(c_fnt, 0);
        fnt_close(c_fnt);
        c_fnt = 0;
    }
    if (s_fnt) {
        fnt_close(s_fnt);
        s_fnt = 0;
    }
}

/* 1 if the terminal is smaller than 80 x 30 (a font's cell too big for it). */
static int too_small(void)
{
    struct con_size z;

    return con_size(&z) || z.cols < DFP_MINCOLS || z.rows < DFP_MINROWS;
}

/* The font chosen (f_want) made the terminal's, the program holding the screen: the console's opened first, to give
 * back. "" gives the console's back. The size read again. 0, or the error, the font as it was. */
static unsigned take_font(void)
{
    unsigned e, n;

    if (!f_want[0]) {
        give_font();
        resize();
        return 0;
    }
    if ((e = open_spec(f_want, &n)) != 0)
        return e;
    if (!c_fnt && (e = open_console(&c_fnt)) != 0) {
        c_fnt = 0;
        fnt_close(n);
        return e;
    }
    if ((e = con_font(n, 0)) != 0) {
        fnt_close(n);
        return e;
    }
    if (too_small()) {                  /* (a cell too big for 80 x 30: the font before it again) */
        con_font(s_fnt ? s_fnt : c_fnt, 0);
        fnt_close(n);
        return E_BADARG;
    }
    if (s_fnt)
        fnt_close(s_fnt);
    s_fnt = n;
    resize();
    return 0;
}

/* (OODOS 2.9) The font the screen shows: spec "Family WxH" (or "Family", its 8x16), or NULL or "" for the console's.
 * (2.12) Any cell the terminal shows: the terminal's font while the program has the screen, so its size follows.
 * Shown at once if the program has the screen, else from its next dfp_open. 0, or the error, and nothing changed:
 * E_NOTFOUND (not installed), E_BADFONT, E_BADARG (not a size, or a cell the terminal can't show, or one that leaves
 * it smaller than 80 x 30), E_NOMEM. */
unsigned dfp_font(const char *spec)
{
    static char was[sizeof f_want];
    unsigned e, n;

    if (spec == NULL)
        spec = "";
    if (memchr(spec, 0, sizeof f_want) == NULL)
        return E_BADARG;
    if (!held) {
        if (*spec) {
            if ((e = open_spec(spec, &n)) != 0)
                return e;
            fnt_close(n);
        }
        strcpy(f_want, spec);
        return 0;
    }
    strcpy(was, f_want);
    strcpy(f_want, spec);
    if ((e = take_font()) != 0)
        strcpy(f_want, was);
    return e;
}

/* (OODOS 2.9) The font chosen by dfp_font: "Family WxH", or "" for the console's. */
const char *dfp_fontname(void)
{
    return f_want;
}

/* ---- the screen taken and given back ---- */

/* The terminal's second screen taken, D-Flat's cells shown on it (kept from the last dfp_open, so a program that gives
 * the screen up to run another comes back to it as it left it), the chosen font made the terminal's, the size read,
 * and the input device taken. 1, or 0: no screen (no video card, an OODOS before 2.12), one smaller than 80 x 30
 * (said), no memory for the cells, or the input device another's. */
int dfp_open(void)
{
    struct con_size z;

    if (held)
        return 1;
    if (con_size(&z) || !z.cellw)
        return 0;
    if (z.cols < DFP_MINCOLS || z.rows < DFP_MINROWS) {
        con_puts("The screen is smaller than 80 x 30: it needs that at least.\r\n");
        return 0;
    }
    if (con_mode(0xFFFFu, &was_mode))
        was_mode = 0;
    con_mode(was_mode | CNM_SIZE, 0);
    con_puts("\x1b[?1049h\x1b[?25l");
    held = 1;
    shown_cx = shown_cy = shown_chid = shown_px = shown_py = shown_pshape = shown_shape = shown_con = -1;
    if (f_want[0] && take_font() != 0)
        f_want[0] = 0;                  /* (a file gone or spoilt since it was chosen: the console's, no word said) */
    if (!resize()) {
        dfp_close();
        return 0;
    }
    mark_all();
    if (!dfp_input_open()) {
        dfp_close();
        return 0;
    }
    dfp_sync();
    return 1;
}

/* The input device, the pointer, the font and the first screen given back; the cells kept, for the next dfp_open
 * (the program's end frees them). */
void dfp_close(void)
{
    dfp_input_close();
    if (held) {
        con_pointer(0, 0, CPS_NONE);
        give_font();
        con_puts("\x1b[0 q\x1b[?25h\x1b[?1049l");
        con_mode(was_mode, 0);
        held = 0;
        resize();
    }
}

/* ---- once a pass ---- */

/* n in decimal at d: the next byte. */
static char *dec(char *d, unsigned n)
{
    char t[6];
    int i = 0;

    do {
        t[i++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    while (i)
        *d++ = t[--i];
    return d;
}

/* What D-Flat has changed sent to the terminal, once a pass (oo2input.c's dfp_poll and dfp_idle): the cells, then
 * the cursor (to its place and shown, or hidden), then the pointer. */
void dfp_sync(void)
{
    static struct con_cells b;
    char e[32], *d;
    int hid, on, shape;
    unsigned long now;
    unsigned y, y0, x0, x1;

    if (!held)
        return;
    if (dirty) {
        b.len = sizeof b;
        b.pitch = (uint16_t)(dfp_cols * 2);
        for (y = 0; y < (unsigned)dfp_rows;) {
            if (rx0[y] > rx1[y]) {
                y++;
                continue;
            }
            y0 = y;
            x0 = rx0[y];
            x1 = rx1[y];
            for (y++; y < (unsigned)dfp_rows && rx0[y] <= rx1[y]; y++) {
                if (rx0[y] < x0)
                    x0 = rx0[y];
                if (rx1[y] > x1)
                    x1 = rx1[y];
            }
            b.col = (uint16_t)x0;
            b.row = (uint16_t)y0;
            b.w = (uint16_t)(x1 - x0 + 1);
            b.h = (uint16_t)(y - y0);
            b.cells = cells + (y0 * (unsigned)dfp_cols + x0) * 2;
            con_cells(&b);
        }
        clean();
    }
    /* The cursor: its shape, then its place, then shown or not; blinking, shown and hidden every BLINK_MS, and shown at
     * once when it moves, changes or comes back. */
    hid = cur_hidden || cur_x < 0 || cur_y < 0 || cur_x >= dfp_cols || cur_y >= dfp_rows;
    now = tm_ms();
    if (hid != shown_chid || cur_x != shown_cx || cur_y != shown_cy || cur_shape != shown_shape)
        blink_at = now;
    /* (now - blink_at) / BLINK_MS, even or odd: the 32-bit division only once the blink is past its second phase */
    on = now - blink_at < BLINK_MS ? 1 : now - blink_at < 2 * BLINK_MS ? 0 : ((now - blink_at) / BLINK_MS) % 2 == 0;
    on = on && !hid;
    d = e;
    if (cur_shape != shown_shape) {
        memcpy(d, cur_shape == 0x0106 ? "\x1b[2 q" : "\x1b[4 q", 5);
        d += 5;
        shown_shape = cur_shape;
    }
    if (!hid && (cur_x != shown_cx || cur_y != shown_cy)) {
        *d++ = 0x1b;
        *d++ = '[';
        d = dec(d, (unsigned)cur_y + 1);
        *d++ = ';';
        d = dec(d, (unsigned)cur_x + 1);
        *d++ = 'H';
        shown_cx = cur_x;
        shown_cy = cur_y;
    }
    if (on != shown_con) {
        memcpy(d, on ? "\x1b[?25h" : "\x1b[?25l", 6);
        d += 6;
        shown_con = on;
    }
    shown_chid = hid;
    if (d != e) {
        *d = 0;
        con_puts(e);
    }
    shape = !ptr_shown ? CPS_NONE : ptr_busy ? CPS_BUSY : CPS_ARROW;
    if (shape != shown_pshape || (shape && (ptr_x != shown_px || ptr_y != shown_py))) {
        con_pointer((unsigned)ptr_x, (unsigned)ptr_y, (unsigned)shape);
        shown_pshape = shape;
        shown_px = ptr_x;
        shown_py = ptr_y;
    }
}

/* (hw/future/input-wait.md) The milliseconds until the cursor's blink next changes, as dfp_sync last showed it: for
 * oo2input.c's dfp_idle, which sleeps no longer. ~0 if it doesn't blink (hidden, off the screen, the screen not held). */
unsigned long dfp_blink_ms(void)
{
    if (!held || shown_chid)
        return ~0UL;
    return BLINK_MS - (tm_ms() - blink_at) % BLINK_MS;
}

/* Busy or not: the pointer's shape, shown at once. */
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

/* (Before 2.12 the program's text surface, which a test read.) The terminal's surface isn't the program's: 0. */
unsigned dfp_text_surface(void)
{
    return 0;
}

/* A line for COM1 alone (a test's, which watches for it): sent inside ESC _ and ESC \ (an application program
 * command), which the screen reads and drops, as a terminal does, while COM1 gets every byte. A line said in pieces
 * (a word, a number, the rest) is gathered and sent whole, at its LF (or when it fills the room). */
void dfp_say(const char *s)
{
    static char line[128];
    static unsigned n;

    for (; *s; s++) {
        if (n == 0) {
            line[0] = 0x1b;
            line[1] = '_';
            n = 2;
        }
        line[n++] = *s;
        if (*s == '\n' || n >= sizeof line - 3) {
            line[n++] = 0x1b;
            line[n++] = '\\';
            line[n] = 0;
            con_puts(line);
            n = 0;
        }
    }
}

/* ---- the cells ---- */

unsigned dfp_getcell(unsigned off)
{
    if (cells == NULL || off >= (unsigned)dfp_cols * dfp_rows * 2)
        return 0x0720;
    return cells[off] | (unsigned)cells[off + 1] << 8;
}

void dfp_putcell(unsigned off, unsigned c)
{
    if (cells != NULL && off < (unsigned)dfp_cols * dfp_rows * 2) {
        cells[off] = (unsigned char)c;
        cells[off + 1] = (unsigned char)(c >> 8);
        mark(off, 2);
    }
}

/* A run of cells, as video.c's movedata. */
void dfp_toscreen(const void *bf, unsigned off, unsigned len)
{
    unsigned all = (unsigned)dfp_cols * dfp_rows * 2;

    if (cells == NULL || off >= all || !len)
        return;
    if (len > all - off)
        len = all - off;
    memcpy(cells + off, bf, len);
    mark(off, len);
}

void dfp_fromscreen(void *bf, unsigned off, unsigned len)
{
    unsigned all = (unsigned)dfp_cols * dfp_rows * 2;

    if (cells == NULL || off >= all)
        return;
    if (len > all - off)
        len = all - off;
    memcpy(bf, cells + off, len);
}

/* As the video BIOS's scroll by a line: the rectangle's rows moved up (or down), the row left blank in `attr`. */
void dfp_scroll(int lf, int tp, int rt, int bt, int up, int attr)
{
    unsigned w = (unsigned)(rt - lf + 1) * 2, pitch = (unsigned)dfp_cols * 2;
    unsigned char *p;
    int y, x;

    if (cells == NULL || lf < 0 || tp < 0 || rt >= dfp_cols || bt >= dfp_rows || lf > rt || tp > bt)
        return;
    if (up)
        for (p = cells + vad(lf, tp), y = tp; y < bt; y++, p += pitch)
            memcpy(p, p + pitch, w);
    else
        for (p = cells + vad(lf, bt), y = bt; y > tp; y--, p -= pitch)
            memcpy(p, p - pitch, w);
    p = cells + vad(lf, up ? bt : tp);
    for (x = 0; x < (int)w; x += 2) {
        p[x] = ' ';
        p[x + 1] = (unsigned char)attr;
    }
    for (y = tp; y <= bt; y++)
        mark_row((unsigned)y, (unsigned)lf, (unsigned)rt);
}

/* ---- console.c's calls: the cursor, the video mode, the screen ---- */

void clearscreen(void)
{
    unsigned i, all = (unsigned)dfp_cols * dfp_rows * 2;

    cursor(0, 0);
    if (cells == NULL)
        return;
    for (i = 0; i < all; i += 2) {
        cells[i] = ' ';
        cells[i + 1] = 0x07;
    }
    mark_all();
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

/* No EGA or VGA line modes: the screen's rows are the terminal's. */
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
