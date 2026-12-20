/* oo2input.c: D-Flat on the OO-2 (hw/future/dflat.md), the keyboard, the mouse and the timers. What D-Flat's
 * console.c did by the PC's keyboard BIOS (int 16h) and mouse.c by the mouse driver (int 33h), and message.c's timer
 * interrupt, done by OODOS 2.x's input group ($12) and timing group ($13) (the Programmer's Guide, chapter 7):
 *
 * - The program owns the input device, keys and mouse, with INO_TAKE: what is typed is its alone while it runs.
 * - A key event (its USB usage, the modifiers, the character the card made) becomes the code the PC's BIOS would have
 *   given D-Flat: the character, or 0x1000 with the key's PC scan code (set 1, its bit 7 set) for a key that makes
 *   none (keys.h's F1, ALT_X, CTRL_FWD and the rest). The modifiers become the BIOS's shift flags.
 * - The mouse is absolute (the owner, 2026-12-10): the card keeps the pointer's place in the screen's pixels, whether
 *   a USB mouse moves it or the host (the Mac app, the web page) sets it, and each event gives it. It is given to
 *   D-Flat in cells (2.12: the terminal's, dfp_cellw x dfp_cellh pixels), held within the travel D-Flat sets; the
 *   pointer is the terminal's (oo2screen.c, CON_POINTER). D-Flat's own moves of the pointer (set_mouseposition, resetmouse) last until the next event: a
 *   program can't set the card's place. Opened again (after a child), the pointer keeps its place, travel and count.
 * - Each mouse event carries the buttons as they were (the card keeps their state, not presses), and the events are
 *   taken in order, a pass stopping at each change, so a press and release read together reach D-Flat both, in turn.
 *   WAITMOUSE asks the card's buttons now (IN_STATUS), since the port's note of them waits for the next pass.
 * - D-Flat's timers count the PC's ticks, 18.2 a second: they are counted down here from TM_MS's milliseconds.
 * - Idle, it sleeps in IN_WAIT (OODOS 2.7, the input group's interface 4) until an event, D-Flat's next timer or the
 *   cursor's next blink (the port's change: hw/future/input-wait.md).
 * - (OODOS 2.14, oodos issue 159) On a remote terminal (COM1's: oo2screen.c's dfp_remote) there is no input device:
 *   the keys and the mouse are the bytes the terminal sends, read by CON_IN and made into the same events by oo2vt.c,
 *   so D-Flat gets the same codes for them. The mouse's place is a cell, given to D-Flat as the middle of an 8 x 16
 *   one. Idle, it sleeps by TM_SLEEP a few milliseconds at a time, as the shell waits for COM1's keys. Ctrl+L asks the
 *   terminal its size again and sends the whole screen (dfp_reask).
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
#include "oo2vt.h"

extern int dfp_remote;                  /* (oo2screen.c) the terminal is remote: its bytes are the keys */
void dfp_reask(void);
static struct vt vt;
#define REMOTE_MS 10                    /* (2.14) idle on a remote terminal: asleep this long at most a time */


/* ---- the keys ---- */

#define KEYQ 32
static int keyq[KEYQ];
static unsigned kq_in, kq_out;
static unsigned mods;                   /* USB's: bit 0 left Ctrl, 1 left Shift, 2 left Alt, 4-6 the right ones */

/* USB HID usages */
#define U_A      0x04
#define U_Z      0x1D
#define U_1      0x1E
#define U_0      0x27
#define U_ENTER  0x28
#define U_ESC    0x29
#define U_BS     0x2A
#define U_TAB    0x2B
#define U_MINUS  0x2D
#define U_EQUAL  0x2E
#define U_F1     0x3A
#define U_F10    0x43
#define U_INS    0x49
#define U_UP     0x52
#define U_KPENT  0x58
#define U_KP1    0x59
#define U_KPDOT  0x63

#define M_CTRL   0x11
#define M_SHIFT  0x22
#define M_ALT    0x44

