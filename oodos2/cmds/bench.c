/* bench.c: BENCH, a benchmark of the whole machine (OODOS 2.16, oodos issue 261; the oocs wiki's "OODOS BENCH
 * (benchmark command)"; the User's Guide's chapter 3, sh-bench).
 *
 *   BENCH                  every kernel on one core, then float and frame on the OO-AP if one is fitted
 *   BENCH -1               one core only (the OO-AP's rows too)
 *   BENCH -AP              only the kernels that use the OO-AP: float and frame, on the card
 *   BENCH -K=int,fix       only the kernels named
 *
 * Each kernel (benchk.c) does a fixed amount of work and checks its own answer against the one known in advance
 * (benchk.h's BK_SUM_*): a wrong answer prints WRONG and no score, however fast it came. Its time is the machine's own
 * clock, TM_MS, so in the emulator a score is what the card would do, whatever the host's speed. A kernel's score is
 * 100 times its reference time (ref_ms, below) over its time now: 100 is one CPU of the OO-2 revision 5 with no OO-AP.
 * The BENCH score is 100 times the kernels' reference times together over their times together.
 *
 * BENCH prints between kernels only, never while one is timed, and leaves the interrupts and the screen as they are,
 * as in real use. */
#include <string.h>
#include "cmd.h"
#include "benchk.h"
#define OOAP 0                          /* (ooap.h's register names as offsets into the card's block) */
#include <ooap.h>

#define BENCH_VERSION "1.0"
#define NK 7u                           /* the kernels */
#define K_FLOAT 5u
#define K_FRAME 6u

static const char *const kname[NK] = { "int", "mem", "sort", "str", "fix", "float", "frame" };
static const uint32_t ksum[NK] = { BK_SUM_INT, BK_SUM_MEM, BK_SUM_SORT, BK_SUM_STR, BK_SUM_FIX, BK_SUM_FLOAT,
                                   BK_SUM_FRAME };

/* BENCH 1.0's 100: each kernel's time in milliseconds on one CPU of the OO-2 revision 5 with no OO-AP, kit oo2/0.15 in
 * the emulator, by TM_MS (the run that set them is in the pull request of oodos issue 261). The OO-AP's rows are scored
 * against the software's time: they do the same work. Changing one is the owner's decision, with a new BENCH version. */
static const uint32_t ref_ms[NK] = { 3933, 3924, 3320, 4021, 3928, 4016, 4001 };

static struct bk_mem mem;
static char line[SH_LINE + 1];         /* the command line, a copy: words are cut out of it */
static unsigned want_k;                 /* the kernels asked for, a bit each */
static int only1, only_ap;              /* -1, -AP */
static volatile unsigned char *apr;     /* the OO-AP's registers, while frame holds it */

/* ---- the OO-AP ---- */

static uint32_t ap_from(uint16_t n)
{
    return ooap_fromlong((long)n);
}

/* FixedMul on the card: its FXMUL, the operands in OPBUF's two halves, the result in its first */
static int32_t ap_fxmul(int32_t a, int32_t b)
{
    uint32_t ua = (uint32_t)a, ub = (uint32_t)b;

    apr[OOAP_OPBUF] = (unsigned char)ua;
    apr[OOAP_OPBUF + 1] = (unsigned char)(ua >> 8);
    apr[OOAP_OPBUF + 2] = (unsigned char)(ua >> 16);
    apr[OOAP_OPBUF + 3] = (unsigned char)(ua >> 24);
    apr[OOAP_OPBUF + 4] = (unsigned char)ub;
    apr[OOAP_OPBUF + 5] = (unsigned char)(ub >> 8);
    apr[OOAP_OPBUF + 6] = (unsigned char)(ub >> 16);
    apr[OOAP_OPBUF + 7] = (unsigned char)(ub >> 24);
    apr[OOAP_CMD] = OOAP_C_FXMUL;
    while (apr[OOAP_STATUS] & OOAP_ST_BUSY)
        ;
    return (int32_t)(apr[OOAP_OPBUF] | (unsigned)apr[OOAP_OPBUF + 1] << 8 | (uint32_t)apr[OOAP_OPBUF + 2] << 16 |
                     (uint32_t)apr[OOAP_OPBUF + 3] << 24);
}

