/* bench.c: BENCH, a benchmark of the whole machine (OODOS 2.16, oodos issue 261; the oocs wiki's "OODOS BENCH
 * (benchmark command)"; the User's Guide's chapter 3, sh-bench).
 *
 *   BENCH                  every kernel on one core, then float and frame on the OO-AP if one is fitted
 *   BENCH -1               one core only (the OO-AP's rows too)
 *   BENCH -AP              only the kernels that use the OO-AP: float and frame, on the card
 *   BENCH -K=int,fix       only the kernels named
 *   BENCH -W=XXXXXX,K,G    (BENCH's own, not its interface) a second copy: kernel K at the page's go G
 *
 * Each kernel (benchk.c) does a fixed amount of work and checks its own answer against the one known in advance
 * (benchk.h's BK_SUM_*): a wrong answer prints WRONG and no score, however fast it came. Its time is the machine's own
 * clock, TM_MS, so in the emulator a score is what the card would do, whatever the host's speed. A kernel's score is
 * 100 times its reference time (ref_ms, below) over its time now: 100 is one CPU of the OO-2 revision 5 with no OO-AP.
 * The BENCH score is 100 times the kernels' reference times together over their times together.
 *
 * With two CPUs (OS_STATUS's cpus), every kernel then runs in two copies at once: for each row a second BENCH started
 * beside this one (PROC_START, BENCH -W=page,kernel,go), with its own memory and data, told when to start by a page this
 * copy alone writes (struct twin), and reporting by its exit code. Each copy says which CPU it ran on (the north
 * bridge's CPUID). With one OO-AP, held by one program at a time, this copy runs the card's rows on it and the second in
 * software (the owner, 2026-12-27, oodos issue 261).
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
static const char *twin;                /* -W='s address: this is the second copy (two cores) */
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

/* ---- where a copy runs: the north bridge's CPUID (oo2/backplane.inc's NB_CPUID, the dual-816 card's revision 6, no
 * side effect), read only on a machine whose OODOS brought up two CPUs: with one, it is CPU 0 ---- */

#define NB_CPUID (*(volatile unsigned char *)0xF8D040UL)
static unsigned cpus = 1;
static unsigned char seen;              /* the CPUs this copy has run on, a bit each */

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

/* A total's row from times[] (1 core's or 2's, n copies), the OO-AP's (ap[]) in place of the software's where there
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

/* ---- two cores: for each row, a second copy of BENCH started beside this one (PROC_START), its own memory and data,
 * doing the row's kernel in software as this copy does it, the two started together by a page this copy writes ---- */

#define TWIN_MAGIC "BnTw"
struct twin {                           /* the page (MAF_SHARED): this copy's alone to write */
    char magic[4];                      /* TWIN_MAGIC, before any second copy is started */
    uint16_t parent;                    /*   this copy's process ID, the second copies' parent */
    volatile uint8_t go;                /*   a row's second copy starts its kernel when go is its G */
};
static struct twin *tw;

/* The second copy's exit code: TW_DONE, TW_OK if its answer was right, the CPUs its work ran on (TW_CPU0 a bit each),
 * and its time in TW_UNIT ms (TW_TIME, the most it holds, 32.8 s, says it took that long or longer: an error, said as
 * the reason, not a score). Any code without TW_DONE is an error's (E_*), said by this copy. */
#define TW_DONE  0x8000u
#define TW_OK    0x4000u
#define TW_CPU0  0x1000u
#define TW_TIME  0x0FFFu
#define TW_UNIT  8u

/* -W='s page: its address in hex (up to 6 digits), a page's start in the RAM MEM_ALLOC gives (banks 3 to $EF), then
 * ",K,G"; 0 if it isn't that */
static struct twin *page_at(const char *s, unsigned *k, unsigned *g)
{
    unsigned long a = 0;
    unsigned n = 0, d, i, v[2];