/* A key that makes no character, as getkey() gave it: 0x1000 and the PC scan code with bit 7 set. */
#define EXT(sc)  (OFFSET | (((sc) | 0x80) & 0xff))

/* The PC's scan codes of the letters a-z. */
static const unsigned char letter_sc[26] = {
    0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
    0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
};

/* The editing keys, USB's $49-$52 (Insert, Home, Page Up, Delete, End, Page Down, Right, Left, Down, Up): their scan
 * codes, and with Ctrl held (0: the plain one). */
static const unsigned char nav_sc[10] = { 0x52, 0x47, 0x49, 0x53, 0x4F, 0x51, 0x4D, 0x4B, 0x50, 0x48 };
static const unsigned char nav_ctrl[10] = { 0, 0x77, 0x84, 0x93, 0x75, 0x76, 0x74, 0x73, 0x91, 0x8D }; /* (Ins, Del and
                                                                                        Dn with Ctrl: nav()) */
/* The keypad's 1-9, 0 and . without Num Lock: which editing key each is (an index into nav_sc, or 10 for none). */
static const unsigned char kp_nav[11] = { 4, 8, 5, 7, 10, 6, 1, 9, 2, 0, 3 };

static int nav(unsigned i)
{
    if (i > 9)
        return 0;
    if (i == 0 && (mods & M_CTRL))
        return CTRL_INS;
    /* Ctrl+Del and Ctrl+Dn: codes of their own (keys.h), not the BIOS's, which D-Flat's rule made Alt+R and Alt+W */
    if (i == 3 && (mods & M_CTRL))
        return CTRL_DEL;
    if (i == 8 && (mods & M_CTRL))
        return CTRL_DN;
    if ((mods & M_CTRL) && nav_ctrl[i])
        return EXT(nav_ctrl[i]);
    return EXT(nav_sc[i]);
}

/* A key pressed (or repeating) as D-Flat's code, or 0 for none. */
static int keycode(const struct in_event *e)
{
    unsigned u = e->code;
    int c = (e->flags & IEF_CHAR) ? e->ch : -1;

    if (u >= U_F1 && u <= U_F10) {
        unsigned n = u - U_F1;
        if (mods & M_ALT)
            return EXT(0x68 + n);
        if (mods & M_CTRL)
            return EXT(0x5E + n);
        if (mods & M_SHIFT)
            return EXT(0x54 + n);
        return EXT(0x3B + n);
    }
    if (mods & M_ALT) {
        if (u >= U_A && u <= U_Z)
            return EXT(letter_sc[u - U_A]);
        if (u >= U_1 && u <= U_0)
            return EXT(0x78 + (u - U_1));
        if (u == U_MINUS)
            return ALT_HYPHEN;
        if (u == U_EQUAL)
            return EXT(0x83);
        if (u == U_BS)
            return (mods & M_SHIFT) ? SHIFT_ALT_BS : ALT_BS;
        if (u == U_INS + 3)             /* Delete */
            return ALT_DEL;
        /* Alt with the arrows: codes of their own (keys.h; compare.c's Next and Previous difference), and with Shift
           too, Left and Right (its Copy to the left and to the right) */
        if (u == U_UP)
            return ALT_UP;
        if (u == U_UP - 1)
            return ALT_DN;
        if (u == U_UP - 2)
            return (mods & M_SHIFT) ? ALT_SHIFT_LEFT : ALT_LEFT;
        if (u == U_UP - 3)
            return (mods & M_SHIFT) ? ALT_SHIFT_RIGHT : ALT_RIGHT;
    }
    if (u >= U_INS && u <= U_UP)
        return nav(u - U_INS);
    if (u >= U_KP1 && u <= U_KPDOT && c < 0)
        return nav(kp_nav[u - U_KP1]);
    switch (u) {
    case U_ENTER:
    case U_KPENT:
        return '\r';
    case U_ESC:
        return ESC;
    case U_BS:
        return RUBOUT;
    case U_TAB:
        return (mods & M_SHIFT) ? SHIFT_HT : '\t';
    }
    if ((mods & M_CTRL) && u >= U_A && u <= U_Z)
        return (int)(u - U_A + 1);
    return c > 0 ? c : 0;
}

