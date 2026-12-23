/* zip.c: ZIP, a command program, new in OODOS 2.8 (hw/future/shell-programs.md, section 5; the User's Guide's
 * chapter 3, sh-zip).
 *
 *   ZIP archive path... [-0] [-Y]
 *
 * archive (".ZIP" added if its last name has no dot) made holding each path, a folder with everything in it, under
 * its own name: ZIP A NOTES makes NOTES/ and NOTES/A.TXT. A path's last name may be a pattern. Each file is deflated
 * (deflate.c), or stored if that didn't make it smaller; -0 stores them all. An existing archive is replaced after a
 * question, as DELETE asks one; -Y doesn't ask.
 *
 * Each entry's local header is written first with its CRC and sizes 0, its data after, then the header is put right
 * by seeking back (so no data descriptors). A file that deflated to no less than it was is written again, stored,
 * over its deflated bytes (the archive cut back first). The central directory's records are kept in memory meanwhile,
 * in blocks of 16 KB from MEM_ALLOC, and written after the last entry.
 *
 * Names: the path below what was named, folders ending in "/". OOFS's names are Latin-1: one with a character from
 * 0x80 up is written as UTF-8, flagged so. Dates: OOFS keeps FAT's packed date, which is ZIP's: copied as it is.
 * "Version made by" is MS-DOS's, with its attributes: locked the read-only bit, hidden, system, archived, a folder
 * the directory bit. The type, creator and flags go in our extra field (zipfmt.h), so a bundle is a bundle again
 * when UNZIP expands it on an OO-2; elsewhere the field is passed over and the files open as usual. */
#include <string.h>
#include "files.h"
#include "zcodec.h"
#include "zipfmt.h"

#define CD_BLOCK 64u                    /* pages a block of central records */
#define CD_MAX   16u                    /* blocks at most */

static int store;                       /* -0 */
static char arch[SH_PATH];              /* the archive's path: a word of the line, perhaps and ".ZIP" (never cut) */
static unsigned ha;                     /* its handle */
static unsigned long arch_id;           /* its entry, not put in itself */
static unsigned long apos;              /* its length so far */
static uint8_t *win;                    /* deflate's ring */
static uint8_t *cd[CD_MAX];             /* the central records */
static unsigned cdu[CD_MAX];            /*   each block's bytes */
static unsigned cdn, cdat;              /*   blocks in use, and the last's bytes */
static unsigned long cdsize;
static unsigned entries;
static unsigned long nfiles, nbytes;
static unsigned fail;                   /* the first error, which ends it */
static char sp[SH_PATH];                /* a path walked */
static char an[SH_PATH];                /* its name in the archive (Latin-1) */
static uint8_t un[2u * SH_PATH];        /*   as written (UTF-8 if it must be) */
static unsigned unl;
static uint8_t hdr[ZC_SIZE];
static uint8_t xf[4u + ZX_OO_LEN];      /* our extra field */
static struct fs_info te, tf;
static unsigned hs;                     /* the file being read */
static unsigned rerr;                   /* its read's error */

static void put16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, unsigned long v)
{
    put16(p, (unsigned)v);
    put16(p + 2, (unsigned)(v >> 16));
}

/* ---- the archive written ---- */

static unsigned rd(uint8_t *buf, unsigned n)
{
    unsigned got;

    if (rerr)
        return 0;
    if ((rerr = fs_read(hs, buf, n, &got)) != 0)
        return 0;
    return got;
}

static unsigned wr(const uint8_t *buf, unsigned n)
{
    unsigned put;

    if (fail)
        return 0;
    if ((fail = fs_write(ha, buf, n, &put)) == 0 && put != n)
        fail = E_NOSPACE;
    if (fail)
        return 0;
    apos += n;
    return n;
}

/* The archive's handle moved to pos. */
static void seek(unsigned long pos)
{
    unsigned long at;
    unsigned e;

    if (!fail && (e = fs_seek(ha, (long)pos, FSS_SET, &at)) != 0)
        fail = e;
    apos = pos;
}

/* A central record's room: n bytes in the last block, or a new one. 0 if there is none (fail set). */
static uint8_t *cd_room(unsigned n)
{
    void *b;
    unsigned e;

    if (!cdn || cdat + n > CD_BLOCK * 256u) {
        if (cdn == CD_MAX) {
            fail = E_FULL;
            return 0;
        }
        if ((e = mem_alloc(CD_BLOCK, 0, 0, &b)) != 0) {
            fail = e;
            return 0;
        }
        if (cdn)
            cdu[cdn - 1u] = cdat;
        cd[cdn++] = (uint8_t *)b;
        cdat = 0;
    }
    cdat += n;
    cdsize += n;
    return cd[cdn - 1u] + cdat - n;
}

