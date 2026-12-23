/* dbgt.c: (OODOS 2.14, oodos issue 169) DBGT.816 WHAT [...], the debug channel's (group $06), test_oo2_debug's. Each
 * says on its console "dbgt: id=N" (its process ID) first, then what it found, and last "dbgt: done":
 *   levels       a line at each level, "lvl 1" to "lvl 5", one DBG_WRITE each: "dbgt: r=A B C D E", each's A
 *   mix N        N pairs: "out I" to the console (CON_WRITE), "dbg I" to the debug channel, at info
 *   flood N      N lines at trace, "f I", one after the other with no wait; then (oodos#222) waits on its go byte
 *                (below), the test writing it once the lines before have all gone out, and "flood end" at error:
 *                "dbgt: dropped=K end=A", K the calls that returned DBG_DROPPED
 *   one TEXT [go]  (with go, oodos#222) waits on its go byte first; then TEXT at info: "dbgt: r=A"
 *   vid          the display taken (VID_OPEN), "held" at info, the display given back: "dbgt: vid=E r=A"
 *   colour       "pink" in its own colour (ESC [ 35 m) and " plain" at info, "tab<TAB>here" at warning
 *   cells        a cell written to its terminal (CON_CELLS: a full-screen program's), then colour's two lines:
 *                "dbgt: cells=E", the call's result
 *   multi        "m1", "m2" and "m3" in one DBG_WRITE, their LFs (and a CR) between them
 *   long         a line of 200 characters, '0' to '9' over and over, at info
 *   printf       dbg_printf: "pf 42 x" at debug, and dbg_level: "dbgt: level=L"
 *   bad          DBG_WRITE at levels 0 and 6: "dbgt: bad=E F", the calls' errors (os_call's)
 *   sio          COM2 opened (SIO_OPEN): "dbgt: sio=E", and closed again if it opened
 *   fill PATH    PATH made and written 512 bytes at a time until a write fails: "dbgt: fill=E"
 * Its own lines go to the console whole, each in one CON_WRITE (out()). (oodos#222) Its waits on its go byte say where
 * it is, "dbgt: at go=XXXXXX" (in hex), and sleep (TM_SLEEP 10 at a time) until the test has written 1 there.
 */
#include "os.h"

static char line[256];
static char buf[512];
static char said[128];
static unsigned saidn;
volatile unsigned char go;

/* The console's lines gathered and written whole, at their LF: a debug line comes between COM1's lines, never inside
 * one (a line written in pieces could have one put between its pieces, each on a line of its own). */
static void out(const char *s)
{
    for (; *s; s++) {
        said[saidn++] = *s;
        if (*s == '\n' || saidn == sizeof said - 1) {
            said[saidn] = 0;
            con_puts(said);
            saidn = 0;
        }
    }
}