static void putkey(int c)
{
    if (c && kq_in - kq_out < KEYQ)
        keyq[kq_in++ % KEYQ] = c;
}

BOOL keyhit(void)
{
    return kq_in != kq_out;
}

int getkey(void)
{
    while (!keyhit()) {
        dfp_poll();
        dfp_idle();
    }
    return keyq[kq_out++ % KEYQ];
}

/* The BIOS's shift flags from USB's modifiers. */
int getshift(void)
{
    int sk = 0;

    if (mods & 0x20)
        sk |= RIGHTSHIFT;
    if (mods & 0x02)
        sk |= LEFTSHIFT;
    if (mods & M_CTRL)
        sk |= CTRLKEY;
    if (mods & M_ALT)
        sk |= ALTKEY;
    return sk;
}

void beep(void)
{
    con_putc(BELL);
}

/* ---- the mouse ---- */

static int opened;                      /* the input device is the program's */
static int reopened;                    /* it was before: the pointer's place, travel and count are D-Flat's still */
static int mx, my;                      /* the pointer, in pixels: the card's, or D-Flat's until the next event */
static int tlf, trt = 80 * 8 - 1, ttp, tbt = 30 * 16 - 1;  /* its travel, in pixels */
static unsigned buttons, releases;
static int hidden = 1;                  /* the driver's count: shown when 0, hidden below */

static void clampmouse(void)
{
    if (mx < tlf)
        mx = tlf;
    if (mx > trt)
        mx = trt;
    if (my < ttp)
        my = ttp;
    if (my > tbt)
        my = tbt;
    dfp_pointer(mx, my, opened && hidden == 0);
}

void resetmouse(void)
{
    hidden = 1;
    mx = DFP_COLS * dfp_cellw / 2;
    my = DFP_ROWS * dfp_cellh / 2;
    tlf = ttp = 0;
    trt = DFP_COLS * dfp_cellw - 1;
    tbt = DFP_ROWS * dfp_cellh - 1;
    clampmouse();
}

BOOL mouse_installed(void)
{
    return opened;
}

int mousebuttons(void)
{
    return (int)(buttons & 3);
}

void get_mouseposition(int *x, int *y)
{
    *x = mx / dfp_cellw;
    *y = my / dfp_cellh;
}

void set_mouseposition(int x, int y)
{
    mx = x * dfp_cellw;
    my = y * dfp_cellh;
    clampmouse();
}

/* (oodos issue 126) Shown and hidden: the place is held within the travel already, so only told on. (video.c hides and
 * shows the pointer round each cell it writes, as the PC's mouse driver needed.) */
void show_mousecursor(void)
{
    if (hidden < 0)
        hidden++;
    if (hidden > 0)
        hidden = 0;
    dfp_pointer(mx, my, opened && hidden == 0);
}

void hide_mousecursor(void)
{
    --hidden;
    dfp_pointer(mx, my, opened && hidden == 0);
}

int button_releases(void)
{
    int n = (int)releases;

    releases = 0;
    return n;
}

void set_mousetravel(int minx, int maxx, int miny, int maxy)
{
    tlf = minx * dfp_cellw;
    trt = maxx * dfp_cellw + dfp_cellw - 1;
    ttp = miny * dfp_cellh;
    tbt = maxy * dfp_cellh + dfp_cellh - 1;
    clampmouse();
}

/* ---- the events ---- */

/* (oodos#147) The port's own queue of the input device's events, read from OODOS's at every pass, as many as there are
 * and room for, and passed to D-Flat from here. OODOS's queue holds 64 events (IN_QUEUE), and D-Flat comes for more
 * only between one event's work and the next: a key typed at the top of a long file takes EDIT some 70 ms, and keys
 * typed faster than that (four events a shifted letter) once filled OODOS's queue and were lost. Now OODOS's holds only
 * what comes during one key's work, and the rest wait here. ev_at (taken) and ev_n (put) count up; EVQ is a power of
 * 2. */
