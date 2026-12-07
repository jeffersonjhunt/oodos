/* memt.c: S12f's test program (hw/future/s12f-memory.md, "The tests"): a .816 the shell runs as MEMT, which makes
 * the memory group's calls ($02) through os.h's wrappers, by a script on its command line: commands separated by
 * ';', each a word and its arguments, numbers in decimal. It first says where it is and who it is ("memt: at
 * go=XXXXXX arg=XXXXXX id=N db=BB"); `sync N` says "sync N" and waits until the test has written N at `go`. What each
 * command did goes to the console, numbers in hex:
 *
 *   a PAGES FLAGS BANK    mem_alloc: "a: e=E at=ADDR"; a block it gives is kept, numbered from 0
 *   ad PAGES              mem_alloc in the bank its variables are in (MAF_INBANK): "a: e=E at=ADDR"
 *   w I, r I              block I written with its pattern, or read back: "r: ok=1 pages=P" (ok=0 and the first
 *                         wrong address if one is wrong)
 *   f I                   mem_free of block I: "f: e=E"
 *   fx ADDR               mem_free of ADDR: "f: e=E"         fv   mem_free of the 32-bit `arg` the test wrote
 *   fo I K                mem_free of block I's address + K: "f: e=E"
 *   as                    MEM_ALLOC by os_call with a block 2 bytes short (a page): "a: e=E"
 *   i                     mem_info: "i: e=E tot= free= big= big1= held= blk= bp= pool=" and len=
 *   il LEN                mem_info with LEN bytes of room: "il: e=E len=L tot=T free=F" (F as it was: EEEE)
 *   st                    os_status's memory free: "st: free=BYTES"
 *   out                   every page taken: whole banks (MAF_BANK) until refused, then the longest piece in a bank
 *                         (info's largest1) until refused: "out: banks=N rest=M e=E"; the blocks aren't kept
 *   full                  a page at a time until refused: "full: n=N e=E"; then the last freed and one taken again:
 *                         "full: again e=E"
 *   run PATH ARGS         proc_run of PATH, ARGS with '|' for ';' and @I for block I's address in decimal:
 *                         "run: e=E code=C how=H"
 *   sync N                above        spin    loop for ever (for Break)        brk   BRK
 *   x CODE                exit with CODE (whatever the program holds left to OODOS to free)
 *
 * No printf (vbcc's library kept out): numbers by hand. */
#include "os.h"

#define BLOCKS 16
#define FULL 600

volatile unsigned char go;
volatile unsigned long arg;

static char script[256];
static char child[256];
static unsigned long blk[BLOCKS];
static unsigned bpages[BLOCKS];
static unsigned nblk;
static unsigned long many[FULL];
static unsigned char brkcode[4];

static void puthex(unsigned long v)
{
    char b[8];
    int i = 0;

    do {
        b[i++] = "0123456789ABCDEF"[(unsigned)(v & 15u)];
        v >>= 4;
    } while (v);
    while (i)
        con_putc(b[--i]);
}

static void put(const char *s)
{
    con_puts(s);
}

static void kv(const char *k, unsigned long v)
{
    put(k);
    puthex(v);
}

static void nl(void)
{
    put("\r\n");
}

/* The next word of *p, 0-ended in place; *p past it and its spaces. */
static char *word(char **p)
{
    char *w = *p, *s = *p;

    while (*s && *s != ' ')
        s++;
    if (*s) {
        *s++ = 0;
        while (*s == ' ')
            s++;
    }
    *p = s;
    return w;
}

static unsigned long num(char **p)
{
    char *w = word(p);
    unsigned long n = 0;

    while (*w >= '0' && *w <= '9')
        n = n * 10u + (unsigned long)(*w++ - '0');
    return n;
}