static char *dec(char *b, unsigned n)
{
    char d[6];
    unsigned i = 0;

    do {
        d[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        *b++ = d[--i];
    *b = 0;
    return b;
}

static void say(const char *s, unsigned n)
{
    char b[8];

    out(s);
    dec(b, n);
    out(b);
}

static char *word(char **p)
{
    char *w;

    while (**p == ' ')
        (*p)++;
    w = *p;
    while (**p && **p != ' ')
        (*p)++;
    if (**p)
        *(*p)++ = 0;
    return w;
}

static unsigned num(const char *w)
{
    unsigned n = 0;

    while (*w >= '0' && *w <= '9')
        n = n * 10u + (unsigned)(*w++ - '0');
    return n;
}

static int is(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* (oodos#222) Where go is said, then asleep until the test has written 1 there. */
static void wait_go(void)
{
    unsigned long at = (unsigned long)&go;
    char b[7];
    int i;

    for (i = 0; i < 6; i++)
        b[i] = "0123456789ABCDEF"[(unsigned)(at >> (20 - 4 * i)) & 15u];
    b[6] = 0;
    out("dbgt: at go=");
    out(b);
    out("\r\n");
    while (go != 1)
        tm_sleep(10);
}

/* "PREFIX" then n, into line. */
static void numbered(const char *prefix, unsigned n)
{
    char *b = line;

    while (*prefix)
        *b++ = *prefix++;
    dec(b, n);
}

int main(void)
{
    char *a = line + 128, *w;
    const char *args = proc_args();
    unsigned i, n, id, parent, r, e, h, k;
    struct os_regs rr;

    for (i = 0; args[i] && i < 127; i++)
        a[i] = args[i];
    a[i] = 0;
    w = word(&a);
    proc_self(&id, &parent);
    say("dbgt: id=", id);
    out("\r\n");
    if (is(w, "levels")) {
        out("dbgt: r=");
        for (i = 1; i <= 5; i++) {
            numbered("lvl ", i);
            say(i > 1 ? " " : "", dbg_write(i, line));
        }
        out("\r\n");
    } else if (is(w, "mix")) {
        n = num(word(&a));
        for (i = 0; i < n; i++) {
            numbered("out ", i);
            out(line);
            out("\r\n");
            numbered("dbg ", i);
            dbg_write(DBG_INFO, line);
        }
    } else if (is(w, "flood")) {
        n = num(word(&a));
        k = 0;
        for (i = 0; i < n; i++) {
            numbered("f ", i);
            if (dbg_write(DBG_TRACE, line) == DBG_DROPPED)
                k++;
        }
        wait_go();
        r = dbg_write(DBG_ERROR, "flood end");
        say("dbgt: dropped=", k);
        say(" end=", r);
        out("\r\n");
    } else if (is(w, "one")) {
        char *t = word(&a);

        if (is(word(&a), "go"))
            wait_go();
        say("dbgt: r=", dbg_write(DBG_INFO, t));
        out("\r\n");
    } else if (is(w, "vid")) {
        e = vid_open();
        r = dbg_write(DBG_INFO, "held");
        if (!e)
            vid_close();
        say("dbgt: vid=", e);
        say(" r=", r);
        out("\r\n");
    } else if (is(w, "colour")) {
        dbg_write(DBG_INFO, "\x1b[35mpink\x1b[0m plain");
        dbg_write(DBG_WARN, "tab\there");
    } else if (is(w, "cells")) {
        static const unsigned char cell[2] = { 'X', 0x07 };
        struct con_cells cb;

        cb.len = sizeof cb;
        cb.col = 0;
        cb.row = 0;
        cb.w = 1;
        cb.h = 1;
        cb.cells = cell;
        cb.pitch = 0;
        say("dbgt: cells=", con_cells(&cb));
        out("\r\n");
        dbg_write(DBG_INFO, "\x1b[35mpink\x1b[0m plain");
        dbg_write(DBG_WARN, "tab\there");
    } else if (is(w, "multi")) {
        say("dbgt: r=", dbg_write(DBG_INFO, "m1\nm2\r\nm3"));
        out("\r\n");
    } else if (is(w, "long")) {
        for (i = 0; i < 200; i++)
            buf[i] = (char)('0' + i % 10u);
        buf[200] = 0;
        dbg_write(DBG_INFO, buf);
    } else if (is(w, "printf")) {
        dbg_printf(DBG_DEBUG, "pf %u %s", 42u, "x");
        say("dbgt: level=", dbg_level());
        out("\r\n");
    } else if (is(w, "bad")) {
        say("dbgt: bad=", os_call(DBG_WRITE, (unsigned)(unsigned long)"x", 0x0000u, &rr));
        say(" ", os_call(DBG_WRITE, (unsigned)(unsigned long)"x", 0x0600u, &rr));
        out("\r\n");
    } else if (is(w, "sio")) {
        e = sio_open(SIO_COM2);
        if (!e)
            sio_close(SIO_COM2);
        say("dbgt: sio=", e);
        out("\r\n");
    } else if (is(w, "fill")) {
        e = fs_open(word(&a), FSO_WRITE | FSO_CREATE | FSO_TRUNC, &h);
        if (!e) {
            for (i = 0; i < sizeof buf; i++)
                buf[i] = (char)i;
            while ((e = fs_write(h, buf, sizeof buf, &n)) == 0 && n == sizeof buf)
                ;
            if (!e)
                e = E_NOSPACE;
            fs_close(h);
        }
        say("dbgt: fill=", e);
        out("\r\n");
    }
    out("dbgt: done\r\n");
    return 0;
}