#define EVQ 128
static struct in_event evq[EVQ];
static unsigned ev_at, ev_n;

/* (2.14) A remote terminal's bytes read into the port's queue as events (oo2vt.c), as many as there are and room for;
 * Ctrl+L, the terminal asked again (dfp_reask). A mouse report's cell made pixels, the cell's middle. */
static void ev_remote(void)
{
    struct in_event e[2];
    unsigned long now = tm_ms();
    int k, i, c;

    while (EVQ - (ev_n - ev_at) >= 2) {
        if (!con_status()) {
            k = vt_time(&vt, e, now);
            c = -1;
        } else {
            c = con_getc();
            if (c == CTRL_L && vt.n == 0) {
                dfp_reask();
                continue;
            }
            k = vt_byte(&vt, c, e, now);
        }
        for (i = 0; i < k; i++) {
            e[i].time = now;
            if (e[i].kind == IEK_MOUSE) {
                e[i].x = (int16_t)(e[i].x * dfp_cellw + dfp_cellw / 2);
                e[i].y = (int16_t)(e[i].y * dfp_cellh + dfp_cellh / 2);
            }
            evq[ev_n++ % EVQ] = e[i];
        }
        if (c < 0)
            break;
    }
}

/* OODOS's events read into the port's queue, as many as it has room for. */
static void ev_fill(void)
{
    unsigned done, at, room;

    if (dfp_remote) {
        ev_remote();
        return;
    }

    while ((room = EVQ - (ev_n - ev_at)) != 0) {
        at = ev_n % EVQ;
        if (room > EVQ - at)
            room = EVQ - at;                /* (up to the ring's end; the rest by the next read) */
        if (in_read(&evq[at], room, 0, &done) || done == 0)
            break;
        ev_n += done;
        if (done < room)
            break;
    }
}

/* The mouse's bounds the screen's pixels, the terminal's cells' (in_config). */
static void mouse_bounds(void)
{
    struct in_config c;

    if (dfp_remote)
        return;
    c.which = ICW_MOUSE;
    c.repeat = c.layout = c.leds = 0;
    c.mouse = 1;                        /* absolute: the place is the card's, in the screen's pixels */
    c.maxx = (uint16_t)(DFP_COLS * dfp_cellw - 1);
    c.maxy = (uint16_t)(DFP_ROWS * dfp_cellh - 1);
    c.caps = c.reserved = 0;
    c.len = sizeof c;
    in_config(&c);
}

/* (2.12, oo2screen.c's resize) The terminal's size or cell changed: the mouse's bounds and travel the whole screen's
 * (D-Flat sets its own again at its new layout: message.c). */
void dfp_input_size(void)
{
    if (!opened)
        return;
    mouse_bounds();
    tlf = ttp = 0;
    trt = DFP_COLS * dfp_cellw - 1;
    tbt = DFP_ROWS * dfp_cellh - 1;
    clampmouse();
}

/* The input device taken (oo2screen.c's dfp_open calls this). */
int dfp_input_open(void)
{
    if (opened)
        return 1;
    if (dfp_remote)
        vt_init(&vt);                   /* (2.14) the terminal's bytes, no device */
    else if (in_open(INK_KEY | INK_MOUSE, INO_TAKE))
        return 0;
    opened = 1;
    mouse_bounds();
    kq_in = kq_out = 0;
    ev_at = ev_n = 0;
    buttons = releases = 0;
    /* The first open: the pointer at the screen's middle, hidden. Opened again (after a child), D-Flat's own state of
     * it stands: where it was, shown or hidden as D-Flat last said, until the card's next event. */
    if (reopened)
        clampmouse();
    else
        resetmouse();
    reopened = 1;
    return 1;
}

void dfp_input_close(void)
{
    if (opened) {
        if (!dfp_remote)
            in_close();
        opened = 0;
    }
}