/* an's name as written into un: Latin-1 as UTF-8 (a flag for it, 1 if it had to be). */
static unsigned utf8(void)
{
    const uint8_t *c = (const uint8_t *)an;
    unsigned wide = 0;

    unl = 0;
    for (; *c; c++)
        if (*c < 0x80u)
            un[unl++] = *c;
        else {
            un[unl++] = (uint8_t)(0xC0u | *c >> 6);
            un[unl++] = (uint8_t)(0x80u | (*c & 0x3Fu));
            wide = 1;
        }
    return wide;
}

/* The local header (its CRC and sizes 0 for now) and its central record, for *f, named un. 0, or fail. */
static unsigned header(const struct fs_info *f, unsigned method, unsigned long *at)
{
    unsigned flags = utf8() ? ZF_UTF8 : 0, attr = 0;
    unsigned long date = f->modified;
    uint8_t *c;
    struct os_time t;

    if (!date) {                        /* none kept: now, or ZIP's first day */
        date = 0x00210000UL;
        t.len = sizeof t;
        if (!os_time_get(&t))
            date = (unsigned long)((unsigned)(t.year - 1980u) << 9 | t.month << 5 | t.day) << 16 |
                   (unsigned)(t.hour << 11 | t.minute << 5 | t.second / 2u);
    }
    put16(xf, ZX_OO);
    put16(xf + 2, ZX_OO_LEN);
    xf[4] = 1;
    memcpy(xf + 5, f->kind == FSK_FILE ? f->type : (const uint8_t *)"\0\0\0\0", 4);
    memcpy(xf + 9, f->kind == FSK_FILE ? f->creator : (const uint8_t *)"\0\0\0\0", 4);
    put16(xf + 13, f->flags);
    if (f->flags & FSF_LOCKED)
        attr |= ZA_RDONLY;
    if (f->flags & FSF_HIDDEN)
        attr |= ZA_HIDDEN;
    if (f->flags & FSF_SYSTEM)
        attr |= ZA_SYSTEM;
    if (f->flags & FSF_ARCHIVED)
        attr |= ZA_ARCHIVE;
    if (f->kind == FSK_FOLDER)
        attr |= ZA_DIR;

    *at = apos;
    memset(hdr, 0, ZC_SIZE);
    put32(hdr, ZS_LOCAL);
    put16(hdr + ZL_NEED, method == ZM_DEFLATED ? 20u : 10u);
    put16(hdr + ZL_FLAGS, flags);
    put16(hdr + ZL_METHOD, method);
    put32(hdr + ZL_TIME, date);
    put16(hdr + ZL_NAMELEN, unl);
    put16(hdr + ZL_XLEN, sizeof xf);
    wr(hdr, ZL_SIZE);
    wr(un, unl);
    wr(xf, sizeof xf);

    if ((c = cd_room(ZC_SIZE + unl + sizeof xf)) == 0)
        return fail;
    memset(c, 0, ZC_SIZE);
    put32(c, ZS_CENTRAL);
    put16(c + ZC_MADEBY, 20u);          /* 2.0, MS-DOS (0) */
    put16(c + ZC_NEED, method == ZM_DEFLATED ? 20u : 10u);
    put16(c + ZC_FLAGS, flags);
    put16(c + ZC_METHOD, method);
    put32(c + ZC_TIME, date);
    put16(c + ZC_NAMELEN, unl);
    put16(c + ZC_XLEN, sizeof xf);
    put16(c + ZC_EXTERNAL, attr);
    put32(c + ZC_OFFSET, *at);
    memcpy(c + ZC_SIZE, un, unl);
    memcpy(c + ZC_SIZE + unl, xf, sizeof xf);
    entries++;
    return fail;
}

/* The last central record's method, CRC and sizes, and its local header's, now that they are known. */
static void finish(unsigned long at, unsigned method, uint32_t crc, uint32_t csize, uint32_t usize)
{
    uint8_t *c = cd[cdn - 1u] + cdat - (ZC_SIZE + unl + sizeof xf);
    unsigned long end = apos;

    put16(c + ZC_NEED, method == ZM_DEFLATED ? 20u : 10u);
    put16(c + ZC_METHOD, method);
    put32(c + ZC_CRC, crc);
    put32(c + ZC_CSIZE, csize);
    put32(c + ZC_USIZE, usize);
    seek(at + ZL_NEED);
    wr(c + ZC_NEED, 2);
    seek(at + ZL_METHOD);
    wr(c + ZC_METHOD, 2);
    seek(at + ZL_CRC);
    wr(c + ZC_CRC, 12);
    seek(end);
}

