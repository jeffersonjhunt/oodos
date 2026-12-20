/* oo2vt.c: (OODOS 2.14, oodos issue 159; the design: the oocs wiki's "oodos-com1-fullscreen", question 4) a remote
 * terminal's keys and mouse, as the bytes it sends (COM1's, by CON_IN), made into the input group's events, as the
 * USB card's would be: a key as its USB usage, the modifiers (USB's bits) and its character, so that oo2input.c turns
 * it into the same code for D-Flat whichever keyboard it came from. What a terminal sends:
 *
 * - the cursor keys ESC [ A-D and ESC O A-D; Home and End ESC [ H, ESC [ F, ESC O H, ESC O F, ESC [ 1 ~, 4 ~, 7 ~,
 *   8 ~; Insert, Delete, Page Up and Page Down ESC [ 2 ~, 3 ~, 5 ~, 6 ~; F1-F4 ESC O P-S and ESC [ 11-14 ~; F5-F12
 *   ESC [ 15 ~, 17-21 ~, 23 ~, 24 ~; Shift+Tab ESC [ Z;
 * - any of those with a modifier, xterm's ; m (m = 1 + Shift 1 + Alt 2 + Ctrl 4): ESC [ 1 ; 5 C is Ctrl+Right;
 * - ESC then a key (a terminal's Meta sends Escape): Alt with that key; ESC alone, with nothing after it in
 *   VT_ESC_MS: Esc;
 * - the mouse, xterm's SGR reports (modes 1002 and 1006): ESC [ < b ; x ; y M for a press or a move with a button
 *   held, m for a release; b's low 2 bits the button (0 left, 1 middle, 2 right), 32 a move, 64 the wheel (dropped);
 * - a control byte as Ctrl with its letter (but CR Enter, Tab, Backspace and DEL Backspace), a printable one as
 *   itself.
 *
 * Nothing here is COM1's own: Telnet's terminal (oodos issue 98) takes the same bytes.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT).
 */
#include "oo2vt.h"

#include <string.h>

/* USB HID usages and modifier bits */
#define U_A      0x04
#define U_1      0x1E
#define U_0      0x27
#define U_ENTER  0x28
#define U_ESC    0x29
#define U_BS     0x2A
#define U_TAB    0x2B
#define U_SPACE  0x2C
#define U_MINUS  0x2D
#define U_EQUAL  0x2E
#define U_F1     0x3A
#define U_F11    0x44
#define U_INS    0x49
#define U_HOME   0x4A
#define U_PGUP   0x4B
#define U_DEL    0x4C
#define U_END    0x4D
#define U_PGDN   0x4E
#define U_RIGHT  0x4F
#define U_LEFT   0x50
#define U_DOWN   0x51
#define U_UP     0x52
#define M_CTRL   0x01
#define M_SHIFT  0x02
#define M_ALT    0x04

void vt_init(struct vt *v)
{
    memset(v, 0, sizeof *v);
}

static int key(struct in_event *e, unsigned usage, unsigned mods, int ch)
{
    memset(e, 0, sizeof *e);
    e->kind = IEK_KEY;
    e->code = (uint16_t)usage;
    e->mods = (uint8_t)mods;
    if (ch > 0) {
        e->flags = IEF_CHAR;
        e->ch = (uint8_t)ch;
    }
    return 1;
}

/* A byte that isn't part of a sequence, with `mods` (Alt, after an ESC). */
static int plain(int c, unsigned mods, struct in_event *e)
{
    if (c == 0x0D)
        return key(e, U_ENTER, mods, '\r');
    if (c == 0x09)
        return key(e, U_TAB, mods, '\t');
    if (c == 0x08 || c == 0x7F)
        return key(e, U_BS, mods, 0x08);
    if (c >= 1 && c <= 26)
        return key(e, U_A + (unsigned)c - 1, mods | M_CTRL, 0);
    if (c < 0x20)
        return 0;
    if (c >= 'a' && c <= 'z')
        return key(e, U_A + (unsigned)(c - 'a'), mods, c);
    if (c >= 'A' && c <= 'Z')
        return key(e, U_A + (unsigned)(c - 'A'), mods | M_SHIFT, c);
    if (c >= '1' && c <= '9')
        return key(e, U_1 + (unsigned)(c - '1'), mods, c);
    if (c == '0')
        return key(e, U_0, mods, c);
    if (c == '-')
        return key(e, U_MINUS, mods, c);
    if (c == '=')
        return key(e, U_EQUAL, mods, c);
    if (c == ' ')
        return key(e, U_SPACE, mods, c);
    return key(e, 0, mods, c);
}

/* xterm's modifier parameter as USB's bits. */
static unsigned modof(unsigned m)
{
    unsigned r = 0;

    if (m < 2)
        return 0;
    m--;
    if (m & 1)
        r |= M_SHIFT;
    if (m & 2)
        r |= M_ALT;
    if (m & 4)
        r |= M_CTRL;
    return r;
}

