/* devt.c: S12a's test program (hw/future/s12a-devices.md, "The tests"): a .816 the shell runs as DEVT, which makes
 * the device groups' calls ($12 input, $13 timing, $14 serial) through os.h's wrappers, by a script on its command
 * line: commands separated by ';', each a word and its arguments, numbers in decimal. It first says where its `go`
 * byte is ("devt: at go=XXXXXX"); `sync N` says "sync N" and waits until the test has written N there. What each
 * command did goes to the console, numbers in hex:
 *
 *   io KINDS FLAGS    in_open          ic                 in_close
 *   ie KINDS          in_enable        if                 in_flush
 *   ir MAX WAIT       in_read: "ir: e=E n=N", then a line an event "ev KIND FLAGS UNIT MODS TIME CODE X Y Z CHAR"
 *   is                in_status        ik WHICH REPEAT LAYOUT LEDS MOUSE MAXX MAXY   in_config
 *   iw MS             (interface 4) in_wait: "iw: e=E n=N ms=M", N the events waiting, M the milliseconds by tm_ms
 *   kc WHICH CAPS     (interface 3) in_config with the settings as read, then WHICH and CAPS (ICB_CAPS) set:
 *                     "kc: e=E caps=C leds=L"; k12 the same with the block's length 2.0's, 12 (os_call)
 *   cs                con_status       cg                 con_getc
 *   ms, tk            tm_ms, tm_ticks  sl MS              tm_sleep, and the milliseconds it took by tm_ms
 *   ti                tm_info          to T, tc T         tm_open, tm_close
 *   t1 N              timer 1 free-running at a millisecond (its latch from tm_info's clock), N periods counted by
 *                     its IFR flag: "t1: n=N ms=M", M by tm_ms. ACR's bits 7-6 and the latches are left as it set them
 *   so P, sc P        sio_open, sio_close
 *   sf P BAUD BITS PARITY STOP FLOW   sio_config
 *   sw TEXT           sio_write of TEXT (a word)     sr MAX WAIT   sio_read: "sr: e=E n=N d=HEX..."
 *   ss P              sio_status
 *   sb N              (P6b) sio_write of N bytes (at most 4,096) by one call, byte i (i + i / 256) & 255: "sb: e=E n=N"
 *   run PATH ARGS     proc_run of PATH, ARGS with '|' for ';' (a child's script): "run: e=E code=C how=H"
 *   vo, vc            vid_open, vid_close: the display held, given back (the scrollback's wheel, oodos issue 74)
 *   sync N            above            spin               loop for ever (for Break)
 *   brk               BRK, run from data through a pointer
 *   x CODE            exit with CODE
 *
 * The VIA's registers are reached by a far pointer once timer 1 is the program's (TM_OPEN), as the book allows. No
 * printf (the C library kept out): numbers by hand. */
#include "os.h"

#define VIA(o) (*(volatile unsigned char *)(0xF86040UL + (o)))
#define VIA_T1CL 4
#define VIA_T1CH 5
#define VIA_T1LL 6
#define VIA_T1LH 7
#define VIA_ACR 11
#define VIA_IFR 13

volatile unsigned char go;
volatile unsigned char sink; /* a register read for its side effect */

static char script[256];
static struct in_event evs[64];
static unsigned char bytes[200];
static unsigned char brkcode[4];
static unsigned char big[4096];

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

static void ev(const struct in_event *e)
{
    kv("ev ", e->kind);
    kv(" ", e->flags);
    kv(" ", e->unit);
    kv(" ", e->mods);
    kv(" ", e->time);
    kv(" ", e->code);
    kv(" ", (uint16_t)e->x);
    kv(" ", (uint16_t)e->y);
    kv(" ", (uint8_t)e->z);
    kv(" ", e->ch);
    nl();
}

