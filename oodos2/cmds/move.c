/* move.c: MOVE, and RENAME its second name, a command program (OODOS 2.8: hw/future/shell-programs.md, section 4;
 * the User's Guide's chapter 3, sh-move and sh-rename). RENAME was the shell's built-in until then; the card holds
 * this program twice, as MOVE.816 and RENAME.816, and it speaks as the name it was started by (its PROC_LIST entry).
 *
 *   MOVE from to          RENAME from to
 *
 * Within a volume: FS_RENAME, a file or a whole folder, said nothing, as RENAME did; into `to` under the same name if
 * it is a folder. Across volumes: copied as COPY copies (tree.c), each copy closed without an error, then the source
 * deleted, and "n bytes moved to PATH"; if a copy fails, the part copied is deleted and the source stays. A pattern:
 * every match into the folder `to`. */
#include <string.h>
#include "tree.h"

static char to[SH_PATH];
static char dst[SH_PATH];
static union {
    struct proc_list b;
    char room[4 + 64 * sizeof(struct proc_entry)];
} pl;

/* The name it was started by: "RENAME" if its file's name starts so, else "MOVE". */
static const char *named(void)
{
    unsigned id, parent, n, i;

    pl.b.len = sizeof pl;
    if (!proc_self(&id, &parent) && !proc_list(&pl.b, &n))
        for (i = 0; i < pl.b.count; i++)
            if (pl.b.e[i].id == id) {
                pl.b.e[i].name[6] = 0;
                if (same(pl.b.e[i].name, "RENAME"))
                    return "RENAME";
            }
    return "MOVE";
}

/* from (its entry in *f) moved to dst on another volume. */
static unsigned across(const char *from, const struct fs_info *f)
{
    unsigned e, flags;

    if ((e = vol_flags(from, &flags)) == 0 && ((flags & FSV_RDONLY) || (f->flags & FSF_LOCKED)))
        e = E_WPROT;                    /* (it couldn't be deleted after: not copied) */
    else if (!e && !info(dst, &fi))
        e = E_EXISTS;
    if (e) {
        say_err(me, e == E_EXISTS ? dst : from, e);
        return e;
    }
    t_files = t_bytes = 0;
    t_quiet = 1;
    e = f->kind == FSK_FOLDER ? copy_tree(from, dst) : copy_file(from, dst);
    if (e) {
        if (!info(dst, &fi))
            delete_tree(dst);           /* the part copied */
        return e;
    }
    if ((e = delete_tree(from)) != 0)
        return e;
    outu(t_bytes);
    out(" bytes moved to ");
    out(dst);
    outnl();
    return 0;
}

/* from moved to dst: renamed within its volume, or across. */
static unsigned move(const char *from, struct fs_info *f)
{
    unsigned e;

    if (!same_vol(from, dst))
        return across(from, f);
    if ((e = fs_rename(from, dst)) != 0)
        say_err(me, from, e);
    return e;
}

/* One of a pattern's matches, into the folder to. */
static unsigned one(const char *path, struct fs_info *e)
{
    unsigned r;

    scpy(dst, to, sizeof dst);
    if ((r = addname(dst, e->name)) != 0)
        say_err(me, path, r);
    else
        move(path, e);
    return 0;                           /* (an error said: on to the next) */
}

int main(void)
{
    char *a, *from, *w;
    int qf, qt;
    unsigned e, te, n;
    static struct fs_info src;

    start(named());
    a = line;
    from = wordq(&a, &qf);
    w = wordq(&a, &qt);
    if (need(from) || need(w))
        goto done;
    scpy(to, w, sizeof to);
    if (is_pattern(from, qf)) {
        if ((e = info(to, &fi)) != 0 || fi.kind != FSK_FOLDER) {
            say_err(me, to, e ? e : E_NOTDIR);
            goto done;
        }
        if (!each(from, one, &n) && !n)
            say_err(me, from, E_NOTFOUND);
        goto done;
    }
    /* `to` first: a folder to move into, or a new name. The common case, a new name on the same volume, is renamed
     * with no FS_INFO of `from`, which only said its error first; if the rename fails, the long way below asks it,
     * and says what it always said. A card changed is said of `from`, as the long way's first call said
     * it: only the first call after a change hears of it (the volume is dropped). */
    te = info(to, &fi);
    if (te == E_CHANGED && same_vol(from, to)) {
        say_err(me, from, te);
        goto done;
    }
    if (te == E_NOTFOUND && same_vol(from, to) && !fs_rename(from, to))
        goto done;
    if ((e = info(from, &src)) != 0) {
        say_err(me, from, e);
        goto done;
    }
    scpy(dst, to, sizeof dst);
    if (!te && fi.kind == FSK_FOLDER && !(fi.id == src.id && same_vol(from, to)) && *leaf(from)) {
        if ((e = addname(dst, leaf(from))) != 0) {  /* into a folder: the same name there */
            say_err(me, to, e);
            goto done;
        }
    }
    move(from, &src);
done:
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
