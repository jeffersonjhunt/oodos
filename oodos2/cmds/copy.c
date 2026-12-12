/* copy.c: COPY, a command program (OODOS 2.8: hw/future/shell-programs.md, section 4; the User's Guide's chapter 3,
 * sh-copy), the shell's built-in until then.
 *
 *   COPY from to
 *
 * A file: "n bytes copied to PATH", as the built-in said, to `to`, or into it under the same name if it is a folder;
 * a file there is replaced. A folder: copied whole, into `to` if it is a folder, else as `to`; never into itself. A
 * pattern: every match into the folder `to`. Each file's line, then for a folder or a pattern "n files, n bytes
 * copied". Everything that goes with a file goes with it (tree.c). */
#include "tree.h"

static char to[SH_PATH];                /* the folder a pattern's matches go into */
static char dst[SH_PATH];               /* a copy's path */
static char up[SH_PATH];                /* the folder it goes in */

static void summary(void)
{
    outu(t_files);
    out(t_files == 1 ? " file, " : " files, ");
    outu(t_bytes);
    out(" bytes copied");
    outnl();
}

/* A folder at from (its entry in *f) copied as dst, which goes in the folder up. */
static unsigned folder(const char *from, const struct fs_info *f)
{
    if (inside(f->id, from, up)) {
        say_why(from, "a folder can't be copied into itself");
        return E_BADARG;
    }
    return copy_tree(from, dst);
}

/* One of a pattern's matches, into the folder to. */
static unsigned one(const char *path, struct fs_info *e)
{
    unsigned r;

    scpy(dst, to, sizeof dst);
    if ((r = addname(dst, e->name)) != 0)
        say_err(me, path, r);
    else if (e->kind == FSK_FOLDER) {
        scpy(up, to, sizeof up);
        folder(path, e);
    } else
        copy_file(path, dst);
    return 0;                           /* (an error said: on to the next) */
}

int main(void)
{
    char *a, *from, *w;
    int qf, qt;
    unsigned e, n;

    start("COPY");
    a = line;
    from = wordq(&a, &qf);
    w = wordq(&a, &qt);
    if (need(from) || need(w))
        goto done;
    scpy(to, w, sizeof to);
    n = slen(from);
    if (n > 1 && from[n - 1] == '/' && from[n - 2] != ':')
        from[n - 1] = 0;                /* "Notes/" is the folder Notes */
    if (is_pattern(from, qf)) {
        if ((e = info(to, &fi)) != 0 || fi.kind != FSK_FOLDER) {
            say_err(me, to, e ? e : E_NOTDIR);
            goto done;
        }
        if (!each(from, one, &n) && !n)
            say_err(me, from, E_NOTFOUND);
        else if (n)
            summary();
        goto done;
    }
    if ((e = info(from, &fi)) != 0) {
        say_err(me, from, e);
        goto done;
    }
    scpy(dst, to, sizeof dst);
    if (!info(to, &fi) && fi.kind == FSK_FOLDER) {
        scpy(up, to, sizeof up);        /* into a folder: the same name there */
        if (*leaf(from) && (e = addname(dst, leaf(from))) != 0) {
            say_err(me, to, e);
            goto done;
        }
    } else
        folder_of(up, to);
    if (info(from, &fi) || fi.kind != FSK_FOLDER)
        copy_file(from, dst);
    else if (!folder(from, &fi))
        summary();
done:
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
