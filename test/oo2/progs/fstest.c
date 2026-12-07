/* fstest.c: S6's test program (hw/future/s6-oofs.md, "The tests"): a small script interpreter over os.h's file
 * calls, so that one script runs on the OO-2 (this file built by vbcc into FSTEST.816, which the shell runs, the
 * calls through the kernel into OOFS.BIN) and on the host (built with FST_HOST into the test, the same fs.c and liboofs called directly), and
 * the test compares the two logs, then the two volumes byte for byte.
 *
 * The script is lines of words; each line's result goes to the log, a line each:
 *
 *   mount NAME PATH [ro]     an image file on the card as NAME:      mountown PATH [ro]   as the volume's own name
 *   card NAME [ro]           the whole card                          umount NAME          vols    every volume
 *   open S MODE PATH         MODE of r w c t x a (FSO_); S a slot 0-9 for the handle       close S
 *   read S N                 N bytes, a hash of them                 check S N SEED       N bytes against the pattern
 *   write S N SEED           N bytes of the pattern, from the handle's position             seek S OFF set|cur|end
 *   trunc S LEN              info PATH       hinfo S                 ls PATH              tree PATH   (every entry under it)
 *   dates PATH               its created, modified and accessed dates, FAT's packed form (0 none: no clock)
 *   mkdir PATH   rm PATH   mv FROM TO   cd PATH   sync   lock PATH 0|1   hide PATH 0|1
 *   aset PATH TAG TEXT       aget PATH TAG   adel PATH TAG   alist PATH
 *   cpm NAME PATH USER [FMT|-] [ro]   (S9) a CP/M image's user area as NAME: (FMT - or none: by the image's size)
 *   flags PATH N             FS_SETINFO's flags set to N         set PATH WHICH C M A   FSW_ bits WHICH, the dates
 *   fset PATH N              (S9) the CPMF item set to the byte N   fget PATH   its byte
 *   key                      (the OO-2 only) wait for a key: the test changes the card meanwhile
 *   xread S                  (the OO-2 only; DS2) 32 bytes read from S into a buffer that crosses a bank: the error
 *   say TEXT                 TEXT to the log (and, on the OO-2, the console)
 *
 * The pattern is golden.c's (oofs's tests): byte p of a file made with seed s is (7p + 13s + p / 256) mod 256. The
 * hash is 16 bits, h = 33h + b, over the bytes read. No printf: vbcc's library is kept out (its numbers by hand).
 *
 * On the OO-2 (build 9: a .816, until then an OO2P image at $020000 the test wrote its script into before ^R), it first
 * says where the test is to write the script and read the log, "fstest: at script=XXXXXX log=XXXXXX loglen=XXXXXX",
 * and waits for a key: the test writes the script meanwhile. */
#include "os.h"

#ifdef FST_HOST
#define FST_SCRIPT 65536u
#define FST_LOG 262144u
#else
#define FST_SCRIPT 8192u
#define FST_LOG 16384u
#endif

#ifdef FST_HOST
static char *fst_script;
static char *fst_log;
static unsigned long fst_logcap;
#else
/* The test writes the script here, once the program has said where (it waits for a key), and reads the log. */
char fst_script[FST_SCRIPT] = { '#' };
char fst_log[FST_LOG];
#endif
unsigned long fst_loglen;

static uint8_t buf[4096];
static struct fs_info fi;
static struct fs_attr fa;
static struct fs_mount fm;
static struct fs_volinfo fv;
static unsigned slots[10];
static char path[600];          /* tree's path */
static char *w[6];              /* a line's words */
static unsigned nw;

/* ---- the log ---- */

static void out(const char *s)
{
    while (*s) {
#ifdef FST_HOST
        if (fst_loglen < fst_logcap - 1)
#else
        if (fst_loglen < FST_LOG - 1)
#endif
            fst_log[fst_loglen++] = *s;
        s++;
    }
}

static void outu(unsigned long v)
{
    char b[11];
    int i = 0;

    do {
        b[i++] = (char)('0' + (unsigned)(v % 10u));
        v /= 10u;
    } while (v);
    b[i] = 0;
    while (i--) {
        char c[2];
        c[0] = b[i];
        c[1] = 0;
        out(c);
    }
}

static void kv(const char *k, unsigned long v)
{
    out(" ");
    out(k);
    out("=");
    outu(v);
}

