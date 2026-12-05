/* sndt.c: S12c's sound program (hw/future/s12c-sound.md, "The tests"): group $11's calls from C, run from the shell
 * as SNDT with a word saying what to do. Each step says "sndt: <what>" on the console and, where the test listens to
 * the card, waits for a key first. Its music is its own: a one-pattern MOD made here at run time, one looped square
 * wave of 32 bytes on two channels (no one else's samples or song).
 *
 *   SNDT info     SND_INFO's record said, and SND_OPEN's answer (E_NODEV with no card), then closed
 *   SNDT bell     a BEL on the console: the card's bell
 *   SNDT play     open; the MOD loaded (its results said) and played, looping; a key; its status read twice 300 ms
 *                 apart ("advancing yes"); the volume set to 100 and 50; a key; LEVELS read; stopped, freed, closed
 *   SNDT checks   the refusals and the object rules, each said as "sndt: NAME E": before the open, a second open, a
 *                 child's (E_BUSY), operations not allowed, a load of nothing and of junk, objects not the caller's,
 *                 a stream opened, fed, ended and closed
 *   SNDT child    the child's: its open, a command needing the card, a status read, its info
 *   SNDT exit     open, the volume 80, the MOD's source muted (MIX), the MOD playing ("sndt: held N"), a key, then the
 *                 end without a close, its exit code 5
 *   SNDT fault    the same, then BRK
 *   SNDT spin     the same but no key: a loop until Break
 *
 * No printf (vbcc's library kept out): numbers by hand. */
#include "os.h"

#define MOD_BYTES (1084u + 1024u + 32u) /* the header, one pattern, one sample */
#define SAMPLE_WORDS 16u
#define PERIOD 428u                     /* C-2: 3,546,895 / 428 = 8,287 Hz, the square 259 Hz */
#define STREAM_RING 8192ul
#define STREAM_CHUNK 4096u

/* os.h's blocks are os.inc's, byte for byte (SNI_SIZE and the rest): a size that differs doesn't compile. */
typedef char sni_size[sizeof(struct snd_info) == 32 ? 1 : -1];
typedef char snl_size[sizeof(struct snd_load) == 26 ? 1 : -1];
typedef char snc_size[sizeof(struct snd_cmd) == 16 ? 1 : -1];

static uint8_t mod[MOD_BYTES];
static uint8_t junk[64];
static uint8_t pcm[STREAM_CHUNK];

static void putn(unsigned n)
{
    char b[6];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        con_putc(b[--i]);
}

static void say(const char *what)
{
    con_puts("sndt: ");
    con_puts(what);
    con_puts("\r\n");
}

