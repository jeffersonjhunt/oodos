/* cmds.c: the shell's built-in commands (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md). Each is an
 * entry of the User's Guide's chapter 3 (docs/oodos2-users-guide/03-commands.md#sh-NAME), which check_docs.py holds
 * to the table below: the lines between "built-ins:" and "(end of the built-ins)", one a built-in.
 *
 * What stays built in (hw/future/shell-programs.md, section 3) changes or reports the shell's own state, or must work
 * when no program can be loaded; every other command is a program (the table after it).
 *
 * A built-in's arguments are words, split at spaces; "..." holds a name with spaces. Its errors are said as
 * "NAME: what: word" (shell.c's say_err). */
#include <string.h>
#include "shell.h"

static int c_buffer(char *a);
static int c_cd(char *a);
static int c_cls(char *a);
static int c_clear(char *a);
static int c_status(char *a);
static int c_ver(char *a);
static int c_echo(char *a);
static int c_exit(char *a);
static int c_fg(char *a);
static int c_jobs(char *a);
static int c_logo(char *a);
static int c_monitor(char *a);
static int c_reboot(char *a);
static int c_set(char *a);
static int c_which(char *a);

struct cmd {
    const char *name;
    int (*fn)(char *);
};

static const struct cmd cmds[] = {
    /* built-ins: */
    { "BUFFER", c_buffer },
    { "CD", c_cd },
    { "CLEAR", c_clear },
    { "CLS", c_cls },
    { "ECHO", c_echo },
    { "EXIT", c_exit },
    { "FG", c_fg },
    { "JOBS", c_jobs },
    { "LOGO", c_logo },
    { "MONITOR", c_monitor },
    { "REBOOT", c_reboot },
    { "SET", c_set },
    { "STATUS", c_status },
    { "VER", c_ver },
    { "WHICH", c_which },
    /* (end of the built-ins) */
};
#define NCMDS (sizeof cmds / sizeof cmds[0])

/* The commands that are programs in SYSTEM:/System/Commands (the shell 9, OODOS 2.8: hw/future/shell-programs.md;
 * oodos2/cmds; HELP from milestone 1 of hw/future/help-system.md; the shell 10, its milestone 3: DATE, TIME, MOUNT,
 * TYPE, INFO, SETTYPE and KILL, which were built in, and TREE; the shell 11, its milestone 4: ZIP and UNZIP; OOShell
 * 12: FONT, hw/future/font-manager.md's milestone 1; OOShell 14: CARDS, OODOS 2.10, oodos issue 32; OOShell 15:
 * MODE, OODOS 2.12, oodos issue 121; OOShell 18: DEBUG, OODOS 2.14, oodos issue 169; OOShell 20: VIEW, OODOS 2.14,
 * oodos issue 179; OOShell 23: BENCH, OODOS 2.16, oodos issue 261; OOShell 24: PLAY, OODOS 2.17, oodos issue
 * 269): each an entry of chapter 3 too, which check_docs.py holds to the lines between "programs:" and "(end of the
 * programs)", one a program, in name order. (What each does is HELP's to say, from the User's Guide:
 * SYSTEM:/System/Help/OODOS.HLP.) From OOShell 22 (OODOS 2.16, oodos issue 214: the owner, 2026-12-22) the shell
 * finds them as it finds any program, by PATH alone, with no look in SYSTEM:/System/Commands first: so the table is
 * the books' list only, not built. */
#if 0
static const char *const progs[] = {
    /* programs: */
    "BENCH",
    "CARDS",
    "COPY",
    "DATE",
    "DEBUG",
    "DELETE",
    "DIR",
    "FONT",
    "HELP",
    "INFO",
    "KILL",
    "MKDIR",
    "MODE",
    "MOUNT",
    "MOVE",
    "PLAY",
    "RENAME",
    "SETTYPE",
    "TIME",
    "TREE",
    "TYPE",
    "UNZIP",
    "VIEW",
    "ZIP",
    /* (end of the programs) */
};
#endif

