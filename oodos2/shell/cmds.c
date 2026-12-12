/* cmds.c: the shell's built-in commands (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md). Each is an
 * entry of the User's Guide's chapter 3 (docs/oodos2-users-guide/03-commands.md#sh-NAME), which check_docs.py holds
 * to the table below: the lines between "built-ins:" and "(end of the built-ins)", one a built-in.
 *
 * A built-in's arguments are words, split at spaces; "..." holds a name with spaces. Its errors are said as
 * "NAME: what: word" (shell.c's say_err). */
#include <string.h>
#include "shell.h"

static int c_buffer(char *a);
static int c_dir(char *a);
static int c_type(char *a);
static int c_copy(char *a);
static int c_rename(char *a);
static int c_delete(char *a);
static int c_mkdir(char *a);
static int c_cd(char *a);
static int c_cls(char *a);
static int c_clear(char *a);
static int c_mount(char *a);
static int c_info(char *a);
static int c_settype(char *a);
static int c_date(char *a);
static int c_time(char *a);
static int c_status(char *a);
static int c_ver(char *a);
static int c_echo(char *a);
static int c_help(char *a);
static int c_exit(char *a);
static int c_fg(char *a);
static int c_jobs(char *a);
static int c_kill(char *a);
static int c_monitor(char *a);
static int c_reboot(char *a);

struct cmd {
    const char *name;
    int (*fn)(char *);
    const char *what;
};

static const struct cmd cmds[] = {
    /* built-ins: */
    { "BUFFER", c_buffer, "the buffer for output sent to a file: BUFFER [bytes], 0 for none" },
    { "CD", c_cd, "the current folder: CD [path]" },
    { "CLEAR", c_clear, "clear the screen (CLS's second name; ^L at the prompt too)" },
    { "CLS", c_cls, "clear the screen (^L at the prompt too)" },
    { "COPY", c_copy, "copy a file: COPY from to" },
    { "DATE", c_date, "the date and time, or set them: DATE [yyyy-mm-dd [hh:mm[:ss]]]" },
    { "DELETE", c_delete, "delete a file or an empty folder: DELETE path" },
    { "DIR", c_dir, "a folder's entries: DIR [path]" },
    { "ECHO", c_echo, "say the rest of the line: ECHO text" },
    { "EXIT", c_exit, "end this shell: EXIT [code]" },
    { "FG", c_fg, "bring a job to the foreground and wait for it: FG [n]" },
    { "HELP", c_help, "the built-in commands" },
    { "INFO", c_info, "a file's or folder's details: INFO path" },
    { "JOBS", c_jobs, "the processes: their IDs, states and names" },
    { "KILL", c_kill, "end a process, as Break would: KILL n" },
    { "MKDIR", c_mkdir, "make a folder: MKDIR path" },
    { "MONITOR", c_monitor, "leave OODOS for the ROM's monitor" },
    { "MOUNT", c_mount, "the volumes; mount one: MOUNT NAME: FILE [-RO] [-U:n] [-F:format]; unmount: MOUNT NAME: -D" },
    { "REBOOT", c_reboot, "write and unmount the volumes, then start the machine again" },
    { "RENAME", c_rename, "rename or move within a volume: RENAME from to" },
    { "SETTYPE", c_settype, "a file's type and creator: SETTYPE path TYPE [CREATOR]" },
    { "STATUS", c_status, "the uptime, interrupts, keys lost, programs and memory (^T too)" },
    { "TIME", c_time, "the time, or set it: TIME [hh:mm[:ss]]" },
    { "TYPE", c_type, "show a text file: TYPE path" },
    { "VER", c_ver, "OODOS's, the ROM's and the shell's versions" },
    /* (end of the built-ins) */
};
#define NCMDS (sizeof cmds / sizeof cmds[0])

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

