/* stress.c: (P3, hw/future/sched.md, "The kernel-lock stress", its first form) STRESS.816 N SEED: calls made in an
 * order SEED chooses for 5 s of the machine's time (TM_MS): CON_WRITE of a short line, MEM_ALLOC of 1-4 pages (a
 * pattern written through it) and MEM_FREE (the pattern checked first), PROC_SELF (the same ID each time), TM_MS
 * (never going back), TM_SLEEP of 0-3 ms (at least that long) and PROC_YIELD. It frees what it holds and ends with
 * exit code 0 and "stress N: ok, C calls" if every check held; else it says which failed, "stress N: bad K", and
 * ends with K. Four of them run at once with SPIN.816 beside them (test_oo2_sched).
 *
 * (P6b, hw/future/p6.md, section 8's seventh test) STRESS.816 N SEED l: the same, but each CON_WRITE a long line,
 * "sN:", then 40-239 of the digit N, a BEL among them in one line of four, then ".", by one CON_WRITE: long enough
 * that a few of them fill COM1's ring, so the writers sleep for room (test_oo2_wait checks each line whole). */
#include "os.h"

#define BLOCKS 4u
#define RUN_MS 5000ul

static unsigned long rnd;
static void *blk[BLOCKS];
static unsigned pages[BLOCKS];
static unsigned char tag[BLOCKS];
static unsigned me;
static char line[] = "sN\r\n";
static char longl[256];
static int lng;

static unsigned next(unsigned n)
{
    rnd = rnd * 1103515245ul + 12345ul;
    return (unsigned)(rnd >> 16) % n;
}

/* "stress N: WHAT" and a number, a line written by one CON_WRITE (nothing beside it breaks into it). */
static void say(const char *what, unsigned long n, const char *after)
{
    char b[48], d[11];
    const char *s = "stress ";
    unsigned o = 0;
    int i = 0;

    while (*s)
        b[o++] = *s++;
    b[o++] = line[1];
    while (*what)
        b[o++] = *what++;
    do {
        d[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        b[o++] = d[--i];
    while (*after)
        b[o++] = *after++;
    b[o++] = '\r';
    b[o++] = '\n';
    b[o] = 0;
    con_puts(b);
}

static unsigned bad(unsigned k)
{
    say(": bad ", k, "");
    return k;
}

/* Block i's pattern: every STRIDEth byte its offset's low byte plus its tag (a byte in each 32: the calls, not the
 * copying, are what the stress is for). */
#define STRIDE 32u
static void fill(unsigned i)
{
    unsigned char *p = (unsigned char *)blk[i];
    unsigned long k, n = (unsigned long)pages[i] * MEM_PAGE;

    for (k = 0; k < n; k += STRIDE)
        p[k] = (unsigned char)(k + tag[i]);
}

static int same(unsigned i)
{
    unsigned char *p = (unsigned char *)blk[i];
    unsigned long k, n = (unsigned long)pages[i] * MEM_PAGE;

    for (k = 0; k < n; k += STRIDE)
        if (p[k] != (unsigned char)(k + tag[i]))
            return 0;
    return 1;
}

static unsigned drop(unsigned i)
{
    if (!same(i))
        return 3;
    if (mem_free(blk[i]))
        return 4;
    blk[i] = 0;
    return 0;
}

int main(void)
{
    const char *p = proc_args();
    unsigned long t0, last, now, calls = 0, a;
    unsigned id, parent, i, k, ms;

    while (*p == ' ')
        p++;
    line[1] = *p ? *p++ : '?';
    while (*p == ' ')
        p++;
    for (rnd = 0; *p >= '0' && *p <= '9'; p++)
        rnd = rnd * 10ul + (unsigned long)(*p - '0');
    while (*p == ' ')
        p++;
    lng = *p == 'l';
    rnd ^= (unsigned long)line[1] << 8;
    if (proc_self(&me, &parent))
        return bad(1);
    t0 = last = tm_ms();
    while ((now = tm_ms()) - t0 < RUN_MS) {
        if (now < last)
            return bad(2);
        last = now;
        calls++;
        switch (next(6)) {
        case 0:
            if (lng) {
                unsigned o = 3, n = 40 + next(200), b = 0xFFFFu;

                if (next(4) == 0)
                    b = next(n);
                longl[0] = 's';
                longl[1] = line[1];
                longl[2] = ':';
                for (k = 0; k < n; k++) {
                    if (k == b)
                        longl[o++] = 7;
                    longl[o++] = line[1];
                }
                longl[o++] = '.';
                longl[o++] = '\r';
                longl[o++] = '\n';
                longl[o] = 0;
                con_puts(longl);
            } else
                con_puts(line);
            break;
        case 1:
            i = next(BLOCKS);
            if (blk[i]) {
                if ((k = drop(i)) != 0)
                    return bad(k);
            } else {
                pages[i] = 1 + next(4);
                tag[i] = (unsigned char)next(256);
                if (mem_alloc(pages[i], 0, 0, &blk[i]))
                    return bad(5);
                fill(i);
            }
            break;
        case 2:
            if (proc_self(&id, &parent) || id != me)
                return bad(6);
            break;
        case 3:
            a = tm_ms();
            if (a < last)
                return bad(2);
            last = a;
            break;
        case 4:
            ms = next(4);
            a = tm_ms();
            if (tm_sleep(ms))
                return bad(7);
            if (tm_ms() - a < ms)
                return bad(8);
            break;
        default:
            if (proc_yield())
                return bad(9);
            break;
        }
    }
    for (i = 0; i < BLOCKS; i++)
        if (blk[i] && (k = drop(i)) != 0)
            return bad(k);
    say(": ok, ", calls, " calls");
    return 0;
}
