/* unzip.c: UNZIP, a command program, new in OODOS 2.8 (hw/future/shell-programs.md, section 5; the User's Guide's
 * chapter 3, sh-unzip).
 *
 *   UNZIP archive [folder] [-L] [-Y]
 *
 * archive's entries expanded into folder (the current one if left out; made if it isn't there): its folders made,
 * its files written, stored or deflated (inflate.c), each checked by its CRC. -L lists the entries instead (size,
 * compressed size, date, name) and expands nothing. A file that is there is replaced only after a question, as
 * DELETE asks one, or with -Y.
 *
 * The archive is read by its central directory, found from its end record at the file's end, so the CRC and sizes
 * are the directory's: an entry whose local header left them for a data descriptor after its data (as a Mac's
 * Archive Utility writes) is read the same. An entry is refused, and said, if its path starts with "/", names a
 * volume (":") or goes up a folder (".."); everything else in the archive is still expanded. A Mac's "__MACOSX"
 * folder (its AppleDouble files, the Mac's own type and creator) is passed over.
 *
 * Names: with the UTF-8 flag (or a Unicode path field whose CRC matches the name) a name is UTF-8, taken to Latin-1,
 * OOFS's names, a letter and an accent after it (as a Mac writes them) made the one letter, and any character
 * Latin-1 hasn't made "_". Without the flag, a name from a system other than MS-DOS that is UTF-8 is read as UTF-8
 * all the same (macOS's ditto sets no flag); any other, as the PC's old code page (437), mapped to Latin-1 where it
 * has the character.
 * Our extra field gives back the type, creator and flags (a bundle is a bundle again); without it, an archive made
 * on MS-DOS or Windows gives its read-only, hidden, system and archive bits. Each file's date is its entry's; each
 * folder's flags and date are set last, after what went in it. */
#include <string.h>
#include "files.h"
#include "zcodec.h"
#include "zipfmt.h"

static int list, yes;                   /* -L, -Y */
static char arch[SH_PATH];              /* a word of the line, perhaps and ".ZIP" (never cut) */
static char dest[SH_PATH];              /* the folder expanded into ("" the current one) */
static unsigned hc, hd;                 /* the archive's two handles: the directory, an entry's data */
static unsigned long cdat, skew;        /* the directory's place; bytes before the archive (a self-extractor's) */
static unsigned total;                  /* entries */
static uint8_t *win;                    /* inflate's window */
static uint8_t rec[ZC_SIZE];            /* a central record */
static uint8_t raw[2u * SH_PATH];       /* its name as stored: (OODOS 2.15) UTF-8 of up to 511 characters, as ZIP
                                           writes it */
static uint8_t xf[256];                 /* its extra fields (the first 256 bytes of them) */
static unsigned nlen, xlen;
static char name[SH_PATH + 1u];         /* the name, Latin-1: 511 characters, and one more to know it is too long */
static char path[SH_PATH];              /* where it goes */
static unsigned long nfiles, nbytes, csum;
static unsigned fail;
static unsigned long left;              /* an entry's compressed bytes not yet read */
static unsigned rerr;
static unsigned ho;                     /* the file written */
static unsigned werr;
static struct fs_info tf;
static unsigned pass;                   /* 0: the entries; 1: the folders' metadata, after */

static const uint8_t cp437[128] = {
    0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5, 0xC9, 0xE6, 0xC6,
    0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x5F, 0x5F, 0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1,
    0xAA, 0xBA, 0xBF, 0x5F, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F,
    0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F,
    0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F,
    0x5F, 0xDF, 0x5F, 0x5F, 0x5F, 0x5F, 0xB5, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0xB1, 0x5F,
    0x5F, 0x5F, 0x5F, 0xF7, 0x5F, 0xB0, 0x5F, 0xB7, 0x5F, 0x5F, 0xB2, 0x5F, 0xA0
};

/* Latin-1's letters with an accent: the letter, its plain letter, and the accent (U+0300 grave, U+0301 acute, U+0302
 * circumflex, U+0303 tilde, U+0308 diaeresis, U+030A ring above, U+0327 cedilla: 0-6), for a name written
 * decomposed, the accent after its letter. */