int builtin(const char *name, char *args)
{
    unsigned i;
    int (*fn)(char *);

    for (i = 0; i < NCMDS; i++)
        if (same(name, cmds[i].name)) {
            fn = cmds[i].fn;
            fn(args);
            return 1;
        }
    return 0;
}

/* The ith built-in's name, or 0 past the last (tab.c's: a command's name completed). */
const char *builtin_name(unsigned i)
{
    const char *n = 0;                      /* (through a local: s7-loader.md's P13) */

    if (i < NCMDS)
        n = cmds[i].name;
    return n;
}

/* ---- shared ---- */

static char buf[SH_PATH];

/* The number at *p (up to `digits` digits), then the character sep (0 for none, the end). -1 if not. */
static long num(const char **p, unsigned digits, char sep)
{
    long n = 0;
    unsigned i = 0;

    while (**p >= '0' && **p <= '9' && i < digits) {
        n = n * 10 + (**p - '0');
        (*p)++;
        i++;
    }
    if (!i)
        return -1;
    if (sep) {
        if (**p != sep)
            return -1;
        (*p)++;
    }
    return n;
}

/* ---- CD ---- */

static int c_cd(char *a)
{
    const char *path = word(&a);
    unsigned e, n;

    if (!*path) {
        if ((e = proc_cwd(buf, SH_PATH, &n)) != 0)
            say_err("CD", 0, e);
        else {
            out(buf);
            outnl();
        }
        return 0;
    }
    if (proc_cwd(buf, SH_PATH, &n))
        buf[0] = 0;                         /* (none to go back to) */
    if ((e = fs_chdir(path)) != 0) {
        if (e == E_BADNAME && !sh_folder(path))     /* (2.16, oodos issue 228) a folder there, past OODOS's 511 */
            say_bad("CD: ", path, ": the folder's path would be longer than 511 characters");
        else
            say_err("CD", path, e);
    } else if (proc_cwd(ppath, PATH_BUF, &n) == E_BADARG) {
        if (buf[0])                         /* (OODOS 2.16) a path past OODOS's 511: back where it was, and said */
            fs_chdir(buf);
        say_bad("CD: ", path, ": the folder's path would be longer than 511 characters");
    }
    return 0;
}

/* ---- STATUS, VER, ECHO ---- */

/* STATUS [-v] (-v from OOShell 12, OODOS 2.9): sh_status's lines. Any other word is passed over, as before -v. */
static int c_status(char *a)
{
    sh_status(same(word(&a), "-V"));
    return 0;
}

/* VER (OOShell 12, OODOS 2.9: hw/future/command-output.md): OODOS's version (the banner's first line, word for word,
 * but for its CPUs (OODOS 2.14)),
 * the ROM BIOS's and OOShell's on lines of their own; then the interface groups OS_VERSION says are there (version not
 * 0), each by number, name and version, in two columns: the core groups ($00-$0F) on the left, the device groups
 * ($10 on) on the right, a column left short when the other is longer. */
static struct os_version ver;

static const char *const gname[] = { "System", "Console", "Memory", "Files", "Processes", "Fonts",
                                     "Debug", "Video", "Sound", "Input", "Timing", "Serial", "OO-AP" };

/* Group g's entry: "$gg Name      vv", 18 characters (more only for a version past 99). */
static void group(unsigned g)
{
    unsigned n = g < 7u ? g : g >= 0x10u && g < 0x16u ? g - 0x10u + 7u : 99u; /* ($05, Fonts: OODOS 2.9; $06, Debug:
                                                                                 OOShell 18; $15, the OO-AP:
                                                                                 OOShell 17) */

    outc('$');
    outc("0123456789ABCDEF"[g >> 4 & 15]);
    outc("0123456789ABCDEF"[g & 15]);
    outc(' ');
    outpad(n < 99u ? gname[n] : "(group)", 10);
    if (ver.group[g] < 10u)
        outc(' ');
    outu(ver.group[g]);
}

