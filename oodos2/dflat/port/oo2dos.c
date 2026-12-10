/* oo2dos.c: D-Flat on the OO-2 (hw/future/dflat.md), the DOS calls D-Flat makes of its compiler's library that oocc's
 * C library hasn't for OODOS: the drive (OODOS names a volume in a path, not by a letter), and the current folder by
 * OODOS's process group (PROC_CWD) and file group (FS_CHDIR).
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