static const uint8_t accents[] = {
    0xC0, 'A', 0, 0xC1, 'A', 1, 0xC2, 'A', 2, 0xC3, 'A', 3, 0xC4, 'A', 4, 0xC5, 'A', 5, 0xC7, 'C', 6, 0xC8, 'E', 0,
    0xC9, 'E', 1, 0xCA, 'E', 2, 0xCB, 'E', 4, 0xCC, 'I', 0, 0xCD, 'I', 1, 0xCE, 'I', 2, 0xCF, 'I', 4, 0xD1, 'N', 3,
    0xD2, 'O', 0, 0xD3, 'O', 1, 0xD4, 'O', 2, 0xD5, 'O', 3, 0xD6, 'O', 4, 0xD9, 'U', 0, 0xDA, 'U', 1, 0xDB, 'U', 2,
    0xDC, 'U', 4, 0xDD, 'Y', 1, 0xE0, 'a', 0, 0xE1, 'a', 1, 0xE2, 'a', 2, 0xE3, 'a', 3, 0xE4, 'a', 4, 0xE5, 'a', 5,
    0xE7, 'c', 6, 0xE8, 'e', 0, 0xE9, 'e', 1, 0xEA, 'e', 2, 0xEB, 'e', 4, 0xEC, 'i', 0, 0xED, 'i', 1, 0xEE, 'i', 2,
    0xEF, 'i', 4, 0xF1, 'n', 3, 0xF2, 'o', 0, 0xF3, 'o', 1, 0xF4, 'o', 2, 0xF5, 'o', 3, 0xF6, 'o', 4, 0xF9, 'u', 0,
    0xFA, 'u', 1, 0xFB, 'u', 2, 0xFC, 'u', 4, 0xFD, 'y', 1, 0xFF, 'y', 4
};

