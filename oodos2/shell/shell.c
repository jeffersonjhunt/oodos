/* shell.c: OODOS 2.x's shell (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md): the prompt, the line
 * editor, a script (Startup), and programs found on the search path and run by PROC_RUN. The built-ins are cmds.c's.
 * The user's book is the OODOS 2.x User's Guide (docs/oodos2-users-guide/).
 *
 * The kernel runs it (SYSTEM:/System/SHELL.816) at boot with SYSTEM:/System/Startup as its command line, and with
 * none whenever it ends. Its command line, if any, names a script: each of its lines is run as if typed, then the
 * prompt comes. A command is a built-in, or a program: a name with no ':' or '/' is looked for in the current folder,
 * then in SYSTEM:/System/Commands, as NAME, NAME.816 or NAME.APP (a bundle); a path is taken as it is (or with
 * .816). The program gets the rest of the line as its command line, and the shell says how it ended unless it ended
 * with exit code 0 (the kernel says nothing for a child: s7-loader.md).
 *
 * Tab completes the line's last word: tab.c (OODOS 2.2, hw/future/s-tab.md).
 *
 * Jobs (OODOS 2.3, hw/future/sched.md's P4): a program with `&` at the line's end is started beside the shell
 * (PROC_START) and said as "[n] NAME"; JOBS, FG and KILL are cmds.c's. Before each prompt the jobs that ended are
 * collected and said.
 *
 * Redirection (OODOS 2.3, hw/future/sched.md's P8): `>`, `>>`, `<`, `2>`, `2>>` and `2>&1` are taken off the line
 * (operators), their files opened and made the shell's own streams (redir_on: PROC_STDIO) while the built-in runs or
 * the program is started, which gets them; then the shell's are put back (redir_off).
 *
 * Before each prompt: the kernel's notices said (OS_NOTICE: an unclaimed IRQ, a card change), the ended jobs said, every volume synced
 * (FS_SYNC: S5's P4), and SYSTEM: mounted again if a card change dropped it (S5's and S6's P5: PROPOSED). */
#include <string.h>
#include "shell.h"

int sh_exiting;
unsigned sh_exit_code;

/* ---- output ---- */

static char obuf[128];
static unsigned on;
static int to_err;                          /* obuf goes to the errors stream */

void oflush(void)
{
    if (on) {
        obuf[on] = 0;
        if (to_err)
            con_eputs(obuf);
        else
            con_puts(obuf);
        on = 0;
    }
}

void oerr(int e)
{
    oflush();
    to_err = e;
}

void outc(int c)
{
    if (on >= sizeof obuf - 1)
        oflush();
    obuf[on++] = (char)c;
}

void out(const char *s)
{
    while (*s)
        outc(*s++);
}

void outnl(void)
{
    outc('\r');
    outc('\n');
    oflush();
}

void outu(unsigned long n)
{
    char b[11];
    int i = 0;

    do {
        b[i++] = (char)('0' + (unsigned)(n % 10UL));
        n /= 10UL;
    } while (n);
    while (i)
        outc(b[--i]);
}

void outu2(unsigned n)
{
    outc('0' + (int)(n / 10u % 10u));
    outc('0' + (int)(n % 10u));
}

void outpad(const char *s, unsigned width)
{
    unsigned n = slen(s);

    out(s);
    while (n++ < width)
        outc(' ');
}

/* ---- strings ---- */

unsigned slen(const char *s)
{
    unsigned n = 0;

    while (s[n])
        n++;
    return n;
}

void scpy(char *d, const char *s, unsigned cap)
{
    unsigned i = 0;

    while (s[i] && i + 1 < cap) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}

void scat(char *d, const char *s, unsigned cap)
{
    unsigned n = slen(d);

    if (n < cap)
        scpy(d + n, s, cap - n);
}

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

int same(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) {
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

int ends_with(const char *s, const char *tail)
{
    unsigned n = slen(s), m = slen(tail);

    return n >= m && same(s + n - m, tail);
}

char *word(char **p)
{
    char *s = *p, *w;

    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '"') {
        w = ++s;
        while (*s && *s != '"')
            s++;
    } else {
        w = s;
        while (*s && *s != ' ' && *s != '\t')
            s++;
    }
    if (*s)
        *s++ = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    *p = s;
    return w;
}

/* ---- errors as words: os.h's E_ codes, 1-25 ---- */

