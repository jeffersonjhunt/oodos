/* ctest.c: S4's program in C (hw/future/s4-oscall.md, "The test programs"), through os.h's wrappers only: a .816
 * the shell runs as CTEST (build 9: until then an OO2P image the debugging kernel's ^R started).
 *
 * It writes through con_puts and con_putc; reads the versions (a full block, and one with room for 4 bytes); makes
 * three calls with no function (E_NOFUNC); calls through a function pointer, which
 * the C reads through D (the program's direct page is where the kernel put it); writes a string of
 * control characters; asks the status with no key typed; waits for two keys; and returns 42, its exit code. (DS2c)
 * It also takes a nested conditional whose first arm is a constant 0, "c ? 0 : o ? p : q", once for a long and once
 * for a pointer, and says the long's high word and whether the pointer is the one chosen: oocc before abff4c2a gave
 * the inner conditional's result the 0's high word (hw/future/d2-switch.md, ask 6). */
#include "os.h"

static void putu(unsigned v)
{
    char buf[6];
    int i = 0;

    do {
        buf[i++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (i)
        con_putc(buf[--i]);
}

static void say(const char *what, unsigned v)
{
    con_puts(what);
    putu(v);
    con_puts("\r\n");
}

static int twice(int x)
{
    return 2 * x;
}

static int (*volatile through)(int);

/* (DS2c) Ask 6's shape: volatile, so the compiler can't fold the choice away. The data isn't in bank 0, so a lost
 * bank shows in the pointer's comparison. */
static volatile int zero = 0, one = 1;
static volatile long lp = 0x12345678L, lq = 0x0ABCDEF0L;
static char pa[2], pb[2];

int main(void)
{
    struct os_version v, small;
    unsigned e, i;
    int c1, c2;

    con_puts("Hello from C\r\n");

    v.len = sizeof v;
    e = os_version(&v);
    if (e) {
        say("os_version: error ", e);
        return 1;
    }
    con_puts("OODOS ");
    putu(v.major);
    con_putc('.');
    putu(v.minor);
    if (v.patch) {
        con_putc('.');
        putu(v.patch);
    }
    con_puts((v.flags & OSVF_DEV) ? " beta" : "");
    con_puts(" build ");
    putu(v.build);
    con_puts(", ROM ");
    putu(v.rom_major);
    con_putc('.');
    putu(v.rom_minor);
    con_puts(", boot record ");
    putu(v.record);
    con_puts("\r\ngroups:");
    for (i = 0; i < v.ngroups && i < OS_GROUPS; i++) {
        con_putc(' ');
        putu(i);
        con_putc('=');
        putu(v.group[i]);
    }
    con_puts("\r\n");
    say("block filled: ", v.len);
    small.len = 4;
    small.build = 0xFFFFu;
    e = os_version(&small);
    con_puts("a 4-byte block: error ");
    putu(e);
    con_puts(", filled ");
    putu(small.len);
    con_puts(", ");
    putu(small.major);
    con_putc('.');
    putu(small.minor);
    say(", build left ", small.build);

    say("function $7F00: error ", os_call(0x7F00u, 0, 0, 0));
    say("function $0042: error ", os_call(0x0042u, 0, 0, 0));
    say("function $01FF: error ", os_call(0x01FFu, 0, 0, 0));

    through = twice;
    say("through a pointer: ", (unsigned)through(21));

    {
        long l = zero ? 0 : one ? lp : lq;
        char *p = zero ? 0 : one ? pa : pb;

        say("nested ?:, a long's high word: ", (unsigned)((unsigned long)l >> 16));
        say("nested ?:, the pointer chosen: ", (unsigned)(p == pa));
    }

    con_puts("controls: A\tB\aC\bD\r\n");
    say("status, no key: ", (unsigned)con_status());
    con_puts("type two keys: ");
    c1 = con_getc();
    while (!con_status())
        ;
    c2 = con_getc();
    con_puts("got ");
    con_putc(c1);
    con_puts(" then ");
    con_putc(c2);
    con_puts("\r\n");
    return 42;
}