void help(void)
{
    unsigned i;
    const char *n, *w;

    for (i = 0; i < NCMDS; i++) {
        n = cmds[i].name;
        w = cmds[i].what;
        outpad(n, 9);
        out(w);
        outnl();
    }
    out("Any other name runs a program: from the current folder, then SYSTEM:/System/Commands.");
    outnl();
    out("A program with & at the line's end runs in the background: NAME args &");
    outnl();
    out("Output to a file: NAME > file (>> adds to it, 2> its errors); input from one: NAME < file");
    outnl();
}

/* ---- shared ---- */

static struct fs_info fi;
static struct fs_info fi2;
static char buf[4096];
static char path2[SH_PATH];

/* The entry at path into fi: 0 or the error. */
static unsigned info(const char *path)
{
    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = path;
    return fs_info(&fi);
}

/* 1 if a word is needed and there is none (said). */
static int need(const char *cmd, const char *w)
{
    if (*w)
        return 0;
    say_bad(cmd, ": what? (HELP says how)", "");
    return 1;
}

/* ---- DIR ---- */

static int c_dir(char *a)
{
    const char *path = word(&a);
    unsigned h, e, files = 0, folders = 0;
    unsigned long bytes = 0;

    if (!*path)
        path = ".";
    if ((e = info(path)) != 0) {
        say_err("DIR", path, e);
        return 0;
    }
    if (fi.kind == FSK_FILE) {
        outpad(fi.name, 32);
        outu(fi.length);
        outnl();
        return 0;
    }
    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err("DIR", path, e);
        return 0;
    }
    for (;;) {
        memset(&fi, 0, sizeof fi);
        fi.len = sizeof fi;
        fi.handle = (uint16_t)h;
        if ((e = fs_readdir(&fi)) != 0)
            break;
        if (fi.kind == FSK_FOLDER) {
            folders++;
            out(fi.name);
            outc('/');
            if (fi.flags & FSF_BUNDLE) {
                outpad("", fi.name_length < 31 ? 31 - fi.name_length : 1);
                out("bundle");
            }
        } else {
            char t[5];

            files++;
            bytes += fi.length;
            outpad(fi.name, 32);
            memcpy(t, fi.type, 4);
            t[4] = 0;
            outu(fi.length);
            if (t[0] && t[0] != ' ') {
                out("  ");
                out(t);
            }
        }
        outnl();
    }
    fs_close(h);
    if (e != E_NOTFOUND) {
        say_err("DIR", path, e);
        return 0;
    }
    outu(files);
    out(files == 1 ? " file, " : " files, ");
    outu(bytes);
    out(" bytes; ");
    outu(folders);
    out(folders == 1 ? " folder" : " folders");
    outnl();
    return 0;
}

/* ---- TYPE ---- */

static int c_type(char *a)
{
    const char *path = word(&a);
    unsigned h, e, got, i;
    int prev = 0;

    if (need("TYPE", path))
        return 0;
    if ((e = fs_open(path, FSO_READ, &h)) != 0) {
        say_err("TYPE", path, e);
        return 0;
    }
    for (;;) {
        if ((e = fs_read(h, buf, sizeof buf, &got)) != 0 || !got)
            break;
        for (i = 0; i < got; i++) {
            int c = (unsigned char)buf[i];

            if (c == '\n' && prev != '\r')
                outc('\r');                 /* a line ended by LF alone, as most text files are */
            outc(c);
            prev = c;
        }
        oflush();
        if (con_status()) {                 /* ^C stops it; another key is dropped */
            if (con_getc() == 3) {
                out("^C");
                break;
            }
        }
    }
    fs_close(h);
    if (prev != '\n')
        outnl();
    else
        oflush();
    if (e)
        say_err("TYPE", path, e);
    return 0;
}

/* ---- COPY ---- */

/* The last name of a path. */
static const char *leaf(const char *p)
{
    const char *l = p;

    for (; *p; p++)
        if (*p == '/' || *p == ':')
            l = p + 1;
    return l;
}

