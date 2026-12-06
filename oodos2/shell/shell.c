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
 * Before each prompt: the kernel's notices said (OS_NOTICE: an unclaimed IRQ, a card change), every volume synced
 * (FS_SYNC: S5's P4), and SYSTEM: mounted again if a card change dropped it (S5's and S6's P5: PROPOSED). */
#include <string.h>
#include "shell.h"

int sh_exiting;
unsigned sh_exit_code;

/* ---- output ---- */

static char obuf[128];
static unsigned on;

void oflush(void)
{
    if (on) {
        obuf[on] = 0;
        con_puts(obuf);
        on = 0;
    }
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

void say_err(const char *what, const char *name, unsigned e)
{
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
#define HIST 8u
static char hist[HIST][SH_LINE + 1];
static unsigned hist_n;                     /* lines kept, counting up; the newest is hist[(hist_n - 1) % HIST] */

static void prompt(void)
{
    unsigned n;

    os_notice();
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

/* A line typed into line[]: its length. Backspace (or DEL) takes back a character; ^U or ^X the line; ^P and ^N
 * (or the arrow keys' ESC [ A and ESC [ B) step through the last 8 lines; ^T says the status; ^C drops the line;
 * Tab completes the last word (tab.c; a second Tab in a row lists the matches). */
static unsigned read_line(void)
{
    unsigned len = 0, back = 0;
    int c, last = 0, tabbed = 0, again, listed;

    for (;;) {
        oflush();
        c = con_getc();
        if (c == '\n' && last == '\r') {
            last = 0;
            continue;
        }
        last = c;
        again = tabbed;
        tabbed = c == '\t';
        if (c == '\r' || c == '\n') {
            outnl();
            line[len] = 0;
            return len;
        }
        if (c == 8 || c == 127) {
            if (len) {
                len--;
                erase(1);
            }
        } else if (c == 0x15 || c == 0x18) {
            erase(len);
            len = 0;
        } else if (c == 3) {
            out("^C");
            outnl();
            line[0] = 0;
            return 0;
        } else if (c == 0x14) {
            outnl();
            sh_status();
            out(cwd);
            out("> ");
            show(0, len);
        } else if (c == '\t') {
            len = sh_tab(line, len, again, &listed);
            if (listed) {
                out(cwd);
                out("> ");
                show(0, len);
            }
        } else if (c == 0x10 || c == 0x0E || c == 0x1B) {
            if (c == 0x1B) {                /* an arrow key's ESC [ A (up) or ESC [ B (down); anything else dropped */
                c = con_getc();
                if (c != '[' && c != 'O')
                    continue;
                c = con_getc();
                if (c == 'A')
                    c = 0x10;
                else if (c == 'B')
                    c = 0x0E;
                else
                    continue;
            }
            if (c == 0x10 && back < hist_n && back < HIST)
                back++;
            else if (c == 0x0E && back > 0)
                back--;
            else
                continue;
            erase(len);
            if (back)
                scpy(line, hist[(hist_n - back) % HIST], sizeof line);
            else
                line[0] = 0;
            len = slen(line);
            show(0, len);
        } else if (((c >= 32 && c < 127) || c >= 160) && len < SH_LINE) {
            line[len++] = (char)c;
            outc(c);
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

static void run_prog(const char *name, const char *args)
{
    unsigned e, code = 0, how = 0;

    if (!find(name)) {
        out(name);
        out(": no such command or program");
        outnl();
        return;
    }
    oflush();
    e = proc_run(ppath, args, &code, &how);
    if (e) {
        say_err(name, 0, e);
        return;
    }
    if (how == PW_BREAK) {
        out(name);
        out(": ended by Break");
        outnl();
    } else if (how == PW_FAULT) {
        out(name);
        out(": ended by a fault (BRK or COP)");
        outnl();
    } else if (code) {
        out(name);
        out(": exit code ");
        outu(code);
        outnl();
    }
}

/* ---- a command ---- */

static char cmdbuf[SH_LINE + 1];

/* The line in s (a copy is taken): a built-in, a volume alone ("WORK:", a CD), or a program. A comment (a ';' that
 * starts the line or follows a space) ends it. */
static void command(const char *s)
{
    char *p, *name;
    unsigned i;

    scpy(cmdbuf, s, sizeof cmdbuf);
    for (i = 0; cmdbuf[i]; i++)
        if (cmdbuf[i] == ';' && (i == 0 || cmdbuf[i - 1] == ' ' || cmdbuf[i - 1] == '\t')) {
            cmdbuf[i] = 0;
            break;
        }
    while (i > 0 && (cmdbuf[i - 1] == ' ' || cmdbuf[i - 1] == '\t'))
        cmdbuf[--i] = 0;
    p = cmdbuf;
    while (*p == ' ' || *p == '\t')
        p++;
    if (!*p)
        return;
    name = p;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    if (*p)
        *p++ = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (builtin(name, p))
        return;
    i = slen(name);
    if (i > 1 && name[i - 1] == ':' && !*p) {
        unsigned e = fs_chdir(name);
        if (e)
            say_err(name, 0, e);
        return;
    }
    run_prog(name, p);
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

/* os.h's block for OS_STATUS is os.inc's STB_SIZE, 28 bytes (vbcc packs structs). */
typedef char sh_check_sizes[sizeof(struct os_status) == 28 ? 1 : -1];
