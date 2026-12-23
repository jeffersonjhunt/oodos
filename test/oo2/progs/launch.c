/* launch.c: S7's launcher (hw/future/s7-loader.md, "The tests"): a .816 the shell runs as LAUNCH (build 9: until
 * then an S4 program at $020000, started by the debugging kernel's ^R) that runs .816 programs from a volume by
 * proc_run, as a shell would, by a script the test writes into ln_script. It first says where that is,
 * "launch: at script=XXXXXX", and waits for a key while the test writes it. Each line is a command; what it did goes
 * to the console:
 *
 *   mount NAME FILE          FILE (an image on the card) mounted as NAME:, left mounted at the end
 *   umount NAME              (P5) NAME: unmounted (its writes on the card): "umount: error E"
 *   cd PATH                  its current folder (a child starts in it)
 *   run PATH [ARGS]          PATH run with ARGS: "run: code N how H", or "run: error E"
 *   say TEXT                 TEXT on the console
 *
 * (P3, hw/future/sched.md's tests) And the process calls of interface 2:
 *
 *   start PATH [ARGS]        PATH started beside it (PROC_START): "start: id N", or "start: error E"
 *   wait ID [nohang]         PROC_WAIT for child ID (0: any): "wait: id N code C how H", or "wait: error E"
 *   kill ID                  PROC_KILL: "kill: error E"
 *   killtree ID              PROC_KILLTREE: "killtree: n N", or "killtree: error E"
 *   fg ID                    PROC_FG: "fg: had N", or "fg: error E"
 *   adopt 0|1                PROC_ADOPT: "adopt: was N", or "adopt: error E"
 *   list                     PROC_LIST: "list: N of M", then "list: id I parent P state S flags F NAME" for each
 *   sleep MS                 TM_SLEEP: "sleep: MS took T" (TM_MS before and after)
 *   trun PATH [ARGS]         run, timed: "trun: code N how H took T", or "trun: error E"
 *   yield                    PROC_YIELD: "yield: error E"
 *
 * (P6d, hw/future/p6.md's tests) And PROC_HOLD, with the devices whose holders may ask for one:
 *
 *   hold MS [BUSY]           PROC_HOLD, then BUSY ms on the CPU: "hold: granted N", or "hold: error E"
 *   busy MS                  MS ms on the CPU, by TM_MS
 *   frames N MS BUSY [SLEEP] N times: PROC_HOLD MS, BUSY ms on the CPU, then VID_DRAW's VOP_VSYNC (the display open),
 *                            or TM_SLEEP SLEEP: "frames: error E" (the first's, 0 none)
 *   vid 0|1                  VID_CLOSE or VID_OPEN: "vid: error E"
 *   snd 0|1                  SND_CLOSE or SND_OPEN: "snd: error E"
 *
 * (oodos#222) And waits on what the other programs are doing, so that a test's script goes on when a state holds, not
 * after a time. Each looks at PROC_LIST, asleep (TM_SLEEP 10) between its looks, until:
 *
 *   parked ID                ID parked: asleep until it is the foreground (PLF_PARKED: CON_IN in the background)
 *   asleep ID                ID there and asleep (PLS_WAITING), whatever it waits for
 *   running ID               ID there, ready or on the CPU, and has run 3 ticks (a scheduler's round): a program that
 *                            only computes (SPIN) is past its start, in its own code (a call is never preempted)
 *   gone ID                  ID no longer there: ended and collected
 *   idle                     no other process (but OODOS's own) ready or on the CPU
 *   sync N                   "launch: at go=XXXXXX sync=N" (where its `go` byte is, in hex), then asleep until the test
 *                            has written N there: a state only the test can see
 *
 * Given a command line, it runs that as its script instead, ';' between the lines, without waiting for a key, and
 * ends with "launch: inner done" (an inner launcher, for the orphans' tests).
 *
 * No printf (the C library kept out): its numbers by hand. */
#include "os.h"

/* The test writes the script here, once the program has said where. */
char ln_script[2048] = { '#' };

/* (oodos#222) sync's: the test writes N here. */
volatile unsigned char go;

static struct fs_mount fm;
/* list's eight entries; (oodos#222) the waits' look at every process (K_PROCS, 64). */
#define LIST_ROOM (4 + 8 * sizeof(struct proc_entry))
static union {
    struct proc_list b;
    char room[4 + 64 * sizeof(struct proc_entry)];
} pl;

/* (P3) Each line is put together here and written by one CON_WRITE, so that a program running beside it can't
 * break into it. */
static char ob[80];
static unsigned on;

static void adds(const char *s)
{
    while (*s && on < sizeof ob - 3)
        ob[on++] = *s++;
}