static const char *const errs[] = {
    "error",
    "no such function",                     /* E_NOFUNC */
    "an argument is out of range",          /* E_BADARG */
    "not enough memory",                    /* E_NOMEM */
    "not found",                            /* E_NOTFOUND */
    "too many open (a table is full)",      /* E_FULL */
    "in use",                               /* E_BUSY */
    "ended by Break",                       /* E_BREAK */
    "ended by a fault",                     /* E_FAULT */
    "the device failed",                    /* E_IO */
    "no card in the slot",                  /* E_NOMEDIA */
    "write-protected or read-only",         /* E_WPROT */
    "the card was changed",                 /* E_CHANGED */
    "the name is taken",                    /* E_EXISTS */
    "the folder isn't empty",               /* E_NOTEMPTY */
    "not a folder",                         /* E_NOTDIR */
    "a folder",                             /* E_ISDIR */
    "a name the rules refuse",              /* E_BADNAME */
    "the volume is full",                   /* E_NOSPACE */
    "not an OOFS or CP/M volume OODOS reads", /* E_BADFS */
    "the volume is damaged (fsck.oofs it)", /* E_DAMAGED */
    "the clock isn't set",                  /* E_NOTIME */
    "not a program OODOS runs",             /* E_BADPROG */
    "the volume can't do that",             /* E_UNSUPP (S9: a CP/M volume's folders, say) */
    "no such device (its card isn't fitted)", /* E_NODEV (S12a) */
    "no room in the video card's aperture", /* E_APERTURE (S12b) */
};

const char *err_word(unsigned e)
{
    const char *w;                          /* (through a local: s7-loader.md's P13) */

    if (e >= sizeof errs / sizeof errs[0])
        e = 0;
    w = errs[e];
    return w;
}

void say_bad(const char *a, const char *b, const char *c)
{
    oerr(1);
    out(a);
    out(b);
    out(c);
    outnl();
    oerr(0);
}

void say_err(const char *what, const char *name, unsigned e)
{
    oerr(1);
    if (what) {
        out(what);
        out(": ");
    }
    if (name) {
        out(name);
        out(": ");
    }
    out(err_word(e));
    if (e >= sizeof errs / sizeof errs[0] || e == 0) {
        out(" ");
        outu(e);
    }
    outnl();
    oerr(0);
}

/* ---- dates ---- */

void sh_date(const struct os_time *t)
{
    outu(t->year);
    outc('-');
    outu2(t->month);
    outc('-');
    outu2(t->day);
    outc(' ');
    outu2(t->hour);
    outc(':');
    outu2(t->minute);
    outc(':');
    outu2(t->second);
}

void sh_fatdate(unsigned long d)
{
    unsigned hi = (unsigned)(d >> 16), lo = (unsigned)d;

    if (!d) {
        out("none");
        return;
    }
    outu(1980u + (hi >> 9));
    outc('-');
    outu2((hi >> 5) & 15u);
    outc('-');
    outu2(hi & 31u);
    outc(' ');
    outu2(lo >> 11);
    outc(':');
    outu2((lo >> 5) & 63u);
    outc(':');
    outu2((lo & 31u) * 2u);
}

/* ---- STATUS (^T's content) ---- */

static struct os_status st;

void sh_status(void)
{
    unsigned e = os_status(&st);

    if (e) {
        say_err("STATUS", 0, e);
        return;
    }
    out("Status: up ");
    outu(st.ms);
    out(" ms, ");
    outu(st.ticks);
    out(" ticks; IRQs: ");
    outu(st.spurious);
    out(" spurious, ");
    outu(st.unclaimed);
    out(" unclaimed");
    outnl();
    out("Keys: ");
    outu(st.keys_lost);
    out(" lost to a full queue; programs: ");
    outu(st.procs);
    out(" running");
    outnl();
    out("Memory: ");
    outu(st.free / 1024UL);
    out(" KB free; bank 0's pool ");
    outu(st.pool);
    out(" bytes free");
    outnl();
}

/* ---- the system volume, found again after a card change (PROPOSED: s8-shell.md) ---- */

static struct fs_volinfo vi;
static struct fs_mount mt;
static int sys_said;                        /* the remount's failure said once, until it works */

static int sys_there(void)
{
    unsigned i, e;

    for (i = 0; i < FS_VOLUMES; i++) {
        memset(&vi, 0, sizeof vi);
        vi.len = sizeof vi;
        vi.index = i;
        if ((e = fs_volinfo(&vi)) != 0)
            return 0;
        if (same(vi.name, "SYSTEM"))
            return 1;
    }
    return 0;
}