/* A file stored: path's bytes copied to the archive, through the ring. Its CRC in *crc. 0 or the error. */
static unsigned copy_in(const char *path, uint32_t *crc, uint32_t *len)
{
    unsigned e, got;

    if ((e = fs_open(path, FSO_READ, &hs)) != 0)
        return e;
    *crc = 0;
    *len = 0;
    while (!fail && (e = fs_read(hs, win, 16384u, &got)) == 0 && got) {
        *crc = crc_add(*crc, win, got);
        *len += got;
        wr(win, got);
    }
    fs_close(hs);
    return e;
}

/* A file at path added, named an. 0, or the error that ends it (said). */
static unsigned add_file(const char *path, const struct fs_info *f)
{
    unsigned long at, data;
    uint32_t crc, len, csize;
    unsigned e, method = store ? ZM_STORED : ZM_DEFLATED;

    if (f->id == arch_id && same_vol(path, arch))
        return 0;                       /* (the archive itself) */
    if (header(f, method, &at))
        goto bad;
    data = apos;
    if (!store) {
        if ((e = fs_open(path, FSO_READ, &hs)) != 0) {
            say_err(me, path, e);       /* (on to the next) */
            return 0;
        }
        rerr = 0;
        e = deflate(win, rd, wr, &crc, &len, &csize);
        fs_close(hs);
        if (rerr) {
            say_err(me, path, rerr);
            fail = rerr;
            return fail;
        }
        if (e || fail)
            goto bad;
        if (csize >= len) {             /* no smaller: stored instead, over it */
            method = ZM_STORED;
            seek(data);
            if (!fail && (e = fs_truncate(ha, data)) != 0)
                fail = e;
        }
    }
    if (method == ZM_STORED) {
        if ((e = copy_in(path, &crc, &len)) != 0) {
            say_err(me, path, e);
            fail = e;
            return fail;
        }
        csize = len;
    }
    if (fail)
        goto bad;
    finish(at, method, crc, csize, len);
    nfiles++;
    nbytes += len;
    out(an);
    out(": ");
    outu(len);
    if (method == ZM_STORED)
        out(" bytes, stored");
    else {
        out(" bytes, deflated to ");
        outu(csize);
    }
    outnl();
    return fail;
bad:
    say_err(me, arch, fail ? fail : E_IO);
    if (!fail)
        fail = E_IO;
    return fail;
}

/* The folder at sp, named an, added with everything in it. */
static unsigned add_folder(const struct fs_info *f)
{
    unsigned long at;
    unsigned h, e, r = 0, sl = slen(sp), al = slen(an);

    if (al) {
        an[al] = '/';                   /* (a folder's entry ends in "/") */
        an[al + 1u] = 0;
        if (header(f, ZM_STORED, &at)) {
            say_err(me, arch, fail);
            return fail;
        }
        finish(at, ZM_STORED, 0, 0, 0);
        an[al] = 0;
    }
    if ((e = fs_open(sp, FSO_READ, &h)) != 0) {
        say_err(me, sp, e);
        return 0;
    }
    for (;;) {
        memset(&te, 0, sizeof te);
        te.len = sizeof te;
        te.handle = (uint16_t)h;
        if ((e = fs_readdir(&te)) != 0)
            break;
        /* (OODOS 2.15) its name in the archive within SH_PATH, a folder's with room for its entry's '/' */
        if (addname(sp, te.name) || al + (al ? 1u : 0u) + slen(te.name) + (te.kind == FSK_FOLDER) >= SH_PATH) {
            say_err(me, te.name, E_BADNAME);
            sp[sl] = 0;
            continue;
        }
        if (al)
            an[al] = '/';
        scpy(an + al + (al ? 1u : 0u), te.name, SH_PATH - al - 1u);
        if (te.kind == FSK_FOLDER) {
            tf = te;
            r = add_folder(&tf);
        } else
            r = add_file(sp, &te);
        sp[sl] = 0;
        an[al] = 0;
        if (r)
            break;
    }
    fs_close(h);
    if (!r && e != E_NOTFOUND)
        say_err(me, sp, e);
    return r;
}