/* ESC [ p ~ 's key, 0 if none. */
static unsigned tilde(unsigned p)
{
    static const unsigned char f[] = { 11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 23, 24 };
    unsigned i;

    switch (p) {
    case 1: case 7: return U_HOME;
    case 2: return U_INS;
    case 3: return U_DEL;
    case 4: case 8: return U_END;
    case 5: return U_PGUP;
    case 6: return U_PGDN;
    }
    for (i = 0; i < sizeof f; i++)
        if (f[i] == p)
            return i < 10 ? U_F1 + i : U_F11 + i - 10;
    return 0;
}

/* A final byte's key (A-D, H, F, P-S), 0 if none. */
static unsigned letter(int c)
{
    switch (c) {
    case 'A': return U_UP;
    case 'B': return U_DOWN;
    case 'C': return U_RIGHT;
    case 'D': return U_LEFT;
    case 'H': return U_HOME;
    case 'F': return U_END;
    case 'P': case 'Q': case 'R': case 'S': return U_F1 + (unsigned)(c - 'P');
    }
    return 0;
}

/* The sequence in v->b (ESC [ ... final, whole) made an event. */
static int csi(struct vt *v, struct in_event *e)
{
    unsigned p[4] = { 0, 0, 0, 0 }, np = 0, i = 2, u, bit;
    int mouse = 0, c = v->b[v->n - 1];

    if (v->b[2] == '<') {
        mouse = 1;
        i = 3;
    }
    for (; i < v->n - 1; i++) {
        if (v->b[i] == ';') {
            if (++np >= 4)
                return 0;
        } else if (v->b[i] >= '0' && v->b[i] <= '9')
            p[np] = p[np] * 10 + (unsigned)(v->b[i] - '0');
        else
            return 0;
    }
    np++;
    if (mouse) {
        if (np != 3 || (c != 'M' && c != 'm') || (p[0] & 64) || !p[1] || !p[2])
            return 0;
        bit = (p[0] & 3) == 0 ? 1 : (p[0] & 3) == 2 ? 2 : (p[0] & 3) == 1 ? 4 : 0;
        if (c == 'm')
            v->buttons &= ~bit;
        else if (!(p[0] & 32))
            v->buttons |= bit;
        memset(e, 0, sizeof *e);
        e->kind = IEK_MOUSE;
        e->code = (uint16_t)v->buttons;
        e->x = (int16_t)(p[1] - 1);
        e->y = (int16_t)(p[2] - 1);
        return 1;
    }
    if (c == '~')
        return (u = tilde(p[0])) != 0 ? key(e, u, modof(p[1]), 0) : 0;
    if (c == 'Z')
        return key(e, U_TAB, M_SHIFT, 0);
    return (u = letter(c)) != 0 ? key(e, u, modof(p[1]), 0) : 0;
}

int vt_byte(struct vt *v, int c, struct in_event *e, unsigned long now)
{
    unsigned u;
    int k;

    c &= 0xFF;
    if (v->n != 0 && now - v->esc_at >= VT_ESC_MS) {   /* (a lone Esc, or a sequence cut short, not yet seen to) */
        k = vt_time(v, e, now);
        return k + vt_byte(v, c, e + k, now);
    }
    if (v->n == 0) {
        if (c != 0x1B)
            return plain(c, 0, e);
        v->b[0] = 0x1B;
        v->n = 1;
        v->esc_at = now;
        return 0;
    }
    if (v->n == 1) {
        if (c == '[' || c == 'O') {
            v->b[v->n++] = (unsigned char)c;
            return 0;
        }
        if (c == 0x1B) {                /* Esc, then another sequence's ESC */
            v->esc_at = now;
            return key(e, U_ESC, 0, 0x1B);
        }
        v->n = 0;
        return plain(c, M_ALT, e);      /* Alt with the key */
    }
    if (c < 0x20 || v->n >= sizeof v->b) {      /* not a sequence's byte: the sequence dropped, the byte taken */
        v->n = 0;
        return c == 0x1B ? vt_byte(v, c, e, now) : plain(c, 0, e);
    }
    v->b[v->n++] = (unsigned char)c;
    if (v->b[1] == 'O') {               /* SS3: one final byte */
        v->n = 0;
        return (u = letter(c)) != 0 ? key(e, u, 0, 0) : 0;
    }
    if (c >= 0x40 && c <= 0x7E) {
        k = csi(v, e);
        v->n = 0;
        return k;
    }
    return 0;
}

int vt_time(struct vt *v, struct in_event *e, unsigned long now)
{
    if (v->n == 0 || now - v->esc_at < VT_ESC_MS)
        return 0;
    if (v->n == 1) {
        v->n = 0;
        return key(e, U_ESC, 0, 0x1B);
    }
    v->n = 0;                           /* cut short: dropped */
    return 0;
}

unsigned long vt_wait(const struct vt *v, unsigned long now)
{
    if (v->n == 0)
        return ~0UL;
    return now - v->esc_at >= VT_ESC_MS ? 0 : VT_ESC_MS - (now - v->esc_at);
}
