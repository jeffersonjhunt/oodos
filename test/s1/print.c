/* print.c: numbers and strings to COM1 through s1_putc, with no C library (stage S1's trial). */
#include "s1.h"

void s1_puts(const char *s)
{
    while (*s)
        s1_putc((unsigned char)*s++);
}

void s1_nl(void)
{
    s1_putc('\r');
    s1_putc('\n');
}

void s1_putu(uint32_t v)
{
    char buf[11];
    int i = 0;

    do {
        buf[i++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v);
    while (i)
        s1_putc(buf[--i]);
}

void s1_putint(long v)
{
    if (v < 0) {
        s1_putc('-');
        s1_putu((uint32_t)0 - (uint32_t)v);
    } else {
        s1_putu((uint32_t)v);
    }
}

void s1_puthex(uint32_t v, unsigned digits)
{
    while (digits--)
        s1_putc("0123456789ABCDEF"[(unsigned)(v >> (digits * 4u)) & 15u]);
}

void s1_say(const char *what, long v)
{
    s1_puts(what);
    s1_putc(' ');
    s1_putint(v);
    s1_nl();
}
