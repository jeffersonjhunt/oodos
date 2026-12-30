/* shell.c: OODOS 2.x's shell (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md): the prompt, the line
 * editor, a script (Startup), and programs found on the search path and run by PROC_RUN. The built-ins are cmds.c's.
 * The user's book is the OODOS 2.x User's Guide (docs/oodos2-users-guide/).
 *
 * The kernel runs it (SYSTEM:/System/SHELL.816) at boot with SYSTEM:/System/Startup as its command line, and with
 * none whenever it ends. Its command line, if any, names a script: each of its lines is run as if typed, then the
 * prompt comes. A command is a built-in, or a program: (OOShell 22, OODOS 2.16) a name with no ':' or '/' is looked
 * for in the folders PATH names, in order, as NAME, NAME.816 or NAME.APP (a bundle); a path is taken as it is (or
 * with .816 or .APP). No folder is built into the search: the card's SYSTEM:/System/Environment sets
 * PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications (OODOS 2.18). The program gets the rest of the line as its
 * command line, and the shell says how it ended unless it ended with exit code 0 (the kernel says nothing for a
 * child: s7-loader.md).
 *
 * Tab completes the line's last word: tab.c (OODOS 2.2, hw/future/s-tab.md).
 *
 * Jobs (OODOS 2.3, hw/future/sched.md's P4): a program with `&` at the line's end is started beside the shell
 * (PROC_START) and said as "[n] NAME"; JOBS and FG are cmds.c's, KILL a program (../cmds/kill.c). Before each
 * prompt the jobs that ended are collected and said.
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

/* ---- STATUS (^T's content) ----
 * OOShell 12 (OODOS 2.9, hw/future/command-output.md): a label and its value a line, the values at column 11; the
 * uptime as a time (uptime.c), not OS_STATUS's milliseconds and ticks. -v (v) adds the uptime's seconds, then a blank
 * line and the counts that are for finding a fault: the interrupts and the keys lost. */

static struct os_status st;
static struct tm_info ti;

#define ST_COL  11u                         /* STATUS's value column: two past "Programs:" */

void sh_status(int v)
{
    unsigned e = os_status(&st), tick = 10u;    /* (the tick's period, if TM_INFO can't say) */

    if (e) {
        say_err("STATUS", 0, e);
        return;
    }
    ti.len = sizeof ti;
    if (!tm_info(&ti) && ti.tick_ms)
        tick = ti.tick_ms;
    outpad("Status:", ST_COL);
    out("up ");
    sh_uptime(st.ms, st.ticks, tick, v);
    outnl();
    outpad("Programs:", ST_COL);
    outu(st.procs);
    out(" running");
    outnl();
    if (st.len >= sizeof st) {                  /* (oodos issue 252) the CPUs OODOS brought up (interface 7's cpus) */
        outpad("CPUs:", ST_COL);
        outu(st.cpus);
        out(" running");
        outnl();
    }
    outpad("Memory:", ST_COL);
    outu(st.free / 1024UL);
    out(" KB free; bank 0's pool ");
    outu(st.pool);
    out(" bytes free");
    outnl();
    if (!v)
        return;
    outnl();
    outpad("IRQs:", ST_COL);
    outu(st.spurious);
    out(" spurious, ");
    outu(st.unclaimed);
    out(" unclaimed");
    outnl();
    outpad("Keys:", ST_COL);
    outu(st.keys_lost);
    out(" lost to a full queue");
    outnl();
}

