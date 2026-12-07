/* letter.c: (P3, hw/future/sched.md's tests) LETTER.816 L N [k] [q] [d D]: the letter L printed N times, a busy loop
 * of D rounds (300 if not given) between each, making no call but CON_WRITE's; then "letter L: done". With k it first
 * waits for a key (CON_IN) and says "letter L: key K"; with q it says "letter L: quiet" and prints no letters, making
 * no call at all until its end. Two of these started beside each other interleave only if the tick takes the CPU
 * from one to give it to the other. */
#include "os.h"

static unsigned num(const char **p)
{
    unsigned n = 0;

    while (**p == ' ')
        (*p)++;
    while (**p >= '0' && **p <= '9')
        n = n * 10u + (unsigned)(*(*p)++ - '0');
    return n;
}

int main(void)
{
    const char *p = proc_args();
    char l, buf[2];
    unsigned n, d = 300, i;
    volatile unsigned j;
    int key = 0, quiet = 0;

    while (*p == ' ')
        p++;
    l = *p ? *p++ : '?';
    n = num(&p);
    for (;;) {
        while (*p == ' ')
            p++;
        if (*p == 'k') {
            key = 1;
            p++;
        } else if (*p == 'q') {
            quiet = 1;
            p++;
        } else if (*p == 'd') {
            p++;
            d = num(&p);
        } else
            break;
    }
    if (key) {
        char m[] = "letter ?: key ?\r\n";
        m[7] = l;
        m[14] = (char)con_getc();
        con_puts(m);                    /* (each line by one CON_WRITE: nothing beside it breaks into it) */
    }
    buf[0] = l;
    buf[1] = 0;
    if (quiet) {
        char m[] = "letter ?: quiet\r\n";
        m[7] = l;
        con_puts(m);
    }
    for (i = 0; i < n; i++) {
        if (!quiet)
            con_puts(buf);
        for (j = 0; j < d; j++)
            ;
    }
    {
        char m[] = "\r\nletter ?: done\r\n";
        m[9] = l;
        con_puts(m);
    }
    return 0;
}
