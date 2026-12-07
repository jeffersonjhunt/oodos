/* copyt.c: (P5, hw/future/sched.md's tests) COPYT.816: files read, copied and checked, timed, for test_oo2_io, which
 * starts several beside each other on one volume (LAUNCH.816's start). The pattern is fstest.c's (oofs's golden.c):
 * byte p of a file of seed s is (7p + 13s + p / 256) mod 256. Its command line is one of:
 *
 *   copy SRC DST             SRC copied to DST (made, or cut to 0), 4 KB a call: "copyt: copy N bytes T ms"
 *   check PATH SEED          PATH read and checked against seed SEED's pattern: "copyt: check N bytes T ms", or
 *                            "copyt: bad at OFFSET"
 *   read PATH R              PATH read R times, 4 KB a call, each pass said ("copyt: pass K"): "copyt: read N bytes
 *                            T ms"
 *   stress N SEED            the file stress (sched.md, "The kernel-lock stress" with files): for 5 s of TM_MS, in
 *                            an order SEED chooses, on its own file IO:/STRESSN.TMP: a write of 1-512 bytes of
 *                            seed N's pattern at their own offsets, anywhere up to the file's end (so it has no
 *                            hole), a read of 1-2,048 bytes within it checked against the pattern (twice as often
 *                            as a write: liboofs's writes cost the CPU far more than its reads), the file closed and
 *                            opened again, a seek to its end (its length the one kept), TM_SLEEP of 0-3 ms,
 *                            PROC_YIELD and a line on the console; then the file closed and deleted. "copyt stress
 *                            N: ok, C calls", or "copyt stress N: bad K"
 *
 * Each ends with exit code 0, or the failing call's error (or K) and a line saying what failed ("copyt: failed WHAT
 * E"). No printf: vbcc's
 * library is kept out (its numbers by hand). */
#include "os.h"

#define CHUNK 4096u
#define RUN_MS 5000ul
#define SPAN 65536ul

static uint8_t buf[CHUNK];
static char ob[80];
static unsigned on;
static unsigned long rnd;

static void adds(const char *s)
{
    while (*s && on < sizeof ob - 3)
        ob[on++] = *s++;
}

static void addn(unsigned long n)
{
    char b[11];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i && on < sizeof ob - 3)
        ob[on++] = b[--i];
}

/* The line put together in ob, written by one CON_WRITE (nothing beside it breaks into it). */
static void eol(void)
{
    ob[on++] = '\r';
    ob[on++] = '\n';
    ob[on] = 0;
    con_puts(ob);
    on = 0;
}

static unsigned fail(const char *what, unsigned e)
{
    adds("copyt: failed ");
    adds(what);
    adds(" ");
    addn(e);
    eol();
    return e ? e : 99u;
}

static unsigned char pat(unsigned long p, unsigned s)
{
    return (unsigned char)(7ul * p + 13ul * s + (p >> 8));
}

/* n bytes of seed s's pattern from offset p into buf (put), or compared with buf (put 0): the index of the first that
 * differs, or n. Byte by byte from one 32-bit sum, so the check costs the CPU little beside the reads. */
static unsigned run(unsigned long p, unsigned n, unsigned s, int put)
{
    unsigned i;
    unsigned char v = pat(p, s), lo = (unsigned char)p;

    for (i = 0; i < n; i++) {
        if (put)
            buf[i] = v;
        else if (buf[i] != v)
            return i;
        v = (unsigned char)(v + 7u);
        if (++lo == 0)
            v++;
    }
    return n;
}

static unsigned long num(const char **p)
{
    unsigned long n = 0;

    while (**p == ' ')
        (*p)++;
    while (**p >= '0' && **p <= '9')
        n = n * 10ul + (unsigned long)(*(*p)++ - '0');
    return n;
}

/* The next word of the command line, 0-ended in place. */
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

static void timed(const char *what, unsigned long n, unsigned long t)
{
    adds("copyt: ");
    adds(what);
    adds(" ");
    addn(n);
    adds(" bytes ");
    addn(t);
    adds(" ms");
    eol();
}

static unsigned copy(const char *src, const char *dst)
{
    unsigned a, b, e, got, put;
    unsigned long n = 0, t = tm_ms();

    if ((e = fs_open(src, FSO_READ, &a)) != 0)
        return fail("open", e);
    if ((e = fs_open(dst, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &b)) != 0)
        return fail("create", e);
    for (;;) {
        if ((e = fs_read(a, buf, CHUNK, &got)) != 0)
            return fail("read", e);
        if (!got)
            break;
        if ((e = fs_write(b, buf, got, &put)) != 0 || put != got)
            return fail("write", e);
        n += got;
    }
    if ((e = fs_close(a)) != 0 || (e = fs_close(b)) != 0)
        return fail("close", e);
    timed("copy", n, tm_ms() - t);
    return 0;
}