static void sys_again(void)
{
    unsigned e, vol;

    if (sys_there())
        return;
    memset(&mt, 0, sizeof mt);
    mt.len = sizeof mt;
    mt.path = "SYSTEM.OOF";
    mt.name = "SYSTEM";
    e = fs_mount(&mt, &vol);
    if (e) {
        if (!sys_said)
            say_err("shell", "SYSTEM.OOF", e);
        sys_said = 1;
        return;
    }
    sys_said = 0;
    out("shell: SYSTEM.OOF mounted again as SYSTEM:");
    outnl();
}

/* ---- the prompt and the line editor ---- */

static char line[SH_LINE + 1];
static char cwd[SH_PATH];
#define HIST 10u
static char hist[HIST][SH_LINE + 1];
static unsigned hist_n;                     /* lines kept, counting up; the newest is hist[(hist_n - 1) % HIST] */

static void prompt(void)
{
    unsigned n;

    con_fg();                               /* (build 42) a job, with &: no prompt until it can be typed at */
    os_notice();
    jobs_collect();                         /* (P4) the jobs that ended, said */
    fs_sync();
    if (proc_cwd(cwd, sizeof cwd, &n)) {    /* no current folder: its volume dropped by a card change */
        sys_again();
        if (fs_chdir("SYSTEM:/") || proc_cwd(cwd, sizeof cwd, &n))
            scpy(cwd, "(no volume)", sizeof cwd);
    } else
        sys_again();
    out(cwd);
    out("> ");
    oflush();
}

/* 1 if the shell's input is a file, not the console. */
static int in_file(void)
{
    struct proc_stdio b;

    b.flags = 0;
    return !proc_stdio(&b) && b.in != PROC_CONSOLE;
}

static void show(unsigned from, unsigned to)
{
    while (from < to)
        outc(line[from++]);
}

static void erase(unsigned n)
{
    while (n--)
        out("\b \b");
}

static void left(unsigned n)
{
    while (n--)
        outc('\b');
}

/* ---- the line editor (the shell 8, OODOS 2.8: hw/future/shell-programs.md) ----
 * The keys come from COM1's terminal and, with CON_MODE's CNM_KEYS, from the USB keyboard as the same sequences. The
 * cursor is moved only by what every console has: Backspace back a column, a character printed forward one; what
 * follows the cursor is printed again after an insert or a delete, then Backspace back to it. */

enum { K_NONE, K_UP, K_DOWN, K_RIGHT, K_LEFT, K_HOME, K_END, K_INS, K_DEL, K_PGUP, K_PGDN, K_WLEFT, K_WRIGHT };

static int pend = -1;                       /* a key read after a lone Esc, given back */
#define ESC_MS 50u                          /* a lone Esc: nothing more in this long */

static int getkey(void)
{
    int c;

    if (pend >= 0) {
        c = pend;
        pend = -1;
        return c;
    }
    return con_getc();
}

/* The next key if one comes within ms milliseconds, else -1. */
static int key_within(unsigned ms)
{
    unsigned long t0 = tm_ms();

    for (;;) {
        if (con_status())
            return con_getc();
        if (tm_ms() - t0 >= ms)
            return -1;
        tm_sleep(1);
    }
}

/* After an ESC: a whole sequence read (ESC [ or ESC O, any digits and ';', then a final character from '@' to '~')
 * and what it means, K_NONE for one that means nothing here (dropped whole). -1: Esc alone. */
static int esc_seq(void)
{
    int c, intro, n = 0, p1 = 0, p2 = 0;

    c = key_within(ESC_MS);
    if (c < 0)
        return -1;
    if (c != '[' && c != 'O') {
        pend = c;                           /* Esc alone, then a key of its own */
        return -1;
    }
    intro = c;
    for (;;) {
        c = key_within(ESC_MS);
        if (c < 0)
            return K_NONE;                  /* cut short */
        if (c >= '0' && c <= '9') {
            if (n == 0)
                p1 = p1 * 10 + (c - '0');
            else
                p2 = p2 * 10 + (c - '0');
        } else if (c == ';')
            n++;
        else if (c >= 0x40 && c <= 0x7E)
            break;
        else if (c < 0x20 || c > 0x3F)
            return K_NONE;                  /* not a sequence's byte: dropped with it */
    }
    if (c == '~' && intro == '[') {
        switch (p1) {
        case 1: case 7: return K_HOME;
        case 4: case 8: return K_END;
        case 2: return K_INS;
        case 3: return K_DEL;
        case 5: return K_PGUP;
        case 6: return K_PGDN;
        }
        return K_NONE;
    }
    switch (c) {
    case 'A': return K_UP;
    case 'B': return K_DOWN;
    case 'C': return p2 && ((p2 - 1) & 4) ? K_WRIGHT : K_RIGHT;  /* xterm's 1 + Ctrl 4: a word */
    case 'D': return p2 && ((p2 - 1) & 4) ? K_WLEFT : K_LEFT;
    case 'H': return K_HOME;
    case 'F': return K_END;
    }
    return K_NONE;
}

