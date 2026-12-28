/* thtest.c: (OODOS 2.17, oodos issue 264, steps T1 to T3) threads in one program, from C: test_oo2_threads's. Its command line
 * names a case, then the case's words. Each line it says starts "thtest: ", by one CON_WRITE. Where the test must
 * hold it, it says "THTEST: at stage=XXXXXX go=XXXXXX" first (a victim "THV: at ..."), its main thread's; a hold n is the main thread setting stage to n and
 * spinning in its own code until the test writes n or more into go (the test reads and writes them through the
 * emulator's memory interface, never by time).
 *
 *   join                  a worker sums 1-100 into a global and returns 7; joined: "thtest: join code 7 sum 5050
 *                         pool same" (os_status's bank 0 pool, before the start and after the join; "pool differs A B"
 *                         if not). Holds 1 (before the start) and 2 (after the join).
 *   victim kill|exit      four workers: one spinning in its own code on go, one asleep in TH_JOIN of the spinner, (step
 *                         T3) one asleep in TH_WAIT (a word nobody changes), and one writing with CON_OUT (with exit:
 *                         until go is 1, then OS_EXIT 42). The main thread waits in TH_JOIN 0. Says "thtest: victim
 *                         ready" once all four are started (its stage 1).
 *   parent kill|exit|break starts "victim kill|exit|break" (PROC_START), with break gives it the console
 *                         (PROC_FG), says "thtest: parent child N", holds 1; with kill, PROC_KILL of it; then
 *                         PROC_WAIT for it: "thtest: parent wait N code C how H", and again with PWF_NOHANG:
 *                         "thtest: parent again E". Holds 2.
 *   limits                test 9's checks, a line each (below), with holds 1 (seven quick workers' records zombies),
 *                         2 (a worker's ticks counted: asleep, TM_SLEEP, between its looks at go).
 *   full                  holds 1 (the test fills the table and holds COM1's shell's start); PROC_KILL of COM1's
 *                         shell (ID 64): "thtest: full kill E"; once ID 64 is gone, TH_START: "thtest: full start
 *                         E"; holds 2 (the test empties the table again and lets the shell start).
 *   runwait               a worker's PROC_RUN of "hold" (a child held at its hold 1, "THC: at ...", then OS_EXIT 3);
 *                         meanwhile another's PROC_WAIT for any child and for that one: "thtest: runwait wait any E
 *                         by id E"; then "thtest: runwait run E code C".
 *   mfault                "THB: at brk=XXXXXX" (thtrap.s's th_brk); holds 1; a filler worker (on the other CPU, until
 *                         the spinner's start), then a worker that turns interrupts off and spins until go is 3 (on
 *                         the main thread's first CPU); holds 2 (the main thread on the other CPU now); then the main
 *                         thread's BRK at th_brk.
 *   wfault                "THB: at ..."; holds 1; a detached worker's BRK at th_brk once go is 2; the main thread,
 *                         interrupts off, at stage 2 until go is 3, then TH_SELF (its record swept) and the end.
 *   tfl                   (step T2, test 6) starts "tfb" and "tfa" (PROC_START), says "thtest: tfl a A b B" and
 *                         ends: both the kernel's then, so it says their ends.
 *   tfa                   "THA: at ...", "THB: at brk=..." and "THR: at held=... armed=..."; holds 1; then two
 *                         workers take their parts by their CPUs: on CPU 0, interrupts off until go is 3 (held set);
 *                         on CPU 1 (detached), a BRK at th_brk once go is 2 (armed set); the main thread waits in
 *                         TH_JOIN 0.
 *   tfb                   "THD: at ..." and "THE: at brk=..."; holds 1 asleep (TM_SLEEP between looks), then BRK.
 *   cpus                  (T2, test 1) a worker and the main thread each write their NB_CPUID, then spin on plain
 *                         reads until the other has: "thtest: cpus main M worker W".
 *   c1spin                (T2, test 7) two workers, one on each CPU: the one on CPU 1 turns interrupts off, sets
 *                         stage to 1 and spins for ever; the main thread waits in TH_JOIN 0.
 *   fgw                   (T2, test 10) a worker held at its stage 1 (go), then CON_OUT ("thtest: fgw worker out"),
 *                         PROC_HOLD and its end, PROC_FG of 1, PROC_RUN of "fgis", VID_OPEN and VID_CLOSE, and
 *                         returns 5; joined, the main thread says what each gave and its PROC_LIST entry's PLF_FG,
 *                         then holds 2.
 *   fgis                  OS_EXIT 1 if its PROC_LIST entry has PLF_FG, else 0.
 *   bg [park]             run in the background: a worker's CON_IN ("thtest: bg key K"), or with park its VID_OPEN
 *                         ("thtest: bg park open E"), each once the program is the foreground.
 *   joins                 TH_JOIN's cases, a line each (TJF_NOHANG, TJF_DETACH, a join of itself or the main thread's
 *                         ID, a second join, the detached sweeps), holds 1-5 for the test to look at the records.
 *   hold                  "THC: at ..." and hold 1, then OS_EXIT 3.
 *   state DIR             test 11's: a worker's printf (to the program's output stream) and FS_CHDIR DIR and
 *                         PROC_ENVGET THV; the main thread's PROC_CWD; a worker's PROC_RUN of "code 9"; another's
 *                         PROC_START of "code 5" and PROC_WAIT for it.
 *   detach                a detached worker returns; TH_SELF until it is collected (the count 1): "thtest: detach
 *                         id N count 1 pool same". Holds 1 (before the start) and 2 (after the line).
 *   lock                  (step T3, test 3) four workers each add 1 to a 32-bit count 2,000 times under th_lock:
 *                         "thtest: lock count N cpus M" (M the CPUs they ran on, a bit each, by
 *                         NB_CPUID: on revision 5, which has none, not a CPU's). Then a holder takes the
 *                         lock and spins on go; two plain waiters queue on it; holds 1 (asleep between looks); a
 *                         th_timedlock of 1 ms: "thtest: lock timed R" (1 taken, 0 not); holds 2, which lets the
 *                         holder go too; each joined: "thtest: lock after N" (the three that took it).
 *   look                  (T3, test 4) a worker reads a word, then is held (its own hold: stage 1, go 1); the main
 *                         thread changes the word and TH_WAKEs it: "thtest: look wake E n N"; let go, the worker's
 *                         TH_WAIT on the value it read: "thtest: look wait E how H".
 *   how                   (T3, review R274-1) a TH_WAIT of 1 ms that nobody wakes: "thtest: how time E how H"; a
 *                         worker's TH_WAIT of 60,000 ms, holds 1 (asleep between looks) while it sleeps, then
 *                         TH_WAKE of all: "thtest: how woken E n N how H".
 *   order                 (T3, R274-1) three workers TH_WAIT on one word, each started after the one before sleeps
 *                         (holds 1, 2 and 3, asleep between looks); TH_WAKE of 1, then once one has woken: "thtest:
 *                         order first n N woke D0 D1 D2" (1 for each worker woken), holds 4; TH_WAKE of all, each
 *                         joined: "thtest: order all n N how H0 H1 H2".
 *   code N                OS_EXIT N.
 *   sleep                 TM_SLEEP for ever (a child to be ended). */