static const struct bk_ops ap_float = { ooap_add, ooap_sub, ooap_mul, ooap_sqrt, ooap_sin, ap_from, 0 };
static struct bk_ops ap_frame;          /* the software's, with the card's FixedMul */

/* ---- output ---- */

static void rjust(unsigned long n, unsigned w)
{
    unsigned long t = n;
    unsigned d = 1;

    while (t >= 10UL) {
        t /= 10UL;
        d++;
    }
    while (d++ < w)
        outc(' ');
    outu(n);
}

/* ---- running a kernel ---- */

static uint32_t soft_ms[NK], ap_ms[NK];   /* each kernel's time, 0 if it didn't run (or was WRONG) */
static unsigned wrong;

/* Kernel k (its OO-AP version if ap): its row, its score or WRONG */
static void kernel(unsigned k, int ap)
{
    uint32_t t0, t, sum, want = ksum[k], score;
    unsigned e = 0;

    out(kname[k]);
    outpad(ap ? " (OO-AP)" : "", 16u - slen(kname[k]));
    oflush();                           /* (the row's name shown before the work, nothing while it is timed) */
    if (ap && k == K_FLOAT)
        e = ooap_open();
    else if (ap)
        e = ap_open(APM_ROUND | APM_SINGLE, &apr);
    if (e) {
        out("not run: ");
        out(err_word(e));
        outnl();
        return;
    }
    t0 = tm_ms();
    switch (k) {
    case 0: sum = bk_int(); break;
    case 1: sum = bk_mem(&mem); break;
    case 2: sum = bk_sort(&mem); break;
    case 3: sum = bk_str(&mem); break;
    case 4: sum = bk_fix(); break;
    case K_FLOAT: sum = bk_float(ap ? &ap_float : &bk_soft); break;
    default: sum = bk_frame(&mem, ap ? &ap_frame : &bk_soft); break;
    }
    t = tm_ms() - t0;
    if (ap && k == K_FLOAT)
        ooap_close();
    else if (ap)
        ap_close();
    if (ap && k == K_FLOAT)
        want = BK_SUM_FLOAT_AP;
    if (sum != want) {
        out("   WRONG");
        outnl();
        wrong++;
        return;
    }
    if (!t)
        t = 1;
    score = (100UL * ref_ms[k] + t / 2u) / t;
    rjust(score, 8);
    rjust(t, 10);
    out(" ms");
    outnl();
    (ap ? ap_ms : soft_ms)[k] = t;
}

/* A total's row: 100 times the reference times of the kernels that ran over their times, the OO-AP's where it ran if
 * ap; none if a kernel was WRONG. Nothing if no kernel of its kind ran. */
static void total(const char *name, int ap)
{
    uint32_t ref = 0, ms = 0, t;
    unsigned k, any = 0;

    for (k = 0; k < NK; k++) {
        t = ap && ap_ms[k] ? ap_ms[k] : soft_ms[k];
        if (ap && only_ap && !ap_ms[k])
            t = 0;
        if (t) {
            ref += ref_ms[k];
            ms += t;
        }
        if (ap && ap_ms[k])
            any = 1;
    }
    if ((ap && !any) || (!wrong && !ms))
        return;
    outpad(name, 16);
    if (wrong) {
        out("    none: a kernel's answer was WRONG");
        outnl();
        return;
    }
    rjust((100UL * ref + ms / 2u) / ms, 8);
    outnl();
}

/* ---- the command line ---- */