static unsigned get16(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static unsigned long get32(const uint8_t *p)
{
    return get16(p) | (unsigned long)get16(p + 2) << 16;
}

/* ---- reading the archive ---- */

/* n bytes at the handle's place into buf: 0, or the error (E_BADFS: it ended first). */
static unsigned readn(unsigned h, void *buf, unsigned n)
{
    unsigned e, got;

    if ((e = fs_read(h, buf, n, &got)) != 0)
        return e;
    return got == n ? 0 : E_BADFS;
}

static unsigned seekto(unsigned h, unsigned long pos)
{
    unsigned long at;

    return fs_seek(h, (long)pos, FSS_SET, &at);
}

/* The end record found, from the archive's last bytes: the directory's place and its entries. 0 or the error. */
static unsigned find_end(void)
{
    unsigned long size, from;
    unsigned n, i, e;
    uint8_t *b = zi_in;                 /* (inflate's input buffer, free until then) */

    if ((e = fs_seek(hc, 0, FSS_END, &size)) != 0)
        return e;
    n = size > ZI_INBUF ? ZI_INBUF : (unsigned)size;
    from = size - n;
    if ((e = seekto(hc, from)) != 0 || (e = readn(hc, b, n)) != 0)
        return e;
    for (i = n >= ZE_SIZE ? n - ZE_SIZE + 1u : 0; i--;)
        if (get32(b + i) == ZS_END) {
            if (get16(b + i + ZE_DISK) || get16(b + i + ZE_CDDISK) ||
                get16(b + i + ZE_ENTRIES) != get16(b + i + ZE_TOTAL))
                return E_UNSUPP;        /* (more than one disk) */
            total = get16(b + i + ZE_TOTAL);
            cdat = get32(b + i + ZE_CDOFFSET);
            if (cdat == 0xFFFFFFFFUL || total == 0xFFFFu)
                return E_UNSUPP;        /* (ZIP64) */
            from += i;                  /* the end record's place: the directory ends there */
            skew = from - get32(b + i + ZE_CDSIZE) - cdat;
            if (from < get32(b + i + ZE_CDSIZE) + cdat)
                return E_BADFS;
            cdat += skew;
            return 0;
        }
    return E_BADFS;
}

/* The next central record into rec, raw (its name), xf (its extra fields): 0 or the error. */
static unsigned next_record(void)
{
    unsigned e, k;

    if ((e = readn(hc, rec, ZC_SIZE)) != 0)
        return e;
    if (get32(rec) != ZS_CENTRAL)
        return E_BADFS;
    nlen = get16(rec + ZC_NAMELEN);
    xlen = get16(rec + ZC_XLEN);
    k = get16(rec + ZC_COMLEN);
    if (nlen > sizeof raw) {
        if ((e = readn(hc, raw, sizeof raw)) != 0)
            return e;
        k += nlen - sizeof raw;         /* (too long a name: refused below) */
    } else if ((e = readn(hc, raw, nlen)) != 0)
        return e;
    if (xlen > sizeof xf) {
        if ((e = readn(hc, xf, sizeof xf)) != 0)
            return e;
        k += xlen - sizeof xf;
        xlen = sizeof xf;
    } else if ((e = readn(hc, xf, xlen)) != 0)
        return e;
    if (k) {
        unsigned long at;
        return fs_seek(hc, (long)k, FSS_CUR, &at);
    }
    return 0;
}

/* The extra field id's data in xf (its length in *n), or 0. */
static const uint8_t *field(unsigned id, unsigned *n)
{
    unsigned i = 0, l;

    while (i + 4u <= xlen) {
        l = get16(xf + i + 2);
        if (i + 4u + l > xlen)
            break;
        if (get16(xf + i) == id) {
            *n = l;
            return xf + i + 4;
        }
        i += 4u + l;
    }
    return 0;
}

/* ---- names ---- */

static unsigned put_latin1(unsigned o, unsigned long u)
{
    unsigned i;

    if (u >= 0x300u && u <= 0x327u && o) {      /* an accent after its letter: the letter with it, if Latin-1 has it */
        static const uint16_t marks[7] = { 0x300, 0x301, 0x302, 0x303, 0x308, 0x30A, 0x327 };
        for (i = 0; i < 7u && marks[i] != u; i++)
            ;
        if (i < 7u) {
            unsigned j;
            for (j = 0; j < sizeof accents; j += 3)
                if (accents[j + 1] == (uint8_t)name[o - 1u] && accents[j + 2] == i) {
                    name[o - 1u] = (char)accents[j];
                    return o;
                }
        }
    }
    if (o + 1u < sizeof name)
        name[o++] = (char)(u && u < 256u ? u : '_');
    return o;
}

/* raw's name into name, Latin-1. 0, or 1 if it is too long. */
/* The n bytes at s are UTF-8, with at least one character from 0x80 up: a name without the format's flag for it,
 * from a system other than MS-DOS (macOS's own ditto writes them so), is read as UTF-8 if it is, else as code page
 * 437. */
static int utf8(const uint8_t *s, unsigned n)
{
    unsigned i = 0, k, wide = 0;

    while (i < n) {
        k = s[i] < 0x80u ? 0 : s[i] >= 0xF8u ? 9 : s[i] >= 0xF0u ? 3 : s[i] >= 0xE0u ? 2 : s[i] >= 0xC2u ? 1 : 9;
        if (k == 9)
            return 0;
        wide |= k;
        for (i++; k; k--, i++)
            if (i >= n || (s[i] & 0xC0u) != 0x80u)
                return 0;
    }
    return wide != 0;
}

static unsigned latin1(void)
{
    unsigned i = 0, o = 0, n = nlen, k, l;
    const uint8_t *s = raw, *up;
    unsigned long u;
    uint32_t crc;

    if (n > sizeof raw)
        return 1;
    if ((up = field(ZX_UPATH, &l)) != 0 && l > 5u && up[0] == 1) {
        crc = crc_add(0, raw, nlen);    /* (Info-ZIP's: the name again, in UTF-8, if it is still the header's) */
        if (get32(up + 1) == crc) {
            s = up + 5;
            n = l - 5u;
            rec[ZC_FLAGS + 1] |= ZF_UTF8 >> 8;
        }
    }
    if (!(get16(rec + ZC_FLAGS) & ZF_UTF8) && (rec[ZC_MADEBY + 1] == 0 || !utf8(s, n))) {
        for (; i < n; i++)
            o = put_latin1(o, s[i] < 0x80u ? s[i] : cp437[s[i] - 0x80u]);
    } else
        while (i < n) {
            u = s[i++];
            k = u < 0x80u ? 0 : u >= 0xF0u ? 3 : u >= 0xE0u ? 2 : u >= 0xC0u ? 1 : 9;
            if (k == 9) {
                o = put_latin1(o, '_');
                continue;
            }
            u &= k ? 0x3Fu >> k : 0x7Fu;      /* (the lead byte's own bits: 5, 4 or 3 of them) */
            while (k-- && i < n && (s[i] & 0xC0u) == 0x80u)
                u = u << 6 | (s[i++] & 0x3Fu);
            o = put_latin1(o, (k + 1u) ? '_' : u);
        }
    name[o] = 0;
    return o >= SH_PATH;
}

/* The archive's name made the path: "" if it is refused (said). Its folder made, with any above it. */
static int safe(int folder)
{
    char *c = name, *s;
    unsigned e;

    for (s = name; *s; s++)
        if (*s == '\\')
            *s = '/';                   /* (some archivers' separator) */
    if (!*c)
        return 0;
    if (*c == '/') {
        if (!pass)
            say_why(name, "starts at a volume's root: not unzipped");
        return 0;
    }
    scpy(path, dest, sizeof path);
    while (*c) {
        for (s = c; *s && *s != '/'; s++)
            ;
        e = *s;
        *s = 0;
        if (strchr(c, ':')) {
            *s = (char)e;
            if (!pass)
                say_why(name, "names a volume: not unzipped");
            return 0;
        }
        if (!strcmp(c, "..")) {
            *s = (char)e;
            if (!pass)
                say_why(name, "goes up out of the folder: not unzipped");
            return 0;
        }
        if (*c && strcmp(c, ".") && addname(path, c)) {
            *s = (char)e;
            if (!pass)
                say_err(me, name, E_BADNAME);
            return 0;
        }
        *s = (char)e;
        c = *s ? s + 1 : s;
        if (*c || folder) {             /* a folder on the way: made if it isn't there */
            if (!pass && (e = fs_mkdir(path)) != 0 &&
                !(e == E_EXISTS && !info(path, &tf) && tf.kind == FSK_FOLDER)) {
                say_err(me, path, e);
                return 0;
            }
        }
    }
    return 1;
}

/* ---- expanding ---- */

static unsigned rd(uint8_t *buf, unsigned n)
{
    unsigned got;

    if (rerr || !left)
        return 0;
    if (n > left)
        n = (unsigned)left;
    if ((rerr = fs_read(hd, buf, n, &got)) != 0)
        return 0;
    left -= got;
    return got;
}

static unsigned wr(const uint8_t *buf, unsigned n)
{
    unsigned put;

    if (werr)
        return 0;
    if ((werr = fs_write(ho, buf, n, &put)) == 0 && put != n)
        werr = E_NOSPACE;
    return werr ? 0 : n;
}

/* The metadata the record gives, for the entry at path: its date, and our field's type, creator and flags, or else
 * MS-DOS's attributes. */
static void metadata(int folder)
{
    const uint8_t *oo;
    unsigned l, a, sys = get16(rec + ZC_MADEBY) >> 8;

    memset(&tf, 0, sizeof tf);
    tf.len = sizeof tf;
    tf.path = path;
    tf.which = FSW_MODIFIED;
    tf.modified = get32(rec + ZC_TIME);
    if ((oo = field(ZX_OO, &l)) != 0 && l >= ZX_OO_LEN && oo[0] >= 1u) {
        tf.which |= FSW_FLAGS;
        tf.flags = get16(oo + 9);
        if (!folder) {
            tf.which |= FSW_TYPE | FSW_CREATOR;
            memcpy(tf.type, oo + 1, 4);
            memcpy(tf.creator, oo + 5, 4);
        } else
            tf.flags &= ~FSF_LOCKED;    /* (a locked folder could take nothing more in) */
    } else if (sys == 0 || sys == 10u || sys == 14u) {     /* MS-DOS, Windows NTFS, VFAT */
        a = rec[ZC_EXTERNAL];
        tf.which |= FSW_FLAGS;
        tf.flags = (a & ZA_RDONLY && !folder ? FSF_LOCKED : 0) | (a & ZA_HIDDEN ? FSF_HIDDEN : 0) |
                   (a & ZA_SYSTEM ? FSF_SYSTEM : 0) | (a & ZA_ARCHIVE ? FSF_ARCHIVED : 0);
    }
    if (fs_setinfo(&tf) && (tf.which & (FSW_TYPE | FSW_CREATOR))) {
        tf.which = FSW_TYPE | FSW_CREATOR;  /* (a volume that keeps less: a CP/M volume keeps none) */
        fs_setinfo(&tf);
    }
}

/* The entry in rec expanded to path. */
static void expand(void)
{
    unsigned method = get16(rec + ZC_METHOD), e = 0, got, z;
    unsigned long usize = get32(rec + ZC_USIZE);
    uint8_t lh[ZL_SIZE];
    uint32_t crc = 0, len = 0;

    if (get16(rec + ZC_FLAGS) & ZF_ENCRYPTED) {
        say_why(name, "encrypted: not unzipped");
        return;
    }
    if (method != ZM_STORED && method != ZM_DEFLATED) {
        say_why(name, "compressed in a way UNZIP doesn't know: not unzipped");
        return;
    }
    if (get32(rec + ZC_CSIZE) == 0xFFFFFFFFUL || usize == 0xFFFFFFFFUL) {
        say_why(name, "too large (ZIP64): not unzipped");
        return;
    }
    if (!info(path, &tf)) {
        if (tf.kind == FSK_FOLDER) {
            say_err(me, path, E_ISDIR);
            return;
        }
        if (!yes) {
            if (in_file()) {
                say_why(path, "is there: -Y replaces it");
                return;
            }
            out("Replace ");
            out(path);
            out("? (Y/N) ");
            if (!ask())
                return;
        }
        if (tf.flags & FSF_LOCKED) {    /* (unlocked to be written; the entry's flags set after) */
            tf.len = sizeof tf;
            tf.path = path;
            tf.which = FSW_FLAGS;
            tf.flags &= ~FSF_LOCKED;
            fs_setinfo(&tf);
        }
    }
    if ((e = seekto(hd, get32(rec + ZC_OFFSET) + skew)) != 0 || (e = readn(hd, lh, ZL_SIZE)) != 0 ||
        (get32(lh) != ZS_LOCAL && (e = E_BADFS) != 0) ||
        (e = fs_seek(hd, (long)(get16(lh + ZL_NAMELEN) + get16(lh + ZL_XLEN)), FSS_CUR, &left)) != 0) {
        say_err(me, arch, e);
        fail = e;
        return;
    }
    if ((e = fs_open(path, FSO_WRITE | FSO_CREATE | FSO_TRUNC, &ho)) != 0) {
        say_err(me, path, e);
        return;
    }
    left = get32(rec + ZC_CSIZE);
    rerr = werr = 0;
    if (method == ZM_DEFLATED) {
        z = inflate(win, rd, wr, &crc, &len);
        if (z == Z_BAD || z == Z_SHORT)
            e = E_DAMAGED;
    } else {
        while (left && !werr && !rerr) {
            got = rd(win, 16384u);
            if (!got)
                break;
            crc = crc_add(crc, win, got);
            len += got;
            wr(win, got);
        }
    }
    if (fs_close(ho) && !werr)
        werr = E_IO;
    if (rerr) {
        say_err(me, arch, rerr);
        fail = rerr;
        return;
    }
    if (werr) {
        say_err(me, path, werr);
        if (werr == E_NOSPACE)
            fail = werr;
        return;
    }
    if (e || crc != get32(rec + ZC_CRC) || len != usize) {
        say_why(name, "damaged in the archive (its CRC or length is wrong): unzipped as it came");
        csum++;
    }
    metadata(0);
    nfiles++;
    nbytes += len;
    outu(len);
    out(" bytes unzipped to ");
    out(path);
    outnl();
}

/* v right-aligned in 10 columns, then two spaces. */
static void num10(unsigned long v)
{
    static char num[12];
    unsigned i = sizeof num - 1u;

    num[i] = 0;
    do {
        num[--i] = (char)('0' + (unsigned)(v % 10UL));
        v /= 10UL;
    } while (v);
    while (i > sizeof num - 11u)
        num[--i] = ' ';
    out(num + i);
    out("  ");
}

static void put_total(unsigned long a, unsigned long b)
{
    num10(a);
    num10(b);
}

/* An entry listed, -L's: its size, its compressed size, its date and its name. */
static void show(void)
{
    put_total(get32(rec + ZC_USIZE), get32(rec + ZC_CSIZE));
    sh_fatdate(get32(rec + ZC_TIME));
    out("  ");
    out(name);
    outnl();
}

int main(void)
{
    char *a, *w;
    int q;
    unsigned e, n, i, got = 0;
    unsigned long sizes = 0, csizes = 0;
    void *b;

    start("UNZIP");
    a = line;
    for (;;) {
        w = wordq(&a, &q);
        if (!*w && !q)
            break;
        if (!is_switch(w, q)) {
            if (!got)
                scpy(arch, w, sizeof arch);
            else if (got == 1u)
                scpy(dest, w, sizeof dest);
            else {
                say_bad("UNZIP: ", w, "? (one archive and one folder)");
                goto done;
            }
            got++;
        } else if (same(w, "-L"))
            list = 1;
        else if (same(w, "-Y"))
            yes = 1;
        else {
            say_bad("UNZIP: ", w, "? (-L, -Y)");
            goto done;
        }
    }
    if (need(arch))
        goto done;
    if (info(arch, &fi)) {              /* "ARCH" is ARCH.ZIP if that is there */
        for (w = (char *)leaf(arch); *w && *w != '.'; w++)
            ;
        if (!*w)
            scat(arch, ".ZIP", sizeof arch);
    }
    n = slen(dest);
    if (n > 1 && dest[n - 1] == '/' && dest[n - 2] != ':')
        dest[n - 1] = 0;
    if ((e = fs_open(arch, FSO_READ, &hc)) != 0) {
        say_err(me, arch, e);
        goto done;
    }
    if ((e = find_end()) != 0) {
        if (e == E_BADFS)
            say_why(arch, "not a ZIP archive (no end to its directory)");
        else if (e == E_UNSUPP)
            say_why(arch, "a ZIP64 or many-disk archive, which UNZIP doesn't read");
        else
            say_err(me, arch, e);
        goto shut;
    }
    crc_init();
    if (!list) {
        if ((e = fs_open(arch, FSO_READ, &hd)) != 0) {
            say_err(me, arch, e);
            goto shut;
        }
        if ((e = mem_alloc(256, MAF_BANK, 0, &b)) != 0) {
            say_err(me, arch, e);
            fs_close(hd);
            goto shut;
        }
        win = (uint8_t *)b;
        if (dest[0] && (e = fs_mkdir(dest)) != 0 && !(e == E_EXISTS && !info(dest, &fi) && fi.kind == FSK_FOLDER)) {
            say_err(me, dest, e);
            goto out;
        }
    } else
        out("      Size      Packed  Date                 Name\r\n");
    for (pass = 0; pass < (list ? 1u : 2u) && !fail; pass++) {    /* the entries; then the folders' metadata */
        if ((e = seekto(hc, cdat)) != 0) {
            say_err(me, arch, e);
            break;
        }
        for (i = 0; i < total && !fail; i++) {
            if ((e = next_record()) != 0) {
                say_err(me, arch, e == E_BADFS ? E_DAMAGED : e);
                fail = e;
                break;
            }
            if (latin1()) {
                if (!pass)
                    say_err(me, "(a name)", E_BADNAME);
                continue;
            }
            if (!strncmp(name, "__MACOSX/", 9) || !strcmp(name, "__MACOSX"))
                continue;               /* (a Mac's own) */
            n = slen(name);
            if (list) {
                show();
                sizes += get32(rec + ZC_USIZE);
                csizes += get32(rec + ZC_CSIZE);
                nfiles++;
                continue;
            }
            if (n && name[n - 1u] == '/') {
                if (safe(1) && pass)
                    metadata(1);
            } else if (!pass && safe(0))
                expand();
        }
    }
    if (list) {
        out("----------  ----------\r\n");
        put_total(sizes, csizes);
        outu(nfiles);
        out(nfiles == 1 ? " entry" : " entries");
        outnl();
    } else if (!fail) {
        outu(nfiles);
        out(nfiles == 1 ? " file, " : " files, ");
        outu(nbytes);
        out(" bytes unzipped");
        if (csum) {
            out(", ");
            outu(csum);
            out(" damaged");
        }
        outnl();
    }
out:
    if (!list) {
        mem_free(win);
        fs_close(hd);
    }
shut:
    fs_close(hc);
done:
    oflush();
    return 0;                           /* (an error said: code 0, so the shell adds nothing) */
}