#include "os.h"
#include <stdio.h>

#define SELF "SYSTEM:/System/Commands/THTEST.816"
#define CPUID (*(volatile unsigned char *)0xF8D040UL) /* (oodos issue 252) backplane.inc's NB_CPUID: 0 or 1 */

volatile unsigned stage, go;
static char ob[160];
static unsigned on;

static void adds(const char *s)
{
    while (*s && on < sizeof ob - 3)
        ob[on++] = *s++;
}

static void addn(unsigned long n)
{
    char b[11];
    int i = 0;

    do {
        b[i++] = (char)('0' + (unsigned)(n % 10u));
        n /= 10u;
    } while (n);
    while (i && on < sizeof ob - 3)
        ob[on++] = b[--i];
}

static void addh(unsigned long n)
{
    int s;

    for (s = 20; s >= 0; s -= 4)
        ob[on++] = "0123456789ABCDEF"[(unsigned)(n >> s) & 15u];
}

static void eol(void)
{
    ob[on++] = '\r';
    ob[on++] = '\n';
    ob[on] = 0;
    con_puts(ob);
    on = 0;
}

static void say2(const char *what, unsigned long a, const char *w2, unsigned long b)
{
    adds("thtest: ");
    adds(what);
    adds(" ");
    addn(a);
    if (w2) {
        adds(" ");
        adds(w2);
        adds(" ");
        addn(b);
    }
    eol();
}

static void hold(unsigned n)
{
    stage = n;
    while (go < n)
        ;
}

/* The same, asleep between its looks (TM_SLEEP), so that it runs next to no ticks of its own meanwhile. */
static void hold_asleep(unsigned n)
{
    stage = n;
    while (go < n)
        tm_sleep(20);
}

static const char *tag = "THTEST";

static void at(void)
{
    adds(tag);
    adds(": at stage=");
    addh((unsigned long)&stage);
    adds(" go=");
    addh((unsigned long)&go);
    eol();
}