/* The next group there from *g, below end: its number, and *g past it; or NONE. */
#define NONE    0xFFFFu
static unsigned next_group(unsigned *g, unsigned end)
{
    while (*g < end && !ver.group[*g])
        (*g)++;
    return *g < end ? (*g)++ : NONE;
}

static int c_ver(char *a)
{
    unsigned e, n, l = 0, r = 0x10u, gl, gr;

    a = a;
    memset(&ver, 0, sizeof ver);
    ver.len = sizeof ver;
    if ((e = os_version(&ver)) != 0) {
        say_err("VER", 0, e);
        return 0;
    }
    out("OODOS ");
    outu(ver.major);
    outc('.');
    outu(ver.minor);
    if (ver.patch) {
        outc('.');
        outu(ver.patch);
    }
    if (ver.flags & OSVF_DEV)               /* a pre-release: "OODOS 2.18 beta build 117" */
        out(" beta");
    out(" build ");
    outu(ver.build);
    outnl();
    out("ROM BIOS ");
    outu(ver.rom_major);
    outc('.');
    outu(ver.rom_minor);
    outnl();
    out("OOShell ");
    outu(SH_VERSION);
    outnl();
    outnl();
    out("Interfaces:");
    outnl();
    n = ver.ngroups < OS_GROUPS ? ver.ngroups : OS_GROUPS;
    for (;;) {
        gl = next_group(&l, n < 0x10u ? n : 0x10u);
        gr = next_group(&r, n);
        if (gl == NONE && gr == NONE)
            break;
        out("  ");
        if (gl != NONE)
            group(gl);
        else
            outpad("", 18);
        if (gr != NONE) {
            out("      ");
            group(gr);
        }
        outnl();
    }
    return 0;
}

static int c_echo(char *a)
{
    out(a);
    outnl();
    return 0;
}

/* ---- LOGO (OOShell 19, OODOS 2.14, oodos issue 186) ----
 * LOGO OFF: the shell draws no plates at boot (shell.c's sh_logo_draw), the boot's text alone; LOGO ON: it does (as
 * when Startup says nothing). Meant for Startup: the plates are drawn once, after Startup's lines have run. LOGO alone
 * says which it is. */
int sh_logo_word(const char *w)
{
    if (same(w, "ON"))
        sh_logo = 1;
    else if (same(w, "OFF"))
        sh_logo = 0;
    else
        return 0;
    return 1;
}

static int c_logo(char *a)
{
    const char *w = word(&a);

    if (!*w) {
        out(sh_logo ? "LOGO ON" : "LOGO OFF");
        outnl();
    } else if (!sh_logo_word(w))
        say_bad("LOGO: ON or OFF", "", "");
    return 0;
}

/* ---- SET (OOShell 21, OODOS 2.16, oodos issue 212; the design for oodos issue 40, "The shell: SET and
 * SYSTEM:/System/Environment") ----
 * The shell's environment (group $04's interface 4): a built-in, since a program changes only its own and a child's
 * SET could never reach the shell. SET lists every variable as NAME=VALUE, in the order set (PROC_ENVLIST); SET NAME
 * says NAME=VALUE, the name in the case it was first set in, or that it isn't set; SET NAME=VALUE sets it, the value
 * the rest of the line after '=', as typed (command() has taken off a comment, the redirections and the spaces at its
 * end); SET NAME= removes it. The variables aren't put into lines (no %NAME%). */
static char nm[ENV_NAME_MAX + 1];           /* a name of the environment's, to compare */
#define ENV_PAGES ((ENV_MAX + MEM_PAGE) / MEM_PAGE)    /* PROC_ENVLIST's room, ENV_MAX + 1, in whole pages */

/* The whole environment (PROC_ENVLIST) in a block of its own (MEM_ALLOC: taken only while SET reads it, not held by
 * every shell), which the caller gives back by mem_free; or 0, the error said. */
