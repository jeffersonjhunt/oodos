/* cardw.c: (P6c, hw/future/p6.md, section 8) CARDW.816 T SCRIPT: the video and sound cards' calls by a script, for
 * test_oo2_wait's P6c cases (the cards' locks, their replies and their loads asleep, the bell during a load). T is
 * its tag, a letter: every line it writes starts "cw T: ", whole, by one CON_WRITE. It first says where its `go` byte
 * is ("cw T: at go=XXXXXX"); then the script's commands, ';' between them, each a word and its arguments in decimal:
 *
 *   go N           "cw T: sync N", then it waits until the test has written N there
 *   vopen          VID_OPEN and a 640 x 480 I8 surface (cleared, mappable): "vopen e=E s=S"
 *   vsync N        VID_DRAW's VOP_VSYNC N times: "vsync e=E n=N"
 *   vspin N        (oodos issue 75) VOP_VSYNC again and again until the test has written N to `go` (or an error):
 *                  "vspin e=E n=COUNT"
 *   vclose         VID_CLOSE: "vclose e=E"
 *   vinfo          VID_INFO: "vinfo e=E f=FLAGS o=OWNER"
 *   mk PATH KB     PATH made anew, KB kilobytes of pat() (below), then "mk e=E"
 *   vfl PATH       the surface filled from PATH by VID_FLOAD (to its end): "vfl e=E kb=K s=S"
 *   sopen          SND_OPEN: "sopen e=E"
 *   sfl PATH       PATH loaded by SND_FLOAD as a sample (signed, 8,000 Hz, its loop its last 16 KB): "sfl e=E kb=K
 *                  h=H"
 *   sclose         SND_CLOSE: "sclose e=E"
 *   sinfo          SND_INFO: "sinfo e=E f=FLAGS o=OWNER id=ID"
 *   sspin PATH N   (oodos issue 75) PATH loaded by SND_FLOAD as sfl does, and the sample freed, again and again
 *                  until the test has written N to `go` (or an error): "sspin e=E n=COUNT"
 *   bell N         N lines "cw T: bell K" with a BEL before each CR LF, one CON_WRITE each
 *
 * Then "cw T: end". Byte i of a file mk makes is (i ^ (i >> 8) ^ (i >> 16) ^ 0x5A) & 255; the test checks the
 * surface's and the sample's bytes on the cards against it. No printf: numbers by hand. */
#include "os.h"

#define PIECE 4096u
#define W 640u
#define H 480u

volatile unsigned char go;
static char script[256];
static uint8_t piece[PIECE];
static char ob[96];
static unsigned on;
static char tag = '?';
static unsigned surf;
static unsigned long size;      /* the last file sfl loaded: its loop's end */

static void adds(const char *s)
{
    while (*s && on < sizeof ob - 4)
        ob[on++] = *s++;
}

static void addn(unsigned long n, unsigned base)
{
    char b[12];
    int i = 0;

    do {
        unsigned d = (unsigned)(n % base);

        b[i++] = (char)(d < 10u ? '0' + d : 'A' + d - 10u);
        n /= base;
    } while (n);
    while (i && on < sizeof ob - 4)
        ob[on++] = b[--i];
}

static void begin(void)
{
    on = 0;
    adds("cw ");
    ob[on++] = tag;
    adds(": ");
}

static void kv(const char *k, unsigned long v)
{
    adds(k);
    addn(v, 10u);
}

static void eol(unsigned bel)
{
    if (bel)
        ob[on++] = 7;
    ob[on++] = '\r';
    ob[on++] = '\n';
    ob[on] = 0;
    con_puts(ob);
    on = 0;
}

