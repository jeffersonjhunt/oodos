/* tree.c: files and folders copied whole (tree.h; deleted whole and counted in deltree.c, so that DELETE carries none
 * of this, nor its buffer). A folder is walked by FS_READDIR with its handle open while what is in it is copied: a
 * folder a level down holds a handle more. The paths walked are built in sp and dp, a name added on the way down and
 * taken off on the way back. */
#include <string.h>
#include "tree.h"

unsigned long t_files, t_bytes;
int t_quiet;
char buf[4096];

static char sp[SH_PATH], dp[SH_PATH];   /* the source's path and the copy's, as walked */
static struct fs_info te;               /* the entry FS_READDIR gave */
static struct fs_info ts;               /* the source's metadata */
static struct fs_info td;               /* the copy's, or what is there */
static struct fs_attr ta;

/* The attribute stream's items, from one path to the other: each read whole (into buf, or a block of its own if it is
 * larger), then set. */
static void attributes(const char *from, const char *to)
{
    void *big;
    unsigned long v;
    unsigned e;

    memset(ta.tag, 0, 4);
    for (;;) {
        ta.len = sizeof ta;
        ta.handle = 0;
        ta.path = from;
        ta.buf = buf;
        ta.cap = 0;
        if (fs_anext(&ta))
            return;
        v = ta.vlen;
        big = 0;
        if (v > sizeof buf) {
            if (v > 65536UL || mem_alloc((unsigned)((v + 255UL) >> 8), 0, 0, &big))
                continue;               /* (no room: that item isn't copied) */
            ta.buf = big;
        }
        ta.cap = v;
        ta.path = from;
        e = fs_aget(&ta);
        if (!e) {
            ta.path = to;
            ta.cap = v;
            e = fs_aset(&ta);
        }
        if (big)
            mem_free(big);
        if (e == E_UNSUPP || e == E_WPROT)
            return;                     /* (a CP/M volume keeps none) */
    }
}

/* What goes with an entry, from *s (its FS_INFO) to the copy at to: the attribute stream, then in one FS_SETINFO the
 * flags, dates, type, creator and Finder information. A volume that keeps fewer gets the type and creator, if those. */
static void metadata(const char *from, const char *to, const struct fs_info *s)
{
    attributes(from, to);
    memset(&td, 0, sizeof td);
    td.len = sizeof td;
    td.path = to;
    td.which = FSW_FLAGS | FSW_CREATED | FSW_MODIFIED | FSW_ACCESSED | FSW_FINDER;
    td.flags = s->flags;
    td.created = s->created;
    td.modified = s->modified;
    td.accessed = s->accessed;
    memcpy(td.finder, s->finder, sizeof td.finder);
    if (s->kind == FSK_FILE) {
        td.which |= FSW_TYPE | FSW_CREATOR;
        memcpy(td.type, s->type, 4);
        memcpy(td.creator, s->creator, 4);
    }
    if (fs_setinfo(&td) && s->kind == FSK_FILE) {
        td.which = FSW_TYPE | FSW_CREATOR;
        fs_setinfo(&td);
    }
}

unsigned copy_file(const char *from, const char *to)
{
    unsigned hi, ho, e, got, put;
    unsigned long n = 0;

    if ((e = info(from, &ts)) != 0) {
        say_err(me, from, e);
        return e;
    }
    if (!info(to, &td) && td.kind == FSK_FILE && td.id == ts.id && same_vol(from, to)) {
        say_why(from, "can't be copied onto itself");  /* (opened for writing, it would be emptied unread) */
        return E_EXISTS;
    }
    if ((e = fs_open(from, FSO_READ, &hi)) != 0) {
        say_err(me, from, e);
        return e;
    }
    if ((e = fs_open(to, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &ho)) != 0) {
        fs_close(hi);
        say_err(me, to, e);
        return e;
    }
    for (;;) {
        if ((e = fs_read(hi, buf, sizeof buf, &got)) != 0 || !got)
            break;
        if ((e = fs_write(ho, buf, got, &put)) != 0)
            break;
        n += got;
    }
    fs_close(hi);
    if (fs_close(ho) && !e)
        e = E_IO;
    if (e) {
        say_err(me, to, e);
        return e;
    }
    metadata(from, to, &ts);
    t_files++;
    t_bytes += n;
    if (!t_quiet) {
        outu(n);
        out(" bytes copied to ");
        out(to);
        outnl();
    }
    return 0;
}

/* sp, a folder, copied to dp. */
static unsigned copy_in(void)
{
    unsigned h, e, r = 0, sl = slen(sp), dl = slen(dp);

    if ((e = fs_mkdir(dp)) != 0 && !(e == E_EXISTS && !info(dp, &td) && td.kind == FSK_FOLDER)) {
        say_err(me, dp, e);
        return e;
    }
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
        if ((r = addname(sp, te.name)) != 0 || (r = addname(dp, te.name)) != 0) {
            say_err(me, te.name, r);
            break;
        }
        r = te.kind == FSK_FOLDER ? copy_in() : copy_file(sp, dp);
        sp[sl] = 0;
        dp[dl] = 0;
        if (r)
            break;
    }
    sp[sl] = 0;
    dp[dl] = 0;
    fs_close(h);
    if (!r && e != E_NOTFOUND) {
        say_err(me, sp, e);
        r = e;
    }
    if (!r && !info(sp, &ts))
        metadata(sp, dp, &ts);          /* (last: its dates as they were, after what went in) */
    return r;
}

unsigned copy_tree(const char *from, const char *to)
{
    scpy(sp, from, sizeof sp);
    scpy(dp, to, sizeof dp);
    return copy_in();
}
