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
 * With two CPUs (OS_STATUS's cpus), every kernel then runs in two threads at once (OODOS 2.18, oodos issue 264, step
 * B1 of the oocs wiki's "OODOS threads and OOGS jobs"): for each row a second thread of this one program (TH_START),
 * with its own memory and its own copy of the kernels (benchk2.c), told when to start by a byte this thread writes,
 * TH_WAIT and TH_WAKE, and joined at its end (TH_JOIN), its results in this program's memory. Each thread says which
 * CPU it ran on (the north bridge's CPUID). With one OO-AP, held by one program at a time and so by one thread, the
 * first thread runs the card's rows on it and the second in software (the owner, 2026-12-27, oodos issue 261). Until
 * 2.18 the second was a second copy of BENCH, a program of its own, told when to start by a shared page: a page its
 * first copy owned, freed if that copy ended while the second still read it (R263-1); a thread's program ends whole.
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
static const uint32_t ref_ms[NK] = { 3933, 4020, 3320, 4021, 3928, 4016, 3926 };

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

/* ---- where a thread runs: the north bridge's CPUID (oo2/backplane.inc's NB_CPUID, the dual-816 card's revision 6, no
 * side effect), read only on a machine whose OODOS brought up two CPUs: with one, it is CPU 0 ---- */

#define NB_CPUID (*(volatile unsigned char *)0xF8D040UL)
static unsigned cpus = 1;
static unsigned char seen;              /* the CPUs the first thread has run on, a bit each */

static void where(void)
{
    seen |= (unsigned char)(cpus > 1u ? 1u << (NB_CPUID & 1u) : 1u);
}

/* ---- running a kernel ---- */

static uint32_t soft_ms[NK], ap_ms[NK];   /* each kernel's time on 1 core, 0 if it didn't run (or was WRONG) */
static unsigned wrong, wrong2;

/* mem's and frame's checks, outside the timed work (benchk.h's bk_untimed): the clock's time between, summed */
static uint32_t untimed_at, untimed_ms;

static void untimed(int on)
{
    if (on)
        untimed_at = tm_ms();
    else
        untimed_ms += tm_ms() - untimed_at;
}

/* Kernel k's work, on the OO-AP if ap: 1 if its answer is right, 0 if not; its time in *t. *e the error, and 0 back, if
 * the card couldn't be had. */
static int work(unsigned k, int ap, uint32_t *t, unsigned *e)
{
    uint32_t t0, sum, want = ksum[k];

    *e = 0;
    if (ap && k == K_FLOAT)
        *e = ooap_open();
    else if (ap)
        *e = ap_open(APM_ROUND | APM_SINGLE, &apr);
    if (*e)
        return 0;
    where();
    untimed_ms = 0;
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
    *t = tm_ms() - t0 - untimed_ms;
    where();
    if (ap && k == K_FLOAT)
        ooap_close();
    else if (ap)
        ap_close();
    if (ap && k == K_FLOAT)
        want = BK_SUM_FLOAT_AP;
    if (!*t)
        *t = 1;
    return sum == want;
}

static void label(unsigned k, int ap)
{
    out(kname[k]);
    outpad(ap ? " (OO-AP)" : "", 16u - slen(kname[k]));
    oflush();                           /* (the row's name shown before the work, nothing while it is timed) */
}

static uint32_t score(uint32_t ref, uint32_t ms)
{
    return (100UL * ref + ms / 2u) / ms;
}

static uint32_t score100(uint32_t ref, uint32_t ms)    /* the same in hundredths, for a scaling */
{
    return (10000UL * ref + ms / 2u) / ms;
}

/* Kernel k (its OO-AP version if ap) on one core: its row, its score or WRONG */
static void kernel(unsigned k, int ap)
{
    uint32_t t;
    unsigned e;
    int ok;

    label(k, ap);
    ok = work(k, ap, &t, &e);
    if (e) {
        out("not run: ");
        out(err_word(e));
        outnl();
        return;
    }
    if (!ok) {
        out("   WRONG");
        outnl();
        wrong++;
        return;
    }
    rjust(score(ref_ms[k], t), 8);
    rjust(t, 10);
    out(" ms");
    outnl();
    (ap ? ap_ms : soft_ms)[k] = t;
}

/* A total's row from times[] (1 core's or 2's, n threads), the OO-AP's (ap[]) in place of the software's where there
 * are any if ap is not 0: 100 times n times the reference times of the kernels that ran over their times; none if a
 * kernel was WRONG (bad). Nothing if no kernel of its kind ran. Its score, 0 for none. */
static uint32_t over(const uint32_t *times, const uint32_t *ap, unsigned n, int hundredths)
{
    uint32_t ref = 0, ms = 0, t;
    unsigned k, any = 0;

    for (k = 0; k < NK; k++) {
        t = ap && ap[k] ? ap[k] : times[k];
        if (ap && only_ap && !ap[k])
            t = 0;
        if (t) {
            ref += ref_ms[k];
            ms += t;
        }
        if (ap && ap[k])
            any = 1;
    }
    return (ap && !any) || !ms ? 0 : hundredths ? score100(n * ref, ms) : score(n * ref, ms);
}

static uint32_t total(const char *name, const uint32_t *times, const uint32_t *ap, unsigned n, unsigned bad)
{
    uint32_t s = over(times, ap, n, 0);
    unsigned k, any = !ap;

    for (k = 0; k < NK && ap; k++)
        if (ap[k])
            any = 1;                    /* (the OO-AP's total only where its rows ran) */
    if (!any || (!bad && !s))
        return 0;
    outpad(name, 16);
    if (bad) {
        out("    none: a kernel's answer was WRONG");
        outnl();
        return 0;
    }
    rjust(s, 8);
    return s;
}

/* "   1.95": two over one (each a score in hundredths), in hundredths */
static void scaling(uint32_t two, uint32_t one)
{
    uint32_t h;

    if (!one || !two)
        return;
    h = (100UL * two + one / 2u) / one;
    rjust(h / 100u, 7);
    outc('.');
    outu2((unsigned)(h % 100u));
}

/* ---- two cores: for each row, a second thread of this program beside this one (TH_START), its own memory and its own
 * copy of the kernels (benchk2.c), doing the row's kernel in software as this thread does it, the two started together
 * by a byte this thread writes ---- */

static struct bk_mem mem2;              /* the second thread's memory, as mem is the first's */
static uint32_t untimed2_at, untimed2_ms;

static void untimed2(int on)            /* (untimed's, for the second thread's kernels: benchk2.c's bk2_untimed) */
{
    if (on)
        untimed2_at = tm_ms();
    else
        untimed2_ms += tm_ms() - untimed2_at;
}

/* The two threads' meeting place, in this program's memory: the first writes k and go, the second ready and its
 * results. Each byte waited on is written by one thread and woken by it (TH_WAIT, TH_WAKE). It starts with a marker,
 * and the first thread's start and end just after it, for BENCH's test (test_oo2_bench's
 * bench_says_when_the_halves_did_not_overlap), which finds the marker in memory. */
static struct mate {
    char mark[8];                       /* "BnchMate" */
    uint32_t m0, m1;                    /* the first: when its half started and ended (TM_MS) */
    uint32_t t0, t1;                    /* the second: when its half started and ended */
    volatile uint8_t ready;             /* the second: started, waiting for go */
    volatile uint8_t go;                /* the first: start the kernel */
    uint8_t k;                          /* the first: the kernel */
    uint8_t seen;                       /* the second: the CPUs its work ran on, a bit each */
    uint8_t ok;                         /* the second: 1 if its answer was right */
    uint32_t ms;                        /* the second: its time */
} mt = {{'B', 'n', 'c', 'h', 'M', 'a', 't', 'e'}};

static void where2(void)
{
    mt.seen |= (uint8_t)(cpus > 1u ? 1u << (NB_CPUID & 1u) : 1u);
}

/* The second thread: it says it is ready, waits for go (asleep, TH_WAIT), does kernel mt.k in software by benchk2.c's
 * copy, prints nothing, and ends; the first joins it. A fault, Break or exit in either ends the program, both threads,
 * and only after both have stopped is its memory freed. */
static unsigned mate(void *arg)
{
    uint32_t t0, sum;
    unsigned how, n;

    (void)arg;
    mt.ready = 1;
    th_wake(&mt.ready, 0, &n);
    while (!mt.go)
        th_wait(&mt.go, 0, TWF_BYTE, 0, &how);
    where2();
    untimed2_ms = 0;
    t0 = tm_ms();
    switch (mt.k) {
    case 0: sum = bk2_int(); break;
    case 1: sum = bk2_mem(&mem2); break;
    case 2: sum = bk2_sort(&mem2); break;
    case 3: sum = bk2_str(&mem2); break;
    case 4: sum = bk2_fix(); break;
    case K_FLOAT: sum = bk2_float(&bk2_soft); break;
    default: sum = bk2_frame(&mem2, &bk2_soft); break;
    }
    mt.t1 = tm_ms();
    mt.t0 = t0;
    mt.ms = mt.t1 - t0 - untimed2_ms;
    where2();
    if (!mt.ms)
        mt.ms = 1;
    mt.ok = (uint8_t)(sum == ksum[mt.k]);
    return 0;
}

static unsigned failed;                 /* the 2-core run couldn't be made: an error said */
static unsigned apart;                  /* 2-core rows whose two halves didn't overlap: not at once */
static uint8_t seen2;                   /* the CPUs the second threads' work ran on */
static uint32_t mine2[NK], theirs2[NK]; /* each thread's time for a row in software, 0 if it didn't run (or WRONG) */

/* Kernel k (on the OO-AP in this thread if ap, in software in the other) in both threads at once: its row, the two's
 * score (each thread's own, added: the work of both over their own times) and its scaling over one core's, or WRONG.
 * 0 if the second thread couldn't be had. The sum is the two's work at once only because the threads overlap: the
 * second is started and waiting before go, and two threads sharing one CPU each take the longer, the other's share in
 * its time, so they score about 100 together. That holds by how they are started, and is checked: each half's start
 * and end are kept (TM_MS), and a row whose halves didn't overlap, one starting only after the other had ended, says
 * "not at once" in place of its score, isn't in the 2-core BENCH score, and makes the exit code 1. */
static int pair(unsigned k, int ap)
{
    uint32_t one, mine, theirs, sc;
    unsigned e, e2, id, code, how, n;
    int ok;

    mt.ready = mt.go = mt.seen = mt.ok = 0;
    mt.ms = mt.m0 = mt.m1 = mt.t0 = mt.t1 = 0;
    mt.k = (uint8_t)k;
    label(k, ap);
    if ((e = th_start(mate, 0, 0, &id)) != 0) {
        outnl();
        say_err("BENCH", "its second copy", e);
        failed = 1;
        return 0;
    }
    while (!mt.ready)
        th_wait(&mt.ready, 0, TWF_BYTE, 0, &how);
    mt.go = 1;
    th_wake(&mt.go, 0, &n);
    mt.m0 = tm_ms();
    ok = work(k, ap, &mine, &e);
    mt.m1 = tm_ms();
    if ((e2 = th_join(id, 0, &code)) != 0) {
        outnl();
        say_err("BENCH", "its second copy", e2);
        failed = 1;
        return 0;
    }
    seen2 |= mt.seen;
    theirs = mt.ms;
    if (e) {
        out("not run: ");
        out(err_word(e));
        outnl();
        return 1;
    }
    if (!ok || !mt.ok) {
        out("   WRONG");
        outnl();
        wrong2++;
        return 1;
    }
    if ((int32_t)(mt.t0 - mt.m1) > 0 || (int32_t)(mt.m0 - mt.t1) > 0) { /* one half started after the other ended */
        out("   not at once");
        outnl();
        apart++;
        return 1;
    }
    one = (ap ? ap_ms : soft_ms)[k];
    sc = score100(ref_ms[k], mine) + score100(ref_ms[k], theirs);
    rjust((sc + 50u) / 100u, 8);
    if (one)
        scaling(sc, score100(ref_ms[k], one));
    outnl();
    if (!ap) {
        mine2[k] = mine;
        theirs2[k] = theirs;
    }
    return 1;
}

static void cpu_names(uint8_t m)
{
    out(m == 3u ? "CPUs 0 and 1" : m == 2u ? "CPU 1" : m ? "CPU 0" : "no CPU (it ran nothing)");
}

static unsigned memory(struct bk_mem *m);

static void two(int card)
{
    unsigned e, k;
    uint32_t s1, s2, one2[NK];
    int up = 1;

    if ((e = memory(&mem2)) != 0) {     /* (the second thread's, once: each row's second thread works in it) */
        say_err("BENCH", "2 cores", e);
        failed = 1;
        return;
    }
    bk2_untimed = untimed2;
    seen = seen2 = 0;
    out("2 cores: two copies at once");
    outnl();
    out("                   Score   Scaling");
    outnl();
    if (!only_ap)
        for (k = 0; k < NK && up; k++)
            if (want_k & 1u << k)
                up = pair(k, 0);
    if (up && card && (want_k & (1u << K_FLOAT | 1u << K_FRAME))) {
        out("(OO-AP): the first copy on the card, the second in software");
        outnl();
        for (k = K_FLOAT; k <= K_FRAME && up; k++)
            if (want_k & 1u << k)
                up = pair(k, 1);
    }
    if (!up)
        return;
    if (!only_ap && (want_k & ((1u << NK) - 1u))) {
        s2 = over(mine2, 0, 1, 1) + over(theirs2, 0, 1, 1);
        if (wrong2) {
            outpad("BENCH score", 16);
            out("    none: a kernel's answer was WRONG");
            outnl();
        } else if (s2) {                /* (none if no row was scored: each was not at once) */
            outpad("BENCH score", 16);
            for (k = 0; k < NK; k++)    /* the 1-core total over the same rows: those scored here */
                one2[k] = mine2[k] ? soft_ms[k] : 0;
            s1 = wrong ? 0 : over(one2, 0, 1, 1);
            rjust((s2 + 50u) / 100u, 8);
            scaling(s2, s1);
            outnl();
        }
    }
    out("Copy 1 ran on ");
    cpu_names(seen);
    out(", copy 2 on ");
    cpu_names(seen2);
    outnl();
    if ((seen | seen2) == 1u || (seen | seen2) == 2u) {
        out("Both copies ran on ");
        cpu_names(seen | seen2);
        out(" alone: the 2-core scores are one CPU's");
        outnl();
    }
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

static unsigned memory(struct bk_mem *m)
{
    unsigned e;

    if ((e = get(BK_BLOCK, (void **)&m->a0)) || (e = get(BK_BLOCK, (void **)&m->a1)) ||
        (e = get(BK_BLOCK, (void **)&m->b0)) || (e = get(BK_BLOCK, (void **)&m->b1)) ||
        (e = get(BK_RECS * sizeof(struct bk_rec), (void **)&m->recs)) || (e = get(BK_TEXT, (void **)&m->text)) ||
        (e = get(BK_FB_W * BK_FB_H, (void **)&m->fb)))
        return e;
    return 0;
}

static struct os_status st;
static struct ap_info ai;

int main(void)
{
    unsigned k, e;
    int card;
    uint32_t start;

    scpy(line, proc_args(), sizeof line);
    if (!options()) {
        oflush();
        return 1;
    }
    if (!os_status(&st) && st.len >= 30u && st.cpus)
        cpus = st.cpus;
    ai.len = sizeof ai;
    card = !ap_info(&ai) && (ai.flags & APF_CARD);
    if ((e = memory(&mem)) != 0) {
        say_err("BENCH", 0, e);
        oflush();
        return 1;
    }
    ap_frame = bk_soft;
    ap_frame.fxmul = ap_fxmul;
    bk_untimed = untimed;

    start = tm_ms();
    out("BENCH " BENCH_VERSION "  OO-2, ");
    outu(cpus);
    out(cpus == 1u ? " CPU, " : " CPUs, ");
    out(card ? "OO-AP fitted" : "no OO-AP");
    outnl();
    out("100 is one CPU of the OO-2 revision 5 without the OO-AP");
    outnl();
    out("1 core: one copy");
    outnl();
    out("                   Score      Time");
    outnl();
    if (!only_ap)
        for (k = 0; k < NK; k++)
            if (want_k & 1u << k)
                kernel(k, 0);
    if (want_k & (1u << K_FLOAT | 1u << K_FRAME)) {
        if (!card) {
            out("float, frame    no OO-AP");
            outnl();
            if (only_ap) {              /* (-AP with no card: nothing to run, on one core or two) */
                oflush();
                return 0;
            }
        } else
            for (k = K_FLOAT; k <= K_FRAME; k++)
                if (want_k & 1u << k)
                    kernel(k, 1);
    }
    if (!only_ap && total("BENCH score", soft_ms, 0, 1, wrong))
        outnl();
    if (total("BENCH (OO-AP)", soft_ms, ap_ms, 1, wrong))
        outnl();
    out("Ran on ");
    cpu_names(seen);
    outnl();
    if (cpus < 2u) {
        out("2 cores: this machine has 1 CPU");
        outnl();
    } else if (only1) {
        out("2 cores: not run (-1)");
        outnl();
    } else
        two(card);
    out("Run: ");
    outu((tm_ms() - start + 500u) / 1000u);
    out(" s");
    outnl();
    oflush();
    return wrong || wrong2 || failed || apart ? 1 : 0;
}
