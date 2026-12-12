/* treecmd.c: TREE, a command program, new in OODOS 2.8 (hw/future/shell-programs.md, sections 3 and 4; the User's
 * Guide's chapter 3, sh-tree). (tree.c is COPY's and MOVE's walk, not this.)
 *
 *   TREE [path] [-F]
 *
 * The folders below path (the current folder by default) as a tree, drawn in ASCII so that a terminal on COM1 shows it
 * as the screen does: the folder's whole path first, then each folder a line, a level down four columns in, "+-- "
 * before it, or "\-- " before the last of its folder's, with "|   " in the columns below a folder that has more after
 * it. A bundle is a folder here, and is drawn with what it holds. -F draws each folder's files too, in the volume's
 * order among its folders, each with its bytes.
 *
 * The walk holds a folder handle a level, as deltree.c's does, kept in tables here rather than on the 1 KB stack, and
 * reads one entry ahead in each folder, so that it knows the last when it comes (a first pass to count them cost a
 * third of TREE's time): the entry read ahead is kept a level, its name in a pool a stack of names deep. A folder more
 * than MAXD levels down is said and left out, and one that can't be opened (the system's handles all open) is said as
 * the error it met. */
#include <string.h>
#include "files.h"

#define MAXD    24u                     /* levels drawn below the top at most */

static int files;                       /* -F */
static char sp[SH_PATH];                /* the folder being drawn, relative to the top ("" the top) */
static char pre[4u * MAXD + 1];         /* the columns before a line at the level being drawn */
static char cur[FS_NAME_MAX + 1];       /* the entry being drawn */
static unsigned hd[MAXD + 1];           /* each level's handle, while it has entries left */
static unsigned ld[MAXD + 1];           /* sp's length at it */
static unsigned pd[MAXD + 1];           /* pre's length for its entries */
static int have[MAXD + 1];              /* 1: an entry was read ahead at it */
static unsigned ak[MAXD + 1];           /*   its kind */
static unsigned long al[MAXD + 1];      /*   its length */
static unsigned ao[MAXD + 1];           /*   its name's place in pool */
static char pool[(MAXD + 1) * (FS_NAME_MAX + 1)];
static struct fs_info te;

/* Level d's next entry that is drawn (a folder, or a file with -F) read ahead: have[d] 1 if there is one, else 0 and
 * its handle closed (an error but the end said). */
static void ahead(unsigned d)
{
    unsigned e;

    for (;;) {
        memset(&te, 0, sizeof te);
        te.len = sizeof te;
        te.handle = (uint16_t)hd[d];
        if ((e = fs_readdir(&te)) != 0)
            break;
        if (te.kind == FSK_FOLDER || files) {
            have[d] = 1;
            ak[d] = te.kind;
            al[d] = te.length;
            scpy(pool + ao[d], te.name, FS_NAME_MAX + 1);
            return;
        }
    }
    have[d] = 0;
    fs_close(hd[d]);
    if (e != E_NOTFOUND)
        say_err(me, sp[0] ? sp : ".", e);
}

/* Level d entered: the folder sp opened and its first entry read ahead. 1 if it has anything to draw, else 0 (an
 * error said). */
static int enter(unsigned d)
{
    const char *p = sp[0] ? sp : ".";
    unsigned e;

    if ((e = fs_open(p, FSO_READ, &hd[d])) != 0) {
        say_err(me, p, e);
        return 0;
    }
    ld[d] = slen(sp);
    pd[d] = slen(pre);
    ao[d] = d ? ao[d - 1] + slen(pool + ao[d - 1]) + 1 : 0;
    ahead(d);
    return have[d];
}

int main(void)
{
    char *a, *w, *path = 0;
    int q, last;
    unsigned e, d, n, k;
    unsigned long len;

    start("TREE");
    a = line;
    for (;;) {
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (is_switch(w, q)) {
            if (!same(w, "-F")) {
                say_bad("TREE: ", w, "? (-F)");
                goto done;
            }
            files = 1;
        } else if (!path)
            path = w;
    }
    if (path && (e = fs_chdir(path)) != 0) {    /* (its own current folder: the shell's isn't changed) */
        say_err(me, path, e);
        goto done;
    }
    if ((e = proc_cwd(sp, sizeof sp, &n)) != 0) {
        say_err(me, path, e);
        goto done;
    }
    out(sp);
    if (n && sp[n - 1] != '/')
        outc('/');
    outnl();
    sp[0] = 0;
    if (!enter(0))
        goto done;
    d = 0;
    for (;;) {
        if (!have[d]) {                     /* this folder drawn: back up a level */
            if (!d)
                break;
            d--;
            sp[ld[d]] = 0;
            pre[pd[d]] = 0;
            continue;
        }
        k = ak[d];
        len = al[d];
        scpy(cur, pool + ao[d], sizeof cur);
        ahead(d);
        last = !have[d];
        out(pre);
        out(last ? "\\-- " : "+-- ");
        out(cur);
        if (k == FSK_FOLDER)
            outc('/');
        else {
            out(" (");
            outu(len);
            out(len == 1 ? " byte)" : " bytes)");
        }
        outnl();
        if (k != FSK_FOLDER)
            continue;
        if ((e = addname(sp, cur)) != 0)
            say_err(me, cur, e);
        else if (d >= MAXD)
            say_why(sp, "too many levels down to draw here (TREE it alone)");
        if (e || d >= MAXD) {
            sp[ld[d]] = 0;
            continue;
        }
        scat(pre, last ? "    " : "|   ", sizeof pre);
        if (enter(d + 1))
            d++;
        else {
            sp[ld[d]] = 0;
            pre[pd[d]] = 0;
        }
    }
done:
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