/* A line typed into line[]: its length. Backspace (or DEL) takes back the character before the cursor, Delete the one
 * under it; Left, Right, Home, End and Ctrl with Left and Right move; typing inserts, or with Insert overtypes; ^U, ^X
 * or Esc take back the line; ^P and ^N (or Up and Down) step through the last 10 lines, Page Up and Page Down to the
 * oldest and the newest; ^L clears the screen; ^T says the status; ^C drops the line; Tab completes the last word
 * (tab.c; a second Tab in a row lists the matches). */
static unsigned read_line(void)
{
    unsigned len = 0, pos = 0, back = 0, i, n;
    int c, k, last = 0, tabbed = 0, again, listed, over = 0;

    for (;;) {
        oflush();
        c = getkey();
        if (c == 0x1A && in_file()) {       /* (P8) its input a file, at its end: this shell ends */
            outnl();
            sh_exiting = 1;
            line[len] = 0;
            return len;
        }
        if (c == '\n' && last == '\r') {
            last = 0;
            continue;
        }
        last = c;
        again = tabbed;
        tabbed = c == '\t';
        k = K_NONE;
        if (c == 0x1B) {
            k = esc_seq();
            if (k < 0)
                c = 0x15;                   /* Esc alone: the line taken back */
            else if (k == K_NONE)
                continue;
        } else if (c == 0x10)
            k = K_UP;
        else if (c == 0x0E)
            k = K_DOWN;
        if (c == '\r' || c == '\n') {
            outnl();
            line[len] = 0;
            return len;
        }
        if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN) {
            n = hist_n < HIST ? hist_n : HIST;  /* the lines there are to go back to */
            if (k == K_UP && back < n)
                back++;
            else if (k == K_DOWN && back > 0)
                back--;
            else if (k == K_PGUP && n && back != n)
                back = n;
            else if (k == K_PGDN && n && back != 1)
                back = 1;
            else
                continue;
            show(pos, len);
            erase(len);
            if (back)
                scpy(line, hist[(hist_n - back) % HIST], sizeof line);
            else
                line[0] = 0;
            len = pos = slen(line);
            show(0, len);
        } else if (k == K_LEFT) {
            if (pos) {
                pos--;
                left(1);
            }
        } else if (k == K_RIGHT) {
            if (pos < len)
                outc(line[pos++]);
        } else if (k == K_HOME) {
            left(pos);
            pos = 0;
        } else if (k == K_END) {
            show(pos, len);
            pos = len;
        } else if (k == K_WLEFT) {
            i = pos;
            while (i && line[i - 1] == ' ')
                i--;
            while (i && line[i - 1] != ' ')
                i--;
            left(pos - i);
            pos = i;
        } else if (k == K_WRIGHT) {
            i = pos;
            while (i < len && line[i] != ' ')
                i++;
            while (i < len && line[i] == ' ')
                i++;
            show(pos, i);
            pos = i;
        } else if (k == K_INS) {
            over = !over;
        } else if (k == K_DEL || c == 8 || c == 127) {
            if (k != K_DEL) {
                if (!pos)
                    continue;
                pos--;
                left(1);
            } else if (pos == len)
                continue;
            memmove(line + pos, line + pos + 1, len - pos - 1);
            len--;
            show(pos, len);
            outc(' ');
            left(len - pos + 1);
        } else if (c == 0x15 || c == 0x18) {
            show(pos, len);
            erase(len);
            len = pos = 0;
        } else if (c == 3) {
            out("^C");
            outnl();
            line[0] = 0;
            return 0;
        } else if (c == 0x0C || c == 0x14) {
            if (c == 0x0C) {                /* ^L: the screen cleared, the prompt and the line at its top */
                oflush();
                if (con_clear())
                    outnl();                /* (a kernel before 2.8: on a new line instead) */
            } else {
                outnl();
                sh_status();
            }
            out(cwd);
            out("> ");
            show(0, len);
            left(len - pos);
        } else if (c == '\t') {
            show(pos, len);                 /* (it completes the line's last word: from its end) */
            len = sh_tab(line, len, again, &listed);
            if (listed) {
                out(cwd);
                out("> ");
                show(0, len);
            }
            pos = len;
        } else if ((c >= 32 && c < 127) || c >= 160) {
            if (over && pos < len) {
                line[pos++] = (char)c;
                outc(c);
            } else if (len < SH_LINE) {
                memmove(line + pos + 1, line + pos, len - pos);
                line[pos] = (char)c;
                len++;
                show(pos, len);
                pos++;
                left(len - pos);
            }
        }
    }
}

