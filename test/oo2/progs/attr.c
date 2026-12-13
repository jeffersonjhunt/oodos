/* attr.c: (OOShell 12, OODOS 2.9: hw/future/command-output.md) ATTR.816, test_oo2_shell's, for INFO to show:
 *
 *   ATTR path      three items put in the file's attribute stream by FS_ASET: OOFS's BKUP (4 bytes) and CMNT (31),
 *                  then an application's own tag, "edit" (6); then its flags made locked and archived (FS_SETINFO)
 *   ATTR +path     the file made, one byte long
 *
 * "attr: done", or "attr: error N" at the first call that failed. */
#include <string.h>
#include "os.h"

static struct fs_attr b;

static unsigned set(const char *path, const char *tag, const char *value, unsigned n)
{
    memset(&b, 0, sizeof b);
    b.len = sizeof b;
    b.path = path;
    memcpy(b.tag, tag, 4);
    b.buf = (void *)value;
    b.cap = n;
    return fs_aset(&b);
}

static struct fs_info f;

static unsigned flags(const char *path)
{
    memset(&f, 0, sizeof f);
    f.len = sizeof f;
    f.path = path;
    f.which = FSW_FLAGS;
    f.flags = FSF_LOCKED | FSF_ARCHIVED;
    return fs_setinfo(&f);
}

static unsigned one_byte(const char *path)
{
    unsigned h, e, done;

    if ((e = fs_open(path, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &h)) != 0)
        return e;
    e = fs_write(h, "x", 1, &done);
    fs_close(h);
    return e;
}

int main(void)
{
    const char *path = proc_args();
    unsigned e;
    char d[5];

    if (path[0] == '+')
        e = one_byte(path + 1);
    else if ((e = set(path, "BKUP", "\x51\x8C\x6A\x9B", 4)) == 0 &&
             (e = set(path, "CMNT", "The second draft, for the post.", 31)) == 0 &&
             (e = set(path, "edit", "\x00\x01\x00\x00\x00\x2A", 6)) == 0)
        e = flags(path);
    if (e) {
        con_puts("attr: error ");
        d[0] = (char)('0' + e / 10u);
        d[1] = (char)('0' + e % 10u);
        d[2] = '\r';
        d[3] = '\n';
        d[4] = 0;
        con_puts(d);
        return 1;
    }
    con_puts("attr: done\r\n");
    return 0;
}
