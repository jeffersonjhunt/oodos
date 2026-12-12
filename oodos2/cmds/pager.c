/* pager.c: a stop after each screenful (files.h), DIR -P's and HELP's: only DIR and HELP link it. Moved from dir.c
 * for HELP (OODOS 2.8: hw/future/help-system.md, milestone 1). */
#include "files.h"

int paging, stopped;
unsigned plines;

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