static char *env_list(void)
{
    void *b;
    unsigned e, n;

    if ((e = mem_alloc(ENV_PAGES, 0, 0, &b)) != 0) {
        say_err("SET", 0, e);
        return 0;
    }
    if ((e = proc_envlist((char *)b, ENV_PAGES * MEM_PAGE, &n)) != 0) {
        mem_free(b);
        say_err("SET", 0, e);
        return 0;
    }
    return (char *)b;
}

#define LONGVAL 0xFFFEu                     /* (env_err's: PROC_ENVSET's E_BADARG for a value too long) */

/* The name's error said: "WHO: NAME: why" (e from PROC_ENVSET or PROC_ENVGET; value 0 for PROC_ENVGET's). */
static void env_err(const char *who, const char *name, const char *value, unsigned e)
{
    if (e == E_BADARG && value && slen(value) > ENV_VALUE_MAX)
        e = LONGVAL;
    oerr(1);
    out(who);
    out(": ");
    out(name);
    out(": ");
    if (e == E_BADARG)
        out("a name is letters, digits and _, at most 31, not starting with a digit");
    else if (e == LONGVAL)
        out("a value is at most 511 characters");
    else if (e == E_FULL)
        out("the environment is full");
    else if (e == E_NOTFOUND)
        out("not set");
    else
        out(err_word(e));                   /* (not enough memory, say) */
    outnl();
    oerr(0);
}

/* NAME=VALUE (nv, changed) set, or with an empty VALUE removed; its error said as who's. 0, or the error. A line with
 * no '=' is SET NAME's, not this. */
unsigned sh_setvar(const char *who, char *nv)
{
    char *v = nv;
    unsigned e;

    while (*v && *v != '=')
        v++;
    if (*v)
        *v++ = 0;
    e = proc_envset(nv, *v ? v : 0);
    if (e)
        env_err(who, nv, v, e);
    return e;
}

static int c_set(char *a)
{
    unsigned e, n;
    char *env;
    const char *p, *q;

    for (p = a; *p && *p != '='; p++)
        ;
    if (*p) {                               /* SET NAME=VALUE, SET NAME= */
        sh_setvar("SET", a);
        return 0;
    }
    if ((env = env_list()) == 0)
        return 0;
    if (!*a) {                              /* SET: every variable */
        for (p = env; *p; p += slen(p) + 1) {
            out(p);
            outnl();
        }
        mem_free(env);
        return 0;
    }
    for (p = env; *p && slen(a) <= ENV_NAME_MAX; p += slen(p) + 1) {   /* SET NAME: as it was first set */
        for (q = p; *q && *q != '='; q++)
            ;
        if ((unsigned)(q - p) == slen(a)) {
            memcpy(nm, p, (unsigned)(q - p));
            nm[q - p] = 0;
            if (same(nm, a)) {
                out(p);
                outnl();
                mem_free(env);
                return 0;
            }
        }
    }
    e = proc_envget(a, env, ENV_PAGES * MEM_PAGE, &n);  /* not set, or not a name */
    mem_free(env);
    env_err("SET", a, 0, e ? e : E_NOTFOUND);
    return 0;
}

/* ---- JOBS, FG and KILL (OODOS 2.3: hw/future/sched.md, P4) ---- */

static union {
    struct proc_list b;
    char room[4 + SH_PROCS * sizeof(struct proc_entry)];
} pl;

/* The processes into pl (PROC_LIST): 0 or the error. */
static unsigned list(void)
{
    unsigned n;

    pl.b.len = sizeof pl;
    return proc_list(&pl.b, &n);
}

/* 1 if process id is running, ready or waiting (not ended, not gone). */
static int alive(unsigned id)
{
    unsigned i;

    if (list())
        return 0;
    for (i = 0; i < pl.b.count; i++)
        if (pl.b.e[i].id == id)
            return pl.b.e[i].state != PLS_ENDED;
    return 0;
}