/* (OOShell 19) The CPUs OODOS brought up into *n (OS_STATUS's cpus, interface 7): 1 if it said, else 0. */
int sh_cpus(unsigned *n)
{
    if (os_status(&st) || st.len < sizeof st)
        return 0;
    *n = st.cpus;
    return 1;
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

#define AHEAD 32u                           /* keys read and given back: (OODOS 2.13, oodos#95) typed ahead of the */
static unsigned char ahead[AHEAD];          /*   cursor's report (new_row), and a key read after a lone Esc */
static unsigned ahead_n;
static int in_file(void);
static void new_row(void);
static void unget_last(int c);
static int raw_within(unsigned ms);

static void prompt(void)
{
    unsigned n, e;

    con_fg();                               /* (build 42) a job, with &: no prompt until it can be typed at */
    os_notice();
    jobs_collect();                         /* (P4) the jobs that ended, said */
    fs_sync();
    if ((e = proc_cwd(cwd, sizeof cwd, &n)) == E_BADARG)    /* (OODOS 2.16) a folder past 511 characters (made so
                                               by a folder above it renamed, say): kept, and the prompt says why */
        scpy(cwd, "(the current folder's path is longer than 511 characters)", sizeof cwd);
    else if (e) {                           /* no current folder: its volume dropped by a card change */
        sys_again();
        if (fs_chdir("SYSTEM:/") || proc_cwd(cwd, sizeof cwd, &n))
            scpy(cwd, "(no volume)", sizeof cwd);
    } else
        sys_again();
    new_row();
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

/* (OODOS 2.13, oodos#95) The prompt on a row of its own: on the main screen, the terminal asked where its cursor is
 * (ESC [ 6 n, which TERM.BIN answers as ESC [ row ; column R, among the keys), and a new line begun if it isn't at
 * column 1, as when a program's last line had no line's end. The keys typed meanwhile are kept, in order, for the line
 * editor (unget). Not on COM1's terminal, nor with the input or output a file. */
#define CPR_MS 200u                         /* the answer: in this long, or not asked again until the next prompt */

static void new_row(void)
{
    struct con_size z;
    struct proc_stdio b;
    unsigned char got[AHEAD];
    unsigned n = 0, i, col = 0, semi = 0;
    int c;

    if (con_size(&z) || z.len < 6 || !z.cellw || in_file())
        return;
    b.flags = 0;
    if (proc_stdio(&b) || b.out != PROC_CONSOLE)
        return;
    out("\x1b[6n");
    oflush();
    for (;;) {
        c = raw_within(CPR_MS);
        if (c < 0)
            break;
        if (n == 0 && c != 0x1B) {          /* a key typed ahead: kept */
            unget_last(c);
            continue;
        }
        got[n++] = (unsigned char)c;
        if (n == 1 || (n == 2 && c == '['))
            continue;
        if (n > 2 && c >= '0' && c <= '9' && n < AHEAD) {
            if (semi)
                col = col * 10 + (c - '0');
            continue;
        }
        if (n > 2 && c == ';' && !semi) {
            semi = 1;
            continue;
        }
        if (n > 3 && c == 'R' && semi) {
            if (col != 1)
                outnl();
            return;
        }
        for (i = 0; i < n; i++)             /* not the answer: kept as keys */
            unget_last(got[i]);
        n = 0;
        col = semi = 0;
    }
    for (i = 0; i < n; i++)
        unget_last(got[i]);
}

/* ---- where the line is on the screen (oodos#108) ----
 * The editor keeps where the cursor is: its row, counted from the prompt's; its column; and whether a character was
 * just written in the last column, the cursor left on it and the next character going to the next line first (the
 * last column's rule, as a VT220's or xterm's: TERM.BIN, oodos#91). A line longer than a row runs on to the next, so
 * a cell is counted from the prompt's first: line[i] is at base + i. The prompt is taken to start a row. The cursor is
 * moved with the cursor's moves (ESC [ n A, B, C and D) and Backspace, which COM1's terminal reads too. */
static unsigned scols = 80;               /* the screen's width: (OODOS 2.12, oodos#93) the terminal's, at each prompt */
static unsigned base;                       /* the prompt's width: line[0]'s cell */
static unsigned crow, ccol;                 /* the cursor's row (from the prompt's) and column */
static int cwrap;                           /* a character just written in the last column, the cursor on it */

/* (OODOS 2.12, oodos#93) The terminal's width, CON_SIZE's: it follows the font (FONT); 80 if it can't be asked. */
unsigned sh_cols(void)
{
    struct con_size z;

    if (con_size(&z) || z.len < 4 || !z.cols)
        return 80;
    return z.cols;
}

/* The prompt just written: the cursor after it. */
static void at_prompt(void)
{
    unsigned q;

    scols = sh_cols();
    q = base - 1;                           /* the prompt's last cell */

    crow = q / scols;
    ccol = q % scols;
    cwrap = ccol == scols - 1;
    if (!cwrap)
        ccol++;
}

static void csi(unsigned n, int f)
{
    out("\x1b[");
    if (n != 1)
        outu(n);
    outc(f);
}

/* c written where the cursor is, as the screen does it. */
static void put(int c)
{
    if (cwrap) {
        crow++;
        ccol = 0;
        cwrap = 0;
    }
    outc(c);
    if (ccol == scols - 1)
        cwrap = 1;
    else
        ccol++;
}

static void show(unsigned from, unsigned to)
{
    while (from < to)
        put(line[from++]);
}

static void blank(unsigned n)
{
    while (n--)
        put(' ');
}

/* The cursor on cell q (counted from the prompt's first), the last column's wait ended. */
static void to_cell(unsigned q)
{
    unsigned r = q / scols, c = q % scols;

    if (r != crow) {                        /* (a move up or down ends the wait) */
        csi(r < crow ? crow - r : r - crow, r < crow ? 'A' : 'B');
        crow = r;
        cwrap = 0;
    }
    if (cwrap && c == ccol) {
        outc('\b');                         /* on the cell already: off it and back, the wait ended */
        csi(1, 'C');
    } else if (c + 1 == ccol)
        outc('\b');
    else if (c < ccol)
        csi(ccol - c, 'D');
    else if (c > ccol)
        csi(c - ccol, 'C');
    ccol = c;
    cwrap = 0;
}

/* The cursor where line[p] goes, len the line's length on the screen. The line's end at a row's start may have no row
 * under it yet (the screen's last): there the character before is written again, leaving the cursor as typing does. */
static void go(unsigned p, unsigned len)
{
    unsigned q = base + p;

    if (p == len && q % scols == 0) {
        if ((cwrap && (crow + 1) * scols == q) || (!cwrap && crow * scols == q && ccol == 0))
            return;
        to_cell(q - 1);
        put(p ? line[p - 1] : ' ');         /* (p 0: the prompt's last character, its space) */
    } else
        to_cell(q);
}

/* The line shown again from `from` (the cursor there), old the length it had on the screen; then the cursor to pos. */
static void redraw(unsigned from, unsigned len, unsigned old, unsigned pos)
{
    show(from, len);
    if (old > len)
        blank(old - len);
    go(pos, len > old ? len : old);
}

/* ---- the line editor (the shell 8, OODOS 2.8: hw/future/shell-programs.md) ----
 * The keys come from COM1's terminal and, with CON_MODE's CNM_KEYS, from the USB keyboard as the same sequences. What
 * follows the cursor is written again after an insert or a delete, then the cursor goes back to it (above). */

enum { K_NONE, K_UP, K_DOWN, K_RIGHT, K_LEFT, K_HOME, K_END, K_INS, K_DEL, K_PGUP, K_PGDN, K_WLEFT, K_WRIGHT };

#define ESC_MS 50u                          /* a lone Esc: nothing more in this long ((2.14) D-Flat's port's too:
                                               dflat/port/oo2vt.h's VT_ESC_MS) */

/* c given back: the next key read. */
static void unget(int c)
{
    if (ahead_n < AHEAD) {
        memmove(ahead + 1, ahead, ahead_n);
        ahead[0] = (unsigned char)c;
        ahead_n++;
    }
}

/* c kept after the keys given back already. */
static void unget_last(int c)
{
    if (ahead_n < AHEAD)
        ahead[ahead_n++] = (unsigned char)c;
}

/* The first key given back, or -1. */
static int got_back(void)
{
    int c;

    if (!ahead_n)
        return -1;
    c = ahead[0];
    ahead_n--;
    memmove(ahead, ahead + 1, ahead_n);
    return c;
}

static int getkey(void)
{
    int c = got_back();

    return c >= 0 ? c : con_getc();
}

/* The next key if one comes within ms milliseconds, else -1. */
static int key_within(unsigned ms)
{
    int c = got_back();

    return c >= 0 ? c : raw_within(ms);
}

/* The next key from the console, not one given back, if one comes within ms milliseconds, else -1. */
static int raw_within(unsigned ms)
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
        unget(c);                           /* Esc alone, then a key of its own */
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
    case 'A': return p2 > 1 ? K_NONE : K_UP;    /* (oodos#27) with Ctrl or Alt (or Shift, or the GUI key) held: */
    case 'B': return p2 > 1 ? K_NONE : K_DOWN;  /* nothing, the history kept to Up and Down alone */
    case 'C': return p2 && ((p2 - 1) & 4) ? K_WRIGHT : K_RIGHT;  /* xterm's 1 + Ctrl 4: a word */
    case 'D': return p2 && ((p2 - 1) & 4) ? K_WLEFT : K_LEFT;
    case 'H': return K_HOME;
    case 'F': return K_END;
    }
    return K_NONE;
}