static void remember(void)
{
    if (!line[0])
        return;
    if (hist_n && same(line, hist[(hist_n - 1) % HIST]))
        return;
    scpy(hist[hist_n % HIST], line, sizeof hist[0]);
    hist_n++;
}

/* ---- programs ---- */

static struct fs_info fi;
static char ppath[SH_PATH];

/* 1 if ppath is a program to run: a bundle, or a file named .816 or of type X816 (the loader trusts the header:
 * s7-loader.md's P7; this is only how the shell tells a program from a document). */
static int runnable(void)
{
    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = ppath;
    if (fs_info(&fi))
        return 0;
    if (fi.kind == FSK_FOLDER)
        return (fi.flags & FSF_BUNDLE) != 0;
    return ends_with(ppath, ".816") || memcmp(fi.type, "X816", 4) == 0;
}

/* Into ppath, dir then name then tail: 1 if it is runnable. */
static int try_path(const char *dir, const char *name, const char *tail)
{
    scpy(ppath, dir, sizeof ppath);
    scat(ppath, name, sizeof ppath);
    scat(ppath, tail, sizeof ppath);
    return runnable();
}

static const char *const tails[] = { "", ".816", ".APP" };
static const char *const dirs[] = { "", "SYSTEM:/System/Commands/" };

/* The program a command names, into ppath: 1, or 0 if there is none. */
static int find(const char *name)
{
    unsigned d, t, nd = 2;
    const char *dir, *tail;
    const char *p;

    for (p = name; *p; p++)
        if (*p == ':' || *p == '/')
            nd = 1;                         /* a path: as it is, not on the search path */
    for (d = 0; d < nd; d++)
        for (t = 0; t < 3; t++) {
            dir = dirs[d];
            tail = tails[t];
            if (try_path(nd == 1 ? "" : dir, name, tail))
                return 1;
        }
    return 0;
}

/* How a program ended, said as chapter 2's table has it: "NAME: ended by Break" and the rest; nothing for exit code
 * 0, unless `done` (a job's end, said before the prompt: "NAME: done"). */
static void say_how(const char *name, unsigned code, unsigned how, int done)
{
    if (how == PW_BREAK) {
        out(name);
        out(": ended by Break");
    } else if (how == PW_FAULT) {
        out(name);
        out(": ended by a fault (BRK or COP)");
    } else if (code) {
        out(name);
        out(": exit code ");
        outu(code);
    } else if (done) {
        out(name);
        out(": done");
    } else
        return;
    outnl();
}

/* ---- jobs (OODOS 2.3: hw/future/sched.md, P4) ---- */

static struct {
    unsigned id;
    char name[16];
} jobs[SH_JOBS];
static unsigned job_seq[SH_JOBS];           /* when each was started, counting up: FG with no n takes the latest */
static unsigned job_n;

const char *job_name(unsigned id)
{
    unsigned i;
    const char *n = "";                     /* (through a local: s7-loader.md's P13) */

    for (i = 0; i < SH_JOBS; i++)
        if (jobs[i].id == id && id) {
            n = jobs[i].name;
            break;
        }
    return n;
}

unsigned job_last(void)
{
    unsigned i, id = 0, best = 0;

    for (i = 0; i < SH_JOBS; i++)
        if (jobs[i].id && job_seq[i] >= best) {
            best = job_seq[i];
            id = jobs[i].id;
        }
    return id;
}

static void job_add(unsigned id, const char *name)
{
    unsigned i;

    for (i = 0; i < SH_JOBS; i++)
        if (!jobs[i].id) {
            jobs[i].id = id;
            scpy(jobs[i].name, name, sizeof jobs[i].name);
            job_seq[i] = ++job_n;
            return;
        }
}