static int c_copy(char *a)
{
    const char *from = word(&a), *to = word(&a);
    unsigned hi, ho, e, got, put;
    unsigned long n = 0;

    if (need("COPY", from) || need("COPY", to))
        return 0;
    if ((e = info(from)) != 0) {
        say_err("COPY", from, e);
        return 0;
    }
    if (fi.kind != FSK_FILE) {
        say_err("COPY", from, E_ISDIR);
        return 0;
    }
    fi2 = fi;                               /* its type and creator, for the copy */
    scpy(path2, to, sizeof path2);
    if (!info(to) && fi.kind == FSK_FOLDER) {   /* into a folder: the same name there */
        unsigned m = slen(path2);
        if (m && path2[m - 1] != '/' && path2[m - 1] != ':')
            scat(path2, "/", sizeof path2);
        scat(path2, leaf(from), sizeof path2);
    }
    if ((e = fs_open(from, FSO_READ, &hi)) != 0) {
        say_err("COPY", from, e);
        return 0;
    }
    if ((e = fs_open(path2, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &ho)) != 0) {
        fs_close(hi);
        say_err("COPY", path2, e);
        return 0;
    }
    for (;;) {
        if ((e = fs_read(hi, buf, sizeof buf, &got)) != 0 || !got)
            break;
        if ((e = fs_write(ho, buf, got, &put)) != 0)
            break;
        n += got;
    }
    fs_close(hi);
    if (fs_close(ho) && !e)
        e = E_IO;
    if (e) {
        say_err("COPY", path2, e);
        return 0;
    }
    memset(&fi, 0, sizeof fi);              /* the type and creator go with it */
    fi.len = sizeof fi;
    fi.path = path2;
    fi.which = FSW_TYPE | FSW_CREATOR;
    memcpy(fi.type, fi2.type, 4);
    memcpy(fi.creator, fi2.creator, 4);
    fs_setinfo(&fi);
    outu(n);
    out(" bytes copied to ");
    out(path2);
    outnl();
    return 0;
}

/* ---- RENAME, DELETE, MKDIR ---- */

static int c_rename(char *a)
{
    const char *from = word(&a), *to = word(&a);
    unsigned e;

    if (need("RENAME", from) || need("RENAME", to))
        return 0;
    if ((e = fs_rename(from, to)) != 0)
        say_err("RENAME", from, e);
    return 0;
}

static int c_delete(char *a)
{
    const char *path = word(&a);
    unsigned e;

    if (need("DELETE", path))
        return 0;
    if ((e = fs_delete(path)) != 0)
        say_err("DELETE", path, e);
    return 0;
}

static int c_mkdir(char *a)
{
    const char *path = word(&a);
    unsigned e;

    if (need("MKDIR", path))
        return 0;
    if ((e = fs_mkdir(path)) != 0)
        say_err("MKDIR", path, e);
    return 0;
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
    if ((e = fs_chdir(path)) != 0)
        say_err("CD", path, e);
    return 0;
}

/* ---- MOUNT ---- */

static struct fs_volinfo vi;
static struct fs_mount mt;

/* "-U:" or "-F:" (either case): the switch's value, or 0. */
static char *sw(char *opt, char letter)
{
    if (opt[0] == '-' && (opt[1] == letter || opt[1] == letter + 32) && opt[2] == ':')
        return opt + 3;
    return 0;
}

/* The mounted volume named name: its FS_VOLINFO into vi; 0 or the error. */
static unsigned vol_info(const char *name)
{
    unsigned i, e;

    for (i = 0; i < FS_VOLUMES; i++) {
        memset(&vi, 0, sizeof vi);
        vi.len = sizeof vi;
        vi.index = i;
        if ((e = fs_volinfo(&vi)) != 0)
            return e;
        if (same(vi.name, name))
            return 0;
    }
    return E_NOTFOUND;
}