/* A line typed into line[]: its length. Backspace (or DEL) takes back the character before the cursor, Delete the one
 * under it; Left, Right, Home, End and Ctrl with Left and Right move; typing inserts, or with Insert overtypes; ^U, ^X
 * or Esc take back the line; ^P and ^N (or Up and Down, with no modifier held) step through the last 10 lines, Page
 * Up and Page Down to the oldest and the newest; ^L clears the screen; ^T says the status; ^C drops the line; ^D on
 * an empty line ends the shell, as EXIT does; Tab completes the last word (tab.c; a second Tab in a row lists the
 * matches). */
static unsigned read_line(void)
{
    unsigned len = 0, pos = 0, back = 0, i, n, old;
    int c, k, last = 0, tabbed = 0, again, listed, over = 0;

    base = slen(cwd) + 2;                   /* the prompt: the folder and "> " */
    at_prompt();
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
            go(len, len);                   /* (on from the line's end, wherever the cursor was in it) */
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
            go(0, len);
            old = len;
            if (back)
                scpy(line, hist[(hist_n - back) % HIST], sizeof line);
            else
                line[0] = 0;
            len = pos = slen(line);
            redraw(0, len, old, pos);
        } else if (k == K_LEFT) {
            if (pos)
                go(--pos, len);
        } else if (k == K_RIGHT) {
            if (pos < len)
                put(line[pos++]);
        } else if (k == K_HOME) {
            pos = 0;
            go(0, len);
        } else if (k == K_END) {
            show(pos, len);
            pos = len;
        } else if (k == K_WLEFT) {
            i = pos;
            while (i && line[i - 1] == ' ')
                i--;
            while (i && line[i - 1] != ' ')
                i--;
            pos = i;
            go(pos, len);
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
                go(--pos, len);
            } else if (pos == len)
                continue;
            memmove(line + pos, line + pos + 1, len - pos - 1);
            len--;
            redraw(pos, len, len + 1, pos);
        } else if (c == 0x15 || c == 0x18) {
            go(0, len);
            old = len;
            len = pos = 0;
            redraw(0, 0, old, 0);
        } else if (c == 4) {                /* (OODOS 2.13, oodos issue 158) ^D on an empty line: the shell ends, as
                                               EXIT; with anything on the line, nothing */
            if (len)
                continue;
            outnl();
            sh_exiting = 1;
            line[0] = 0;
            return 0;
        } else if (c == 3) {
            go(len, len);
            out("^C");
            outnl();
            line[0] = 0;
            return 0;
        } else if (c == 0x0C || c == 0x14) {
            if (c == 0x0C) {                /* ^L: the screen cleared, the prompt and the line at its top */
                oflush();
                if (con_clear())
                    outnl();                /* (a kernel before 2.8: on a new line instead) */
                con_forget();               /* (OODOS 2.10) and the scrollback emptied, as CLEAR does */
            } else {
                go(len, len);
                outnl();
                sh_status(0);
            }
            out(cwd);
            out("> ");
            at_prompt();
            redraw(0, len, len, pos);
        } else if (c == '\t') {
            go(len, len);                   /* (it completes the line's last word: from its end) */
            old = len;
            len = sh_tab(line, len, again, &listed, &n);
            if (listed) {
                out(cwd);
                out("> ");
                at_prompt();
                show(0, len);
            } else if (n < len || n < old) {
                go(n, old);
                redraw(n, len, old, len);
            }
            pos = len;
        } else if ((c >= 32 && c < 127) || c >= 160) {
            if (over && pos < len) {
                line[pos++] = (char)c;
                put(c);
            } else if (len < SH_LINE) {
                memmove(line + pos + 1, line + pos, len - pos);
                line[pos] = (char)c;
                len++;
                redraw(pos, len, len, pos + 1);
                pos++;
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
char ppath[PATH_BUF];
unsigned sh_miss;

/* 1 if ppath is a program to run: a bundle, or a file named .816 or of type X816 (the loader trusts the header:
 * s7-loader.md's P7; this is only how the shell tells a program from a document). fi then holds its entry. */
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

const char *sh_found(void)
{
    return fi.name;
}

unsigned sh_folder(const char *p)
{
    unsigned e;

    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = p;
    if ((e = fs_info(&fi)) != 0)
        return e;
    return fi.kind == FSK_FOLDER ? 0 : E_NOTDIR;
}

static const char *const tails[] = { "", ".816", ".APP" };

/* (OOShell 22, OODOS 2.16, oodos issue 214: the owner's decisions of 2026-12-22) The program a command names, into
 * ppath: 1; or 0 if there is none, sh_miss saying why (0: none found; SH_NOPATH: PATH has no entry to look in; or an
 * error). A name with a ':' or a '/' is a path, taken as it is. Any other is looked for in PATH's entries alone, in
 * order (cmds/path.c: a relative one from the current folder, now), and in each as NAME, NAME.816 and NAME.APP; an
 * empty entry, and one too long for the name, are passed over, and one that isn't there, or can't be read, finds
 * nothing. No folder is looked in but PATH's: with PATH empty, only a path runs. */
int sh_find(const char *name)
{
    const char *p, *v, *s;
    char *b;
    unsigned t, n;
    int found = 0;

    sh_miss = 0;
    for (p = name; *p; p++)
        if (*p == ':' || *p == '/') {
            for (t = 0; t < 3; t++)
                if (slen(name) + slen(tails[t]) < PATH_BUF) {  /* (never cut short) */
                    scpy(ppath, name, PATH_BUF);
                    scat(ppath, tails[t], PATH_BUF);
                    if (runnable())
                        return 1;
                }
            return 0;
        }
    b = path_get(&sh_miss);
    if (sh_miss)
        return 0;
    if (path_empty(b))
        sh_miss = SH_NOPATH;
    for (v = b; !found && path_next(&v, &s, &n); )
        for (t = 0; n && t < 3 && !found; t++)
            found = path_join(ppath, s, n, name, tails[t]) && runnable();
    if (b)
        mem_free(b);
    return found;
}

/* A program not found, said: "NAME: no such command or program", and why if the shell can say it. */
void sh_notfound(const char *name)
{
    if (sh_miss && sh_miss != SH_NOPATH)
        say_err(name, 0, sh_miss);
    else                                    /* (the shell 9) the commands that are programs need SYSTEM: */
        say_bad(name, ": no such command or program", sh_miss ? " (PATH is empty)" :
                sys_there() ? "" : " (SYSTEM: isn't mounted)");
}

/* How a program ended, said as chapter 2's table has it: "NAME: ended by Break" and the rest; nothing for exit code
 * 0, unless `done` (a job's end, said before the prompt: "NAME: done"). (OOShell 24, oodos#269) Break's on a row of its
 * own: a new line begun first if the terminal's cursor isn't at a line's start (new_row), as when the program was
 * rewriting a line in place. */
static void say_how(const char *name, unsigned code, unsigned how, int done)
{
    if (how == PW_BREAK) {
        new_row();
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

    if (!sh_find(name)) {
        sh_notfound(name);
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

/* ---- the boot's plates (OOShell 19, OODOS 2.14, oodos issue 186; the owner's pick, option C, 2026-12-20, and the
 * shell's drawing, 2026-12-21) ----
 * Once at boot, after Startup and before the first prompt, the shell draws a row of OO-2 plates at the screen's top
 * left, one for each CPU OODOS brought up (OS_STATUS's cpus), 4 pixels apart, above the boot's text: the cursor kept
 * (ESC 7), the top left (ESC [ H), lines put in there for the plates' height (ESC [ n L, which moves the text and any
 * image down), the row as one sixel string, then the cursor back (ESC 8) and down those lines. The plate is
 * SYSTEM:/System/LOGO.SIX, a sixel image (img2sixel's, from the livery's 48-pixel plate), kept once on the card; the
 * row is made from it here, each band's runs written once for each plate with blank sixels between, so the terminal
 * draws it as any image (the Programmer's Guide's "Sixel images"). Terminal 0's shell draws it after running Startup
 * (its command line, the kernel's SH_STARTUP); COM1's (its first command line -BOOT) after reading Startup's LOGO lines,
 * and only if its far end says it draws sixel. Nothing is drawn after LOGO OFF, on a terminal without sixel, or with no
 * LOGO.SIX on the card (nothing said: the boot's text is all there is then). */
#define SH_STARTUP      "SYSTEM:/System/Startup"
#define LOGO_PATH       "SYSTEM:/System/LOGO.SIX"
#define LOGO_GAP        4u                  /* the pixels between plates */
#define LOGO_MAX        16u                 /* plates at most */

int sh_logo = 1;

static struct con_size lz;
static char sbuf[4096];                     /* (Startup's lines, then the plate's image) */

/* The number at *p (decimal), *p past it; 0 for none. */
static unsigned lnum(const char **p)
{
    unsigned n = 0;

    while (**p >= '0' && **p <= '9')
        n = n * 10u + (unsigned)(*(*p)++ - '0');
    return n;
}

/* The pixels the sixels from p to end cover, and *col the colour selected at end (as it was at p, if none is). */
static unsigned run_width(const char *p, const char *end, unsigned *col)
{
    unsigned w = 0, rep = 1;

    while (p < end) {
        if (*p == '#') {
            p++;
            *col = lnum(&p);
            while (p < end && (*p == ';' || (*p >= '0' && *p <= '9')))
                p++;
            continue;
        }
        if (*p == '!') {
            p++;
            rep = lnum(&p);
            continue;
        }
        if (*p >= '?' && *p <= '~') {
            w += rep;
            rep = 1;
        }
        p++;
    }
    return w;
}

/* The bytes p to end written. */
static void outn(const char *p, const char *end)
{
    while (p < end)
        outc(*p++);
}

static void logo_draw(void)
{
    unsigned h, e, got = 0, n = 1, k, pan = 1, pad = 1, ph = 0, pv = 0, cellh, rows, col = 0, c0, w, pitch;
    const char *p, *q, *end, *r;

    if (fs_open(LOGO_PATH, FSO_READ, &h))     /* (first: with no plate on the card, COM1's far end isn't asked) */
        return;
    e = fs_read(h, sbuf, sizeof sbuf - 1, &got);
    fs_close(h);
    if (e || got == sizeof sbuf - 1)
        return;
    memset(&lz, 0, sizeof lz);
    if (con_size(&lz))
        return;
    if ((lz.flags & CSF_REMOTE) && !(lz.flags & CSF_ANSWERED) && con_ask(&lz))
        return;
    if (!(lz.flags & CSF_SIXEL))
        return;
    sbuf[got] = 0;
    end = sbuf + got;
    for (q = sbuf; q < end && *q != 'q'; q++)    /* ESC P ... q: the image's start */
        ;
    if (q >= end || sbuf[0] != 0x1B || sbuf[1] != 'P')
        return;
    p = q + 1;
    if (*p == '"') {                            /* its raster attributes: the plate's size */
        p++;
        pan = lnum(&p);
        if (*p == ';')
            p++, pad = lnum(&p);
        if (*p == ';')
            p++, ph = lnum(&p);
        if (*p == ';')
            p++, pv = lnum(&p);
    }
    for (r = p; r < end && *r != 0x1B && *r != 0x18 && *r != 0x1A; r++)   /* its end: ESC \ (or CAN or SUB) */
        ;
    end = r;
    if (!ph || !pv)
        return;
    if (!sh_cpus(&n) || !n)
        n = 1;
    if (n > LOGO_MAX)
        n = LOGO_MAX;
    cellh = lz.cellh ? lz.cellh : 16u;          /* (a far end doesn't say its cell: a common one) */
    rows = (pv + cellh - 1u) / cellh;
    pitch = ph + LOGO_GAP;
    out("\0337\033[H\033[");
    outu(rows);
    outc('L');
    outn(sbuf, q + 1);                          /* ESC P ... q, as the plate's */
    outc('"');
    outu(pan);
    outc(';');
    outu(pad);
    outc(';');
    outu(n * pitch - LOGO_GAP);
    outc(';');
    outu(pv);
    while (p < end) {                           /* each run (to $ or -), once a plate */
        for (r = p; r < end && *r != '$' && *r != '-'; r++)
            ;
        c0 = col;
        w = run_width(p, r, &col);
        outn(p, r);
        for (k = 1; k < n; k++) {
            outc('!');
            outu(pitch - w);
            outc('?');
            outc('#');
            outu(c0);
            outn(p, r);
        }
        if (r < end)
            outc(*r++);
        p = r;
    }
    out("\033\\\0338\033[");
    outu(rows);
    outc('B');
    oflush();
}

/* Startup's LOGO lines, read and not run (COM1's shell: terminal 0's runs Startup). */
static void logo_startup(void)
{
    unsigned h, e, got = 0, i, start;
    char *p;
    const char *w;

    if (fs_open(SH_STARTUP, FSO_READ, &h))
        return;
    e = fs_read(h, sbuf, sizeof sbuf - 1, &got);
    fs_close(h);
    if (e)
        return;
    sbuf[got] = 0;
    for (i = 0, start = 0; i <= got; i++)
        if (sbuf[i] == '\r' || sbuf[i] == '\n' || sbuf[i] == 0) {
            sbuf[i] = 0;
            p = sbuf + start;
            if (same(word(&p), "LOGO") && *(w = word(&p)))
                sh_logo_word(w);
            start = i + 1;
        }
}

/* ---- a script: Startup, or any file named on the shell's command line ---- */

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

/* ---- the environment's file (OOShell 21, OODOS 2.16, oodos issue 212; the owner's decision 1 on oodos issue 40) ----
 * SYSTEM:/System/Environment: NAME=VALUE a line, each set in the shell's environment as SET NAME=VALUE sets it (a
 * value the rest of the line after '='), with Startup's line rules: a line that starts with ';', or the rest of a
 * line after a space and a ';', is a comment; blank lines are passed over; only the first 4095 bytes are read. (OODOS
 * 2.16, oodos issue 224) A line may be as long as a variable: a name (ENV_NAME_MAX), '=' and a value (ENV_VALUE_MAX),
 * 543 characters, its comment and spaces counted; a line typed, or one of Startup's, which are commands, stays at 255
 * (SH_LINE, PROC_ARGMAX). Read by every shell the kernel starts (its parent OODOS's own, 1), before Startup:
 * terminal 0's, COM1's, each virtual terminal's, and each run again after EXIT or Break, for only terminal 0's first
 * runs Startup. A shell a program runs gets its parent's environment instead, as any program does. A line that is
 * wrong is said, with its number, and the rest are read. (OOShell 22, oodos issue 214) No file: said in a line, and
 * the shell goes on with PATH not set, so that only a path runs until SET PATH sets it. */
#define SH_ENVIRON      "SYSTEM:/System/Environment"
#define ENV_LINE        (ENV_NAME_MAX + 1u + ENV_VALUE_MAX)   /* a line's characters at most */

static char ewho[48];                       /* "shell: SYSTEM:/System/Environment: line N" */

static void environ_file(void)
{
    unsigned h, e, got = 0, i, start, n = 0, k, m;
    int cr = 0;
    char *p, *q, c, d[6];

    if ((e = fs_open(SH_ENVIRON, FSO_READ, &h)) != 0) {
        if (e != E_NOTFOUND)
            say_err("shell", SH_ENVIRON, e);
        else
            say_bad("shell: " SH_ENVIRON, ": not found, so PATH is empty", "");
        return;
    }
    e = fs_read(h, sbuf, sizeof sbuf - 1, &got);
    fs_close(h);
    if (e) {
        say_err("shell", SH_ENVIRON, e);
        return;
    }
    if (got == sizeof sbuf - 1)
        say_bad("shell: " SH_ENVIRON, ": only its first 4095 bytes are read", "");
    sbuf[got] = 0;
    for (i = 0, start = 0; i <= got; i++) {
        c = sbuf[i];
        if (c != '\r' && c != '\n' && c != 0) {
            cr = 0;
            continue;
        }
        if (c == '\n' && cr) {             /* (CR LF: one line's end) */
            cr = 0;
            start = i + 1;
            continue;
        }
        cr = c == '\r';
        sbuf[i] = 0;
        p = sbuf + start;
        start = i + 1;
        scpy(ewho, "shell: " SH_ENVIRON ": line ", sizeof ewho);
        k = 0;
        m = ++n;
        do {
            d[k++] = (char)('0' + m % 10u);
            m /= 10u;
        } while (m);
        for (m = slen(ewho); k; )
            ewho[m++] = d[--k];
        ewho[m] = 0;
        if (slen(p) > ENV_LINE) {
            say_bad(ewho, ": too long", "");
            continue;
        }
        for (q = p; *q; q++)                /* a comment: ';' at the start, or after a space */
            if (*q == ';' && (q == p || q[-1] == ' ' || q[-1] == '\t')) {
                *q = 0;
                break;
            }
        while (q > p && (q[-1] == ' ' || q[-1] == '\t'))
            *--q = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            continue;
        for (q = p; *q && *q != '='; q++)
            ;
        if (!*q) {
            say_bad(ewho, ": ", "not NAME=VALUE");
            continue;
        }
        sh_setvar(ewho, p);
    }
}

/* ---- main ---- */

int main(void)
{
    const char *a = proc_args();
    int boot = 0;
    unsigned parent;

    con_mode(CNM_KEYS, 0);                  /* (the shell 8) the USB keyboard's editing keys as a terminal's; E_NOFUNC
                                               before OODOS 2.8, and the shell goes on without them */
    while (*a == ' ')
        a++;
    if (!proc_self(0, &parent) && parent == 1u)   /* (OOShell 21) a shell the kernel started: the environment's file */
        environ_file();
    if (same(a, "-BOOT")) {                 /* (OOShell 19) COM1's first run, at boot */
        logo_startup();
        boot = 1;
    } else if (*a) {
        boot = same(a, SH_STARTUP);         /* terminal 0's first run, at boot: Startup */
        script(a);
    }
    if (boot && sh_logo && !sh_exiting)
        logo_draw();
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

/* os.h's block for OS_STATUS is os.inc's STB_SIZE, 30 bytes (oocc packs structs). */
typedef char sh_check_sizes[sizeof(struct os_status) == 30 ? 1 : -1];
