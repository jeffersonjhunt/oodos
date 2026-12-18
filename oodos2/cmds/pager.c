/* pager.c: a stop after each screenful (files.h), DIR -P's and HELP's: only DIR and HELP link it. Moved from dir.c
 * for HELP (OODOS 2.8: hw/future/help-system.md, milestone 1). */
#include "files.h"

int paging, stopped;
unsigned plines;

/* (OODOS 2.12, oodos issue 94) The terminal's size, read once: 80 x 30 if it has no screen (CON_SIZE's cell 0) or
 * OODOS hasn't CON_SIZE. */
static unsigned cols, rows;

static void size_of(void)
{
    struct con_size z;

    if (cols)
        return;
    cols = 80;
    rows = 30;
    if (con_size(&z) == 0 && z.cellw && z.cols && z.rows > 1) {
        cols = z.cols;
        rows = z.rows;
    }
}

unsigned scr_cols(void)
{
    size_of();
    return cols;
}

unsigned scr_rows(void)
{
    size_of();
    return rows;
}

void pnl(void)
{
    outnl();
    plines++;
}

int room_for_line(void)
{
    static const char more[] = "-- more: a key goes on, ^C ends it --";
    int c;

    if (stopped)
        return 0;
    if (!paging || plines < PAGE)
        return 1;
    out(more);
    oflush();
    c = con_getc();
    outc('\r');
    outpad("", sizeof more - 1);
    outc('\r');
    oflush();
    plines = 0;
    if (c == 3) {
        out("^C");
        outnl();
        stopped = 1;
        return 0;
    }
    return 1;
}
