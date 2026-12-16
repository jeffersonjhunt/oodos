/* ctest.c: S4's program in C (hw/future/s4-oscall.md, "The test programs"), through os.h's wrappers only: a .816
 * the shell runs as CTEST (build 9: until then an OO2P image the debugging kernel's ^R started).
 *
 * It writes through con_puts and con_putc; reads the versions (a full block, and one with room for 4 bytes); (OODOS
 * 2.10) reads the cards (OS_CARDS: a full block, its module and ID a card, then blocks too small for the header, with
 * room for the header alone, for one entry and part of the next, with a shorter entry asked for, and a longer); makes
 * three calls with no function (E_NOFUNC); calls through a function pointer, which
 * the C reads through D (the program's direct page is where the kernel put it); writes a string of
 * control characters; asks the status with no key typed; waits for two keys; and returns 42, its exit code. (DS2c)
 * It also takes a nested conditional whose first arm is a constant 0, "c ? 0 : o ? p : q", once for a long and once
 * for a pointer, and says the long's high word and whether the pointer is the one chosen: oocc before abff4c2a gave
 * the inner conditional's result the 0's high word (hw/future/d2-switch.md, ask 6). */
#include <string.h>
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

/* (OODOS 2.10) OS_CARDS's blocks: the whole machine's, and another to try its room and entry size on. */
static struct os_cards cards;
static union {
    struct os_cards b;
    unsigned char raw[sizeof(struct os_cards)];
} cb;

/* OS_CARDS by os_call into cb, its room and entry size set first: the error, *n the cards there are. */
static unsigned cards_raw(unsigned room, unsigned esize, unsigned *n)
{
    unsigned long p = (unsigned long)&cb;
    struct os_regs r;
    unsigned e;

    memset(&cb, 0xA5, sizeof cb);
    cb.b.len = room;
    cb.b.esize = (unsigned char)esize;
    r.a = 0xFFFFu;
    e = os_call(OS_CARDS, (unsigned)p, (unsigned)(p >> 16), &r);
    *n = r.a;
    return e;
}

static void say_cards(void)
{
    unsigned e, n, i, j, same;

    e = os_cards(&cards, &n);
    if (e) {
        say("os_cards: error ", e);
        return;
    }
    con_puts("cards: ");
    putu(n);
    con_puts(" there, ");
    putu(cards.count);
    con_puts(" filled, entry ");
    putu(cards.esize);
    say(", length ", cards.len);
    con_puts("cards:");
    for (i = 0; i < cards.count; i++) {
        con_putc(' ');
        putu(cards.e[i].module);
        con_putc('/');
        putu(cards.e[i].id);
    }
    con_puts("\r\n");
    e = cards_raw(3, 0, &n);
    say("cards, room 3: error ", e);
    e = cards_raw(4, 0, &n);
    con_puts("cards, room 4: error ");
    putu(e);
    con_puts(", filled ");
    putu(cb.b.count);
    con_puts(", length ");
    putu(cb.b.len);
    say(", entry ", cb.b.esize);
    e = cards_raw(4 + 2 * sizeof(struct os_card) - 1, 0, &n);   /* one entry, and all but a byte of the next */
    con_puts("cards, room for 1 and part: error ");
    putu(e);
    con_puts(", filled ");
    putu(cb.b.count);
    con_puts(", length ");
    putu(cb.b.len);
    say(", the byte after ", cb.raw[4 + sizeof(struct os_card)]);
    e = cards_raw(sizeof cb, 8, &n);                            /* 8-byte entries: each card's first 8 bytes */
    same = cb.b.count == cards.count;
    for (i = 0; same && i < cb.b.count; i++)
        for (j = 0; j < 8u; j++)
            if (cb.raw[4 + i * 8u + j] != ((const unsigned char *)&cards.e[i])[j])
                same = 0;
    con_puts("cards, entry 8: error ");
    putu(e);
    con_puts(", filled ");
    putu(cb.b.count);
    con_puts(", length ");
    putu(cb.b.len);
    con_puts(", entry ");
    putu(cb.b.esize);
    say(", as the whole's ", same);
    e = cards_raw(sizeof cb, 200, &n);
    con_puts("cards, entry 200: error ");
    putu(e);
    say(", entry ", cb.b.esize);
}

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
    say_cards();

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