/* PATH read R times (check: once, each byte against seed s's pattern). */
static unsigned readall(const char *path, unsigned long r, int check, unsigned s)
{
    unsigned h, e, got, i, k;
    unsigned long n = 0, p, t = tm_ms();

    for (k = 0; k < r; k++) {
        if ((e = fs_open(path, FSO_READ, &h)) != 0)
            return fail("open", e);
        for (p = 0;; p += got) {
            if ((e = fs_read(h, buf, CHUNK, &got)) != 0)
                return fail("read", e);
            if (!got)
                break;
            if (check && (i = run(p, got, s, 0)) != got) {
                adds("copyt: bad at ");
                addn(p + i);
                eol();
                return 98u;
            }
        }
        n += p;
        if ((e = fs_close(h)) != 0)
            return fail("close", e);
        if (!check) {
            adds("copyt: pass ");
            addn(k + 1);
            eol();
        }
    }
    timed(check ? "check" : "read", n, tm_ms() - t);
    return 0;
}

static unsigned next(unsigned n)
{
    rnd = rnd * 1103515245ul + 12345ul;
    return (unsigned)(rnd >> 16) % n;
}

static unsigned bad(unsigned me, unsigned k)
{
    adds("copyt stress ");
    addn(me);
    adds(": bad ");
    addn(k);
    eol();
    return k;
}

static unsigned stress(unsigned me, unsigned long seed)
{
    char path[] = "IO:/STRESSn.TMP";
    unsigned h, e, i, n, got;
    unsigned long len = 0, o, pos, t0, calls = 0;

    path[10] = (char)('0' + me % 10u);
    rnd = seed ^ ((unsigned long)me << 8);
    if ((e = fs_open(path, FSO_READ | FSO_WRITE | FSO_CREATE | FSO_TRUNC, &h)) != 0)
        return bad(me, 1);
    t0 = tm_ms();
    while (tm_ms() - t0 < RUN_MS) {
        calls++;
        switch (next(8)) {
        case 0: /* a write, at most to the end + 512, so no hole */
            o = len ? (unsigned long)next(1000) * (len / 1000ul + 1ul) % (len + 1ul) : 0;
            if (o + 2048ul > SPAN)
                o = SPAN - 2048ul;
            n = 1 + next(512);
            run(o, n, me, 1);
            if (fs_seek(h, (long)o, FSS_SET, &pos) || pos != o)
                return bad(me, 2);
            if ((e = fs_write(h, buf, n, &got)) != 0 || got != n)
                return bad(me, 3);
            if (o + n > len)
                len = o + n;
            break;
        case 1: /* a read within it, checked */
        case 2:
            if (!len)
                break;
            o = (unsigned long)next(1000) * len / 1000ul;
            n = 1 + next(2048);
            if (o + n > len)
                n = (unsigned)(len - o);
            if (fs_seek(h, (long)o, FSS_SET, &pos) || pos != o)
                return bad(me, 4);
            if ((e = fs_read(h, buf, n, &got)) != 0 || got != n)
                return bad(me, 5);
            if (run(o, n, me, 0) != n)
                return bad(me, 6);
            break;
        case 3: /* closed and opened again; its length where it was */
            if (fs_close(h) || fs_open(path, FSO_READ | FSO_WRITE, &h))
                return bad(me, 7);
            if (fs_seek(h, 0, FSS_END, &pos) || pos != len)
                return bad(me, 8);
            break;
        case 4:
            if (tm_sleep(next(4)))
                return bad(me, 9);
            break;
        case 5:
        case 6:
            if (proc_yield())
                return bad(me, 10);
            break;
        default:
            adds("f");
            addn(me);
            eol();
            break;
        }
    }
    if (fs_close(h) || fs_delete(path))
        return bad(me, 11);
    adds("copyt stress ");
    addn(me);
    adds(": ok, ");
    addn(calls);
    adds(" calls");
    eol();
    return 0;
}

int main(void)
{
    char *p = (char *)proc_args();
    const char *q;
    char *c = word(&p), *a = word(&p), *b;
    unsigned long n;

    if (c[0] == 'c' && c[1] == 'o') {
        b = word(&p);
        return (int)copy(a, b);
    }
    if (c[0] == 'c' && c[1] == 'h') {
        q = p;
        return (int)readall(a, 1, 1, (unsigned)num(&q));
    }
    if (c[0] == 'r') {
        q = p;
        n = num(&q);
        return (int)readall(a, n ? n : 1ul, 0, 0);
    }
    if (c[0] == 's') {
        q = p;
        n = num(&q);
        q = a;
        return (int)stress((unsigned)num(&q), n);
    }
    return (int)fail("usage", 0);
}