static void endl(void)
{
    out("\n");
}

/* ---- words ---- */

static unsigned long num(const char *s)
{
    unsigned long v = 0;

    while (*s >= '0' && *s <= '9')
        v = v * 10u + (unsigned long)(*s++ - '0');
    return v;
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static unsigned slot(const char *s)
{
    return (unsigned)(num(s) % 10u);
}

/* ---- the pattern and the hash ---- */

static uint8_t lo, hi, sd;      /* the pattern at offset p: lo = p mod 256, hi = (p / 256) mod 256; sd = 13s */

static void pat_at(unsigned long p, unsigned long seed)
{
    lo = (uint8_t)p;
    hi = (uint8_t)(p >> 8);
    sd = (uint8_t)(13u * (uint8_t)seed);   /* (a cast: vbcc gets & 0xFF on a long wrong, s1-toolchain.md) */
}

static uint8_t pat_next(void)
{
    uint8_t b = (uint8_t)(7u * lo + sd + hi);

    if (++lo == 0)
        hi++;
    return b;
}

static unsigned long position(unsigned h)
{
    unsigned long p = 0;

    fs_seek(h, 0, FSS_CUR, &p);
    return p;
}

/* ---- the commands ---- */

static unsigned mode_of(const char *s)
{
    unsigned m = 0;

    for (; *s; s++)
        m |= *s == 'r' ? FSO_READ : *s == 'w' ? FSO_WRITE : *s == 'c' ? FSO_CREATE : *s == 't' ? FSO_TRUNC
           : *s == 'x' ? FSO_EXCL : *s == 'a' ? FSO_APPEND : 0;
    return m;
}

static void err(unsigned e)
{
    kv("e", e);
}

static void info_out(const struct fs_info *b)
{
    kv("kind", b->kind);
    kv("flags", b->flags);
    if (b->kind == FSK_FILE)
        kv("len", b->length);
    else
        kv("entries", b->entries);
    kv("attr", b->attr_length);
    out(" name=");
    out(b->name);
}

/* Read n bytes from handle h; the hash, or (check) the pattern's bytes that differ. */
static void read_n(unsigned h, unsigned long n, int check, unsigned long seed)
{
    unsigned long total = 0, bad = 0;
    uint16_t hash = 0;
    unsigned i, got, e = 0, want;

    if (check)
        pat_at(position(h), seed);
    while (total < n) {
        want = n - total > sizeof buf ? (unsigned)sizeof buf : (unsigned)(n - total);
        e = fs_read(h, buf, want, &got);
        for (i = 0; i < got; i++) {
            if (check) {
                if (buf[i] != pat_next())
                    bad++;
            } else
                hash = (uint16_t)(hash * 33u + buf[i]);
        }
        total += got;
        if (e || got < want)
            break;
    }
    err(e);
    kv("done", total);
    if (check)
        kv("bad", bad);
    else
        kv("hash", hash);
}

static void write_n(unsigned h, unsigned long n, unsigned long seed)
{
    unsigned long total = 0;
    unsigned i, got = 0, e = 0, want;

    pat_at(position(h), seed);
    while (total < n) {
        want = n - total > sizeof buf ? (unsigned)sizeof buf : (unsigned)(n - total);
        for (i = 0; i < want; i++)
            buf[i] = pat_next();
        e = fs_write(h, buf, want, &got);
        total += got;
        if (e || got < want)
            break;
    }
    err(e);
    kv("done", total);
}

static void ls(const char *p)
{
    unsigned h, e = fs_open(p, FSO_READ, &h);

    err(e);
    endl();
    if (e)
        return;
    for (;;) {
        fi.len = sizeof fi;
        fi.handle = h;
        fi.path = 0;
        e = fs_readdir(&fi);
        if (e)
            break;
        out(" ");
        info_out(&fi);
        endl();
    }
    out(" end");
    err(e);
    fs_close(h);
}

/* Every entry under the folder at path[0..n): its path, kind and length, a file's hash. */
static void tree(unsigned n)
{
    unsigned h, e, got, i, fh, kind;
    uint16_t hash;
    unsigned long len, total;

    e = fs_open(path, FSO_READ, &h);
    if (e) {
        out(path);
        err(e);
        endl();
        return;
    }
    fi.len = sizeof fi;
    fi.handle = h;
    fi.path = 0;
    while (!(e = fs_readdir(&fi))) {
        unsigned m = n;
        const char *s = fi.name;

        if (m && path[m - 1] != '/' && path[m - 1] != ':')
            path[m++] = '/';
        while (*s && m < sizeof path - 1)
            path[m++] = *s++;
        path[m] = 0;
        kind = fi.kind;
        len = fi.length;
        out(path);
        kv("kind", kind);
        kv("flags", fi.flags);
        kv("attr", fi.attr_length);
        if (kind == FSK_FILE) {
            kv("len", len);
            hash = 0;
            total = 0;
            e = fs_open(path, FSO_READ, &fh);
            while (!e) {
                e = fs_read(fh, buf, sizeof buf, &got);
                for (i = 0; i < got; i++)
                    hash = (uint16_t)(hash * 33u + buf[i]);
                total += got;
                if (got < sizeof buf)
                    break;
            }
            if (!e)
                fs_close(fh);
            kv("read", total);
            kv("hash", hash);
            err(e);
            endl();
        } else {
            endl();
            tree(m);
        }
        path[n] = 0;
        fi.len = sizeof fi;         /* (tree(m) used fi) */
        fi.handle = h;
        fi.path = 0;
    }
    if (e != E_NOTFOUND) {
        out(path);
        out(" readdir");
        err(e);
        endl();
    }
    fs_close(h);
}

static void tag_of(const char *s, uint8_t *t)
{
    unsigned i;

    for (i = 0; i < 4; i++)
        t[i] = (uint8_t)(*s ? *s++ : ' ');
}

static void attr_block(const char *p)
{
    fa.len = sizeof fa;
    fa.handle = 0;
    fa.path = p;
    fa.buf = buf;
    fa.cap = 0;
    fa.vlen = 0;
}

static void setflag(const char *p, unsigned bit, int on)
{
    unsigned e;

    fi.len = sizeof fi;
    fi.path = p;
    fi.handle = 0;
    e = fs_info(&fi);
    if (!e) {
        fi.flags = (uint16_t)(on ? fi.flags | bit : fi.flags & ~bit);
        fi.which = FSW_FLAGS;
        fi.path = p;
        e = fs_setinfo(&fi);
    }
    err(e);
}

static void command(void)
{
    const char *c = w[0];
    unsigned e, h, s;
    unsigned long p;

    if (nw == 0 || c[0] == '#')
        return;
    for (s = 0; s < nw; s++) {
        if (s)
            out(" ");
        out(w[s]);
    }
    out(":");
    if (same(c, "mount") || same(c, "mountown") || same(c, "card")) {
        int own = same(c, "mountown"), card = same(c, "card");
        fm.flags = (uint16_t)((card ? FSM_CARD : 0) | (nw > (own ? 2u : card ? 2u : 3u) ? FSM_RDONLY : 0));
        /* (Not "card ? 0 : own ? w[1] : w[2]": oocc at 6be65386 joins the inner ?: into the 0's widening to a
         * pointer, so the path came out with bank 0: hw/future/d2-switch.md, DS3.) */
        if (card)
            fm.path = 0;
        else
            fm.path = own ? w[1] : w[2];
        fm.name = own ? 0 : w[1];
        e = fs_mount(&fm, &h);
        err(e);
        if (!e)
            kv("vol", h);
    } else if (same(c, "cpm")) {       /* (S9) */
        fm.flags = (uint16_t)(FSM_CPM | (nw > 5u || (nw == 5u && same(w[4], "ro")) ? FSM_RDONLY : 0));
        fm.path = w[2];
        fm.name = w[1];
        fm.user = (uint16_t)num(w[3]);
        fm.format = nw > 4u && !same(w[4], "-") && !same(w[4], "ro") ? w[4] : 0;
        e = fs_mount(&fm, &h);
        err(e);
        if (!e)
            kv("vol", h);
    } else if (same(c, "umount"))
        err(fs_unmount(w[1]));
    else if (same(c, "vols")) {
        for (s = 0;; s++) {
            fv.index = (uint16_t)s;
            e = fs_volinfo(&fv);
            if (e)
                break;
            endl();
            out(" ");
            out(fv.name);
            out(" label=");
            out(fv.label);
            kv("flags", fv.flags);
            kv("blocks", fv.blocks);
            kv("free", fv.free);
            kv("bs", fv.block_size);
            kv("files", fv.files);
            kv("folders", fv.folders);
            if (fv.flags & FSV_CPM) {
                kv("user", fv.user);
                out(" format=");
                out(fv.format);
            }
        }
        endl();
        out(" end");
        err(e);
    } else if (same(c, "open")) {
        e = fs_open(w[3], mode_of(w[2]), &h);
        err(e);
        slots[slot(w[1])] = e ? 0 : h;
    } else if (same(c, "close"))
        err(fs_close(slots[slot(w[1])]));
    else if (same(c, "read"))
        read_n(slots[slot(w[1])], num(w[2]), 0, 0);
    else if (same(c, "check"))
        read_n(slots[slot(w[1])], num(w[2]), 1, num(w[3]));
    else if (same(c, "write"))
        write_n(slots[slot(w[1])], num(w[2]), num(w[3]));
    else if (same(c, "seek")) {
        long off = w[2][0] == '-' ? -(long)num(w[2] + 1) : (long)num(w[2]);
        e = fs_seek(slots[slot(w[1])], off, same(w[3], "end") ? FSS_END : same(w[3], "cur") ? FSS_CUR : FSS_SET, &p);
        err(e);
        if (!e)
            kv("pos", p);
    } else if (same(c, "trunc"))
        err(fs_truncate(slots[slot(w[1])], num(w[2])));
    else if (same(c, "info") || same(c, "hinfo")) {
        fi.len = sizeof fi;
        fi.path = same(c, "info") ? w[1] : 0;
        fi.handle = (uint16_t)slots[slot(w[1])];
        e = fs_info(&fi);
        err(e);
        if (!e)
            info_out(&fi);
    } else if (same(c, "dates")) {     /* (s-rtc.md) an entry's three dates, FAT's packed form */
        fi.len = sizeof fi;
        fi.path = w[1];
        e = fs_info(&fi);
        err(e);
        if (!e) {
            kv("c", fi.created);
            kv("m", fi.modified);
            kv("a", fi.accessed);
        }
    } else if (same(c, "ls"))
        ls(w[1]);
    else if (same(c, "tree")) {
        endl();
        for (s = 0; w[1][s] && s < sizeof path - 1; s++)
            path[s] = w[1][s];
        path[s] = 0;
        tree(s);
        out(" end");
    } else if (same(c, "mkdir"))
        err(fs_mkdir(w[1]));
    else if (same(c, "rm"))
        err(fs_delete(w[1]));
    else if (same(c, "mv"))
        err(fs_rename(w[1], w[2]));
    else if (same(c, "cd"))
        err(fs_chdir(w[1]));
    else if (same(c, "sync"))
        err(fs_sync());
    else if (same(c, "lock"))
        setflag(w[1], FSF_LOCKED, w[2][0] == '1');
    else if (same(c, "hide"))
        setflag(w[1], FSF_HIDDEN, w[2][0] == '1');
    else if (same(c, "flags") || same(c, "set")) {
        fi.len = sizeof fi;
        fi.path = w[1];
        fi.handle = 0;
        e = fs_info(&fi);
        if (!e) {
            if (same(c, "flags")) {
                fi.flags = (uint16_t)num(w[2]);
                fi.which = FSW_FLAGS;
            } else {
                fi.which = (uint16_t)num(w[2]);
                fi.created = num(w[3]);
                fi.modified = num(w[4]);
                fi.accessed = num(w[5]);
            }
            fi.path = w[1];
            e = fs_setinfo(&fi);
        }
        err(e);
    } else if (same(c, "fset")) {
        attr_block(w[1]);
        tag_of("CPMF", fa.tag);
        buf[0] = (uint8_t)num(w[2]);
        fa.cap = 1;
        err(fs_aset(&fa));
    } else if (same(c, "fget")) {
        attr_block(w[1]);
        tag_of("CPMF", fa.tag);
        fa.cap = 1;
        buf[0] = 0;
        e = fs_aget(&fa);
        err(e);
        if (!e)
            kv("bits", buf[0]);
    } else if (same(c, "aset")) {
        attr_block(w[1]);
        tag_of(w[2], fa.tag);
        fa.buf = w[3];
        for (fa.cap = 0; w[3][fa.cap]; fa.cap++)
            ;
        err(fs_aset(&fa));
    } else if (same(c, "aget")) {
        attr_block(w[1]);
        tag_of(w[2], fa.tag);
        fa.cap = sizeof buf - 1;
        e = fs_aget(&fa);
        err(e);
        kv("vlen", fa.vlen);
        if (!e) {
            buf[fa.vlen < sizeof buf ? (unsigned)fa.vlen : sizeof buf - 1] = 0;
            out(" value=");
            out((const char *)buf);
        }
    } else if (same(c, "adel")) {
        attr_block(w[1]);
        tag_of(w[2], fa.tag);
        err(fs_adel(&fa));
    } else if (same(c, "alist")) {
        attr_block(w[1]);
        fa.tag[0] = fa.tag[1] = fa.tag[2] = fa.tag[3] = 0;
        for (;;) {
            fa.len = sizeof fa;
            e = fs_anext(&fa);
            if (e)
                break;
            buf[0] = fa.tag[0];
            buf[1] = fa.tag[1];
            buf[2] = fa.tag[2];
            buf[3] = fa.tag[3];
            buf[4] = 0;
            out(" ");
            out((const char *)buf);
            kv("vlen", fa.vlen);
        }
        out(" end");
        err(e);
    } else if (same(c, "key")) {
#ifndef FST_HOST
        con_puts("fstest: key\r\n");
        con_getc();
#endif
        out(" ok");
    } else if (same(c, "xread")) {     /* (DS2) the OO-2 only: a read into a buffer that crosses a bank */
#ifndef FST_HOST
        void *blk;
        uint8_t *lo, *hi;
        unsigned i, got, changed = 0;

        /* A block of a bank and a page from a bank's start, so a bank's end is inside it; 16 bytes of each side of
         * it filled, and 32 bytes read from 16 before it: refused, E_BADARG, and none of the 32 changed. */
        e = mem_alloc(MEM_BANK + 1u, MAF_CROSS | MAF_BANK, 0, &blk);
        err(e);
        if (!e) {
            lo = (uint8_t *)((unsigned long)blk + 0xFFF0ul);
            hi = (uint8_t *)((unsigned long)blk + 0x10000ul);
            for (i = 0; i < 16u; i++)
                lo[i] = hi[i] = 0xA5u;
            err(fs_read(slots[slot(w[1])], lo, 32u, &got));
            for (i = 0; i < 16u; i++)
                changed += (lo[i] != 0xA5u) + (hi[i] != 0xA5u);
            kv("changed", changed);
            err(mem_free(blk));
        }
#endif
    } else if (same(c, "say")) {
#ifndef FST_HOST
        con_puts(w[1]);
        con_puts("\r\n");
#endif
    } else
        out(" ?");
    endl();
}

/* Run the script, a line at a time: its words split in place. */
static void run(void)
{
    char *p = fst_script, *end = fst_script + FST_SCRIPT;

    while (p < end && *p) {
        nw = 0;
        while (p < end && *p && *p != '\n') {
            while (*p == ' ')
                *p++ = 0;
            if (!*p || *p == '\n')
                break;
            if (nw < 6)
                w[nw++] = p;
            while (p < end && *p && *p != ' ' && *p != '\n')
                p++;
        }
        if (p < end && *p == '\n')
            *p++ = 0;
        command();
    }
}

#ifdef FST_HOST
/* The host's entry (test_oo2_fs.cpp): the script (0-ended, modified) run, its log into log (cap bytes, 0-ended). */
unsigned long fst_run(char *script, char *log, unsigned long cap)
{
    unsigned i;

    fst_script = script;
    fst_log = log;
    fst_logcap = cap;
    fst_loglen = 0;
    for (i = 0; i < 10; i++)
        slots[i] = 0;
    run();
    log[fst_loglen] = 0;
    return fst_loglen;
}
#else
/* An address as six hex digits. */
static void hex6(const void *p)
{
    unsigned long v = (unsigned long)p;
    int i;

    for (i = 20; i >= 0; i -= 4)
        con_putc("0123456789ABCDEF"[(unsigned)(v >> i) & 15u]);
}

int main(void)
{
    con_puts("fstest: at script=");
    hex6(fst_script);
    con_puts(" log=");
    hex6(fst_log);
    con_puts(" loglen=");
    hex6(&fst_loglen);
    con_puts("\r\n");
    con_getc();                         /* the script written meanwhile */
    con_puts("fstest: running\r\n");
    run();
    fst_log[fst_loglen] = 0;
    con_puts("fstest: done\r\n");
    return 0;
}
#endif
