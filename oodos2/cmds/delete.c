/* delete.c: DELETE, a command program (OODOS 2.8: hw/future/shell-programs.md, section 4; the User's Guide's
 * chapter 3, sh-delete), the shell's built-in until then.
 *
 *   DELETE path [-Y]
 *
 * A file or an empty folder (or a pattern matching one entry) goes as the built-in deleted it, with no question. A
 * folder with anything in it, or a pattern matching more than one entry, is said and asked about first: "Delete 12
 * files and 3 folders in WORK:/Old? (Y/N)", Y deleting it all; -Y doesn't ask. With its input a file, DELETE without
 * -Y refuses rather than take the file's next character as the answer. An entry that can't go (a locked one) is said
 * and left; the rest go. */
#include "tree.h"

static unsigned long nfiles, nfolders;
static char first[SH_PATH];             /* a pattern's first match */
static char where[SH_PATH];

static unsigned counted(const char *path, struct fs_info *e)
{
    if (!first[0])
        scpy(first, path, sizeof first);
    if (e->kind == FSK_FOLDER) {
        nfolders++;
        count_tree(path, &nfiles, &nfolders);
    } else
        nfiles++;
    return 0;
}

static unsigned gone(const char *path, struct fs_info *e)
{
    e = e;
    delete_tree(path);
    return 0;                           /* (an entry that can't go is said: on to the next) */
}

static void some(unsigned long n, const char *one, const char *many)
{
    outu(n);
    out(n == 1 ? one : many);
}

/* 1 if what was counted may be deleted: -Y, or asked and answered Y. what: the path, for the refusal. */
static int may(int yes, const char *what, const char *why)
{
    if (yes)
        return 1;
    if (in_file()) {
        say_why(what, why);
        return 0;
    }
    out("Delete ");
    if (nfiles)
        some(nfiles, " file", " files");
    if (nfiles && nfolders)
        out(" and ");
    if (nfolders || !nfiles)
        some(nfolders, " folder", " folders");
    out(" in ");
    out(where);
    out("? (Y/N) ");
    return ask();
}

int main(void)
{
    char *a, *w, *path = 0;
    int q, qp = 0, yes = 0;
    unsigned e, n;

    start("DELETE");
    a = line;
    for (;;) {
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (is_switch(w, q)) {
            if (!same(w, "-Y")) {
                say_bad("DELETE: ", w, "? (-Y)");
                goto done;
            }
            yes = 1;
        } else if (!path) {
            path = w;
            qp = q;
        }
    }
    if (need(path ? path : ""))
        goto done;
    if (is_pattern(path, qp)) {
        if (each(path, counted, &n))
            goto done;
        if (!n) {
            say_err(me, path, E_NOTFOUND);
            goto done;
        }
        if (n > 1) {
            folder_of(where, path);
            if (!where[0] && proc_cwd(where, sizeof where, &e))
                where[0] = 0;
            if (may(yes, path, "matches more than one entry: -Y deletes them without asking"))
                each(path, gone, &n);
            goto done;
        }
        path = first;                   /* one match: as if it were named */
    }
    if (!info(path, &fi) && fi.kind == FSK_FOLDER && fi.entries && fi.name[0]) {
        count_tree(path, &nfiles, &nfolders);
        scpy(where, path, sizeof where);
        if (may(yes, path, "the folder isn't empty: -Y deletes it and everything in it"))
            delete_tree(path);
    } else if ((e = fs_delete(path)) != 0)
        say_err(me, path, e);
done:
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
