/* mount.c: MOUNT, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-mount), the shell's built-in until then, its forms and messages as they were.
 *
 *   MOUNT                   MOUNT NAME: FILE [-RO] [-U:n] [-F:format]          MOUNT NAME: -D
 */
#include <string.h>
#include "cmd.h"

static char line[SH_LINE + 1];
static char buf[64];
static struct fs_volinfo vi;
static struct fs_mount mt;

/* 1 if a word is needed and there is none (said). */
static int need(const char *w)
{
    if (*w)
        return 0;
    say_bad("MOUNT", ": what? (HELP says how)", "");
    return 1;
}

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
static void mount(char *a)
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
        return;
    }
    n = slen(name);
    if (n > 1 && name[n - 1] == ':')
        name[n - 1] = 0;
    if (same(file, "-D")) {
        if ((e = fs_unmount(name)) != 0)
            say_err("MOUNT", name, e);
        return;
    }
    if (need(file))
        return;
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
                return;
            }
            mt.user = (uint16_t)user;
            mt.flags |= FSM_CPM;
        } else if ((v = sw(opt, 'F')) != 0 && *v) {
            mt.format = v;
            mt.flags |= FSM_CPM;
        } else {
            say_bad("MOUNT: ", opt, "? (-RO, -U:n, -F:format, or -D alone)");
            return;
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
        return;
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
}

int main(void)
{
    scpy(line, proc_args(), sizeof line);
    mount(line);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