/* A process ID: the word's number, 1-255; 0 if it isn't one (said, as CMD's). */
static unsigned id_of(const char *cmd, const char *w)
{
    unsigned n = 0, i;

    for (i = 0; w[i] >= '0' && w[i] <= '9' && n < 1000u; i++)
        n = n * 10u + (unsigned)(w[i] - '0');
    if (i == 0 || w[i] || n == 0 || n > 255u) {
        oerr(1);
        out(cmd);
        out(": ");
        out(w);
        out("? (a process ID, as JOBS lists it)");
        outnl();
        oerr(0);
        return 0;
    }
    return n;
}

static const char *const states[] = { "?", "ready", "running", "waiting", "ended" };

/* JOBS: every process (PROC_LIST), in ID order: its ID, its parent's, its state, its name, and which is OODOS's own
 * which has the console (the foreground) and which wait to have it (until FG). */
static int c_jobs(char *a)
{
    unsigned e, i;
    const struct proc_entry *p;
    const char *st;

    a = a;
    if ((e = list()) != 0) {
        say_err("JOBS", 0, e);
        return 0;
    }
    out(" ID  PARENT  STATE    NAME");
    outnl();
    for (i = 0; i < pl.b.count; i++) {
        p = &pl.b.e[i];
        st = states[p->state <= PLS_ENDED ? p->state : 0];
        if (p->id < 100u)
            outc(' ');
        if (p->id < 10u)
            outc(' ');
        outu(p->id);
        out("     ");
        if (p->parent < 100u)
            outc(' ');
        if (p->parent < 10u)
            outc(' ');
        if (p->flags & PLF_KERNEL)
            outc('-');
        else
            outu(p->parent);
        out("  ");
        outpad(st, 9);
        {
            char nm[17];

            memcpy(nm, p->name, 16);
            nm[16] = 0;
            out(nm);
        }
        if (p->flags & PLF_KERNEL)
            out(" (OODOS's own)");
        if (p->flags & PLF_FG)
            out(" (the foreground)");
        if (p->flags & PLF_PARKED)
            out(" (until FG)");
        outnl();
    }
    return 0;
}

/* FG [n]: the console (its keys and Break) given to process n (PROC_FG), or to the last job started; then waited for
 * as a program run in the foreground is: its end said as one, and the console back with the shell. A process that
 * isn't one of the shell's children (an orphan, say) is waited for until it has ended. */
static int c_fg(char *a)
{
    const char *w = word(&a);
    struct proc_wait pw;
    unsigned id, e, had;

    if (*w) {
        if ((id = id_of("FG", w)) == 0)
            return 0;
    } else if ((id = job_last()) == 0) {
        say_bad("FG: no job (a program started with &) to bring back", "", "");
        return 0;
    }
    oflush();
    if ((e = proc_fg(id, &had)) != 0) {
        char n[6], d[6];
        unsigned i = 0, k = 0, v = id;

        do {
            d[i++] = (char)('0' + v % 10u);
            v /= 10u;
        } while (v);
        while (i)
            n[k++] = d[--i];
        n[k] = 0;
        say_err("FG", n, e);
        return 0;
    }
    pw.flags = 0;
    pw.id = (uint16_t)id;
    if (!proc_waitb(&pw)) {
        job_said(&pw, 1);
        return 0;
    }
    while (alive(id))                       /* not the shell's child: until it ends */
        tm_sleep(20);
    return 0;
}

/* ---- BUFFER ---- */