static unsigned word(const char **p, char *w, unsigned cap)
{
    unsigned n = 0;

    while (**p == ' ')
        (*p)++;
    while (**p && **p != ' ' && n + 1 < cap)
        w[n++] = *(*p)++;
    w[n] = 0;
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

static unsigned long pool(void)
{
    struct os_status s;

    s.len = sizeof s;
    os_status(&s);
    return s.pool;
}

static unsigned procs(void)
{
    struct os_status s;

    s.len = sizeof s;
    os_status(&s);
    return s.procs;
}

/* ---- join ---- */
static unsigned long sum;

static unsigned summer(void *arg)
{
    unsigned i, n = *(unsigned *)arg;

    for (i = 1; i <= n; i++)
        sum += i;
    return 7;
}

static void c_join(void)
{
    unsigned id, code, e, n = 100;
    unsigned long p0, p1;

    at();
    hold(1);
    p0 = pool();
    e = th_start(summer, &n, 0, &id);
    if (e) {
        say2("join start error", e, 0, 0);
        return;
    }
    e = th_join(id, 0, &code);
    p1 = pool();
    hold(2);
    adds("thtest: join code ");
    addn(e ? 1000u + e : code);
    adds(" sum ");
    addn(sum);
    if (p0 == p1)
        adds(" pool same");
    else {
        adds(" pool differs ");
        addn(p0);
        adds(" ");
        addn(p1);
    }
    eol();
}

/* ---- victim and parent ---- */
static volatile unsigned spinner;
static int exit_mode;

static volatile unsigned spun;

static unsigned spin(void *arg)
{
    (void)arg;
    for (;;)                            /* (in its own code, making no call; go only read) */
        spun += go;
}

static unsigned joiner(void *arg)
{
    unsigned code;

    (void)arg;
    th_join(spinner, 0, &code);
    return 0;
}

static unsigned writer(void *arg)
{
    (void)arg;
    for (;;) {
        if (exit_mode && go >= 1)
            os_exit(42);
        con_puts(".");
    }
}

static volatile unsigned still;          /* (step T3) TH_WAIT's word: nobody changes it */

static unsigned waiter(void *arg)
{
    unsigned how;

    (void)arg;
    for (;;)
        th_wait(&still, 0, 0, 0, &how);
}

static void c_victim(const char *p)
{
    char w[8];
    unsigned id, code;

    word(&p, w, sizeof w);
    exit_mode = is(w, "exit");
    tag = "THV";
    at();
    th_start(spin, 0, 0, &id);
    spinner = id;
    th_start(joiner, 0, 0, &id);
    th_start(waiter, 0, 0, &id);
    th_start(writer, 0, 0, &id);
    stage = 1;
    con_puts("thtest: victim ready\r\n");
    th_join(0, 0, &code);
    con_puts("thtest: victim's threads all ended\r\n");
}

static void c_parent(const char *p)
{
    char w[8], args[16] = "victim ";
    unsigned id, e, got, code, how, i;

    word(&p, w, sizeof w);
    for (i = 0; w[i]; i++)
        args[7 + i] = w[i];
    args[7 + i] = 0;
    at();
    e = proc_start(SELF, args, &id);
    if (e) {
        say2("parent start error", e, 0, 0);
        return;
    }
    if (is(w, "break"))
        proc_fg(id, &got);
    say2("parent child", id, 0, 0);
    hold(1);
    if (is(w, "kill"))
        say2("parent kill", proc_kill(id), 0, 0);
    e = proc_wait(id, 0, &got, &code, &how);
    adds("thtest: parent wait ");
    addn(e ? 1000u + e : got);
    adds(" code ");
    addn(code);
    adds(" how ");
    addn(how);
    eol();
    say2("parent again", proc_wait(0, PWF_NOHANG, &got, &code, &how), 0, 0);
    hold(2);
}

/* ---- limits ---- */
static volatile unsigned stop, ready, stop2;
static unsigned self_id, self_parent;
static volatile unsigned w_kill, w_join0, w_self, w_par, w_tree0, w_treen, w_treep, w_wait, w_code, w_how;

static unsigned spinner_n(void *arg)
{
    while (!stop)
        ;
    return (unsigned)(unsigned long)arg;
}

static unsigned quick(void *arg)
{
    return (unsigned)(unsigned long)arg;
}

static unsigned checker(void *arg)
{
    unsigned c, a, b;

    (void)arg;
    w_kill = proc_kill(self_id);
    w_join0 = th_join(0, 0, &c);
    proc_self(&a, &b);
    w_self = a;
    w_par = b;
    while (!stop)
        ;
    return 11;
}

static unsigned treer(void *arg)
{
    unsigned id, n = 0, got, code, how;

    (void)arg;
    w_tree0 = proc_start(SELF, "sleep", &id);
    if (!w_tree0) {
        w_tree0 = proc_killtree(0, &n);
        w_treen = n;
        w_wait = proc_wait(id, 0, &got, &code, &how);
        w_code = code;
        w_how = how;
    }
    w_treep = proc_killtree(self_parent, &n);
    return 12;
}

static unsigned ticker(void *arg)
{
    volatile unsigned long i;

    (void)arg;
    for (i = 0; i < 200000ul; i++)
        ;
    ready = 1;
    while (!stop2)
        tm_sleep(20);
    return 13;
}

static unsigned long my_ticks(void)
{
    static struct {
        uint16_t len, count;
        struct proc_entry e[64];
    } b;
    unsigned i, n;

    b.len = sizeof b;
    proc_list((struct proc_list *)&b, &n);
    for (i = 0; i < b.count; i++)
        if (b.e[i].id == self_id)
            return b.e[i].ticks;
    return 0;
}

static unsigned list_n(void)
{
    static struct {
        uint16_t len, count;
        struct proc_entry e[64];
    } b;
    unsigned n;

    b.len = sizeof b;
    proc_list((struct proc_list *)&b, &n);
    return n;
}

static void c_limits(void)
{
    unsigned ids[8], i, e, code, n0, s0, had, x;
    unsigned long a, b;

    proc_self(&self_id, &self_parent);
    at();
    n0 = list_n();
    s0 = procs();
    /* Seven workers alive, the main one the eighth: the ninth start is E_FULL. */
    th_start(checker, 0, 0, &ids[0]);
    for (i = 1; i < 7; i++)
        th_start(spinner_n, (void *)(unsigned long)i, 0, &ids[i]);
    say2("limits ninth", th_start(spinner_n, 0, 0, &x), 0, 0);
    say2("limits list", list_n() == n0, "status", procs() == s0);
    say2("limits kill thread", proc_kill(ids[1]), "fg thread", proc_fg(ids[1], &had));
    say2("limits join not a thread", th_join(self_parent, 0, &code), "exit main", os_call(TH_EXIT, 0, 0, 0));
    while (!w_self)
        ;
    say2("limits worker kill program", w_kill, "worker join 0", w_join0);
    say2("limits worker self", w_self == self_id, "parent", w_par == self_parent);
    stop = 1;
    for (i = 0; i < 7; i++) {
        e = th_join(ids[i], 0, &code);
        if (e || code != (i ? i : 11u))
            say2("limits join error", e, "code", code);
    }
    /* Seven quick workers, each a zombie (the test holds until each is) before the ninth start. */
    for (i = 0; i < 7; i++)
        th_start(quick, (void *)(unsigned long)(20u + i), 0, &ids[i]);
    hold(1);
    say2("limits ninth with zombies", th_start(spinner_n, 0, 0, &x), 0, 0);
    for (i = 0; i < 7; i++)
        th_join(ids[i], 0, &code);
    /* A worker's PROC_KILLTREE of 0 and of the program's parent. */
    th_start(treer, 0, 0, &ids[0]);
    th_join(ids[0], 0, &code);
    say2("limits killtree", w_tree0, "ended", w_treen);
    say2("limits killtree wait", w_wait, "how", w_how);
    say2("limits killtree parent", w_treep, 0, 0);
    /* A program's ticks: a worker's among them, and none lost at its join. */
    th_start(ticker, 0, 0, &ids[0]);
    while (!ready)
        tm_sleep(20);
    a = my_ticks();
    say2("limits ticks", a, 0, 0);
    hold_asleep(2);
    stop2 = 1;
    th_join(ids[0], 0, &code);
    b = my_ticks();
    say2("limits ticks after", b, "kept", b >= a);
    con_puts("thtest: limits done\r\n");
}

/* ---- full ---- */
static int has_id(unsigned id)
{
    static struct {
        uint16_t len, count;
        struct proc_entry e[64];
    } b;
    unsigned i, n;

    b.len = sizeof b;
    proc_list((struct proc_list *)&b, &n);
    for (i = 0; i < b.count; i++)
        if (b.e[i].id == id)
            return 1;
    return 0;
}

/* (review R266-5) COM1's shell ended, its record free (the test holds its start again), then TH_START. */
static void c_full(void)
{
    unsigned x;

    at();
    hold(1);
    say2("full kill", proc_kill(64), 0, 0);
    while (has_id(64))
        tm_sleep(10);
    say2("full start", th_start(spinner_n, 0, 0, &x), 0, 0);
    hold(2);
}

/* ---- runwait (review R266-1) ---- */
static volatile unsigned rw_run, rw_code, rw_any, rw_byid;
static unsigned rw_child;

static unsigned rw_runner(void *arg)
{
    unsigned code, how;

    (void)arg;
    rw_run = proc_run(SELF, "hold", &code, &how);
    rw_code = code;
    return 0;
}

static unsigned rw_waiter(void *arg)
{
    unsigned got, code, how;

    (void)arg;
    rw_any = proc_wait(0, 0, &got, &code, &how);
    rw_byid = proc_wait(rw_child, 0, &got, &code, &how);
    return 0;
}

static unsigned child_of(unsigned parent)
{
    static struct {
        uint16_t len, count;
        struct proc_entry e[64];
    } b;
    unsigned i, n;

    b.len = sizeof b;
    proc_list((struct proc_list *)&b, &n);
    for (i = 0; i < b.count; i++)
        if (b.e[i].parent == parent)
            return b.e[i].id;
    return 0;
}

static void c_runwait(void)
{
    unsigned a, w, code, par;

    proc_self(&self_id, &par);
    th_start(rw_runner, 0, 0, &a);
    while (!(rw_child = child_of(self_id)))
        tm_sleep(10);
    th_start(rw_waiter, 0, 0, &w);
    th_join(w, 0, &code);
    say2("runwait wait any", rw_any, "by id", rw_byid);
    th_join(a, 0, &code);
    say2("runwait run", rw_run, "code", rw_code);
}

/* ---- fault places (review R266-2) ---- */
void th_brk(void);
void th_sei(void);
void th_cli(void);
static volatile unsigned wsei;

static void brk_at(const char *t)
{
    adds(t);
    adds(": at brk=");
    addh((unsigned long)th_brk);
    eol();
}

static unsigned sei_spinner(void *arg)
{
    (void)arg;
    th_sei();
    wsei = 1;
    while (go < 3)
        ;
    th_cli();
    for (;;)
        spun += go;
}


static unsigned filler(void *arg)
{
    (void)arg;
    while (!wsei)
        ;
    return 0;
}

/* The main thread's fault while a worker spins with interrupts off on the main thread's first CPU: the end waits for
 * it (th_lend). The places by the scheduler's own rule (smp.s's k_place: a tie keeps a new thread on its starter's
 * CPU): a filler first, on the other CPU, then the spinner, beside the main thread; the filler's end leaves the other
 * CPU idle, and it takes the main thread from the spinner's queue. The test checks each place. */
static void c_mfault(void)
{
    unsigned id;

    at();
    brk_at("THB");
    hold(1);                            /* (its lines out on COM1 before any CPU's interrupts are off) */
    th_start(filler, 0, 0, &id);
    th_start(sei_spinner, 0, 0, &id);
    while (!wsei)
        ;
    hold(2);
    th_brk();
}

static unsigned breaker(void *arg)
{
    (void)arg;
    while (go < 2)
        ;
    th_brk();
    return 0;
}

/* A detached worker's fault, its record swept (TH_SELF) before the main thread ends: the main thread with interrupts
 * off meanwhile, so it ends only at that call's return (no thread left: th_lend doesn't run). */
static void c_wfault(void)
{
    struct th_start b;
    unsigned id, me, n;

    at();
    brk_at("THB");
    b.flags = THF_DETACH;
    b.entry = (unsigned long)breaker;
    b.arg = 0;
    b.stack = 0;
    b.dp = 0;
    th_startb(&b, &id);
    hold(1);                            /* (its lines out on COM1 before its interrupts are off) */
    th_sei();
    stage = 2;
    while (go < 3)
        ;
    th_self(&me, &n);
    th_cli();
    con_puts("thtest: wfault not ended\r\n");
}

/* (Step T2, test 6) Two workers that take their parts by the CPU each finds itself on: the one on CPU 0 turns
 * interrupts off there and spins until go is 3 (held, the hold of the program's end), the one on CPU 1 BRKs at th_brk
 * once go is 2 (armed; detached). Each part is claimed with interrupts off on its CPU, so once; a thread that finds
 * its CPU's part taken yields, and the other CPU, idle, takes it. */
static volatile unsigned held, armed;

static unsigned part(void *arg)
{
    (void)arg;
    for (;;) {
        th_sei();
        if (CPUID == 0 && !held) {
            held = 1;
            while (go < 3)
                ;
            th_cli();
            for (;;)
                spun += go;
        }
        if (CPUID == 1 && !armed) {
            armed = 1;
            th_cli();
            while (go < 2)
                ;
            th_brk();
        }
        th_cli();
        proc_yield();
    }
}

/* The program whose worker faults: its main thread asleep in TH_JOIN 0, woken by the fault's mark to end the
 * program, its end then waiting (th_lend) for the worker held on CPU 0, while another program ("tfb") faults. */
static void c_tfa(void)
{
    struct th_start b;
    unsigned id, code;

    tag = "THA";
    at();
    brk_at("THB");
    adds("THR: at held=");
    addh((unsigned long)&held);
    adds(" armed=");
    addh((unsigned long)&armed);
    eol();
    hold(1);                            /* (its lines out on COM1 before any CPU's interrupts are off) */
    b.flags = THF_DETACH;
    b.entry = (unsigned long)part;
    b.arg = 0;
    b.stack = 0;
    b.dp = 0;
    th_startb(&b, &id);
    b.flags = 0;
    th_startb(&b, &id);
    th_join(0, 0, &code);
    con_puts("thtest: tfa not ended\r\n");
}

static void c_tfb(void)
{
    tag = "THD";
    at();
    brk_at("THE");
    hold_asleep(1);
    th_brk();
}

static void c_tfl(void)
{
    unsigned a = 0, b = 0;

    proc_start(SELF, "tfb", &b);
    proc_start(SELF, "tfa", &a);
    say2("tfl a", a, "b", b);
}

/* ---- both CPUs (step T2, test 1) ---- */
static volatile unsigned char c_main = 0xFF, c_work = 0xFF;

static unsigned cpuw(void *arg)
{
    (void)arg;
    c_work = CPUID;
    while (c_main == 0xFF)
        ;
    return 0;
}

static void c_cpus(void)
{
    unsigned id, code;

    if (th_start(cpuw, 0, 0, &id)) {
        con_puts("thtest: cpus start error\r\n");
        return;
    }
    c_main = CPUID;
    while (c_work == 0xFF)
        ;
    th_join(id, 0, &code);
    say2("cpus main", c_main, "worker", c_work);
}

/* ---- interrupts off on CPU 1 (step T2, test 7) ---- */
/* Two workers, so that with the main thread asleep one runs on each CPU, neither having to move (smp.s's k_place: the
 * first to the other CPU, the second beside the main thread, which then sleeps): the one on CPU 1 turns interrupts
 * off there, sets stage to 1 and spins for ever (claimed with interrupts off, so once); the other then sleeps, so
 * that CPU 0, idle, takes what waits in CPU 1's queue (COM1's shell among it). */
static volatile unsigned c1_claimed;

static unsigned c1spinner(void *arg)
{
    (void)arg;
    for (;;) {
        if (CPUID == 1) {
            th_sei();
            if (CPUID == 1 && !c1_claimed) {
                c1_claimed = 1;
                stage = 1;
                for (;;)
                    ;
            }
            th_cli();
        }
        if (c1_claimed)                 /* (the other: asleep, so CPU 0 is free for the rest, CPU 1's queue too) */
            for (;;)
                tm_sleep(1000);
    }
}

static void c_c1spin(void)
{
    unsigned id, code;

    at();
    th_start(c1spinner, 0, 0, &id);
    th_start(c1spinner, 0, 0, &id);
    th_join(0, 0, &code);
    con_puts("thtest: c1spin joined\r\n");
}

/* ---- a foreground program's worker (step T2, test 10) ---- */
static unsigned list_flags(unsigned id)
{
    static struct {
        uint16_t len, count;
        struct proc_entry e[64];
    } b;
    unsigned i, n;

    b.len = sizeof b;
    proc_list((struct proc_list *)&b, &n);
    for (i = 0; i < b.count; i++)
        if (b.e[i].id == id)
            return b.e[i].flags;
    return 0x100u;
}

static volatile unsigned f_hold, f_fg, f_run, f_code, f_open;

static unsigned fgworker(void *arg)
{
    unsigned g, had, how;

    (void)arg;
    stage = 1;
    while (go < 1)
        ;
    con_puts("thtest: fgw worker out\r\n");
    f_hold = proc_hold(10, &g);
    proc_hold(0, &g);
    f_fg = proc_fg(1, &had);
    f_run = proc_run(SELF, "fgis", (unsigned *)&f_code, &how);
    f_open = vid_open();
    if (!f_open)
        vid_close();
    return 5;
}

static void c_fgw(void)
{
    unsigned id, code, e;

    proc_self(&self_id, &self_parent);
    at();
    th_start(fgworker, 0, 0, &id);
    e = th_join(id, 0, &code);
    say2("fgw hold", f_hold, "fg", f_fg);
    say2("fgw run", f_run, "code", f_code);
    say2("fgw open", f_open, "joined", e ? 1000u + e : code);
    say2("fgw listfg", list_flags(self_id) & PLF_FG, 0, 0);
    hold(2);
}

static void c_fgis(void)
{
    unsigned me, par;

    proc_self(&me, &par);
    os_exit(list_flags(me) & PLF_FG ? 1u : 0u);
}

/* ---- the foreground (review R266-3) ---- */
static volatile unsigned bg_key, bg_open;

static unsigned keyer(void *arg)
{
    (void)arg;
    bg_key = con_getc();
    return 0;
}

static unsigned opener(void *arg)
{
    (void)arg;
    bg_open = 1000u + vid_open();
    if (bg_open == 1000u)
        vid_close();
    return 0;
}

static void c_bg(const char *p)
{
    char w[8];
    unsigned id, code;

    word(&p, w, sizeof w);
    if (is(w, "park")) {
        th_start(opener, 0, 0, &id);
        th_join(id, 0, &code);
        say2("bg park open", bg_open - 1000u, 0, 0);
    } else {
        th_start(keyer, 0, 0, &id);
        th_join(id, 0, &code);
        adds("thtest: bg key ");
        ob[on++] = (char)bg_key;
        eol();
    }
}

/* ---- joins (review R266-7) ---- */
static volatile unsigned stop1, stop3;
static volatile unsigned j_self, j_main;

static unsigned spin1(void *arg)
{
    (void)arg;
    while (!stop1)
        ;
    return 1;
}

static unsigned spin3(void *arg)
{
    (void)arg;
    while (!stop3)
        ;
    return 3;
}

static unsigned selfjoin(void *arg)
{
    unsigned me, n, c;

    (void)arg;
    th_self(&me, &n);
    j_self = th_join(me, 0, &c);
    j_main = th_join(self_id, 0, &c);
    return 0;
}

static unsigned start_detached(unsigned (*fn)(void *), void *arg)
{
    struct th_start b;
    unsigned id = 0;

    b.flags = THF_DETACH;
    b.entry = (unsigned long)fn;
    b.arg = (unsigned long)arg;
    b.stack = 0;
    b.dp = 0;
    th_startb(&b, &id);
    return id;
}

static void c_joins(void)
{
    unsigned s1, s3, q, q2, d1, d2, w, x, code, par, e;

    proc_self(&self_id, &par);
    at();
    th_start(spin1, 0, 0, &s1);
    say2("joins nohang", th_join(s1, TJF_NOHANG, &code), 0, 0);
    say2("joins main's own", th_join(self_id, 0, &code), "bad flag", th_join(s1, 4, &code));
    th_start(selfjoin, 0, 0, &w);
    th_join(w, 0, &code);
    say2("joins worker itself", j_self, "worker main", j_main);
    say2("joins detach running", th_join(s1, TJF_DETACH, &code), "then join", th_join(s1, 0, &code));
    stop1 = 1;
    th_start(quick, (void *)9, 0, &q);
    e = th_join(q, 0, &code);
    say2("joins first", e, "code", code);
    say2("joins second", th_join(q, 0, &code), 0, 0);
    /* A zombie detached: collected at once. */
    th_start(quick, (void *)8, 0, &q2);
    say2("joins zombie id", q2, 0, 0);
    hold(1);
    say2("joins detach zombie", th_join(q2, TJF_DETACH, &code), 0, 0);
    hold(2);
    /* The sweeps: a detached zombie collected by TH_START (its place then free for the new one), and by TH_JOIN. */
    d1 = start_detached(quick, (void *)7);
    say2("joins detached id", d1, 0, 0);
    hold(3);
    th_start(spin3, 0, 0, &s3);
    say2("joins start took", s3, "swept's place", s3 == d1);
    d2 = start_detached(quick, (void *)6);
    say2("joins detached id", d2, 0, 0);
    hold(4);
    say2("joins nohang again", th_join(s3, TJF_NOHANG, &code), 0, 0);
    hold(5);
    stop3 = 1;
    e = th_join(s3, 0, &code);
    say2("joins last", e, "code", code);
    (void)x;
}

/* ---- state ---- */
static const char *dir;
static char envv[16];
static volatile unsigned st_cd, st_env, st_run, st_rcode, st_rhow, st_start, st_wait, st_wcode;

static unsigned printer(void *arg)
{
    unsigned len;

    (void)arg;
    printf("thtest: worker printf\n");
    fflush(stdout);
    st_cd = fs_chdir(dir);
    st_env = proc_envget("THV", envv, sizeof envv, &len);
    return 0;
}

static unsigned runner(void *arg)
{
    unsigned code, how;

    (void)arg;
    st_run = proc_run(SELF, "code 9", &code, &how);
    st_rcode = code;
    st_rhow = how;
    return 0;
}

static unsigned starter(void *arg)
{
    unsigned id, got, code, how;

    (void)arg;
    st_start = proc_start(SELF, "code 5", &id);
    if (!st_start) {
        st_wait = proc_wait(id, 0, &got, &code, &how);
        st_wcode = code;
    }
    return 0;
}

static void c_state(const char *p)
{
    static char d[64], cwd[80];
    unsigned id, code, len;

    word(&p, d, sizeof d);
    dir = d;
    th_start(printer, 0, 4096, &id);
    th_join(id, 0, &code);
    say2("state chdir", st_cd, "envget", st_env);
    adds("thtest: state env ");
    adds(envv);
    eol();
    proc_cwd(cwd, sizeof cwd, &len);
    adds("thtest: state cwd ");
    adds(cwd);
    eol();
    th_start(runner, 0, 0, &id);
    th_join(id, 0, &code);
    say2("state run", st_run, "code", st_rcode);
    th_start(starter, 0, 0, &id);
    th_join(id, 0, &code);
    say2("state start", st_start, "wait", st_wait);
    say2("state start code", st_wcode, 0, 0);
}

/* ---- detach ---- */
static unsigned c_detach(void)
{
    struct th_start b;
    unsigned id, n = 0, me;
    unsigned long p0, p1;

    at();
    hold(1);
    p0 = pool();
    b.flags = THF_DETACH;
    b.entry = (unsigned long)quick;
    b.arg = 3;
    b.stack = 0;
    b.dp = 0;
    th_startb(&b, &id);
    do
        th_self(&me, &n);
    while (n != 1);
    p1 = pool();
    adds("thtest: detach id ");
    addn(id);
    adds(" count ");
    addn(n);
    adds(p0 == p1 ? " pool same" : " pool differs");
    eol();
    hold(2);
    return 0;
}

/* ---- (step T3) lock and look ---- */
static struct th_lock lk;
static volatile unsigned long count;
static volatile unsigned char ran[4];
static volatile unsigned lk_held, lk_after;

static unsigned adder(void *arg)
{
    unsigned i, me = *(unsigned *)arg;

    for (i = 0; i < 2000u; i++) {
        th_lock(&lk);
        count = count + 1;              /* (a load, an add and a store: exact only under the lock) */
        th_unlock(&lk);
        ran[me] |= (unsigned char)(1u << CPUID);
    }
    return 0;
}

static unsigned holder(void *arg)
{
    (void)arg;
    th_lock(&lk);
    lk_held = 1;
    while (go < 2)
        ;
    lk_after++;
    th_unlock(&lk);
    return 0;
}

static unsigned plain(void *arg)
{
    (void)arg;
    th_lock(&lk);
    lk_after++;
    th_unlock(&lk);
    return 0;
}

static unsigned timed(void *arg)
{
    unsigned r;

    (void)arg;
    r = th_timedlock(&lk, 1);
    if (r) {
        lk_after++;
        th_unlock(&lk);
    }
    return r;
}

static void c_lock(void)
{
    unsigned id[4], arg[4], i, code, m = 0, h, w1, w2, t;

    at();
    for (i = 0; i < 4; i++) {
        arg[i] = i;
        th_start(adder, &arg[i], 0, &id[i]);
    }
    for (i = 0; i < 4; i++) {
        th_join(id[i], 0, &code);
        m |= ran[i];
    }
    say2("lock count", count, "cpus", m);
    th_start(holder, 0, 0, &h);
    while (!lk_held)
        ;
    th_start(plain, 0, 0, &w1);
    th_start(plain, 0, 0, &w2);
    hold_asleep(1);
    th_start(timed, 0, 0, &t);
    th_join(t, 0, &code);
    say2("lock timed", code, 0, 0);
    hold(2);
    th_join(h, 0, &code);
    th_join(w1, 0, &code);
    th_join(w2, 0, &code);
    say2("lock after", lk_after, 0, 0);
}

static volatile unsigned lv = 5, l_e, l_how;

static unsigned looker(void *arg)
{
    unsigned seen = lv;

    (void)arg;
    stage = 1;
    while (go < 1)
        ;
    l_e = th_wait(&lv, seen, 0, 0, (unsigned *)&l_how);
    return 0;
}

static void c_look(void)
{
    unsigned id, n = 99, e, code;

    at();
    th_start(looker, 0, 0, &id);
    while (stage < 1)
        ;
    lv = 6;
    e = th_wake(&lv, 0, &n);
    adds("thtest: look wake ");
    addn(e);
    adds(" n ");
    addn(n);
    eol();
    th_join(id, 0, &code);
    adds("thtest: look wait ");
    addn(l_e);
    adds(" how ");
    addn(l_how);
    eol();
}

/* ---- (step T3, review R274-1) how and order ---- */
static volatile unsigned hw, hw_e, hw_how = 99;

static unsigned hwaiter(void *arg)
{
    (void)arg;
    hw_e = th_wait(&hw, 0, 0, 60000u, (unsigned *)&hw_how);
    return 0;
}

static void c_how(void)
{
    unsigned id, e, how = 99, n = 99, code;

    at();
    e = th_wait(&hw, 0, 0, 1, &how);
    say2("how time", e, "how", how);
    th_start(hwaiter, 0, 0, &id);
    hold_asleep(1);
    e = th_wake(&hw, 0, &n);
    th_join(id, 0, &code);
    adds("thtest: how woken ");
    addn(e ? e : hw_e);
    adds(" n ");
    addn(n);
    adds(" how ");
    addn(hw_how);
    eol();
}

static volatile unsigned ow, ow_how[3];
static volatile unsigned char ow_done[3];

static unsigned owaiter(void *arg)
{
    unsigned me = *(unsigned *)arg, how = 99;

    th_wait(&ow, 0, 0, 0, &how);
    ow_how[me] = how;
    ow_done[me] = 1;
    return 0;
}

static void c_order(void)
{
    unsigned id[3], arg[3], i, n = 99, code;

    at();
    for (i = 0; i < 3; i++) {
        arg[i] = i;
        th_start(owaiter, &arg[i], 0, &id[i]);
        hold_asleep(i + 1);             /* (the test sees it asleep on the word before the next starts) */
    }
    th_wake(&ow, 1, &n);
    while (!ow_done[0] && !ow_done[1] && !ow_done[2])
        proc_yield();
    adds("thtest: order first n ");
    addn(n);
    adds(" woke");
    for (i = 0; i < 3; i++) {
        adds(" ");
        addn(ow_done[i]);
    }
    eol();
    hold_asleep(4);
    th_wake(&ow, 0, &n);
    for (i = 0; i < 3; i++)
        th_join(id[i], 0, &code);
    adds("thtest: order all n ");
    addn(n);
    adds(" how");
    for (i = 0; i < 3; i++) {
        adds(" ");
        addn(ow_how[i]);
    }
    eol();
}

int main(void)
{
    const char *p = proc_args();
    char w[12];
    unsigned n = 0;

    word(&p, w, sizeof w);
    if (is(w, "join"))
        c_join();
    else if (is(w, "victim"))
        c_victim(p);
    else if (is(w, "parent"))
        c_parent(p);
    else if (is(w, "limits"))
        c_limits();
    else if (is(w, "full"))
        c_full();
    else if (is(w, "state"))
        c_state(p);
    else if (is(w, "detach"))
        c_detach();
    else if (is(w, "runwait"))
        c_runwait();
    else if (is(w, "mfault"))
        c_mfault();
    else if (is(w, "wfault"))
        c_wfault();
    else if (is(w, "tfl"))
        c_tfl();
    else if (is(w, "tfa"))
        c_tfa();
    else if (is(w, "tfb"))
        c_tfb();
    else if (is(w, "cpus"))
        c_cpus();
    else if (is(w, "c1spin"))
        c_c1spin();
    else if (is(w, "fgw"))
        c_fgw();
    else if (is(w, "fgis"))
        c_fgis();
    else if (is(w, "bg"))
        c_bg(p);
    else if (is(w, "joins"))
        c_joins();
    else if (is(w, "lock"))
        c_lock();
    else if (is(w, "look"))
        c_look();
    else if (is(w, "how"))
        c_how();
    else if (is(w, "order"))
        c_order();
    else if (is(w, "hold")) {
        tag = "THC";
        at();
        hold(1);
        os_exit(3);
    }
    else if (is(w, "code")) {
        while (*p == ' ')
            p++;
        while (*p >= '0' && *p <= '9')
            n = n * 10u + (unsigned)(*p++ - '0');
        os_exit(n);
    } else if (is(w, "sleep"))
        for (;;)
            tm_sleep(1000);
    else
        con_puts("thtest: no such case\r\n");
    return 0;
}