/* "[n] NAME", or "[n]" alone for a job whose name wasn't kept. */
static char jtag[24];

static const char *job_tag(unsigned id)
{
    const char *n = job_name(id);
    char d[6];
    unsigned i = 0, k = 0;

    jtag[k++] = '[';
    do {
        d[i++] = (char)('0' + id % 10u);
        id /= 10u;
    } while (id);
    while (i)
        jtag[k++] = d[--i];
    jtag[k++] = ']';
    jtag[k] = 0;
    if (*n) {
        scat(jtag, " ", sizeof jtag);
        scat(jtag, n, sizeof jtag);
    }
    return jtag;
}

static void say_lost(const char *name, unsigned e)
{
    if (e)
        say_err(name, "not all of its output was written", e);
}

void job_said(const struct proc_wait *w, int fg)
{
    unsigned i, id = w->id;
    const char *n = fg ? job_name(id) : "";

    if (!*n)
        n = job_tag(id);
    say_how(n, w->code, w->how, !fg);
    say_lost(n, w->out);
    for (i = 0; i < SH_JOBS; i++)
        if (jobs[i].id == id)
            jobs[i].id = 0;
}

/* The shell's children that have ended, collected (PROC_WAIT without waiting) and said: "[n] NAME: done", or how it
 * ended. Its children are its jobs: a program it runs in the foreground is collected by PROC_RUN. */
void jobs_collect(void)
{
    struct proc_wait w;

    oflush();
    for (;;) {
        w.flags = PWF_NOHANG;
        w.id = 0;
        if (proc_waitb(&w))
            return;
        job_said(&w, 0);
    }
}

/* ---- redirection (OODOS 2.3: hw/future/sched.md, P8) ---- */

static char rbuf[SH_LINE + 1];              /* the line's redirections' paths, each 0-ended */
static char *r_path[3];                     /* the input's, the output's and the errors' path, 0 for none */
static unsigned r_mode[3];                  /*   and how each is opened (FSO_) */
static int r_join;                          /* 2>&1: the errors to wherever the output goes */
static unsigned r_h[3];                     /* the handles open, 0 none */
static struct proc_stdio r_io;              /* the streams set, then (PROC_STDIO's) as they were */

/* The handles closed: 0, or the error if what was written through one didn't all reach its file. */
static unsigned redir_close(void)
{
    unsigned s, e, bad = 0;

    for (s = 0; s < 3; s++)
        if (r_h[s]) {
            e = fs_close(r_h[s]);
            if (e)
                bad = e;
            r_h[s] = 0;
        }
    return bad;
}

/* The line's redirections made the shell's streams: 0; or, said, the error. */
static unsigned redir_on(void)
{
    uint16_t *v = &r_io.in;
    unsigned s, e;

    r_io.flags = 0;
    for (s = 0; s < 3; s++) {
        if (!r_path[s])
            continue;
        if ((e = fs_open(r_path[s], r_mode[s], &r_h[s])) != 0) {
            r_h[s] = 0;
            redir_close();
            say_err(r_path[s], 0, e);
            return e;
        }
        v[s] = (uint16_t)r_h[s];
        r_io.flags |= (uint16_t)(SIF_IN << s);
    }
    if (r_join && r_h[1]) {
        r_io.err = (uint16_t)r_h[1];
        r_io.flags |= SIF_ERR;
    } else if (r_join) {                    /* the output not redirected here: wherever the shell's own goes */
        struct proc_stdio now;

        now.flags = 0;
        if (!proc_stdio(&now)) {
            r_io.err = now.out;
            r_io.flags |= SIF_ERR;
        }
    }
    if (!r_io.flags)
        return 0;
    oflush();
    if ((e = proc_stdio(&r_io)) != 0) {
        r_io.flags = 0;
        redir_close();
        say_err(r_path[0] ? r_path[0] : r_path[1] ? r_path[1] : r_path[2], 0, e);   /* a folder, say */
    }
    return e;
}

/* The shell's own streams again, and its handles closed: a program started has them still, and if it writes what
 * can't all be written, its end says so (job_said). What the command (name) wrote and couldn't be is said here. */
static void redir_off(const char *name)
{
    if (!r_io.flags)
        return;
    oflush();
    proc_stdio(&r_io);
    r_io.flags = 0;
    say_lost(name, redir_close());
}