    for (; *s && *s != ','; s++, n++) {
        if (*s >= '0' && *s <= '9')
            d = (unsigned)(*s - '0');
        else if ((*s | 0x20) >= 'a' && (*s | 0x20) <= 'f')
            d = (unsigned)((*s | 0x20) - 'a' + 10);
        else
            return 0;
        a = a << 4 | d;
    }
    for (i = 0; i < 2u; i++) {
        if (*s++ != ',' || *s < '0' || *s > '9')
            return 0;
        for (v[i] = 0; *s >= '0' && *s <= '9' && v[i] < 1000u; s++)
            v[i] = v[i] * 10u + (unsigned)(*s - '0');
    }
    if (*s || !n || n > 6u || (a & 0xFFu) || a < 0x030000UL || a >= 0xF00000UL || v[0] >= NK || !v[1] || v[1] > 255u)
        return 0;
    *k = v[0];
    *g = v[1];
    return (struct twin *)a;
}

/* The second copy (BENCH -W=page,K,G: BENCH's own switch, for its first copy to give, not part of BENCH's interface).
 *
 * IT MUST NEVER WRITE THE PAGE, nor any memory but its own. The page is its first copy's: Break (or PROC_KILL) ends
 * the first copy and frees everything it holds, the page with it, while this copy runs on, its kernel's few seconds
 * to the end; a write then would land in memory that may be another program's by then. So it only reads the page
 * (and only after it has found the magic and its parent's ID there: any other -W= is refused, E_BADARG), and it reports
 * by its exit code, which OODOS keeps for its parent. It waits, using almost no CPU (TM_SLEEP, 20 ms at a time), for go
 * to be G, ending at its next look if its first copy has ended; then does kernel K in software, prints nothing, and ends. */
static int second(const char *arg)
{
    unsigned id, parent, i, p, k, g, e, code;
    uint32_t t;

    proc_self(&id, &parent);
    if ((tw = page_at(arg, &k, &g)) == 0 || memcmp(tw->magic, TWIN_MAGIC, 4) || tw->parent != parent)
        return E_BADARG;
    while (tw->go != (uint8_t)g) {
        proc_self(&i, &p);
        if (p != parent)                /* (its first copy has ended: Break) */
            return E_BREAK;
        tm_sleep(20);                   /* (two ticks: the first without the CPU, so its first copy sees it wait) */
    }
    seen = 0;
    code = TW_DONE | (work(k, 0, &t, &e) ? TW_OK : 0u);
    t = (t + TW_UNIT / 2u) / TW_UNIT;
    return (int)(code | (unsigned)seen * TW_CPU0 | (t > TW_TIME ? TW_TIME : (unsigned)t));
}

static uint8_t go;
static unsigned failed;                 /* the 2-core run couldn't be made: an error said */
static uint8_t seen2;                   /* the CPUs the second copies' work ran on */
static uint32_t mine2[NK], theirs2[NK]; /* each copy's own time for a row in software, 0 if it didn't run (or WRONG) */

/* The second copy ended without its result: how, from PROC_WAIT */
static void twin_ended(unsigned code, unsigned how)
{
    say_err("BENCH", "its second copy ended", how == PW_BREAK ? E_BREAK : how == PW_FAULT ? E_FAULT
            : code ? code : E_IO);
    failed = 1;
}

/* Wait, without a time, for the second copy to be waiting for go (PROC_LIST's PLS_WAITING: its start done, its memory
 * taken): 1, or 0 if it has ended */
#define K_PROCS 64u                     /* (kernel.inc's: OODOS's process records, so PROC_LIST's most) */
static struct { uint16_t len, count; struct proc_entry e[K_PROCS]; } pl;

static int waiting(unsigned id)
{
    unsigned n, i;

    for (;;) {
        pl.len = sizeof pl;
        if (!proc_list((struct proc_list *)&pl, &n))
            for (i = 0; i < pl.count; i++)
                if (pl.e[i].id == id) {
                    if (pl.e[i].state == PLS_WAITING)
                        return 1;
                    if (pl.e[i].state == PLS_ENDED)
                        return 0;
                }
        proc_yield();
    }
}

static char path[SH_PATH], args[24];