/* BUFFER [n]: the bytes of the buffer that output sent to a file gathers in (PROC_OUTBUF, build 38), or set to n. */
static int c_buffer(char *a)
{
    const char *w = word(&a), *p = w;
    long n = 0xFFFFL;
    unsigned e, now;

    if (*w && ((n = num(&p, 5, 0)) < 0 || *p || (n && (n < (long)PROC_OUTBUF_MIN || n > (long)PROC_OUTBUF_MAX)))) {
        say_bad("BUFFER: a size is 512 to 16384 bytes, or 0 for none", "", "");
        return 0;
    }
    if ((e = proc_outbuf((unsigned)n, &now)) != 0) {
        say_err("BUFFER", 0, e);
        return 0;
    }
    if (*w)
        return 0;
    out("Output sent to a file: ");
    if (now) {
        outu(now);
        out(" bytes of buffer");
    } else
        out("no buffer");
    outnl();
    return 0;
}

/* ---- EXIT, MONITOR and REBOOT ---- */

static int c_exit(char *a)
{
    const char *w = word(&a), *p = w;
    long n = 0;

    if (*w && ((n = num(&p, 5, 0)) < 0 || *p || n > 65535L)) {
        say_bad("EXIT: a code is 0 to 65535", "", "");
        return 0;
    }
    sh_exit_code = (unsigned)n;
    sh_exiting = 1;
    return 0;
}

/* CLS and CLEAR (the shell 8, OODOS 2.8): CON_CLEAR, the screen and a terminal on COM1; nothing to a file. (OODOS
 * 2.10) CLS keeps the screen's scrollback, what it showed among it; CLEAR empties it too (CON_FORGET). */
static int cls(const char *name, char *a, int forget)
{
    char *w = word(&a);

    if (*w) {
        say_bad(name, ": takes no argument", "");
        return 0;
    }
    oflush();
    con_clear();
    if (forget)
        con_forget();
    return 0;
}

static int c_cls(char *a)
{
    return cls("CLS", a, 0);
}

static int c_clear(char *a)
{
    return cls("CLEAR", a, 1);
}

static int c_monitor(char *a)
{
    unsigned e;

    a = a;
    oflush();
    fs_sync();
    e = os_monitor();                       /* back only if the ROM can't be left safely */
    say_err("MONITOR", 0, e);
    return 0;
}

/* REBOOT: the kernel closes every file, syncs and unmounts the volumes, writes its cache to the card, and starts the
 * machine again by the ROM's cold boot (OS_REBOOT, build 9). Never back. */
static int c_reboot(char *a)
{
    a = a;
    oflush();
    os_reboot();
    return 0;
}

/* ---- WHICH (OOShell 22, OODOS 2.16, oodos issue 214; the design, the oocs wiki's "oodos-path", section 5) ----
 * WHICH NAME: what the shell runs for NAME, by its own search (shell.c's sh_find), so it can't say otherwise: "NAME:
 * built in"; "NAME:: a change of volume" for a volume's name alone; the program's path, in full (a relative entry's
 * read from the current folder, its "." and ".." folded), its name as the volume keeps it; or the shell's own line for
 * a name it doesn't find. WHICH alone: PATH's entries in order, one a line, each with " is " and the folder it names
 * now when that isn't its text, and why it is passed over: (empty), (not found), (not a folder) or (too long); "PATH
 * is empty" when it has no entry that isn't. */
static char *full, *here;                   /* PATH_BUF bytes each, of a block WHICH takes while it runs: the path in
                                               full, and the current folder */

/* The volume's part of the path p (its name and ':'), its length; 0 if p has none. */
static unsigned vol_part(const char *p)
{
    unsigned i;

    for (i = 0; p[i] && p[i] != '/'; i++)
        if (p[i] == ':')
            return i + 1;
    return 0;
}