static void addn(unsigned n)
{
    char b[6];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i && on < sizeof ob - 3)
        ob[on++] = b[--i];
}

static void addhex(unsigned long v)
{
    int i;

    for (i = 20; i >= 0; i -= 4)
        if (on < sizeof ob - 3)
            ob[on++] = "0123456789ABCDEF"[(unsigned)(v >> i) & 15u];
}

static void eol(void)
{
    ob[on++] = '\r';
    ob[on++] = '\n';
    ob[on] = 0;
    con_puts(ob);
    on = 0;
}

static void say2(const char *a, unsigned n, const char *b, unsigned m)
{
    adds(a);
    addn(n);
    if (b) {
        adds(b);
        addn(m);
    }
    eol();
}

/* The word at *p, 0-ended in place; *p past it and its spaces. */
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

static unsigned num(char *w)
{
    unsigned n = 0;

    while (*w >= '0' && *w <= '9')
        n = n * 10u + (unsigned)(*w++ - '0');
    return n;
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* (P6d) ms milliseconds on the CPU: most of them in this program's own code, between its calls of TM_MS. */
static volatile unsigned spun;

static void busy(unsigned ms)
{
    unsigned long t = tm_ms();

    while (tm_ms() - t < ms)
        for (spun = 0; spun < 200u; spun++)
            ;
}

/* (oodos#222) The waits: what each looks for in PROC_LIST's entries. */
enum { W_PARKED, W_ASLEEP, W_RUNNING, W_GONE, W_IDLE };
static unsigned self;

/* 1 if `what` holds of process `id` (W_IDLE: of every other process) now. */
static int seen(int what, unsigned id)
{
    struct proc_entry *q = 0;
    unsigned k, n;

    pl.b.len = sizeof pl;
    if (proc_list(&pl.b, &n))
        return 0;
    for (k = 0; k < pl.b.count; k++) {
        struct proc_entry *e = &pl.b.e[k];

        if (what == W_IDLE) {
            if (e->id != self && !(e->flags & PLF_KERNEL) && (e->state == PLS_READY || e->state == PLS_RUNNING))
                return 0;
        } else if (e->id == id)
            q = e;
    }
    switch (what) {
    case W_PARKED:
        return q && (q->flags & PLF_PARKED);
    case W_ASLEEP:
        return q && q->state == PLS_WAITING;
    case W_RUNNING:
        return q && (q->state == PLS_READY || q->state == PLS_RUNNING) && q->ticks >= 3ul;
    case W_GONE:
        return !q;
    }
    return 1; /* W_IDLE: none ready */
}

static void until(int what, unsigned id)
{
    while (!seen(what, id))
        tm_sleep(10);
}

int main(void)
{
    char *line = ln_script, *next, *p, *c, *a1;
    const char *args = proc_args();
    unsigned e, code, how, vol, id, n, k;
    unsigned long at = (unsigned long)ln_script, t;
    int i, inner = *args != 0;
    char sep = '\n';

    proc_self(&self, &n);
    if (inner) {
        for (i = 0; args[i] && i < (int)sizeof ln_script - 1; i++)
            ln_script[i] = args[i];
        ln_script[i] = 0;
        sep = ';';
    } else {
        adds("launch: at script=");
        addhex(at);
        eol();
        con_getc();                     /* the script written meanwhile */
        con_puts("launch: running\r\n");
    }
    while (*line) {
        for (next = line; *next && *next != sep; next++)
            ;
        if (*next)
            *next++ = 0;
        p = line;
        c = word(&p);
        if (same(c, "mount")) {
            a1 = word(&p);
            fm.len = sizeof fm;
            fm.flags = 0;
            fm.name = a1;
            fm.path = word(&p);
            e = fs_mount(&fm, &vol);
            say2("mount: error ", e, 0, 0);
        } else if (same(c, "umount")) {
            say2("umount: error ", fs_unmount(word(&p)), 0, 0);
        } else if (same(c, "cd")) {
            say2("cd: error ", fs_chdir(word(&p)), 0, 0);
        } else if (same(c, "run")) {
            a1 = word(&p);
            e = proc_run(a1, *p ? p : 0, &code, &how);
            if (e)
                say2("run: error ", e, 0, 0);
            else
                say2("run: code ", code, " how ", how);
        } else if (same(c, "say")) {
            adds(p);
            eol();
        } else if (same(c, "start")) {
            a1 = word(&p);
            e = proc_start(a1, *p ? p : 0, &id);
            if (e)
                say2("start: error ", e, 0, 0);
            else
                say2("start: id ", id, 0, 0);
        } else if (same(c, "wait")) {
            id = num(word(&p));
            e = proc_wait(id, same(word(&p), "nohang") ? PWF_NOHANG : 0, &id, &code, &how);
            if (e)
                say2("wait: error ", e, 0, 0);
            else {
                say2("wait: id ", id, " code ", code);
                say2("wait: how ", how, 0, 0);
            }
        } else if (same(c, "kill")) {
            say2("kill: error ", proc_kill(num(word(&p))), 0, 0);
        } else if (same(c, "killtree")) {
            e = proc_killtree(num(word(&p)), &n);
            if (e)
                say2("killtree: error ", e, 0, 0);
            else
                say2("killtree: n ", n, 0, 0);
        } else if (same(c, "fg")) {
            e = proc_fg(num(word(&p)), &n);
            if (e)
                say2("fg: error ", e, 0, 0);
            else
                say2("fg: had ", n, 0, 0);
        } else if (same(c, "adopt")) {
            e = proc_adopt(num(word(&p)), &n);
            if (e)
                say2("adopt: error ", e, 0, 0);
            else
                say2("adopt: was ", n, 0, 0);
        } else if (same(c, "list")) {
            pl.b.len = LIST_ROOM;
            e = proc_list(&pl.b, &n);
            if (e)
                say2("list: error ", e, 0, 0);
            else {
                say2("list: ", pl.b.count, " of ", n);
                for (k = 0; k < pl.b.count; k++) {
                    struct proc_entry *q = &pl.b.e[k];
                    say2("list: id ", q->id, " parent ", q->parent);
                    say2("list: state ", q->state, " flags ", q->flags);
                    adds("list: name ");
                    for (i = 0; i < 16 && q->name[i]; i++)
                        ob[on++] = q->name[i];
                    eol();
                }
            }
        } else if (same(c, "sleep")) {
            n = num(word(&p));
            t = tm_ms();
            e = tm_sleep(n);
            t = tm_ms() - t;
            if (e)
                say2("sleep: error ", e, 0, 0);
            else
                say2("sleep: ", n, " took ", (unsigned)t);
        } else if (same(c, "trun")) {
            a1 = word(&p);
            t = tm_ms();
            e = proc_run(a1, *p ? p : 0, &code, &how);
            t = tm_ms() - t;
            if (e)
                say2("trun: error ", e, 0, 0);
            else {
                say2("trun: code ", code, " how ", how);
                say2("trun: took ", (unsigned)t, 0, 0);
            }
        } else if (same(c, "yield")) {
            say2("yield: error ", proc_yield(), 0, 0);
        } else if (same(c, "hold")) {
            n = num(word(&p));
            k = num(word(&p));
            e = proc_hold(n, &n);
            if (k)
                busy(k);
            if (e)
                say2("hold: error ", e, 0, 0);
            else
                say2("hold: granted ", n, 0, 0);
        } else if (same(c, "busy")) {
            busy(num(word(&p)));
        } else if (same(c, "frames")) {
            unsigned ms, on_cpu, zz;

            k = num(word(&p));
            ms = num(word(&p));
            on_cpu = num(word(&p));
            zz = num(word(&p));
            e = 0;
            while (k-- && !e) {
                e = proc_hold(ms, 0);
                busy(on_cpu);
                if (!e) {
                    if (zz)
                        e = tm_sleep(zz);
                    else
                        e = vid_draw(VOP_VSYNC, 0, 0);
                }
            }
            say2("frames: error ", e, 0, 0);
        } else if (same(c, "parked")) {
            until(W_PARKED, num(word(&p)));
        } else if (same(c, "asleep")) {
            until(W_ASLEEP, num(word(&p)));
        } else if (same(c, "running")) {
            until(W_RUNNING, num(word(&p)));
        } else if (same(c, "gone")) {
            until(W_GONE, num(word(&p)));
        } else if (same(c, "idle")) {
            until(W_IDLE, 0);
        } else if (same(c, "sync")) {
            n = num(word(&p));
            adds("launch: at go=");
            addhex((unsigned long)&go);
            adds(" sync=");
            addn(n);
            eol();
            while (go != (unsigned char)n)
                tm_sleep(10);
        } else if (same(c, "vid")) {
            if (num(word(&p)))
                e = vid_open();
            else
                e = vid_close();
            say2("vid: error ", e, 0, 0);
        } else if (same(c, "snd")) {
            if (num(word(&p)))
                e = snd_open();
            else
                e = snd_close();
            say2("snd: error ", e, 0, 0);
        }
        line = next;
    }
    con_puts(inner ? "launch: inner done\r\n" : "launch: done\r\n");
    return 0;
}