/* Kernel k (on the OO-AP in this copy if ap, in software in the other) in both copies at once: its row, the two's score
 * (each copy's own, added: the work of both over their own times) and its scaling over one core's, or WRONG. 0 if the
 * second copy couldn't be had. The sum is the two's work at once only because the copies overlap: the second starts
 * within one of its 20 ms sleeps of go, and two copies sharing one CPU each take the longer, the other's share in its
 * time, so they score about 100 together. Nothing here checks the overlap; it holds by how they are started. */
static int pair(unsigned k, int ap)
{
    uint32_t one, mine, theirs, sc;
    unsigned e, id, got, code, how, n;
    unsigned long a = (unsigned long)tw;
    int ok;

    scpy(args, "-W=", sizeof args);
    for (n = 0; n < 6u; n++)
        args[3u + n] = "0123456789ABCDEF"[(unsigned)(a >> (20u - 4u * n)) & 15u];
    args[9] = ',';
    args[10] = (char)('0' + k);
    args[11] = ',';
    ++go;
    args[12] = (char)('0' + go / 100u);
    args[13] = (char)('0' + go / 10u % 10u);
    args[14] = (char)('0' + go % 10u);
    args[15] = 0;
    label(k, ap);
    if ((e = proc_start(path, args, &id)) != 0) {
        outnl();
        say_err("BENCH", "its second copy", e);
        failed = 1;
        return 0;
    }
    if (!waiting(id)) {
        proc_wait(id, 0, &got, &code, &how);
        outnl();
        twin_ended(code, how);
        return 0;
    }
    tw->go = go;
    ok = work(k, ap, &mine, &e);
    proc_wait(id, 0, &got, &code, &how);
    if (how != PW_EXIT || !(code & TW_DONE)) {
        outnl();
        twin_ended(code, how);
        return 0;
    }
    if ((code & TW_TIME) == TW_TIME) {   /* (its time past what the code holds: no score from it) */
        outnl();
        say_bad("BENCH: ", "its second copy", ": its time was 32 s or more, past what its exit code holds");
        failed = 1;
        return 0;
    }
    seen2 |= (uint8_t)((code / TW_CPU0) & 3u);
    theirs = (uint32_t)(code & TW_TIME) * TW_UNIT;
    if (e) {
        out("not run: ");
        out(err_word(e));
        outnl();
        return 1;
    }
    if (!ok || !(code & TW_OK)) {
        out("   WRONG");
        outnl();
        wrong2++;
        return 1;
    }
    if (!theirs)
        theirs = 1;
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

static void two(int card)
{
    unsigned e, n, k;
    uint32_t s1, s2;
    void *page;
    int up = 1;

    if ((e = proc_path(0, path, sizeof path, &n)) || (e = mem_alloc(1, MAF_SHARED, 0, &page))) {
        say_err("BENCH", "2 cores", e);
        failed = 1;
        return;
    }
    tw = (struct twin *)page;
    memset(page, 0, sizeof *tw);
    memcpy(tw->magic, TWIN_MAGIC, 4);
    proc_self(&n, &k);
    tw->parent = (uint16_t)n;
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
        outpad("BENCH score", 16);
        if (wrong2) {
            out("    none: a kernel's answer was WRONG");
            outnl();
        } else {
            s2 = over(mine2, 0, 1, 1) + over(theirs2, 0, 1, 1);
            s1 = wrong ? 0 : over(soft_ms, 0, 1, 1);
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
        else if (w[0] == '-' && (w[1] == 'W' || w[1] == 'w') && w[2] == '=')
            twin = w + 3;               /* (checked by second()) */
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
    if ((e = memory()) != 0) {
        if (twin)
            return (int)e;              /* (the second copy says nothing: its first copy reports the code) */
        say_err("BENCH", 0, e);
        oflush();
        return 1;
    }
    ap_frame = bk_soft;
    ap_frame.fxmul = ap_fxmul;
    bk_untimed = untimed;
    if (twin)
        return second(twin);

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
    return wrong || wrong2 || failed ? 1 : 0;
}