/* A program run: in the foreground by PROC_RUN, which waits for it; or, with `&` (bg), started beside the shell by
 * PROC_START, said as "[n] NAME", and the prompt given back. */
static void run_prog(const char *name, const char *args, int bg)
{
    unsigned e, id, code = 0, how = 0;

    if (!find(name)) {
        say_bad(name, ": no such command or program", "");
        return;
    }
    oflush();
    if (redir_on())
        return;
    if (bg) {
        struct proc_run b;

        b.flags = PRF_PARK;                 /* (build 42) it waits for FG before it takes the screen or the keys */
        b.path = ppath;
        b.args = args;
        e = proc_startb(&b, &id);
        redir_off(name);
        if (e) {
            say_err(name, 0, e);
            return;
        }
        job_add(id, name);
        out(job_tag(id));
        outnl();
        return;
    }
    e = proc_run(ppath, args, &code, &how);
    redir_off(name);
    if (e) {
        say_err(name, 0, e);
        return;
    }
    say_how(name, code, how, 0);
}

/* ---- a command ---- */

static char cmdbuf[SH_LINE + 1];

/* 1 if name is a built-in's. */
static int is_builtin(const char *name)
{
    unsigned i;
    const char *b;

    for (i = 0; (b = builtin_name(i)) != 0; i++)
        if (same(name, b))
            return 1;
    return 0;
}

/* 1 if the character at cmdbuf[i] is outside double quotes. */
static int unquoted(unsigned i)
{
    unsigned j, q = 0;

    for (j = 0; j < i; j++)
        if (cmdbuf[j] == '"')
            q ^= 1u;
    return !q;
}

static int space(int c)
{
    return c == ' ' || c == '\t';
}

/* The line's redirections, taken off cmdbuf into r_path, r_mode and r_join: `< PATH`, `> PATH`, `>> PATH`, `2> PATH`,
 * `2>> PATH` and `2>&1`, outside double quotes, anywhere on the line. A path may follow at once or after spaces, and
 * in double quotes holds anything; the `2` is a word's first character (`A2>X` is A2 with its output to X). Of two
 * for one stream, the last. 0, or 1 if one names no file (said). */
static int redirections(void)
{
    unsigned i = 0, o = 0, b = 0, s, q = 0;
    char c;

    r_path[0] = r_path[1] = r_path[2] = 0;
    r_join = 0;
    while ((c = cmdbuf[i]) != 0) {
        if (c == '"')
            q ^= 1u;
        s = 3;
        if (!q && c == '<')
            s = 0;
        else if (!q && c == '>')
            s = 1;
        else if (!q && c == '2' && cmdbuf[i + 1] == '>' && (i == 0 || space(cmdbuf[i - 1]))) {
            s = 2;
            i++;
        }
        if (s == 3) {
            cmdbuf[o++] = c;
            i++;
            continue;
        }
        i++;
        if (s == 2 && cmdbuf[i] == '&' && cmdbuf[i + 1] == '1') {
            i += 2;
            r_join = 1;
            r_path[2] = 0;
        } else {
            r_mode[s] = s ? FSO_WRITE | FSO_CREATE | FSO_TRUNC : FSO_READ;
            if (s && cmdbuf[i] == '>') {
                i++;
                r_mode[s] = FSO_WRITE | FSO_CREATE | FSO_APPEND;
            }
            while (space(cmdbuf[i]))
                i++;
            r_path[s] = rbuf + b;
            if (cmdbuf[i] == '"') {
                for (i++; cmdbuf[i] && cmdbuf[i] != '"'; i++)
                    rbuf[b++] = cmdbuf[i];
                if (cmdbuf[i])
                    i++;
            } else
                while (cmdbuf[i] && !space(cmdbuf[i]) && cmdbuf[i] != '<' && cmdbuf[i] != '>')
                    rbuf[b++] = cmdbuf[i++];
            rbuf[b++] = 0;
            if (!r_path[s][0]) {
                say_bad(s == 0 ? "<" : s == 1 ? ">" : "2>", ": what file?", "");
                return 1;
            }
            if (s == 2)
                r_join = 0;
        }
        while (o > 0 && space(cmdbuf[o - 1]))   /* a space where it was, and none at the end */
            o--;
        if (o > 0 && cmdbuf[i])
            cmdbuf[o++] = ' ';
        while (space(cmdbuf[i]))
            i++;
    }
    while (o > 0 && space(cmdbuf[o - 1]))
        o--;
    cmdbuf[o] = 0;
    return 0;
}