static void sayn(const char *what, unsigned n)
{
    con_puts("sndt: ");
    con_puts(what);
    con_putc(' ');
    putn(n);
    con_puts("\r\n");
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* Stop with the error: said, and the program's end with code 1. */
static void check(const char *what, unsigned e)
{
    if (e) {
        sayn(what, e);
        os_exit(1);
    }
}

static void wait_key(const char *what)
{
    say(what);
    con_getc();
}

/* The MOD: a ProTracker file of 31 samples (tag M.K.), one position, one pattern; sample 1 a square wave looped
 * whole, struck at row 0 on channels 1 (left) and 2 (right). */
static void make_mod(void)
{
    unsigned i;
    uint8_t *s = mod + 20;              /* sample 1's header, after the title */
    uint8_t *row;

    for (i = 0; i < MOD_BYTES; i++)
        mod[i] = 0;
    mod[0] = 'S';
    mod[1] = 'N';
    mod[2] = 'D';
    mod[3] = 'T';
    s[22] = 0;                          /* its length in words, big-endian */
    s[23] = SAMPLE_WORDS;
    s[24] = 0;                          /* finetune */
    s[25] = 64;                         /* volume */
    s[26] = 0;                          /* the loop from word 0, */
    s[27] = 0;
    s[28] = 0;                          /*   the whole sample */
    s[29] = SAMPLE_WORDS;
    mod[950] = 1;                       /* the song: one position, */
    mod[951] = 0;                       /*   restarting at 0, */
    mod[952] = 0;                       /*   pattern 0 */
    mod[1080] = 'M';
    mod[1081] = '.';
    mod[1082] = 'K';
    mod[1083] = '.';
    row = mod + 1084;                   /* pattern 0's row 0: four channels of 4 bytes */
    for (i = 0; i < 2; i++) {
        row[i * 4 + 0] = (uint8_t)(PERIOD >> 8);        /* sample 1's high nibble 0, the period's top */
        row[i * 4 + 1] = (uint8_t)(PERIOD & 0xFFu);
        row[i * 4 + 2] = 0x10;                          /* sample 1's low nibble; no effect */
        row[i * 4 + 3] = 0;
    }
    for (i = 0; i < SAMPLE_WORDS * 2u; i++)             /* 8-bit signed: half high, half low */
        mod[1084u + 1024u + i] = (uint8_t)(i < SAMPLE_WORDS ? 0x40 : 0xC0);
}

/* The MOD loaded: its handle. */
static unsigned load_mod(int tell)
{
    uint8_t a[6];
    uint8_t r[8];
    unsigned h;

    make_mod();
    check("load", snd_load(SOP_MOD_LOAD, a, 0, mod, MOD_BYTES, &h, r));
    if (tell) {
        sayn("mod samples", r[0]);
        sayn("mod positions", r[1]);
        sayn("mod patterns", r[2]);
    }
    return h;
}

static unsigned mod_play(unsigned h)
{
    uint8_t a[11];
    unsigned i;

    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[0] = (uint8_t)h;
    a[1] = (uint8_t)(h >> 8);
    a[3] = SMF_LOOP;
    return snd_cmd(SOP_MOD_PLAY, a, sizeof a, 0, 0);
}

static unsigned two(unsigned op, unsigned x, unsigned y)
{
    uint8_t a[2];

    a[0] = (uint8_t)x;
    a[1] = (uint8_t)y;
    return snd_cmd(op, a, 2, 0, 0);
}

/* MOD_STATUS: its state, and its ms played into *ms. */
static unsigned mod_status(unsigned long *ms)
{
    uint8_t b[SNR_MODSTATUS];
    unsigned n = sizeof b;

    check("status", snd_cmd(SOP_MOD_STATUS, 0, 0, b, &n));
    if (n != SNR_MODSTATUS)
        sayn("status length", n);
    *ms = b[10] | (unsigned long)b[11] << 8 | (unsigned long)b[12] << 16 | (unsigned long)b[13] << 24;
    return b[0];
}

static void info(void)
{
    struct snd_info v;
    unsigned i, fit = 1;

    v.len = sizeof v;
    check("info", snd_info(&v));
    sayn("info length", v.len);
    sayn("flags", v.flags);
    sayn("id", v.id);
    sayn("fw major", v.fw_major);
    sayn("memsize", v.memsize);
    if (v.free == 0 || v.free > v.store)
        fit = 0;
    sayn("store fits", fit);
    sayn("mod channels", v.cls[7]);
    v.len = 4;                          /* a short room: filled to it */
    check("info", snd_info(&v));
    sayn("short length", v.len);
    i = snd_open();
    sayn("open", i);
    if (!i)
        check("close", snd_close());
    say("info done");
}

static void play(void)
{
    unsigned h, n, st;
    unsigned long a, b;
    uint8_t lv[SNR_LEVELS];

    check("open", snd_open());
    h = load_mod(1);
    sayn("mod handle", h);
    check("play", mod_play(h));
    wait_key("playing");
    st = mod_status(&a);
    sayn("state", st);
    check("sleep", tm_sleep(300));
    mod_status(&b);
    say(b > a ? "advancing yes" : "advancing no");
    check("volume", two(SOP_VOLUME, 100, 50));
    wait_key("volume");
    n = sizeof lv;
    check("levels", snd_cmd(SOP_LEVELS, 0, 0, lv, &n));
    sayn("levels", n);
    check("stop", snd_cmd(SOP_MOD_STOP, 0, 0, 0, 0));
    sayn("stopped", mod_status(&a));
    check("free", snd_free(h));
    check("close", snd_close());
    say("closed");
}

static void checks(void)
{
    struct snd_info v;
    unsigned h, s, code, how, n, i;
    uint8_t a[15];
    uint8_t res[SNR_SSTATUS];

    sayn("before cmd", snd_cmd(SOP_MOD_STOP, 0, 0, 0, 0));
    sayn("before load", snd_load(SOP_MOD_LOAD, a, 0, mod, MOD_BYTES, &h, 0));
    sayn("before close", snd_close());
    sayn("before status", snd_cmd(SOP_MOD_STATUS, 0, 0, 0, 0));      /* reading the card's state: anyone */
    check("open", snd_open());
    sayn("second open", snd_open());
    v.len = sizeof v;
    check("info", snd_info(&v));
    sayn("open flags", v.flags);
    check("proc", proc_run("SYSTEM:/System/Commands/SNDT.816", "child", &code, &how));
    sayn("child code", code);
    sayn("bell op", snd_cmd(0x61u, 0, 0, 0, 0));        /* BELL: the console's */
    sayn("load op", snd_cmd(SOP_MOD_LOAD, 0, 0, 0, 0)); /* a load: SND_LOAD's */
    sayn("cmd as load", snd_load(SOP_MOD_PLAY, a, 0, mod, MOD_BYTES, &h, 0));
    sayn("load nothing", snd_load(SOP_MOD_LOAD, a, 0, mod, 0, &h, 0));
    h = load_mod(0);
    for (i = 0; i < sizeof junk; i++)
        junk[i] = 0;
    sayn("load junk", snd_load(SOP_MOD_LOAD, a, 0, junk, sizeof junk, &s, 0));
    sayn("free not mine", snd_free(SND_OBJ_FIRST + 31u));
    sayn("free not an object", snd_free(0x0042u));
    sayn("play bad handle", mod_play(SND_OBJ_FIRST + 30u));
    check("play", mod_play(h));
    sayn("free playing", snd_free(h));
    sayn("free again", snd_free(h));
    /* A stream: the kernel's handle, its data by SND_LOAD, closed by SND_CMD. */
    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[3] = 0x40;                        /* 8,000 Hz */
    a[4] = 0x1F;
    a[6] = (uint8_t)STREAM_RING;
    a[7] = (uint8_t)(STREAM_RING >> 8);
    a[11] = (uint8_t)(STREAM_CHUNK >> 8);
    for (i = 0; i < STREAM_CHUNK; i++)
        pcm[i] = (uint8_t)((i & 16u) ? 0x40 : 0xC0);
    {
        struct snd_cmd b;               /* (os_call itself: A, the new stream, back) */
        struct os_regs r;
        unsigned long p = (unsigned long)&b;

        b.len = sizeof b;
        b.op = SOP_STREAM_OPEN;
        b.arglen = sizeof a;
        b.args = a;
        b.res = 0;
        b.reslen = 0;
        sayn("stream open", os_call(SND_CMD, (unsigned)p, (unsigned)(p >> 16), &r));
        s = r.a;
    }
    sayn("stream handle", s);
    a[0] = (uint8_t)s;
    a[1] = (uint8_t)(s >> 8);
    sayn("stream data", snd_load(SOP_STREAM_DATA, a, 2, pcm, STREAM_CHUNK, &n, 0));
    sayn("stream end", snd_cmd(SOP_STREAM_END, a, 2, 0, 0));
    n = sizeof res;
    sayn("stream status", snd_cmd(SOP_STREAM_STATUS, a, 2, res, &n));
    sayn("stream status length", n);
    sayn("stream close", snd_cmd(SOP_STREAM_CLOSE, a, 2, 0, 0));
    sayn("stream gone", snd_free(s));
    check("close", snd_close());
    sayn("closed cmd", snd_cmd(SOP_MOD_STOP, 0, 0, 0, 0));
    say("checks done");
}

static void child(void)
{
    struct snd_info v;

    sayn("child open", snd_open());
    sayn("child volume", two(SOP_VOLUME, 1, 1));
    sayn("child status", snd_cmd(SOP_MOD_STATUS, 0, 0, 0, 0));
    v.len = sizeof v;
    check("child info", snd_info(&v));
    sayn("child flags", v.flags);
    os_exit(7);
}

int main(void)
{
    const char *a = proc_args();
    unsigned h;

    if (same(a, "info"))
        info();
    else if (same(a, "bell")) {
        con_putc(7);
        say("rang");
    } else if (same(a, "play"))
        play();
    else if (same(a, "checks"))
        checks();
    else if (same(a, "child"))
        child();
    else if (same(a, "exit") || same(a, "fault") || same(a, "spin")) {
        check("open", snd_open());
        check("volume", two(SOP_VOLUME, 80, 80));
        check("mix", two(SOP_MIX, SSRC_MOD, 0));
        h = load_mod(0);
        check("play", mod_play(h));
        sayn("held", h);
        if (!same(a, "spin"))
            con_getc();                 /* the test looks at the card meanwhile */
        if (same(a, "exit"))
            os_exit(5);
        if (same(a, "fault")) {
            static const unsigned char brk[2] = { 0, 0 };
            ((void (*)(void))brk)();
        }
        for (;;)
            ;
    } else
        say("info, bell, play, checks, exit, fault or spin");
    return 0;
}
