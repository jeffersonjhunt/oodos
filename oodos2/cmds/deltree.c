/* deltree.c: files and folders deleted whole, and what a folder holds counted (tree.h), for DELETE and MOVE. A folder
 * is walked by FS_READDIR with its handle open while what is in it is deleted: the handle's place moves on by the last
 * name it gave, so an entry deleted meanwhile doesn't upset it; a folder a level down holds a handle more. The path
 * walked is built in sp, a name added on the way down and taken off on the way back. */
#include <string.h>
#include "tree.h"

static char sp[SH_PATH];                /* the path, as walked */
static struct fs_info te;               /* the entry FS_READDIR gave */
static struct fs_info ts;               /* what was named */

/* sp, an entry of kind k, deleted, and if a folder everything in it first. */
static unsigned del_in(unsigned k)
{
    unsigned h, e, r = 0, x, sl = slen(sp);

    if (k == FSK_FOLDER) {
        if ((e = fs_open(sp, FSO_READ, &h)) != 0) {
            say_err(me, sp, e);
            return e;
        }
        for (;;) {
            memset(&te, 0, sizeof te);
            te.len = sizeof te;
            te.handle = (uint16_t)h;
            if ((e = fs_readdir(&te)) != 0)
                break;
            if ((x = addname(sp, te.name)) != 0)
                say_err(me, te.name, x);
            else
                x = del_in(te.kind);
            sp[sl] = 0;
            if (x && !r)
                r = x;
        }
        fs_close(h);
        if (e != E_NOTFOUND) {
            say_err(me, sp, e);
            return r ? r : e;
        }
    }
    if ((e = fs_delete(sp)) != 0) {
        say_err(me, sp, e);
        if (!r)
            r = e;
    }
    return r;
}

unsigned delete_tree(const char *path)
{
    unsigned e;

    if ((e = info(path, &ts)) != 0) {
        say_err(me, path, e);
        return e;
    }
    scpy(sp, path, sizeof sp);
    return del_in(ts.kind);
}

static void count_in(unsigned long *files, unsigned long *folders)
{
    unsigned h, sl = slen(sp);

    if (fs_open(sp, FSO_READ, &h))
        return;
    for (;;) {
        memset(&te, 0, sizeof te);
        te.len = sizeof te;
        te.handle = (uint16_t)h;
        if (fs_readdir(&te))
            break;
        if (te.kind == FSK_FOLDER) {
            (*folders)++;
            if (!addname(sp, te.name))
                count_in(files, folders);
            else                        /* (OODOS 2.15) said, not passed over quietly: what is in it isn't counted */
                say_why(te.name, "its path would be longer than 511 characters: what is in it isn't counted");
            sp[sl] = 0;
        } else
            (*files)++;
    }
    fs_close(h);
}

void count_tree(const char *path, unsigned long *files, unsigned long *folders)
{
    scpy(sp, path, sizeof sp);
    count_in(files, folders);
}