static char *word(char **p)
{
    char *s = *p, *w;

    while (*s == ' ')
        s++;
    w = s;
    while (*s && *s != ' ')
        s++;
    if (*s)
        *s++ = 0;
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

static uint8_t pat(unsigned long i)
{
    return (uint8_t)((i ^ (i >> 8) ^ (i >> 16) ^ 0x5Au) & 255u);
}

static unsigned mk(const char *p, unsigned long n)
{
    unsigned fh, k, done, e;
    unsigned long i = 0;

    e = fs_open(p, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &fh);
    if (e)
        return e;
    while (i < n) {
        k = PIECE;
        if (n - i < PIECE)
            k = (unsigned)(n - i);
        for (done = 0; done < k; done++)
            piece[done] = pat(i + done);
        e = fs_write(fh, piece, k, &done);
        if (e)
            break;
        i += k;
    }
    fs_close(fh);
    return e;
}

/* SAMPLE_LOAD's arguments, but for the handle and the length: signed, 8,000 Hz, its loop its last 16 KB. */
static void sample_args(uint8_t *a, unsigned long n)
{
    unsigned i;
    unsigned long from = n - 16384ul;

    for (i = 0; i < 18; i++)
        a[i] = 0;
    a[6] = 1;
    a[8] = (uint8_t)8000u;
    a[9] = (uint8_t)(8000u >> 8);
    a[10] = (uint8_t)from;
    a[11] = (uint8_t)(from >> 8);
    a[12] = (uint8_t)(from >> 16);
    a[14] = (uint8_t)n;
    a[15] = (uint8_t)(n >> 8);
    a[16] = (uint8_t)(n >> 16);
}

static void one(char *c)
{
    char *w = word(&c);
    unsigned e = 0, k, fh;
    unsigned long n = 0;

    begin();
    if (is(w, "go")) {
        k = (unsigned)num(&c);
        kv("sync ", k);
        eol(0);
        while (go != (unsigned char)k)
            ;
        return;
    } else if (is(w, "vopen")) {
        struct vid_surface s;

        e = vid_open();
        if (!e) {
            s.len = sizeof s;
            s.width = W;
            s.height = H;
            s.format = VFMT_I8;
            s.flags = VSF_CLEAR | VSF_MAPPABLE;
            e = vid_alloc(&s, &surf);
        }
        kv("vopen e=", e);
        kv(" s=", surf);
    } else if (is(w, "vsync")) {
        k = (unsigned)num(&c);
        while (n < k && !e) {
            e = vid_vsync();
            n++;
        }
        kv("vsync e=", e);
        kv(" n=", n);
    } else if (is(w, "vspin")) {
        k = (unsigned)num(&c);
        while (go != (unsigned char)k && !e) {
            e = vid_vsync();
            n++;
        }
        kv("vspin e=", e);
        kv(" n=", n);
    } else if (is(w, "vclose")) {
        kv("vclose e=", vid_close());
    } else if (is(w, "vinfo")) {
        struct vid_info v;

        v.len = sizeof v;
        e = vid_info(&v);
        kv("vinfo e=", e);
        kv(" f=", v.flags);
        kv(" o=", v.owner);
    } else if (is(w, "mk")) {
        char *p = word(&c);

        kv("mk e=", mk(p, num(&c) * 1024ul));
    } else if (is(w, "vfl")) {
        e = fs_open(word(&c), FSO_READ, &fh);
        if (!e) {
            e = vid_fload(surf, fh, 0, 0, &n);
            fs_close(fh);
        }
        kv("vfl e=", e);
        kv(" kb=", n >> 10);
        kv(" s=", surf);
    } else if (is(w, "sopen")) {
        kv("sopen e=", snd_open());
    } else if (is(w, "sfl")) {
        uint8_t a[18];
        unsigned h = 0;
        unsigned long at = 0;

        e = fs_open(word(&c), FSO_READ, &fh);
        if (!e)
            e = fs_seek(fh, 0, FSS_END, &size);
        if (!e)
            e = fs_seek(fh, 0, FSS_SET, &at);
        if (!e) {
            sample_args(a, size);
            e = snd_fload(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, &h, 0, &n);
            fs_close(fh);
        }
        kv("sfl e=", e);
        kv(" kb=", n >> 10);
        kv(" h=", h);
    } else if (is(w, "sclose")) {
        kv("sclose e=", snd_close());
    } else if (is(w, "sinfo")) {
        struct snd_info s;

        s.len = sizeof s;
        e = snd_info(&s);
        kv("sinfo e=", e);
        kv(" f=", s.flags);
        kv(" o=", s.owner);
        kv(" id=", s.id);
    } else if (is(w, "sspin")) {
        char *p = word(&c);
        uint8_t a[18];
        unsigned h;
        unsigned long at, got;

        k = (unsigned)num(&c);
        e = fs_open(p, FSO_READ, &fh);
        if (!e) {
            e = fs_seek(fh, 0, FSS_END, &size);
            sample_args(a, size);
            while (!e && go != (unsigned char)k) {
                e = fs_seek(fh, 0, FSS_SET, &at);
                if (!e)
                    e = snd_fload(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, &h, 0, &got);
                if (!e)
                    e = snd_free(h);
                n++;
            }
            fs_close(fh);
        }
        kv("sspin e=", e);
        kv(" n=", n);
    } else if (is(w, "bell")) {
        k = (unsigned)num(&c);
        for (n = 1; n <= k; n++) {
            begin();
            kv("bell ", n);
            eol(1);
        }
        return;
    } else {
        adds("what is ");
        adds(w);
    }
    eol(0);
}

int main(void)
{
    const char *a = proc_args();
    char *p = script, *c;
    unsigned i = 0;

    while (*a == ' ')
        a++;
    if (*a)
        tag = *a++;
    for (; a[i] && i < sizeof script - 1; i++)
        script[i] = a[i];
    script[i] = 0;
    begin();
    adds("at go=");
    addn((unsigned long)&go, 16u);
    eol(0);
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
    begin();
    adds("end");
    eol(0);
    return 0;
}