static int is(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void alloc(unsigned pages, unsigned flags, unsigned bank)
{
    void *at = 0;
    unsigned e = mem_alloc(pages, flags, bank, &at);

    kv("a: e=", e);
    kv(" at=", e ? 0ul : (unsigned long)at);
    if (!e && nblk < BLOCKS) {
        blk[nblk] = (unsigned long)at;
        bpages[nblk++] = pages;
    }
}

/* Block i's byte j of page pg: its pattern. */
static unsigned char pat(unsigned i, unsigned pg, unsigned j)
{
    return (unsigned char)(j ^ pg ^ (i * 37u) ^ (pg >> 8));
}

/* Block i written (wr) or read back, a page at a time (a page never crosses a bank). */
static void pattern(unsigned i, int wr)
{
    unsigned pg, j;
    unsigned char *p;

    for (pg = 0; pg < bpages[i]; pg++) {
        p = (unsigned char *)(blk[i] + (unsigned long)pg * MEM_PAGE);
        for (j = 0; j < MEM_PAGE; j++) {
            if (wr)
                p[j] = pat(i, pg, j);
            else if (p[j] != pat(i, pg, j)) {
                kv("r: ok=0 at=", (unsigned long)(p + j));
                return;
            }
        }
    }
    if (!wr)
        kv("r: ok=1 pages=", bpages[i]);
}

static void info(void)
{
    struct mem_info m;
    unsigned e;

    m.len = sizeof m;
    e = mem_info(&m);
    kv("i: e=", e);
    kv(" len=", m.len);
    kv(" tot=", m.total);
    kv(" free=", m.free);
    kv(" big=", m.largest);
    kv(" big1=", m.largest1);
    kv(" held=", m.held);
    kv(" blk=", m.blocks);
    kv(" bp=", m.bpages);
    kv(" pool=", m.pool);
}

static void out(void)
{
    struct mem_info m;
    unsigned banks = 0, rest = 0, e;
    void *at;

    while ((e = mem_alloc(MEM_BANK, MAF_BANK, 0, &at)) == 0)
        banks++;
    for (;;) {
        m.len = sizeof m;
        mem_info(&m);
        if ((e = mem_alloc(m.largest1 ? m.largest1 : 1u, 0, 0, &at)) != 0)
            break;
        rest++;
    }
    kv("out: banks=", banks);
    kv(" rest=", rest);
    kv(" e=", e);
}

static void full(void)
{
    unsigned n = 0, e = 0;
    void *at;

    while (n < FULL && (e = mem_alloc(1, 0, 0, &at)) == 0)
        many[n++] = (unsigned long)at;
    kv("full: n=", n);
    kv(" e=", e);
    nl();
    if (n) {
        e = mem_free((void *)many[n - 1]);
        if (!e)
            e = mem_alloc(1, 0, 0, &at);
    }
    kv("full: again e=", e);
}

/* ARGS with '|' for ';' and @I for block I's address, in decimal. */
static void run(char *a)
{
    char *path = word(&a), *d = child, b[12];
    unsigned e, code = 0, how = 0, i;
    unsigned long v;

    while (*a && d < child + sizeof child - 12) {
        if (*a == '|') {
            *d++ = ';';
            a++;
        } else if (*a == '@' && a[1] >= '0' && a[1] <= '9') {
            v = blk[(unsigned)(a[1] - '0')];
            a += 2;
            i = 0;
            do {
                b[i++] = (char)('0' + (unsigned)(v % 10u));
                v /= 10u;
            } while (v);
            while (i)
                *d++ = b[--i];
        } else
            *d++ = *a++;
    }
    *d = 0;
    e = proc_run(path, child, &code, &how);
    kv("run: e=", e);
    kv(" code=", code);
    kv(" how=", how);
}

static void one(char *c)
{
    char *w = word(&c);
    unsigned i;

    if (is(w, "a")) {
        unsigned pages = (unsigned)num(&c), flags = (unsigned)num(&c);
        alloc(pages, flags, (unsigned)num(&c));
    } else if (is(w, "ad")) { /* (the bank its variables are in) */
        alloc((unsigned)num(&c), MAF_INBANK, (unsigned)((unsigned long)&go >> 16));
    } else if (is(w, "w")) {
        pattern((unsigned)num(&c), 1);
        put("w: done");
    } else if (is(w, "r")) {
        pattern((unsigned)num(&c), 0);
    } else if (is(w, "f")) {
        i = (unsigned)num(&c);
        kv("f: e=", mem_free((void *)blk[i]));
    } else if (is(w, "fx")) {
        kv("f: e=", mem_free((void *)num(&c)));
    } else if (is(w, "fo")) {
        i = (unsigned)num(&c);
        kv("f: e=", mem_free((void *)(blk[i] + num(&c))));
    } else if (is(w, "as")) {
        struct mem_block b;
        unsigned long p = (unsigned long)&b;
        b.len = sizeof b - 2;
        b.flags = 0;
        b.pages = 1;
        b.bank = 0;
        kv("a: e=", os_call(MEM_ALLOC, (unsigned)p, (unsigned)(p >> 16), 0));
    } else if (is(w, "fv")) {
        kv("f: e=", mem_free((void *)arg));
    } else if (is(w, "i")) {
        info();
    } else if (is(w, "il")) {
        struct mem_info m;
        unsigned e;
        m.len = (uint16_t)num(&c);
        m.total = 0xEEEEu;
        m.free = 0xEEEEu;
        e = mem_info(&m);
        kv("il: e=", e);
        kv(" len=", m.len);
        kv(" tot=", m.total);
        kv(" free=", m.free);
    } else if (is(w, "st")) {
        struct os_status s;
        os_status(&s);
        kv("st: free=", s.free);
    } else if (is(w, "out")) {
        out();
    } else if (is(w, "full")) {
        full();
    } else if (is(w, "run")) {
        run(c);
    } else if (is(w, "sync")) {
        unsigned k = (unsigned)num(&c);
        kv("sync ", k);
        nl();
        while (go != (unsigned char)k)
            ;
        return;
    } else if (is(w, "spin")) {
        put("spin");
        nl();
        for (;;)
            ;
    } else if (is(w, "brk")) {
        void (*f)(void) = (void (*)(void))(unsigned long)brkcode; /* (through an integer: code isn't data) */
        put("brk");
        nl();
        f();
    } else if (is(w, "x")) {
        os_exit((unsigned)num(&c));
    } else {
        put("memt: what is ");
        put(w);
    }
    nl();
}

int main(void)
{
    const char *a = proc_args();
    char *p = script, *c;
    unsigned i, id = 0;

    for (i = 0; a[i] && i < sizeof script - 1; i++)
        script[i] = a[i];
    script[i] = 0;
    brkcode[0] = 0x00; /* BRK and its signature byte */
    brkcode[1] = 0x00;
    proc_self(&id, 0);
    kv("memt: at go=", (unsigned long)&go);
    kv(" arg=", (unsigned long)&arg);
    kv(" id=", id);
    kv(" db=", (unsigned long)&go >> 16);
    nl();
    while (*p) {
        c = p;
        while (*p && *p != ';')
            p++;
        if (*p)
            *p++ = 0;
        while (*c == ' ')
            c++;
        if (*c)
            one(c);
    }
    put("memt: end");
    nl();
    return 0;
}