static void t1(unsigned n)
{
    struct tm_info ti;
    unsigned latch, i;
    unsigned long t0, t;

    ti.len = sizeof ti;
    tm_info(&ti);
    latch = (unsigned)(ti.via_hz / 1000u) - 2u;
    VIA(VIA_ACR) = (unsigned char)((VIA(VIA_ACR) & 0x3Fu) | 0x40u); /* free-running, no PB7 */
    VIA(VIA_T1LL) = (unsigned char)latch;
    VIA(VIA_T1LH) = (unsigned char)(latch >> 8);
    VIA(VIA_T1CL) = (unsigned char)latch;
    VIA(VIA_T1CH) = (unsigned char)(latch >> 8); /* started */
    sink = VIA(VIA_T1CL);
    t0 = tm_ms();
    for (i = 0; i < n; i++) {
        while (!(VIA(VIA_IFR) & 0x40u))
            ;
        sink = VIA(VIA_T1CL); /* the flag cleared */
    }
    t = tm_ms();
    kv("t1: n=", n);
    kv(" ms=", t - t0);
    nl();
}

static void run(char *a)
{
    char *path = word(&a), *s;
    unsigned e, code = 0, how = 0;

    for (s = a; *s; s++)
        if (*s == '|')
            *s = ';';
    e = proc_run(path, a, &code, &how);
    kv("run: e=", e);
    kv(" code=", code);
    kv(" how=", how);
    nl();
}