/* The input device's events taken in, in order, up to and including the first that changes the mouse's buttons or
 * the modifiers: D-Flat looks at the buttons and the shift flags once a pass, so each change is seen in its own. The
 * rest wait for the next pass, in the port's queue (OODOS's emptied into it first). */
void dfp_poll(void)
{
    if (opened) {
        ev_fill();
        for (;;) {
            const struct in_event *e;

            if (ev_at == ev_n) {
                ev_fill();
                if (ev_at == ev_n)
                    break;
            }
            e = &evq[ev_at % EVQ];
            /* Keys still queued go to D-Flat before a change of the modifiers is taken: D-Flat reads the modifiers
             * (getshift) with each key, so a key typed before Alt went down must not be read with Alt down. */
            if (e->kind == IEK_KEY && e->mods != mods && kq_in != kq_out)
                break;
            /* (oodos#147) nor a key past the room in the keys' queue: it waits for the next pass */
            if (e->kind == IEK_KEY && kq_in - kq_out >= KEYQ)
                break;
            ev_at++;
            if (e->kind == IEK_KEY) {
                unsigned was = mods;
                mods = e->mods;
                /* A key held: its repeats come at the keyboard's rate, and one that comes while D-Flat hasn't yet
                 * taken the key before is dropped, so a key that takes longer than the repeat to act on doesn't go
                 * on acting after it is let go (the PC's BIOS buffer was emptied after each such key, for the same
                 * end: message.c's clearBIOSbuffer) */
                if (!(e->flags & IEF_UP) && !((e->flags & IEF_REPEAT) && kq_in != kq_out))
                    putkey(keycode(e));
                if (mods != was)
                    break;
            } else if (e->kind == IEK_MOUSE) {
                unsigned b = e->code & 3;
                mx = e->x;
                my = e->y;
                clampmouse();
                if (b != buttons) {
                    releases += (buttons & ~b) != 0;
                    buttons = b;
                    break;
                }
            }
        }
    }
    dfp_sizecheck();
    dfp_sync();
}

/* WAITMOUSE (system.h's waitformouse): until the mouse's buttons are up. D-Flat asked the mouse driver for the buttons
 * as they are (int 33h); the port's note of them is brought up to date only by a pass (dfp_poll), which doesn't run
 * meanwhile, so the card's are asked by IN_STATUS. The release stays queued, and comes to D-Flat at the next pass, as
 * the driver's count of releases gave it. */
void dfp_waitmouse(void)
{
    struct in_status s;

    while (opened) {
        if (dfp_remote) {               /* (2.14) the buttons as the terminal's reports left them */
            ev_fill();
            if (!(vt.buttons & 3))
                break;
        } else {
            s.len = sizeof s;
            if (in_status(&s) || !(s.mbuttons & 3))
                break;
        }
        dfp_idle();
    }
}

/* ---- the timers ---- */

static unsigned long last_ms;
static unsigned long spare_ms;

int dfp_ticks(void)
{
    unsigned long now = tm_ms();
    int n = 0;

    if (last_ms == 0)
        last_ms = now;
    spare_ms += now - last_ms;
    last_ms = now;
    while (spare_ms >= 55) {            /* the PC's tick: 1,000 / 18.2 ms */
        spare_ms -= 55;
        if (n < 100)
            n++;
    }
    return n;
}

/* Nothing to do (hw/future/input-wait.md): asleep in IN_WAIT until an event comes, D-Flat's soonest timer runs out
 * (its ticks counted on from where dfp_ticks left off), the cursor's blink changes, or IDLE_MS pass. The CPU only
 * yielded, as before 2.7, while the port still holds something for D-Flat (events read and not yet passed, keys
 * queued), with the device not open, or on an OODOS without IN_WAIT.
 *
 * What D-Flat has moved since the pass began (the cursor, the pointer) is shown first (dfp_sync): message.c comes
 * here straight after handling a pass's events, a key typed among them, and the cursor's move would otherwise wait
 * for the next event or blink to be shown. Its blink is timed from there too. */
#define IDLE_MS 1000
static int no_wait;                     /* IN_WAIT gave E_NOFUNC: an OODOS before the input group's interface 4 */

