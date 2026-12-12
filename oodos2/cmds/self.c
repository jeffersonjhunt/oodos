/* self.c: the name a command program was started by (cmd.h's started_as), for a program on the card under two names:
 * MOVE.816 and RENAME.816, DATE.816 and TIME.816 (OODOS 2.8: hw/future/shell-programs.md, section 4, "Two names, one
 * program"). Only those programs link it. */
#include "cmd.h"

static union {
    struct proc_list b;
    char room[4 + 64 * sizeof(struct proc_entry)];
} pl;

int started_as(const char *name)
{
    unsigned id, parent, n, i, k = slen(name);

    pl.b.len = sizeof pl;
    if (k > 15 || proc_self(&id, &parent) || proc_list(&pl.b, &n))
        return 0;
    for (i = 0; i < pl.b.count; i++)
        if (pl.b.e[i].id == id) {
            pl.b.e[i].name[k] = 0;          /* its file's name, cut to name's length */
            return same(pl.b.e[i].name, name);
        }
    return 0;
}