/* A path named on the line: a file, or a folder whole, under its own name (a folder "." or a volume's root: what is
 * in it, with no name before). */
static unsigned add(const char *path, struct fs_info *f)
{
    const char *l = leaf(path);

    scpy(sp, path, sizeof sp);
    scpy(an, f->name[0] ? f->name : l, sizeof an);    /* (its name as the volume has it, not as typed) */
    if (!strcmp(l, ".") || !strcmp(l, ".."))
        an[0] = 0;
    if (f->kind == FSK_FOLDER)
        return add_folder(f);
    if (!an[0]) {
        say_err(me, path, E_BADNAME);
        return 0;
    }
    return add_file(path, f);
}

static unsigned matched(const char *path, struct fs_info *e)
{
    tf = *e;
    return add(path, &tf);
}

/* The central directory and its end record written. */
static void directory(void)
{
    unsigned i;
    unsigned long at = apos;

    if (cdn)
        cdu[cdn - 1u] = cdat;
    for (i = 0; i < cdn && !fail; i++)
        wr(cd[i], cdu[i]);
    memset(hdr, 0, ZE_SIZE);
    put32(hdr, ZS_END);
    put16(hdr + ZE_ENTRIES, entries);
    put16(hdr + ZE_TOTAL, entries);
    put32(hdr + ZE_CDSIZE, cdsize);
    put32(hdr + ZE_CDOFFSET, at);
    wr(hdr, ZE_SIZE);
}

int main(void)
{
    char *a, *w;
    int q, yes = 0, got = 0;
    unsigned e, n, i, paths = 0;
    unsigned long size;
    void *b;

    start("ZIP");
    a = line;
    for (;;) {                          /* the switches, wherever they are; the archive, then the paths */
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (!is_switch(w, q)) {
            if (!got++)
                scpy(arch, w, sizeof arch);
            else
                paths++;
        } else if (same(w, "-0"))
            store = 1;
        else if (same(w, "-Y"))
            yes = 1;
        else {
            say_bad("ZIP: ", w, "? (-0, -Y)");
            goto done;
        }
    }
    if (need(arch) || need(paths ? "-" : ""))
        goto done;
    for (w = (char *)leaf(arch); *w && *w != '.'; w++)
        ;
    if (!*w)
        scat(arch, ".ZIP", sizeof arch);
    if (!info(arch, &fi)) {
        if (fi.kind == FSK_FOLDER) {
            say_err(me, arch, E_ISDIR);
            goto done;
        }
        if (!yes) {
            if (in_file()) {
                say_why(arch, "is there: -Y replaces it");
                goto done;
            }
            out("Replace ");
            out(arch);
            out("? (Y/N) ");
            if (!ask())
                goto done;
        }
    }
    if ((e = mem_alloc(256, MAF_BANK, 0, &b)) != 0) {
        say_err(me, arch, e);
        goto done;
    }
    win = (uint8_t *)b;
    crc_init();
    if ((e = fs_open(arch, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &ha)) != 0) {
        say_err(me, arch, e);
        mem_free(win);
        goto done;
    }
    if (!info(arch, &fi))
        arch_id = fi.id;
    scpy(line, proc_args(), sizeof line);
    a = line;
    got = 0;
    while (!fail) {
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (is_switch(w, q) || !got++)
            continue;                   /* (a switch, or the archive) */
        n = slen(w);
        if (n > 1 && w[n - 1] == '/' && w[n - 2] != ':')
            w[n - 1] = 0;               /* "Notes/" is the folder Notes */
        if (is_pattern(w, q)) {
            if (!each(w, matched, &n) && !n)
                say_err(me, w, E_NOTFOUND);
        } else if ((e = info(w, &fi)) != 0)
            say_err(me, w, e);
        else
            add(w, &fi);
    }
    if (!fail)
        directory();
    size = apos;
    if ((e = fs_close(ha)) != 0 && !fail)
        fail = e;
    if (fail) {
        say_err(me, arch, fail);
        fs_delete(arch);                /* (half an archive is no use) */
    } else {
        outu(nfiles);
        out(nfiles == 1 ? " file, " : " files, ");
        outu(nbytes);
        out(" bytes, zipped into ");
        out(arch);
        out(" (");
        outu(size);
        out(" bytes)");
        outnl();
    }
    for (i = 0; i < cdn; i++)
        mem_free(cd[i]);
    mem_free(win);
done:
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