/* MOUNT (S8's P14; S9: a CP/M image's user area, -U: and -F:, the owner's decision 1 of 2026-12-04): alone, the
 * volumes; NAME: FILE mounts the image (OOFS, or else CP/M's user 0 by the image's size), -RO read-only, -U:n a CP/M
 * user area, -F:format its format (oodos-8m, oodos-32m, oodos-ram, apple-do); NAME: -D unmounts it. The switches'
 * letters in either case. A word starting with '/' is never a switch, as a path starts so: the "/" forms, deprecated
 * in 2.5, are removed in 2.7 (the shell 7; the owner, 2026-12-10: hw/future/freeze-2.0.md, Deprecations), so "/D" is
 * a FILE and a "/RO" after FILE an unknown word. FILE is always the second word, so a name starting with '-' is a
 * file but for "-D" itself, which is given as "/-D" (the card's FAT volume from its root). */
static int c_mount(char *a)
{
    char *name = word(&a), *file = word(&a), *opt, *v;
    unsigned i, e, vol, n, user;

    if (!*name) {                           /* the volumes */
        for (i = 0; i < FS_VOLUMES; i++) {
            memset(&vi, 0, sizeof vi);
            vi.len = sizeof vi;
            vi.index = i;
            if (fs_volinfo(&vi))
                break;
            scpy(buf, vi.name, 40);
            scat(buf, ":", 40);
            outpad(buf, 10);
            outu(vi.blocks * (vi.block_size / 1024UL));
            out(" KB, ");
            outu(vi.free * (vi.block_size / 1024UL));
            out(" KB free; ");
            outu(vi.files);
            out(" files, ");
            outu(vi.folders);
            out(" folders");
            if (vi.flags & FSV_CPM) {
                out("; CP/M user ");
                outu(vi.user);
                out(", ");
                out(vi.format);
            }
            if (vi.flags & FSV_RDONLY)
                out("; read-only");
            if (vi.label[0]) {
                out("; \"");
                out(vi.label);
                outc('"');
            }
            outnl();
        }
        return 0;
    }
    n = slen(name);
    if (n > 1 && name[n - 1] == ':')
        name[n - 1] = 0;
    if (same(file, "-D")) {
        if ((e = fs_unmount(name)) != 0)
            say_err("MOUNT", name, e);
        return 0;
    }
    if (need("MOUNT", file))
        return 0;
    memset(&mt, 0, sizeof mt);
    mt.len = sizeof mt;
    mt.path = file;
    mt.name = name;
    for (;;) {
        opt = word(&a);
        if (!*opt)
            break;
        if (same(opt, "-RO"))
            mt.flags |= FSM_RDONLY;
        else if ((v = sw(opt, 'U')) != 0) {
            for (user = 0, i = 0; v[i] >= '0' && v[i] <= '9' && user < 100; i++)
                user = user * 10 + (unsigned)(v[i] - '0');
            if (i == 0 || v[i] || user > 15) {
                say_bad("MOUNT: ", opt, "? (a user area is 0-15)");
                return 0;
            }
            mt.user = (uint16_t)user;
            mt.flags |= FSM_CPM;
        } else if ((v = sw(opt, 'F')) != 0 && *v) {
            mt.format = v;
            mt.flags |= FSM_CPM;
        } else {
            say_bad("MOUNT: ", opt, "? (-RO, -U:n, -F:format, or -D alone)");
            return 0;
        }
    }
    e = fs_mount(&mt, &vol);
    if (e == E_BADFS && !(mt.flags & FSM_CPM)) {   /* not OOFS: a CP/M image, user 0, its format by its size? */
        mt.flags |= FSM_CPM;
        e = fs_mount(&mt, &vol);
        if (e == E_BADFS)
            mt.flags &= ~FSM_CPM;
    }
    if (e) {
        say_err("MOUNT", file, e);
        return 0;
    }
    out(name);
    out(": mounted (");
    out(file);
    if ((mt.flags & FSM_CPM) && !vol_info(name)) {
        out(", CP/M user ");
        outu(vi.user);
        out(", ");
        out(vi.format);
    }
    out(mt.flags & FSM_RDONLY ? ", read-only)" : ")");
    outnl();
    return 0;
}

/* ---- INFO ---- */

