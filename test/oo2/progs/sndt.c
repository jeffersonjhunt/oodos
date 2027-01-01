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
 *                 (S12e: exit, fault and spin also open the input device for the card's events, INK_SOUND)
 *
 * S12e's (hw/future/s12e-loads-events.md): the loads from files and the card's events.
 *
 *   SNDT floads   WORK.IMG mounted as LW: (OOFS) and BLANKR.IMG as LC: (CP/M); on each, the MOD and BIG.SMP, a sample
 *                 of 80 KB (more than a program's bank), written here and loaded by SND_FLOAD; the MOD played (a
 *                 key), then the sample as an effect, its loop the last 16 KB, so it is heard only if they came (a key)
 *   SNDT ferrors  the refusals of SND_FLOAD (a length past the file, no bytes left, a handle not open, a command as
 *                 a load, junk the card refuses once every byte came), a key, then a MOD loaded from its file
 *   SNDT events   the input device opened for the card's events: a MOD of 400 ms played to its end (MOD_ENDED, its
 *                 time), MUSIC_THRESH, a stream's NEED and STREAM_ENDED; then INK_SOUND off: no event comes
 *   SNDT rderr    a read error part way through a load: SND.MOD and BIG.SMP written to LW:, LW: unmounted (its
 *                 cache written and dropped) and mounted again; a key (the test fails one of BIG.SMP's sectors on
 *                 the card); BIG.SMP loaded by SND_FLOAD, its error and the file's position said; a key; then the MOD
 *                 loaded from its file and played (a key)
 *
 * (OODOS 2.13, oodos issue 150)
 *
 *   SNDT many     open; small samples loaded until SND_LOAD refuses one ("sndt: many loaded N", the first and last
 *                 handles, and the refusal), then closed: SND_OBJECTS at once, E_FULL past them
 *
 * (OODOS 2.18, oodos issues 284 and 285) STREAM_OPEN's stream by snd_stream_open (checks, events); and SND_FLOAD that
 * returns at once (snd_fstart), each step with the card, the input device for its events, and BIG.SMP on LW:, then
 * a key ("sndt: NAME ready") before the load, whose transfer the test holds still (the card's DRQ) where it says:
 *
 *   SNDT nowait   the load started ("fstart E", its handle, its kb); a key; its SEV_LOADED (its object, status and
 *                 kb); the sample played (a key), freed, closed
 *   SNDT nwcmd    the load started; a key; VOLUME 90 while it moves; SND_FREE of its object, then whether its
 *                 SEV_LOADED came before the free's answer, and the answer
 *   SNDT nwsecond the load started; a key; a second no-wait load (E_BUSY), then a sample of 4 KB from memory by
 *                 SND_LOAD, its answer and handle; a key (the test reads both objects); freed, closed
 *   SNDT nwplace  the load started; a key; FS_SEEK to 0 and FS_READ of 16 bytes on its handle meanwhile; its
 *                 SEV_LOADED; a key (the test reads the object); then the file loaded again from 0, a key, and
 *                 FS_CLOSE of it while that load moves, whether its SEV_LOADED came before the close's answer
 *   SNDT nwrderr  SND.MOD and BIG.SMP, LW: unmounted and mounted again; a key (the test fails a sector); the load
 *                 started, its SEV_LOADED (status, object, kb), SND_FREE of its object after it; a key; the MOD loaded
 *                 from its file and played (a key)
 *   SNDT nwseek   the load started; a key; FS_SEEK of its file to 1,000; a key (the test lets the load run to its
 *                 end meanwhile); FS_READ of 16 bytes, whether they are BIG.SMP's from 1,000, and the position after
 *                 (kb's bytes: "seek position N"); its SEV_LOADED
 *   SNDT nwclose  the load started; a key; SND_CLOSE while it moves, its answer, the file's position after it, and
 *                 whether a SEV_LOADED came
 *   SNDT nwexit   the load started; a key; the program's end (exit code 5) while it moves
 *
 * No printf (the C library kept out): numbers by hand. */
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
typedef char ies_size[sizeof(struct in_sound) == sizeof(struct in_event) ? 1 : -1];

#define BIG 81920ul                     /* (S12e) BIG.SMP's bytes: 80 KB */
#define BIG_LOOP 65536ul                /*   its loop, the last 16 KB */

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
    s = 0;
    sayn("stream open", snd_stream_open(a, sizeof a, &s)); /* (2.18, oodos issue 284) its stream back */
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

/* ---- S12e: the loads from files, and the card's events ---- */

/* BIG.SMP's byte i (the test computes the same): a pattern each piece differs in, then a square wave of 32 bytes,
 * 8-bit signed, for the loop. */
static uint8_t big(unsigned long i)
{
    if (i >= BIG_LOOP)
        return (uint8_t)((i & 16u) ? 0x40 : 0xC0);
    return (uint8_t)(i ^ (i >> 8) ^ (i >> 16));
}

static char path[24];

/* path: VOL:NAME */
static const char *at(const char *vol, const char *name)
{
    unsigned i = 0;

    while (*vol)
        path[i++] = *vol++;
    path[i++] = ':';
    while (*name)
        path[i++] = *name++;
    path[i] = 0;
    return path;
}

/* The file made anew: n bytes, from mem if it isn't 0, else BIG.SMP's (big()). */
static void put_file(const char *p, const uint8_t *mem, unsigned long n)
{
    unsigned fh, k, done;
    unsigned long i = 0;

    check("create", fs_open(p, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &fh));
    while (i < n) {
        k = n - i > STREAM_CHUNK ? STREAM_CHUNK : (unsigned)(n - i);
        for (done = 0; done < k; done++) {
            unsigned long j = i + done;

            pcm[done] = mem ? mem[j] : big(j);
        }
        check("write", fs_write(fh, pcm, k, &done));
        i += k;
    }
    check("close", fs_close(fh));
}

static unsigned mount(const char *name, const char *image, unsigned cpm)
{
    struct fs_mount m;
    unsigned v;

    m.len = sizeof m;
    m.flags = cpm ? FSM_CPM : 0;
    m.path = image;
    m.name = name;
    m.user = 0;
    m.format = 0;
    return fs_mount(&m, &v);
}

static unsigned fopen_r(const char *p)
{
    unsigned fh;

    check("open file", fs_open(p, FSO_READ, &fh));
    return fh;
}

/* SAMPLE_LOAD's arguments, but for the handle and the length: signed, 8,000 Hz, its loop the last 16 KB. */
static void sample_args(uint8_t *a)
{
    unsigned i;

    for (i = 0; i < 18; i++)
        a[i] = 0;
    a[6] = 1;                           /* signed */
    a[8] = (uint8_t)8000u;
    a[9] = (uint8_t)(8000u >> 8);
    a[12] = 1;                          /* loop start 65,536 */
    a[14] = (uint8_t)BIG;               /* loop end 81,920 */
    a[15] = (uint8_t)(BIG >> 8);
    a[16] = (uint8_t)(BIG >> 16);
}

/* Effect 0 the sample h, looped, held 5 s; played on the ES5503. */
static void play_sample(unsigned h)
{
    uint8_t d[13];
    uint8_t p[7];
    uint8_t v;
    unsigned i, n = 1;

    for (i = 0; i < sizeof d; i++)
        d[i] = 0;
    d[0] = 0;                           /* effect 0, */
    d[1] = 1;                           /*   a sample's */
    d[2] = (uint8_t)h;
    d[3] = (uint8_t)(h >> 8);
    d[6] = 1;                           /* looped */
    d[9] = (uint8_t)5000u;              /* held 5 s */
    d[10] = (uint8_t)(5000u >> 8);
    check("effect", snd_cmd(SOP_EFFECT_DEF, d, sizeof d, 0, 0));
    for (i = 0; i < sizeof p; i++)
        p[i] = 0;
    p[1] = 255;                         /* its volume, */
    p[2] = 128;                         /*   the middle */
    p[3] = 1;                           /* its priority */
    check("play effect", snd_cmd(SOP_PLAY, p, sizeof p, &v, &n));
}

static void floads(void)
{
    static const char *const vols[2] = { "LW", "LC" };
    uint8_t a[18];
    uint8_t r[8];
    unsigned v, fh, h;
    unsigned long n, pos;

    check("open", snd_open());
    sayn("mount LW", mount("LW", "WORK.IMG", 0));
    sayn("mount LC", mount("LC", "BLANKR.IMG", 1));
    make_mod();
    for (v = 0; v < 2; v++) {
        con_puts("sndt: on ");
        con_puts(vols[v]);
        con_puts("\r\n");
        put_file(at(vols[v], "SND.MOD"), mod, MOD_BYTES);
        put_file(at(vols[v], "BIG.SMP"), 0, BIG);
        fh = fopen_r(at(vols[v], "SND.MOD"));
        check("fload mod", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, r, &n));
        check("close file", fs_close(fh));
        sayn("mod bytes", (unsigned)n);
        sayn("mod patterns", r[2]);
        check("play", mod_play(h));
        wait_key("file mod playing");
        check("stop", snd_cmd(SOP_MOD_STOP, 0, 0, 0, 0));
        check("free", snd_free(h));
        fh = fopen_r(at(vols[v], "BIG.SMP"));
        sample_args(a);
        check("fload sample", snd_fload(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, &h, 0, &n));
        sayn("sample kb", (unsigned)(n >> 10));
        check("seek", fs_seek(fh, 0, FSS_CUR, &pos));
        say(pos == BIG ? "position at the end yes" : "position at the end no");
        check("close file", fs_close(fh));
        sayn("sample handle", h);
        play_sample(h);
        wait_key("file sample playing");
        check("voices", snd_cmd(SOP_VOICE_STOP, a + 7, 1, 0, 0)); /* (a[7] 0: every voice) */
        check("free", snd_free(h));
    }
    check("close", snd_close());
    say("floads done");
}

static void ferrors(void)
{
    uint8_t a[18];
    unsigned fh, h, e;
    unsigned long n;

    check("open", snd_open());
    check("mount", mount("LW", "WORK.IMG", 0));
    make_mod();
    put_file(at("LW", "SND.MOD"), mod, MOD_BYTES);
    for (e = 0; e < sizeof junk; e++)
        junk[e] = 0;
    put_file(at("LW", "JUNK.BIN"), junk, sizeof junk);
    fh = fopen_r(at("LW", "SND.MOD"));
    sayn("past the end", snd_fload(SOP_MOD_LOAD, a, 0, fh, MOD_BYTES + 1ul, &h, 0, &n));
    check("seek", fs_seek(fh, 0, FSS_END, &n));
    sayn("at the end", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    check("close file", fs_close(fh));
    sayn("not open", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    sayn("not a load", snd_fload(SOP_MOD_PLAY, a, 0, fh, 0, &h, 0, &n));
    fh = fopen_r(at("LW", "JUNK.BIN"));
    sayn("junk", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    check("close file", fs_close(fh));
    wait_key("errors done");
    fh = fopen_r(at("LW", "SND.MOD"));
    sayn("after them", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    check("close file", fs_close(fh));
    check("play", mod_play(h));
    wait_key("after playing");
    check("close", snd_close());
    say("ferrors done");
}

/* A read error part way through a load: BIG.SMP's sectors aren't in the cache, so the one the test fails is read
 * from the card. */
static void rderr(void)
{
    uint8_t a[18];
    unsigned fh, h;
    unsigned long n, pos;

    check("open", snd_open());
    check("mount", mount("LW", "WORK.IMG", 0));
    make_mod();
    put_file(at("LW", "SND.MOD"), mod, MOD_BYTES);
    put_file(at("LW", "BIG.SMP"), 0, BIG);
    check("unmount", fs_unmount("LW"));
    check("mount again", mount("LW", "WORK.IMG", 0));
    wait_key("rderr ready");
    fh = fopen_r(at("LW", "BIG.SMP"));
    sample_args(a);
    h = 0;
    sayn("rderr load", snd_fload(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, &h, 0, &n));
    check("seek", fs_seek(fh, 0, FSS_CUR, &pos));
    sayn("rderr position kb", (unsigned)(pos >> 10));
    check("close file", fs_close(fh));
    wait_key("rderr failed");
    fh = fopen_r(at("LW", "SND.MOD"));
    sayn("rderr after", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    check("close file", fs_close(fh));
    check("play", mod_play(h));
    wait_key("rderr playing");
    check("close", snd_close());
    say("rderr done");
}

/* The next IEK_SOUND event of the card's kind `want` into *ev, `limit` ms at most: 1, or 0 if none came. Other
 * kinds of event are counted in *others. */
static int next_ev(unsigned want, struct in_sound *ev, unsigned limit, unsigned *others)
{
    unsigned got;

    for (;;) {
        check("read", in_read((struct in_event *)ev, 1, 0, &got));
        if (got) {
            if (ev->kind != IEK_SOUND)
                ++*others;
            else if (ev->event == want)
                return 1;
            continue;
        }
        if (!limit)
            return 0;
        check("sleep", tm_sleep(10));
        limit = limit > 10u ? limit - 10u : 0;
    }
}

static unsigned word(const uint8_t *d)
{
    return d[0] | (unsigned)d[1] << 8;
}

static unsigned events_stream(void)
{
    uint8_t a[15];
    unsigned i, s = 0;

    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[3] = 0x40;                        /* 8,000 Hz */
    a[4] = 0x1F;
    a[6] = (uint8_t)STREAM_RING;
    a[7] = (uint8_t)(STREAM_RING >> 8);
    a[11] = (uint8_t)(STREAM_CHUNK >> 8);
    check("stream open", snd_stream_open(a, sizeof a, &s)); /* (2.18) */
    return s;
}

static void events(void)
{
    struct in_sound ev;
    struct in_status st;
    uint8_t a[11];
    unsigned h, s, i, others = 0, n;
    unsigned long t0, t1;

    check("open", snd_open());
    sayn("input open", in_open(INK_SOUND, 0));
    h = load_mod(0);
    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[0] = (uint8_t)h;
    a[1] = (uint8_t)(h >> 8);
    a[5] = (uint8_t)400u;               /* 400 ms, then its end */
    a[6] = (uint8_t)(400u >> 8);
    t0 = tm_ms();
    check("play", snd_cmd(SOP_MOD_PLAY, a, sizeof a, 0, 0));
    if (next_ev(SEV_MOD_ENDED, &ev, 3000, &others)) {
        sayn("mod ended after", (unsigned)(ev.time - t0));
        sayn("mod ended mod", word(ev.data) == h);
        sayn("mod ended status", ev.status);
    } else
        say("no mod ended");
    i = 1;
    sayn("music thresh", snd_cmd(SOP_MUSIC_THRESH, &i, 1, 0, 0));
    t1 = tm_ms();
    s = events_stream();
    if (next_ev(SEV_NEED, &ev, 2000, &others)) {
        sayn("need stream", word(ev.data) == s);
        sayn("need time", ev.time >= t1 && ev.time <= tm_ms());
        sayn("need room", (word(ev.data + 2) | (unsigned long)word(ev.data + 4) << 16) >= STREAM_CHUNK);
    } else
        say("no need");
    for (i = 0; i < STREAM_CHUNK; i++)
        pcm[i] = (uint8_t)((i & 16u) ? 0x40 : 0xC0);
    a[0] = (uint8_t)s;
    a[1] = (uint8_t)(s >> 8);
    check("stream data", snd_load(SOP_STREAM_DATA, a, 2, pcm, STREAM_CHUNK, &n, 0));
    check("stream end", snd_cmd(SOP_STREAM_END, a, 2, 0, 0));
    if (next_ev(SEV_STREAM_ENDED, &ev, 3000, &others))
        sayn("stream ended", word(ev.data) == s);
    else
        say("no stream ended");
    check("stream close", snd_cmd(SOP_STREAM_CLOSE, a, 2, 0, 0));
    sayn("others", others);
    /* INK_SOUND off: the MOD played to its end again, and nothing queued. */
    check("enable", in_enable(0, &n));
    check("flush", in_flush(&n));
    a[0] = (uint8_t)h;
    a[1] = (uint8_t)(h >> 8);
    a[5] = (uint8_t)200u;
    a[6] = 0;
    check("play", snd_cmd(SOP_MOD_PLAY, a, sizeof a, 0, 0));
    check("sleep", tm_sleep(500));
    st.len = sizeof st;
    check("status", in_status(&st));
    sayn("not opted waiting", st.waiting);
    check("input close", in_close());
    check("close", snd_close());
    say("events done");
}

/* ---- (OODOS 2.18, oodos issue 285) SND_FLOAD that returns at once ---- */

/* The card, the input device for its events, BIG.SMP on LW: (and, with mod, SND.MOD, then LW: unmounted and mounted
 * again, so BIG.SMP's sectors are read from the card), BIG.SMP open; then "sndt: NAME ready" and a key. */
static unsigned nw_setup(const char *name, int mod_too)
{
    unsigned fh;

    check("open", snd_open());
    check("input", in_open(INK_SOUND, 0));
    check("mount", mount("LW", "WORK.IMG", 0));
    put_file(at("LW", "BIG.SMP"), 0, BIG);
    if (mod_too) {
        make_mod();
        put_file(at("LW", "SND.MOD"), mod, MOD_BYTES);
        check("unmount", fs_unmount("LW"));
        check("mount again", mount("LW", "WORK.IMG", 0));
    }
    fh = fopen_r(at("LW", "BIG.SMP"));
    con_puts("sndt: ");
    con_puts(name);
    con_puts(" ready\r\n");
    con_getc();
    return fh;
}

/* BIG.SMP's sample from fh's position by snd_fstart (its arguments on the stack, gone when it returns): said
 * ("fstart E", "fstart kb N"); its answer. */
static unsigned nw_start(unsigned fh, unsigned *h)
{
    uint8_t a[18];
    unsigned long n = 0;
    unsigned e;

    sample_args(a);
    e = snd_fstart(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, h, &n);
    sayn("fstart", e);
    sayn("fstart kb", (unsigned)(n >> 10));
    return e;
}

static unsigned long ev_bytes(const struct in_sound *ev)
{
    return word(ev->data + 2) | (unsigned long)word(ev->data + 4) << 16;
}

static void nw_end(const char *name)
{
    check("input close", in_close());
    check("close", snd_close());
    check("unmount", fs_unmount("LW"));
    con_puts("sndt: ");
    con_puts(name);
    con_puts(" done\r\n");
}

static void nowait(void)
{
    struct in_sound ev;
    uint8_t a[1];
    unsigned fh, h = 0, others = 0;

    fh = nw_setup("nowait", 0);
    check("fstart", nw_start(fh, &h));
    sayn("fstart handle", h);
    wait_key("nowait returned");
    if (next_ev(SEV_LOADED, &ev, 5000, &others)) {
        sayn("loaded object", word(ev.data) == h);
        sayn("loaded status", ev.status);
        sayn("loaded kb", (unsigned)(ev_bytes(&ev) >> 10));
    } else
        say("no loaded");
    check("close file", fs_close(fh));
    play_sample(h);
    wait_key("nowait playing");
    a[0] = 0;
    check("voices", snd_cmd(SOP_VOICE_STOP, a, 1, 0, 0)); /* (0: every voice) */
    check("free", snd_free(h));
    nw_end("nowait");
}

static void nwcmd(void)
{
    struct in_sound ev;
    unsigned fh, h = 0, others = 0, e;

    fh = nw_setup("nwcmd", 0);
    check("fstart", nw_start(fh, &h));
    wait_key("nwcmd held");
    sayn("volume during", two(SOP_VOLUME, 90, 90));
    say("free next");
    e = snd_free(h);
    sayn("loaded before free", next_ev(SEV_LOADED, &ev, 0, &others));
    sayn("free", e);
    check("close file", fs_close(fh));
    nw_end("nwcmd");
}

static void nwsecond(void)
{
    uint8_t a[18];
    unsigned fh, fh2, h = 0, h2 = 0, i;

    fh = nw_setup("nwsecond", 0);
    fh2 = fopen_r(at("LW", "BIG.SMP"));
    check("fstart", nw_start(fh, &h));
    wait_key("nwsecond held");
    sample_args(a);
    sayn("second fstart", snd_fstart(SOP_SAMPLE_LOAD, a, sizeof a, fh2, 0, &h2, 0));
    for (i = 0; i < STREAM_CHUNK; i++)
        pcm[i] = (uint8_t)(i * 7u + 3u);
    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[6] = 1;                           /* signed */
    a[8] = (uint8_t)8000u;              /* 8,000 Hz; no loop */
    a[9] = (uint8_t)(8000u >> 8);
    say("load next");
    sayn("memory load", snd_load(SOP_SAMPLE_LOAD, a, sizeof a, pcm, STREAM_CHUNK, &h2, 0));
    sayn("memory handle", h2);
    sayn("file handle", h);
    wait_key("nwsecond loaded");
    check("free", snd_free(h));
    check("free", snd_free(h2));
    check("close file", fs_close(fh));
    check("close file", fs_close(fh2));
    nw_end("nwsecond");
}

static void nwplace(void)
{
    struct in_sound ev;
    uint8_t b[16];
    unsigned fh, h = 0, h2 = 0, others = 0, done, e;
    unsigned long pos;

    fh = nw_setup("nwplace", 0);
    check("fstart", nw_start(fh, &h));
    wait_key("nwplace held");
    sayn("seek during", fs_seek(fh, 0, FSS_SET, &pos));
    sayn("read during", fs_read(fh, b, sizeof b, &done));
    say("reads done");
    if (next_ev(SEV_LOADED, &ev, 5000, &others))
        sayn("loaded status", ev.status);
    else
        say("no loaded");
    sayn("place handle", h);
    wait_key("nwplace loaded");
    check("free", snd_free(h));
    check("seek", fs_seek(fh, 0, FSS_SET, &pos));
    check("fstart", nw_start(fh, &h2));
    wait_key("nwplace held again");
    say("close next");
    e = fs_close(fh);
    sayn("loaded before close", next_ev(SEV_LOADED, &ev, 0, &others));
    sayn("file close", e);
    check("free", snd_free(h2));
    nw_end("nwplace");
}

static void nwseek(void)
{
    struct in_sound ev;
    uint8_t b[16];
    unsigned fh, h = 0, others = 0, done, i, own = 1;
    unsigned long pos;

    fh = nw_setup("nwseek", 0);
    check("fstart", nw_start(fh, &h));
    wait_key("nwseek held");
    sayn("seek during", fs_seek(fh, 1000, FSS_SET, &pos));
    wait_key("nwseek seeked");
    sayn("read after", fs_read(fh, b, sizeof b, &done));
    if (done != sizeof b)
        own = 0;
    for (i = 0; i < done; i++)
        if (b[i] != big(1000ul + i))
            own = 0;
    sayn("own bytes", own);
    check("seek", fs_seek(fh, 0, FSS_CUR, &pos));
    sayn("seek position", (unsigned)pos);
    if (next_ev(SEV_LOADED, &ev, 5000, &others))
        sayn("loaded status", ev.status);
    else
        say("no loaded");
    check("free", snd_free(h));
    check("close file", fs_close(fh));
    nw_end("nwseek");
}

static void nwrderr(void)
{
    struct in_sound ev;
    uint8_t a[1];
    unsigned fh, h = 0, others = 0;
    unsigned long n;

    fh = nw_setup("nwrderr", 1);
    check("fstart", nw_start(fh, &h));
    if (next_ev(SEV_LOADED, &ev, 5000, &others)) {
        sayn("loaded status", ev.status);
        sayn("loaded object", word(ev.data) == h);
        sayn("loaded kb", (unsigned)(ev_bytes(&ev) >> 10));
    } else
        say("no loaded");
    sayn("free after", snd_free(h));
    check("close file", fs_close(fh));
    wait_key("nwrderr failed");
    fh = fopen_r(at("LW", "SND.MOD"));
    a[0] = 0;
    sayn("nwrderr after", snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &h, 0, &n));
    check("close file", fs_close(fh));
    check("play", mod_play(h));
    wait_key("nwrderr playing");
    nw_end("nwrderr");
}

static void nwclose(void)
{
    struct in_sound ev;
    unsigned fh, h = 0, others = 0, e;
    unsigned long pos;

    fh = nw_setup("nwclose", 0);
    check("fstart", nw_start(fh, &h));
    wait_key("nwclose held");
    say("close next");
    e = snd_close();
    sayn("close", e);
    check("seek", fs_seek(fh, 0, FSS_CUR, &pos));
    sayn("close position kb", (unsigned)(pos >> 10));
    sayn("loaded after close", next_ev(SEV_LOADED, &ev, 0, &others));
    check("close file", fs_close(fh));
    check("input close", in_close());
    check("unmount", fs_unmount("LW"));
    say("nwclose done");
}

static void nwexit(void)
{
    unsigned fh, h = 0;

    fh = nw_setup("nwexit", 0);
    check("fstart", nw_start(fh, &h));
    wait_key("nwexit held");
    os_exit(5);
}

/* (2.13) Samples of 64 bytes loaded until one is refused, then the card closed (its objects freed). */
static void many(void)
{
    uint8_t a[18];
    unsigned h, i, e, first = 0, last = 0;

    for (i = 0; i < 64; i++)
        pcm[i] = (uint8_t)((i & 16u) ? 0x40 : 0xC0);
    for (i = 0; i < sizeof a; i++)
        a[i] = 0;
    a[6] = 1;                           /* signed */
    a[8] = (uint8_t)8000u;              /* 8,000 Hz; no loop */
    a[9] = (uint8_t)(8000u >> 8);
    check("open", snd_open());
    for (i = 0;; i++) {
        e = snd_load(SOP_SAMPLE_LOAD, a, sizeof a, pcm, 64, &h, 0);
        if (e)
            break;
        if (i == 0)
            first = h;
        last = h;
    }
    sayn("many loaded", i);
    sayn("many first", first);
    sayn("many last", last);
    sayn("many refused", e);
    check("close", snd_close());
    say("many done");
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
    else if (same(a, "floads"))
        floads();
    else if (same(a, "ferrors"))
        ferrors();
    else if (same(a, "events"))
        events();
    else if (same(a, "rderr"))
        rderr();
    else if (same(a, "many"))
        many();
    else if (same(a, "nowait"))
        nowait();
    else if (same(a, "nwcmd"))
        nwcmd();
    else if (same(a, "nwsecond"))
        nwsecond();
    else if (same(a, "nwplace"))
        nwplace();
    else if (same(a, "nwseek"))
        nwseek();
    else if (same(a, "nwrderr"))
        nwrderr();
    else if (same(a, "nwclose"))
        nwclose();
    else if (same(a, "nwexit"))
        nwexit();
    else if (same(a, "exit") || same(a, "fault") || same(a, "spin")) {
        check("open", snd_open());
        check("input", in_open(INK_SOUND, 0)); /* (S12e) the card's events too */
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
            ((void (*)(void))(unsigned long)brk)(); /* (through an integer: code isn't data) */
        }
        for (;;)
            ;
    } else
        say("info, bell, play, checks, floads, ferrors, events, rderr, many, nowait, nwcmd, nwsecond, nwplace, "
            "nwseek, nwrderr, nwclose, nwexit, exit, fault or spin");
    return 0;
}