/* -K='s list into want_k: 1, or 0 with the name it didn't know said */
static int kernels(char *s)
{
    char *n;
    unsigned k;

    while (*s) {
        n = s;
        while (*s && *s != ',')
            s++;
        if (*s)
            *s++ = 0;
        if (!*n)
            continue;
        for (k = 0; k < NK && !same(n, kname[k]); k++)
            ;
        if (k == NK) {
            say_bad("BENCH: ", n, ": no such kernel (int, mem, sort, str, fix, float, frame)");
            return 0;
        }
        want_k |= 1u << k;
    }
    return 1;
}

static int options(void)
{
    char *a = line, *w;

    while (*(w = word(&a))) {
        if (same(w, "-1"))
            only1 = 1;
        else if (same(w, "-AP"))
            only_ap = 1;
        else if ((w[0] == '-' && (w[1] == 'K' || w[1] == 'k') && w[2] == '=')) {
            if (!kernels(w + 3))
                return 0;
        } else {
            say_bad("BENCH: ", w, "? (BENCH, BENCH -1, BENCH -AP or BENCH -K=kernel,...)");
            return 0;
        }
    }
    if (!want_k)
        want_k = (1u << NK) - 1u;
    return 1;
}

/* ---- memory: each kernel's, from MEM_ALLOC, each block within a bank ---- */

static unsigned get(unsigned bytes, void **p)
{
    return mem_alloc((bytes + 255u) / 256u, 0, 0, p);
}

static unsigned memory(void)
{
    unsigned e;

    if ((e = get(BK_BLOCK, (void **)&mem.a0)) || (e = get(BK_BLOCK, (void **)&mem.a1)) ||
        (e = get(BK_BLOCK, (void **)&mem.b0)) || (e = get(BK_BLOCK, (void **)&mem.b1)) ||
        (e = get(BK_RECS * sizeof(struct bk_rec), (void **)&mem.recs)) || (e = get(BK_TEXT, (void **)&mem.text)) ||
        (e = get(BK_FB_W * BK_FB_H, (void **)&mem.fb)))
        return e;
    return 0;
}

static struct os_status st;
static struct ap_info ai;

int main(void)
{
    unsigned k, e, cpus = 1;
    int card;
    uint32_t start;

    scpy(line, proc_args(), sizeof line);
    if (!options()) {
        oflush();
        return 0;
    }
    if (!os_status(&st) && st.len >= 30u && st.cpus)
        cpus = st.cpus;
    ai.len = sizeof ai;
    card = !ap_info(&ai) && (ai.flags & APF_CARD);
    if ((e = memory()) != 0) {
        say_err("BENCH", 0, e);
        oflush();
        return 0;
    }
    ap_frame = bk_soft;
    ap_frame.fxmul = ap_fxmul;

    start = tm_ms();
    out("BENCH " BENCH_VERSION "  OO-2, ");
    outu(cpus);
    out(cpus == 1u ? " CPU, " : " CPUs, ");
    out(card ? "OO-AP fitted" : "no OO-AP");
    outnl();
    out("100 is one CPU of the OO-2 revision 5 without the OO-AP");
    outnl();
    out("1 core, on CPU 0");
    outnl();
    out("Kernel             Score      Time");
    outnl();
    if (!only_ap)
        for (k = 0; k < NK; k++)
            if (want_k & 1u << k)
                kernel(k, 0);
    if (want_k & (1u << K_FLOAT | 1u << K_FRAME)) {
        if (!card) {
            out("float, frame    no OO-AP");
            outnl();
        } else
            for (k = K_FLOAT; k <= K_FRAME; k++)
                if (want_k & 1u << k)
                    kernel(k, 1);
    }
    if (!only_ap)
        total("BENCH score", 0);
    total("BENCH (OO-AP)", 1);
    (void)only1;                        /* (one core is all BENCH 1.0 runs until the 2-core mode: oodos issue 252) */
    out("2 cores: ");
    out(cpus < 2u ? "this machine has 1 CPU" : "not in BENCH " BENCH_VERSION " yet");
    outnl();
    out("Run: ");
    outu((tm_ms() - start + 500u) / 1000u);
    out(" s");
    outnl();
    oflush();
    return 0;
}
