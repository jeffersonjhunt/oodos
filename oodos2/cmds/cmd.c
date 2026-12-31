/* cmd.c: what the shell and its command programs share (cmd.h; OODOS 2.8: hw/future/shell-programs.md, section 4),
 * taken out of the shell's shell.c as it was: the output buffer, errors as words, strings and words, and dates. */
#include <string.h>
#include "cmd.h"

/* ---- output ---- */

static char obuf[128];
static unsigned on;
static int to_err;                          /* obuf goes to the errors stream */

void oflush(void)
{
    if (on) {
        obuf[on] = 0;
        if (to_err)
            con_eputs(obuf);
        else
            con_puts(obuf);
        on = 0;
    }
}

void oerr(int e)
{
    oflush();
    to_err = e;
}

void outc(int c)
{
    if (on >= sizeof obuf - 1)
        oflush();
    obuf[on++] = (char)c;
}

void out(const char *s)
{
    while (*s)
        outc(*s++);
}

void outnl(void)
{
    outc('\r');
    outc('\n');
    oflush();
}

void outu(unsigned long n)
{
    char b[11];
    int i = 0;

    do {
        b[i++] = (char)('0' + (unsigned)(n % 10UL));
        n /= 10UL;
    } while (n);
    while (i)
        outc(b[--i]);
}

void outu2(unsigned n)
{
    outc('0' + (int)(n / 10u % 10u));
    outc('0' + (int)(n % 10u));
}

void outpad(const char *s, unsigned width)
{
    unsigned n = slen(s);

    out(s);
    while (n++ < width)
        outc(' ');
}

/* ---- strings ---- */

unsigned slen(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
}

void scpy(char *d, const char *s, unsigned cap)
{
    unsigned i = 0;

    while (s[i] && i + 1 < cap) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}

void scat(char *d, const char *s, unsigned cap)
{
    unsigned n = slen(d);

    if (n < cap)
        scpy(d + n, s, cap - n);
}

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

int same(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) {
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

int ends_with(const char *s, const char *tail)
{
    unsigned n = slen(s), m = slen(tail);

    return n >= m && same(s + n - m, tail);
}

char *wordq(char **p, int *quoted)
{
    char *s = *p, *w;

    *quoted = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '"') {
        *quoted = 1;
        w = ++s;
        while (*s && *s != '"')
            s++;
    } else {
        w = s;
        while (*s && *s != ' ' && *s != '\t')
            s++;
    }
    if (*s)
        *s++ = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    *p = s;
    return w;
}

char *word(char **p)
{
    int q;

    return wordq(p, &q);
}

/* ---- errors as words: os.h's E_ codes, 1-26 ---- */

static const char *const errs[] = {
    "error",
    "no such function",                     /* E_NOFUNC */
    "an argument is out of range",          /* E_BADARG */
    "not enough memory",                    /* E_NOMEM */
    "not found",                            /* E_NOTFOUND */
    "too many open (a table is full)",      /* E_FULL */
    "in use",                               /* E_BUSY */
    "ended by Break",                       /* E_BREAK */
    "ended by a fault",                     /* E_FAULT */
    "the device failed",                    /* E_IO */
    "no card in the slot",                  /* E_NOMEDIA */
    "write-protected or read-only",         /* E_WPROT */
    "the card was changed",                 /* E_CHANGED */
    "the name is taken",                    /* E_EXISTS */
    "the folder isn't empty",               /* E_NOTEMPTY */
    "not a folder",                         /* E_NOTDIR */
    "a folder",                             /* E_ISDIR */
    "a name the rules refuse",              /* E_BADNAME */
    "the volume is full",                   /* E_NOSPACE */
    "not an OOFS or CP/M volume OODOS reads", /* E_BADFS */
    "the volume is damaged (fsck.oofs it)", /* E_DAMAGED */
    "the clock isn't set",                  /* E_NOTIME */
    "not a program OODOS runs",             /* E_BADPROG */
    "the volume can't do that",             /* E_UNSUPP (S9: a CP/M volume's folders, say) */
    "no such device (its card isn't fitted)", /* E_NODEV (S12a) */
    "no room in the video card's aperture", /* E_APERTURE (S12b) */
    "not a font OODOS loads",               /* E_BADFONT (OODOS 2.9) */
    "no OO-AP job to poll",                 /* E_NOJOB (OODOS 2.18) */
};

const char *err_word(unsigned e)
{
    const char *w;                          /* (through a local: s7-loader.md's P13) */

    if (e >= sizeof errs / sizeof errs[0])
        e = 0;
    w = errs[e];
    return w;
}

void say_bad(const char *a, const char *b, const char *c)
{
    oerr(1);
    out(a);
    out(b);
    out(c);
    outnl();
    oerr(0);
}

void say_err(const char *what, const char *name, unsigned e)
{
    oerr(1);
    if (what) {
        out(what);
        out(": ");
    }
    if (name) {
        out(name);
        out(": ");
    }
    out(err_word(e));
    if (e >= sizeof errs / sizeof errs[0] || e == 0) {
        out(" ");
        outu(e);
    }
    outnl();
    oerr(0);
}

/* ---- dates ---- */

void sh_date(const struct os_time *t)
{
    outu(t->year);
    outc('-');
    outu2(t->month);
    outc('-');
    outu2(t->day);
    outc(' ');
    outu2(t->hour);
    outc(':');
    outu2(t->minute);
    outc(':');
    outu2(t->second);
}

void sh_fatdate(unsigned long d)
{
    unsigned hi = (unsigned)(d >> 16), lo = (unsigned)d;

    if (!d) {
        out("none");
        return;
    }
    outu(1980u + (hi >> 9));
    outc('-');
    outu2((hi >> 5) & 15u);
    outc('-');
    outu2(hi & 31u);
    outc(' ');
    outu2(lo >> 11);
    outc(':');
    outu2((lo >> 5) & 63u);
    outc(':');
    outu2((lo & 31u) * 2u);
}

