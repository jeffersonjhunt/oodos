/* thtest.c: (OODOS 2.17, oodos issue 264, step T1) threads in one program, from C: test_oo2_threads's. Its command line
 * names a case, then the case's words. Each line it says starts "thtest: ", by one CON_WRITE. Where the test must
 * hold it, it says "THTEST: at stage=XXXXXX go=XXXXXX" first (a victim "THV: at ..."), its main thread's; a hold n is the main thread setting stage to n and
 * spinning in its own code until the test writes n or more into go (the test reads and writes them through the
 * emulator's memory interface, never by time).
 *
 *   join                  a worker sums 1-100 into a global and returns 7; joined: "thtest: join code 7 sum 5050
 *                         pool same" (os_status's bank 0 pool, before the start and after the join; "pool differs A B"
 *                         if not). Holds 1 (before the start) and 2 (after the join).
 *   victim kill|exit      three workers: one spinning in its own code on go, one asleep in TH_JOIN of the spinner, and
 *                         one writing with CON_OUT (with exit: until go is 1, then OS_EXIT 42). The main thread
 *                         waits in TH_JOIN 0. Says "thtest: victim ready" once all three are started (its stage 1).
 *   parent kill|exit      starts "victim kill|exit" (PROC_START), says "thtest: parent child N", holds 1; with kill,
 *                         PROC_KILL of it; then PROC_WAIT for it: "thtest: parent wait N code C how H", and again
 *                         with PWF_NOHANG: "thtest: parent again E". Holds 2.
 *   limits                test 9's checks, a line each (below), with holds 1 (seven quick workers' records zombies),
 *                         2 (a worker's ticks counted: asleep, TM_SLEEP, between its looks at go).
 *   full                  holds 1 (the test fills the table); TH_START: "thtest: full start E"; PROC_KILL of COM1's
 *                         shell (ID 64): "thtest: full kill E"; holds 2 (the test empties the table again).
 *   state DIR             test 11's: a worker's printf (to the program's output stream) and FS_CHDIR DIR and
 *                         PROC_ENVGET THV; the main thread's PROC_CWD; a worker's PROC_RUN of "code 9"; another's
 *                         PROC_START of "code 5" and PROC_WAIT for it.
 *   detach                a detached worker returns; TH_SELF until it is collected (the count 1): "thtest: detach
 *                         id N count 1 pool same". Holds 1 (before the start) and 2 (after the line).
 *   code N                OS_EXIT N.
 *   sleep                 TM_SLEEP for ever (a child to be ended). */
#include "os.h"
#include <stdio.h>

#define SELF "SYSTEM:/System/Commands/THTEST.816"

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
static void c_full(void)
{
    unsigned x;

    at();
    hold(1);
    say2("full start", th_start(spinner_n, 0, 0, &x), 0, 0);
    say2("full kill", proc_kill(64), 0, 0);
    hold(2);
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