static void four(const uint8_t *c)
{
    unsigned i;

    for (i = 0; i < 4 && c[i]; i++)
        outc(c[i]);
    if (!c[0])
        out("none");
}

static const char *const flagn[] = { "locked", "hidden", "system", "bundle", "custom icon", "archived" };

static int c_info(char *a)
{
    const char *path = word(&a), *f;
    unsigned e, i, any = 0;

    if (need("INFO", path))
        return 0;
    if ((e = info(path)) != 0) {
        say_err("INFO", path, e);
        return 0;
    }
    out(fi.name[0] ? fi.name : "(the root)");
    out(": ");
    if (fi.kind == FSK_FOLDER) {
        out(fi.flags & FSF_BUNDLE ? "a bundle, " : "a folder, ");
        outu(fi.entries);
        out(fi.entries == 1 ? " entry" : " entries");
    } else {
        out("a file, ");
        outu(fi.length);
        out(" bytes; type ");
        four(fi.type);
        out(", creator ");
        four(fi.creator);
    }
    outnl();
    out("  flags:");
    for (i = 0; i < 6; i++)
        if (fi.flags & (1u << i)) {
            f = flagn[i];
            outc(' ');
            out(f);
            any = 1;
        }
    if (!any)
        out(" none");
    outnl();
    out("  created ");
    sh_fatdate(fi.created);
    out("; modified ");
    sh_fatdate(fi.modified);
    outnl();
    out("  attributes: ");
    outu(fi.attr_length);
    out(" bytes");
    outnl();
    return 0;
}

/* ---- SETTYPE ---- */

static int code4(const char *w, uint8_t *c)
{
    unsigned i, n = slen(w);

    if (n < 1 || n > 4)
        return 0;
    for (i = 0; i < 4; i++)
        c[i] = (uint8_t)(i < n ? w[i] : ' ');
    return 1;
}

static int c_settype(char *a)
{
    const char *path = word(&a), *t = word(&a), *c = word(&a);
    unsigned e;

    if (need("SETTYPE", path) || need("SETTYPE", t))
        return 0;
    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = path;
    fi.which = FSW_TYPE;
    if (!code4(t, fi.type) || (*c && !code4(c, fi.creator))) {
        say_bad("SETTYPE: a type or creator is 1 to 4 characters", "", "");
        return 0;
    }
    if (*c)
        fi.which |= FSW_CREATOR;
    if ((e = fs_setinfo(&fi)) != 0)
        say_err("SETTYPE", path, e);
    return 0;
}

/* ---- DATE and TIME ---- */

