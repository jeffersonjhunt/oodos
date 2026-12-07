/* lines.c: (P6b, hw/future/p6.md, section 8) LINES.816 L N [g G] [b B]: N lines (0: without end), each its letter L
 * 200 times, a space, its number (from 1, four digits) and CR LF, 207 characters; the first half of them one line to a
 * CON_WRITE, the rest G lines to a CON_WRITE (10 if not given; up to 50, 10,350 characters). With b, a BEL ends one
 * line in B (before its CR LF), counted from the first. Then "lines L: done". Two of these beside each other write
 * far more than COM1's ring holds, so each sleeps for room (test_oo2_wait checks every line whole); without end it is
 * the background printer the echo's case runs beside. Each write is a direct CON_WRITE, never stdio's. */
#include "os.h"

#define WIDTH 200u
#define LINE (WIDTH + 7u)
#define MAXG 50u

static char buf[MAXG * LINE + 1];

static unsigned num(const char **p)
{
    unsigned n = 0;

    while (**p == ' ')
        (*p)++;
    while (**p >= '0' && **p <= '9')
        n = n * 10u + (unsigned)(*(*p)++ - '0');
    return n;
}

/* Line k (from 1) at b: its characters (207, or 208 with a BEL). */
static unsigned put(char *b, char l, unsigned k, unsigned bel)
{
    unsigned i, o = 0, d = 1000;

    for (i = 0; i < WIDTH; i++)
        b[o++] = l;
    b[o++] = ' ';
    for (i = 0; i < 4; i++) {
        b[o++] = (char)('0' + k / d % 10u);
        d /= 10u;
    }
    if (bel && k % bel == 0)
        b[o++] = 7;
    b[o++] = '\r';
    b[o++] = '\n';
    return o;
}

int main(void)
{
    const char *p = proc_args();
    char l;
    unsigned n, g = 10, bel = 0, k = 1, o, j;

    while (*p == ' ')
        p++;
    l = *p ? *p++ : '?';
    n = num(&p);
    for (;;) {
        while (*p == ' ')
            p++;
        if (*p == 'g') {
            p++;
            g = num(&p);
        } else if (*p == 'b') {
            p++;
            bel = num(&p);
        } else
            break;
    }
    if (g == 0)
        g = 1;
    if (g > MAXG)
        g = MAXG;
    while (n == 0 || k <= n) {
        unsigned many = 1;

        if (n != 0 && k > n / 2)
            many = g;
        o = 0;
        for (j = 0; j < many && (n == 0 || k <= n); j++)
            o += put(buf + o, l, k++, bel);
        buf[o] = 0;
        con_puts(buf);
        if (k > 9999)
            k = 1;
    }
    {
        char m[] = "lines ?: done\r\n";
        m[6] = l;
        con_puts(m);
    }
    return 0;
}
