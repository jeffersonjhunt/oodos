/* oo2dos.c: D-Flat on the OO-2 (hw/future/dflat.md), the DOS calls D-Flat makes of its compiler's library that oocc's
 * C library hasn't for OODOS: the drive (OODOS names a volume in a path, not by a letter), and the current folder by
 * OODOS's process group (PROC_CWD) and file group (FS_CHDIR); and the clock's hour and minute, for the status bar.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
 */
#include "dflat.h"
#include "os.h"

int getdisk(void)
{
    return 0;
}

void setdisk(int d)
{
    (void)d;
}

char *getcwd(char *buf, size_t size)
{
    unsigned len;

    if (proc_cwd(buf, (unsigned)size, &len))
        return NULL;
    return buf;
}

int chdir(const char *path)
{
    return fs_chdir(path) ? -1 : 0;
}

/* The clock's hour (0-23) and minute, as OS_TIME_GET has them (local time): 1, or 0 if the clock can't be read. The
 * status bar's clock asks each second: localtime(time(NULL)) came to the same, but by making seconds since 1970 of
 * the clock's date and counting them back a year at a time, some 5 ms of the machine's, a key typed meanwhile waiting
 * for it. */
int dfp_clock(int *hour, int *minute)
{
    struct os_time t;

    t.len = sizeof t;
    if (os_time_get(&t))
        return 0;
    *hour = t.hour;
    *minute = t.minute;
    return 1;
}