/* The line's `&`, taken off cmdbuf (its length n, trailing spaces gone) before the name is split: 1 if it ends in one
 * (a word of its own, outside quotes: run in the background), the `&` and the spaces before it removed. `2>&1` is
 * never read as one. (P4. Pipes' `|`, P9, is to be taken off the line too, outside quotes.) */
static int operators(unsigned n)
{
    if (n == 0 || cmdbuf[n - 1] != '&' || !unquoted(n - 1))
        return 0;
    if (n > 1 && cmdbuf[n - 2] != ' ' && cmdbuf[n - 2] != '\t')
        return 0;
    cmdbuf[--n] = 0;
    while (n > 0 && (cmdbuf[n - 1] == ' ' || cmdbuf[n - 1] == '\t'))
        cmdbuf[--n] = 0;
    return 1;
}

/* The line in s (a copy is taken): a built-in, a volume alone ("WORK:", a CD), or a program; a program with `&` at
 * the line's end runs in the background. A comment (a ';' that starts the line or follows a space) ends it. */
static void command(const char *s)
{
    char *p, *name;
    unsigned i;
    int bg;

    scpy(cmdbuf, s, sizeof cmdbuf);
    for (i = 0; cmdbuf[i]; i++)
        if (cmdbuf[i] == ';' && (i == 0 || cmdbuf[i - 1] == ' ' || cmdbuf[i - 1] == '\t')) {
            cmdbuf[i] = 0;
            break;
        }
    while (i > 0 && (cmdbuf[i - 1] == ' ' || cmdbuf[i - 1] == '\t'))
        cmdbuf[--i] = 0;
    bg = operators(i);
    if (redirections())
        return;
    p = cmdbuf;
    while (*p == ' ' || *p == '\t')
        p++;
    if (!*p) {
        if (bg) {
            out("&: run what? (a program's name, then &)");
            outnl();
        } else if (r_path[0] || r_path[1] || r_path[2] || r_join) {
            out("<, >: run what? (a command, then where its input or output goes)");
            outnl();
        }
        return;
    }
    name = p;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    if (*p)
        *p++ = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    i = slen(name);
    if (bg && (is_builtin(name) || (i > 1 && name[i - 1] == ':' && !*p))) {
        out(name);
        out(": a built-in command runs in the shell, not in the background");
        outnl();
        return;
    }
    if (is_builtin(name)) {
        if (!redir_on()) {
            builtin(name, p);
            redir_off(name);
        }
        return;
    }
    if (i > 1 && name[i - 1] == ':' && !*p) {
        unsigned e = fs_chdir(name);
        if (e)
            say_err(name, 0, e);
        return;
    }
    run_prog(name, p, bg);
}

/* ---- a script: Startup, or any file named on the shell's command line ---- */

static char sbuf[4096];

static void script(const char *path)
{
    unsigned h, e, got = 0, i, start;

    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err("shell", path, e);
        return;
    }
    e = fs_read(h, sbuf, sizeof sbuf - 1, &got);
    fs_close(h);
    if (e) {
        say_err("shell", path, e);
        return;
    }
    if (got == sizeof sbuf - 1) {
        out("shell: ");
        out(path);
        out(": only its first 4095 bytes are read");
        outnl();
    }
    sbuf[got] = 0;
    for (i = 0, start = 0; i <= got && !sh_exiting; i++)
        if (sbuf[i] == '\r' || sbuf[i] == '\n' || sbuf[i] == 0) {
            sbuf[i] = 0;
            if (i - start > SH_LINE) {
                out("shell: a line of ");
                out(path);
                out(" is too long");
                outnl();
            } else
                command(sbuf + start);
            start = i + 1;
        }
}

/* ---- main ---- */

int main(void)
{
    const char *a = proc_args();

    con_mode(CNM_KEYS, 0);                  /* (the shell 8) the USB keyboard's editing keys as a terminal's; E_NOFUNC
                                               before OODOS 2.8, and the shell goes on without them */
    while (*a == ' ')
        a++;
    if (*a)
        script(a);
    while (!sh_exiting) {
        prompt();
        if (read_line()) {
            remember();
            command(line);
        }
        oflush();
    }
    oflush();
    return (int)sh_exit_code;
}

/* os.h's block for OS_STATUS is os.inc's STB_SIZE, 28 bytes (oocc packs structs). */
typedef char sh_check_sizes[sizeof(struct os_status) == 28 ? 1 : -1];