void dfp_idle(void)
{
    unsigned long ms = IDLE_MS, t, past;
    int ticks;

    dfp_sync();
    if (!opened || no_wait || ev_at != ev_n || kq_in != kq_out || (dfp_remote && con_status())) {
        proc_yield();
        return;
    }
    ticks = dfp_timer_ticks();
    if (ticks >= 0) {
        t = (unsigned long)ticks * 55;
        past = spare_ms + (last_ms ? tm_ms() - last_ms : 0);
        t = t > past ? t - past : 0;
        if (t < ms)
            ms = t;
    }
    t = dfp_blink_ms();
    if (t < ms)
        ms = t;
    if (dfp_remote) {                   /* (2.14) no device to wait on: a short sleep, the keys looked at again */
        t = vt_wait(&vt, tm_ms());
        if (t < ms)
            ms = t;
        if (ms == 0)
            proc_yield();
        else
            tm_sleep(ms < REMOTE_MS ? (unsigned)ms : REMOTE_MS);
    } else if (ms == 0)
        proc_yield();
    else if (in_wait((unsigned)ms, 0) == E_NOFUNC) {
        no_wait = 1;
        proc_yield();
    }
}

/* WAITKEYBOARD as a help definition's box uses it (helpbox.c's DisplayDefinition): until a key is typed or a mouse
 * button pressed, asleep meanwhile. On the PC it waited for the key that opened the box to be let go, the
 * box shown while it was held; the port has no key port to watch, so the box stays until the next key or click
 * instead. Keys typed before it showed are dropped (as clearBIOSbuffer did); the key that closes it is taken, and a
 * click's button waited up for, so that what closes the box does nothing else. A button held when it showed (the
 * click that opened it) is let go first, without closing it.
 *
 * Asleep in IN_WAIT as dfp_idle is, but for the cursor's blink alone: D-Flat's timers aren't counted down meanwhile
 * (message.c does that, a pass at a time), so dfp_idle, which wakes for the soonest of them, would find it due at
 * once and only yield, the CPU never given up. */
static void wait_input(void)
{
    unsigned long ms = dfp_blink_ms();

    if (ms > IDLE_MS)
        ms = IDLE_MS;
    dfp_sync();
    if (!opened || no_wait || ev_at != ev_n)
        proc_yield();
    else if (dfp_remote) {
        if (!con_status())
            tm_sleep(REMOTE_MS);
    } else if (in_wait((unsigned)ms, 0) == E_NOFUNC) {
        no_wait = 1;
        proc_yield();
    }
}

void dfp_waitinput(void)
{
    unsigned held = buttons & 3;

    kq_out = kq_in;
    while (opened) {
        dfp_poll();
        if (kq_in != kq_out) {
            kq_out = kq_in;
            break;
        }
        if ((buttons & 3) & ~held) {
            while (opened && (buttons & 3)) {
                dfp_poll();
                if (buttons & 3)
                    wait_input();
            }
            kq_out = kq_in;
            break;
        }
        held = buttons & 3;
        wait_input();
    }
}

/* ---- console.c's last: Alt+ keys back to their letters ---- */

static int altconvert[] = {
    ALT_A,ALT_B,ALT_C,ALT_D,ALT_E,ALT_F,ALT_G,ALT_H,
    ALT_I,ALT_J,ALT_K,ALT_L,ALT_M,ALT_N,ALT_O,ALT_P,
    ALT_Q,ALT_R,ALT_S,ALT_T,ALT_U,ALT_V,ALT_W,ALT_X,
    ALT_Y,ALT_Z,ALT_0,ALT_1,ALT_2,ALT_3,ALT_4,ALT_5,
    ALT_6,ALT_7,ALT_8,ALT_9
};

int AltConvert(int c)
{
    int i, a = 0;

    for (i = 0; i < 36; i++)
        if (c == altconvert[i])
            break;
    if (i < 26)
        a = 'a' + i;
    else if (i < 36)
        a = '0' + i - 26;
    return a;
}