static int up(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* p, a path, in full into `full` ("NAME:/a/b"), as the files' calls read it from the current folder: 1, or 0 if it
 * can't be (no current folder, or too long). */
static int in_full(const char *p)
{
    unsigned n, v = vol_part(p), k, i;
    const char *c, *e;

    if (proc_cwd(here, PATH_BUF, &n))
        return 0;
    k = vol_part(here);
    if (!v && p[0] == '/') {                /* /a: from the current volume's root */
        memcpy(full, here, k);
        full[k] = 0;
    } else if (v) {                         /* NAME:/a, or NAME:a on another volume: from NAME:'s root; NAME:a on */
        for (i = 0; i < v && v == k && up(p[i]) == up(here[i]); i++) /* the current one: its current folder */
            ;
        if (p[v] != '/' && i == v)
            scpy(full, here, PATH_BUF);
        else {
            memcpy(full, p, v);
            full[v] = 0;
        }
    } else
        scpy(full, here, PATH_BUF);         /* a: from the current folder */
    for (c = p + v; ; c = e + 1) {
        for (e = c; *e && *e != '/'; e++)
            ;
        n = slen(full);
        if (full[n - 1] == ':') {
            full[n++] = '/';                /* (the root: "NAME:/") */
            full[n] = 0;
        }
        if (e - c == 2 && c[0] == '.' && c[1] == '.') {
            if (full[n - 2] != ':') {       /* up one, never past the root */
                while (full[n - 1] != '/')
                    n--;
                full[full[n - 2] == ':' ? n : n - 1] = 0;
            }
        } else if (e > c && !(e - c == 1 && *c == '.')) {
            if (full[n - 1] != '/')
                full[n++] = '/';
            if (n + (unsigned)(e - c) >= PATH_BUF)
                return 0;
            memcpy(full + n, c, (unsigned)(e - c));
            full[n + (unsigned)(e - c)] = 0;
        }
        if (!*e)
            return 1;
    }
}

static int c_which(char *a)
{
    const char *w = word(&a), *v, *s, *b;
    char *pv;
    void *m;
    unsigned i, n, e;

    if (*a) {
        say_bad("WHICH: one name, or none", "", "");
        return 0;
    }
    if (*w) {
        for (i = 0; (b = builtin_name(i)) != 0; i++)
            if (same(w, b)) {
                out(w);
                out(": built in");
                outnl();
                return 0;
            }
        i = slen(w);
        if (i > 1 && w[i - 1] == ':') {    /* a volume's name alone: the shell changes to it (shell.c's command) */
            out(w);
            out(": a change of volume");
            outnl();
            return 0;
        }
    }
    if ((e = mem_alloc(2 * PATH_BUF / MEM_PAGE, 0, 0, &m)) != 0) {
        say_err("WHICH", 0, e);
        return 0;
    }
    full = (char *)m;
    here = full + PATH_BUF;
    if (*w) {
        if (!sh_find(w))
            sh_notfound(w);
        else {
            for (n = slen(ppath); n && ppath[n - 1] != '/' && ppath[n - 1] != ':'; n--)
                ;
            scpy(ppath + n, sh_found(), PATH_BUF - n);  /* its name as the volume keeps it */
            out(in_full(ppath) ? full : ppath);
            outnl();
        }
    } else if ((pv = path_get(&e)) == 0 && e)
        say_err("WHICH", 0, e);
    else {
        if (path_empty(pv)) {
            out("PATH is empty");
            outnl();
        } else
            for (v = pv; path_next(&v, &s, &n); outnl()) {
                if (!n) {
                    out("(empty)");
                    continue;
                }
                for (i = 0; i < n; i++)
                    outc(s[i]);
                if (n + 6 >= PATH_BUF) {    /* (path.c's path_join: no name fits with it) */
                    out(" (too long)");
                    continue;
                }
                memcpy(ppath, s, n);
                ppath[n] = 0;
                if (n > 1 && ppath[n - 1] == '/' && ppath[n - 2] != ':' && ppath[n - 2] != '/')
                    ppath[n - 1] = 0;       /* (a folder named with a '/' at its end, as Tab lists one) */
                if (in_full(ppath) && !same(full, ppath)) {
                    out(" is ");
                    out(full);
                }
                e = sh_folder(ppath);
                if (e == E_NOTDIR)
                    out(" (not a folder)");
                else if (e)
                    out(" (not found)");
            }
        if (pv)
            mem_free(pv);
    }
    mem_free(m);
    return 0;
}