static void one(char *c)
{
    char *w = word(&c);
    unsigned e = 0, n = 0, i;

    if (is(w, "io")) {
        unsigned k = (unsigned)num(&c);
        e = in_open(k, (unsigned)num(&c));
        kv("io: e=", e);
    } else if (is(w, "ic")) {
        kv("ic: e=", in_close());
    } else if (is(w, "ie")) {
        e = in_enable((unsigned)num(&c), &n);
        kv("ie: e=", e);
        kv(" now=", n);
    } else if (is(w, "if")) {
        e = in_flush(&n);
        kv("if: e=", e);
        kv(" n=", n);
    } else if (is(w, "ir")) {
        unsigned max = (unsigned)num(&c);
        e = in_read(evs, max, (unsigned)num(&c), &n);
        kv("ir: e=", e);
        kv(" n=", n);
        nl();
        for (i = 0; !e && i < n; i++)
            ev(&evs[i]);
        return;
    } else if (is(w, "iw")) {
        unsigned ms = (unsigned)num(&c);
        unsigned long t0 = tm_ms();
        e = in_wait(ms, &n);
        kv("iw: e=", e);
        kv(" n=", n);
        kv(" ms=", (unsigned)(tm_ms() - t0));
    } else if (is(w, "is")) {
        struct in_status s;
        s.len = sizeof s;
        e = in_status(&s);
        kv("is: e=", e);
        kv(" own=", s.owner);
        kv(" k=", s.kinds);
        kv(" w=", s.waiting);
        kv(" lost=", s.lost);
        kv(" dev=", s.devices);
        kv(" pads=", s.pads);
        kv(" mods=", s.mods);
        kv(" mb=", s.mbuttons);
        kv(" game=", s.game);
        kv(" fl=", s.flags);
        kv(" pd=", s.paddle[0]);
    } else if (is(w, "ik")) {
        struct in_config k;
        k.which = (uint16_t)num(&c);
        k.repeat = (uint8_t)num(&c);
        k.layout = (uint8_t)num(&c);
        k.leds = (uint8_t)num(&c);
        k.mouse = (uint8_t)num(&c);
        k.maxx = (uint16_t)num(&c);
        k.maxy = (uint16_t)num(&c);
        e = in_config(&k);
        kv("ik: e=", e);
        kv(" r=", k.repeat);
        kv(" l=", k.layout);
        kv(" leds=", k.leds);
        kv(" m=", k.mouse);
        kv(" mx=", k.maxx);
        kv(" my=", k.maxy);
    } else if (is(w, "kc") || is(w, "k12")) {
        struct in_config k;
        unsigned which = (unsigned)num(&c), caps = (unsigned)num(&c);
        unsigned long a = (unsigned long)&k;
        k.which = 0;
        k.repeat = k.layout = k.leds = k.mouse = 0;
        k.maxx = k.maxy = 0;
        k.caps = 0;
        k.reserved = 0;
        e = in_config(&k); /* the settings now (every field in range: 0), then passed back */
        if (!e) {
            k.which = (uint16_t)which;
            k.caps = (uint8_t)caps;
            if (is(w, "k12")) {
                k.len = 12;
                e = os_call(IN_CONFIG, (unsigned)a, (unsigned)(a >> 16), 0);
            } else
                e = in_config(&k);
        }
        kv(w[1] == '1' ? "k12: e=" : "kc: e=", e);
        kv(" caps=", k.caps);
        kv(" leds=", k.leds);
    } else if (is(w, "cs")) {
        kv("cs: n=", (unsigned)con_status());
    } else if (is(w, "cg")) {
        kv("cg: c=", (unsigned)con_getc());
    } else if (is(w, "ms")) {
        kv("ms: ms=", tm_ms());
    } else if (is(w, "tk")) {
        kv("tk: tk=", tm_ticks());
    } else if (is(w, "sl")) {
        unsigned long t0 = tm_ms(), t;
        e = tm_sleep((unsigned)num(&c));
        t = tm_ms();
        kv("sl: e=", e);
        kv(" ms=", t - t0);
    } else if (is(w, "ti")) {
        struct tm_info t;
        t.len = sizeof t;
        e = tm_info(&t);
        kv("ti: e=", e);
        kv(" tick=", t.tick_ms);
        kv(" hz=", t.via_hz);
        kv(" own=", t.t1_owner);
    } else if (is(w, "to")) {
        kv("to: e=", tm_open((unsigned)num(&c)));
    } else if (is(w, "tc")) {
        kv("tc: e=", tm_close((unsigned)num(&c)));
    } else if (is(w, "t1")) {
        t1((unsigned)num(&c));
        return;
    } else if (is(w, "so")) {
        kv("so: e=", sio_open((unsigned)num(&c)));
    } else if (is(w, "sc")) {
        kv("sc: e=", sio_close((unsigned)num(&c)));
    } else if (is(w, "sf")) {
        struct sio_config f;
        f.len = sizeof f;
        f.port = (uint16_t)num(&c);
        f.baud = num(&c);
        f.bits = (uint8_t)num(&c);
        f.parity = (uint8_t)num(&c);
        f.stop = (uint8_t)num(&c);
        f.flow = (uint8_t)num(&c);
        kv("sf: e=", sio_config(&f));
    } else if (is(w, "sw")) {
        char *t = word(&c), *s = t;
        while (*s)
            s++;
        e = sio_write(SIO_COM2, t, (unsigned)(s - t), &n);
        kv("sw: e=", e);
        kv(" n=", n);
    } else if (is(w, "sb")) {
        unsigned k = (unsigned)num(&c);
        if (k > sizeof big)
            k = sizeof big;
        for (i = 0; i < k; i++)
            big[i] = (unsigned char)(i + (i >> 8));
        e = sio_write(SIO_COM2, big, k, &n);
        kv("sb: e=", e);
        kv(" n=", n);
    } else if (is(w, "sr")) {
        unsigned max = (unsigned)num(&c);
        if (max > sizeof bytes)
            max = sizeof bytes;
        e = sio_read(SIO_COM2, bytes, max, (unsigned)num(&c), &n);
        kv("sr: e=", e);
        kv(" n=", n);
        put(" d=");
        for (i = 0; !e && i < n; i++) {
            con_putc("0123456789ABCDEF"[bytes[i] >> 4]);
            con_putc("0123456789ABCDEF"[bytes[i] & 15u]);
        }
    } else if (is(w, "ss")) {
        struct sio_status s;
        s.len = sizeof s;
        s.port = (uint16_t)num(&c);
        e = sio_status(&s);
        kv("ss: e=", e);
        kv(" w=", s.waiting);
        kv(" err=", s.errors);
        kv(" msr=", s.msr);
        kv(" lsr=", s.lsr);
        kv(" fl=", s.flags);
    } else if (is(w, "run")) {
        run(c);
        return;
    } else if (is(w, "vo")) {
        kv("vo: e=", vid_open());
    } else if (is(w, "vc")) {
        kv("vc: e=", vid_close());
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
        put("devt: what is ");
        put(w);
    }
    nl();
}

int main(void)
{
    const char *a = proc_args();
    char *p = script, *c;
    unsigned i;

    for (i = 0; a[i] && i < sizeof script - 1; i++)
        script[i] = a[i];
    script[i] = 0;
    brkcode[0] = 0x00; /* BRK and its signature byte */
    brkcode[1] = 0x00;
    kv("devt: at go=", (unsigned long)&go);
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
    put("devt: end");
    nl();
    return 0;
}