static struct os_time tm;
static const char *const wdays[] = { "", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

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

/* hh:mm[:ss] at w into tm: 1, or 0 if it isn't one. */
static int hms(const char *w)
{
    long h, m, s = 0;

    if ((h = num(&w, 2, ':')) < 0 || (m = num(&w, 2, 0)) < 0)
        return 0;
    if (*w == ':') {
        w++;
        if ((s = num(&w, 2, 0)) < 0)
            return 0;
    }
    if (*w)
        return 0;
    tm.hour = (uint8_t)h;
    tm.minute = (uint8_t)m;
    tm.second = (uint8_t)s;
    return 1;
}

static void show_time(int date)
{
    unsigned e = os_time_get(&tm);
    const char *d;

    if (e) {
        say_err(date ? "DATE" : "TIME", 0, e);
        return;
    }
    if (date) {
        sh_date(&tm);
        d = wdays[tm.weekday < 8 ? tm.weekday : 0];
        outc(' ');
        out(d);
    } else {
        outu2(tm.hour);
        outc(':');
        outu2(tm.minute);
        outc(':');
        outu2(tm.second);
    }
    outnl();
}

static int set_time(const char *cmd)
{
    unsigned e;

    tm.len = sizeof tm;
    if ((e = os_time_set(&tm)) != 0) {
        say_err(cmd, 0, e);
        return 0;
    }
    return 1;
}

static int c_date(char *a)
{
    const char *d = word(&a), *t = word(&a), *p = d;
    long y, mo, dd;

    if (!*d) {
        show_time(1);
        return 0;
    }
    memset(&tm, 0, sizeof tm);
    if ((y = num(&p, 4, '-')) < 0 || (mo = num(&p, 2, '-')) < 0 || (dd = num(&p, 2, 0)) < 0 || *p
        || (*t && !hms(t))) {
        say_bad("DATE: yyyy-mm-dd, then hh:mm or hh:mm:ss if the time too", "", "");
        return 0;
    }
    if (!*t) {                              /* the date alone: the time kept, if the clock has one */
        struct os_time now;
        if (!os_time_get(&now)) {
            tm.hour = now.hour;
            tm.minute = now.minute;
            tm.second = now.second;
        }
    }
    tm.year = (uint16_t)y;
    tm.month = (uint8_t)mo;
    tm.day = (uint8_t)dd;
    if (set_time("DATE"))
        show_time(1);
    return 0;
}

static int c_time(char *a)
{
    const char *t = word(&a);
    struct os_time now;
    unsigned e;

    if (!*t) {
        show_time(0);
        return 0;
    }
    if ((e = os_time_get(&now)) != 0) {
        say_err("TIME", 0, e);
        say_bad("TIME: set the date with it first: DATE yyyy-mm-dd hh:mm", "", "");
        return 0;
    }
    tm = now;
    if (!hms(t)) {
        say_bad("TIME: hh:mm or hh:mm:ss", "", "");
        return 0;
    }
    if (set_time("TIME"))
        show_time(0);
    return 0;
}

/* ---- STATUS, VER, ECHO, HELP ---- */

static int c_status(char *a)
{
    a = a;                                  /* (unused: oocc would warn of it) */
    sh_status();
    return 0;
}

static struct os_version ver;

static int c_ver(char *a)
{
    unsigned e, i;
    int first;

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
    if (ver.flags & OSVF_DEV)               /* a pre-release: "OODOS 2.8 beta build 50" */
        out(" beta");
    out(" build ");
    outu(ver.build);
    out("; ROM BIOS ");
    outu(ver.rom_major);
    outc('.');
    outu(ver.rom_minor);
    out("; the shell ");
    outu(SH_VERSION);
    outnl();
    out("Interfaces:");                     /* each group's version, OS_VERSION's: the groups there (not 0) */
    first = 1;
    for (i = 0; i < ver.ngroups && i < OS_GROUPS; i++) {
        if (!ver.group[i])
            continue;
        out(first ? " $" : ", $");
        first = 0;
        outc("0123456789ABCDEF"[i >> 4 & 15]);
        outc("0123456789ABCDEF"[i & 15]);
        outc(' ');
        outu(ver.group[i]);
    }
    outnl();
    return 0;
}

static int c_echo(char *a)
{
    out(a);
    outnl();
    return 0;
}

static int c_help(char *a)
{
    a = a;
    help();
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

/* KILL n: process n ended as Break would end it (PROC_KILL), at its next safe point. The shell waits a second at
 * most for it to end, so that a job's end is said before the next prompt. */
static int c_kill(char *a)
{
    const char *w = word(&a);
    unsigned id, e, t;

    if (need("KILL", w) || (id = id_of("KILL", w)) == 0)
        return 0;
    if ((e = proc_kill(id)) != 0) {
        say_err("KILL", w, e);
        return 0;
    }
    for (t = 0; t < 50u && alive(id); t++)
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

/* CLS and CLEAR (the shell 8, OODOS 2.8): CON_CLEAR, the screen and a terminal on COM1; nothing to a file. */
static int cls(const char *name, char *a)
{
    char *w = word(&a);

    if (*w) {
        say_bad(name, ": takes no argument", "");
        return 0;
    }
    oflush();
    con_clear();
    return 0;
}

static int c_cls(char *a)
{
    return cls("CLS", a);
}

static int c_clear(char *a)
{
    return cls("CLEAR", a);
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
