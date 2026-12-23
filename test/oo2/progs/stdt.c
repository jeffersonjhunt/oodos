/* stdt.c: (P8, hw/future/sched.md, section 7) STDT.816 X [...], the standard streams, test_oo2_redir's. By its letter:
 *   w        a line by CON_WRITE, one by CON_EWRITE, then one by CON_OUT
 *   l "T"    the text T between the quotes, and CR LF
 *   r        the input read to its end ($1A) by CON_IN, CON_STATUS looked at before each: what it came to
 *   t        the input shown to its end, each '>' as ')'
 *   c        w run as a child (PROC_RUN), then a line of its own
 *   n N      N lines, numbered, one to a CON_WRITE
 *   x        600 characters across a bank's end in one CON_WRITE, then 9,000 in another
 *   z        lines of 100 characters, one to a CON_WRITE, without end (but a short count)
 *   f        1,000 characters to a CON_WRITE until one is cut short, said on the errors stream
 *   o N      N characters (9,000 at most), one to a CON_OUT
 *   g        (oodos#222) a line; then, on the errors stream, where its `go` byte is, "stdt: at go=XXXXXX" (in hex),
 *            and asleep (TM_SLEEP 100 at a time) until the test has written 1 there; then another line
 *   y PATH   a line to the output, which is PATH's file; then, on the errors stream, its length by FS_INFO, and by
 *            FS_READDIR of the root, and what is read of it; then another line
 *   v NAME   the volume NAME's change count (FS_VOLINFO)
 *   b        PROC_OUTBUF's answers and refusals
 *   s PATH   PROC_STDIO's answers and refusals, PATH a file it makes
 */
#include "os.h"

static char buf[9001];
volatile unsigned char go; /* g's: the test writes 1 here */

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

    con_puts(s);
    dec(b, n);
    con_puts(b);
}

static void fill(unsigned n)
{
    unsigned i;

    for (i = 0; i < n; i++)
        buf[i] = i % 100u == 98u ? '\r' : i % 100u == 99u ? '\n' : (char)('a' + i % 26u);
    buf[n] = 0;
}

static void w(void)
{
    const char *p;

    con_puts("stdt: by CON_WRITE\r\n");
    con_eputs("stdt: by CON_EWRITE\r\n");
    for (p = "stdt: by CON_OUT\r\n"; *p; p++)
        con_putc(*p);
}

static void r(void)
{
    unsigned n = 0, sum = 0, not1 = 0;
    int c;

    for (;;) {
        if (con_status() != 1)
            not1++;
        c = con_getc();
        if (c == 0x1A)
            break;
        n++;
        sum += (unsigned)c;
    }
    say("read ", n);
    say(" sum ", sum);
    say(" status not 1 ", not1);
    say("; then ", (unsigned)con_status());
    say(" ", (unsigned)con_getc());
    say(" ", (unsigned)con_getc());
    con_puts("\r\n");
}

static void x(void)
{
    void *a;
    unsigned long at;
    unsigned i, e = mem_alloc(260u, MAF_CROSS | MAF_BANK, 0, &a);

    if (e) {
        say("no memory ", e);
        return;
    }
    fill(600);
    at = (unsigned long)a + 0x10000UL - 300UL;
    for (i = 0; i <= 600u; i++)
        *(char *)(at + i) = buf[i];
    i = con_puts((const char *)at);
    fill(9000);
    e = con_puts(buf);
    if (i != 600u || e != 9000u)
        con_eputs("stdt: x: a wrong count\r\n");
}

static struct proc_stdio b;

static unsigned stdio(unsigned flags, unsigned in, unsigned out, unsigned err)
{
    b.flags = flags;
    b.in = in;
    b.out = out;
    b.err = err;
    return proc_stdio(&b);
}

static int told(unsigned in, unsigned out, unsigned err)
{
    return !stdio(0, 1, 1, 1) && b.in == in && b.out == out && b.err == err;
}

/* Each check's number if it fails. */
#define OK(n, t) if (!(t)) { say("stdt: check ", n); con_puts("\r\n"); bad++; }

static void s(const char *path)
{
    unsigned h, hr, hd, bad = 0, n;

    OK(1, told(PROC_CONSOLE, PROC_CONSOLE, PROC_CONSOLE));
    OK(2, !fs_open(path, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &h));
    OK(3, !fs_open(path, FSO_READ, &hr));
    OK(4, !fs_open("/", FSO_READ, &hd));
    OK(5, stdio(SIF_OUT, 0, 0, 0) == E_NOTFOUND);
    OK(6, stdio(SIF_OUT, 0, 32, 0) == E_NOTFOUND);
    OK(7, stdio(SIF_IN, hd, 0, 0) == E_ISDIR);
    OK(8, stdio(SIF_IN, h, 0, 0) == E_BADARG);
    OK(9, stdio(SIF_OUT | SIF_ERR, 0, h, hr) == E_BADARG);  /* neither is set */
    OK(10, stdio(8, 0, 0, 0) == E_BADARG);
    OK(11, told(PROC_CONSOLE, PROC_CONSOLE, PROC_CONSOLE));
    OK(12, !stdio(SIF_OUT | SIF_ERR, 0, h, h) && b.out == PROC_CONSOLE && b.err == PROC_CONSOLE);
    con_puts("to the file\r\n");
    con_eputs("and this\r\n");
    OK(13, told(PROC_CONSOLE, h, h));
    OK(14, !stdio(SIF_ERR, 0, 0, PROC_CONSOLE) && b.err == h);
    con_eputs("stdt: errors to the console\r\n");
    OK(15, !fs_close(h));                                   /* a stream closed is the console again */
    OK(16, told(PROC_CONSOLE, PROC_CONSOLE, PROC_CONSOLE));
    OK(17, fs_close(h) == E_NOTFOUND);
    OK(18, !fs_read(hr, buf, 100, &n) && n == 23u);
    OK(19, !fs_close(hr) && !fs_close(hd));
    say("stdt: failed ", bad);
    con_puts("\r\n");
}

static struct fs_info fi;
static struct fs_volinfo vi;

static void esay(const char *s, unsigned n)
{
    char d[8];

    con_eputs(s);
    dec(d, n);
    con_eputs(d);
}

static void y(const char *path)
{
    unsigned h, n = 0;

    con_puts("stdt: first\r\n");
    fi.len = sizeof fi;
    fi.path = path;
    if (!fs_info(&fi))
        esay("length ", (unsigned)fi.length);
    if (!fs_open(path, FSO_READ, &h)) {
        fs_read(h, buf, 100, &n);
        buf[n] = 0;
        con_eputs(", read ");
        con_eputs(buf);
        con_puts("stdt: second\r\n");             /* and by a handle open already */
        fs_read(h, buf, 100, &n);
        buf[n] = 0;
        con_eputs("then ");
        con_eputs(buf);
        fs_close(h);
    }
    con_puts("stdt: third\r\n");
    if (!fs_open("W:/", FSO_READ, &h)) {
        for (;;) {
            fi.len = sizeof fi;
            fi.path = 0;
            fi.handle = (uint16_t)h;
            if (fs_readdir(&fi))
                break;
            if (fi.name[0] == 'Y' && fi.name[1] == '.')
                esay("listed ", (unsigned)fi.length);
        }
        fs_close(h);
    }
    con_eputs("\r\n");
}

static void v(const char *name)
{
    for (vi.index = 0; ; vi.index++) {
        vi.len = sizeof vi;
        if (fs_volinfo(&vi))
            return;
        if (vi.name[0] == *name && !vi.name[1])
            break;
    }
    say("change ", (unsigned)vi.change);
    con_puts("\r\n");
}

int main(void)
{
    const char *p = proc_args();
    char c, *q;
    unsigned n = 0, i, code, how;

    while (*p == ' ')
        p++;
    c = *p ? *p++ : 0;
    while (*p == ' ')
        p++;
    switch (c) {
    case 'w':
        w();
        break;
    case 'l':
        for (p++, q = buf; *p && *p != '"'; )
            *q++ = *p++;
        *q++ = '\r';
        *q++ = '\n';
        *q = 0;
        con_puts(buf);
        break;
    case 'r':
        r();
        break;
    case 't':
        while ((code = (unsigned)con_getc()) != 0x1Au)
            con_putc(code == '>' ? ')' : (int)code);
        break;
    case 'c':
        con_puts("stdt: the parent, before\r\n");
        proc_run("SYSTEM:/System/Commands/STDT.816", "w", &code, &how);
        con_puts("stdt: the parent, after\r\n");
        break;
    case 'n':
        while (*p >= '0' && *p <= '9')
            n = n * 10u + (unsigned)(*p++ - '0');
        for (i = 1; i <= n; i++) {
            q = dec(buf, i);
            *q++ = '\r';
            *q++ = '\n';
            *q = 0;
            con_puts(buf);
        }
        break;
    case 'x':
        x();
        break;
    case 'z':
        fill(100);
        while (con_puts(buf) == 100u)
            ;
        break;
    case 'f':
        fill(1000);
        while ((n = con_puts(buf)) == 1000u)
            ;
        con_eputs(n < 1000u ? "stdt: cut short\r\n" : "stdt: too many\r\n");
        break;
    case 'o':
        while (*p >= '0' && *p <= '9')
            n = n * 10u + (unsigned)(*p++ - '0');
        fill(n);
        for (q = buf; *q; q++)
            con_putc(*q);
        break;
    case 'g': {
        unsigned long at = (unsigned long)&go;

        con_puts("stdt: before\r\n");
        q = buf;
        for (p = "stdt: at go="; *p; )
            *q++ = *p++;
        for (i = 24; i; ) {
            i -= 4;
            *q++ = "0123456789ABCDEF"[(unsigned)(at >> i) & 15u];
        }
        *q++ = '\r';
        *q++ = '\n';
        *q = 0;
        con_eputs(buf);
        while (go != 1)
            tm_sleep(100);
        con_puts("stdt: after\r\n");
        break;
    }
    case 'y':
        y(p);
        break;
    case 'v':
        v(p);
        break;
    case 'b':
        n = proc_outbuf(0xFFFFu, &i);
        if (n || i != 4096u || proc_outbuf(511u, &code) != E_BADARG || proc_outbuf(16385u, &code) != E_BADARG
            || proc_outbuf(16384u, &code) || code != 4096u || proc_outbuf(0, &code) || code != 16384u
            || proc_outbuf(4096u, &code) || code != 0)
            con_puts("stdt: PROC_OUTBUF is wrong\r\n");
        else
            con_puts("stdt: PROC_OUTBUF is right\r\n");
        break;
    case 's':
        s(p);
        break;
    }
    return 0;
}
