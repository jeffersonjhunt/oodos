/* tab.c: Tab in the shell's line editor (OODOS 2.2; hw/future/s-tab.md): the word the line ends on, completed. The
 * editor has no cursor movement (S8's P16), so the word is always the last one. The User's Guide, chapter 1,
 * "Typing a line", is the user's account.
 *
 * The first word is a command: a built-in, a volume's name, or a program the search would find in one of PATH's
 * folders (OOShell 22, OODOS 2.15: oodos issue 214), in PATH's order, offered without its .816 or .APP unless what is
 * typed reaches into it. A first
 * word with a ':' or '/' is a path to a program, so its folders are offered too. A later word is a path: the
 * volumes' names (when no folder is typed), then the entries of the folder named so far, by FS_READDIR. Names match
 * in either case and are filled in as stored. One match is filled in whole, then a '/' for a folder, nothing more
 * for a volume (its ':' is part of it), else a space; several fill in what they share, and a second Tab in a row
 * lists them, in columns. A name with a space is put in double quotes, as word() reads it back; a command's name
 * can't have one (command() splits at the first space), so such a name isn't offered there. Nothing to add: BEL.
 *
 * Linked with cmds.c in the far code segment. Its buffers are static: the matches' pool, 2 KB. */
#include <string.h>
#include "shell.h"

#define POOL    2048u                       /* the matches, each 0-ended, in the order found */

static char pool[POOL];
static unsigned pool_n;                     /* bytes of pool used */
static unsigned nmatch;                     /* matches found, the ones past the pool's room counted too */
static unsigned common;                     /* the characters every match shares with the first, case ignored */
static int lost;                            /* a match didn't fit in the pool */
static const char *leaf;                    /* what is typed of the name, after its folder */
static unsigned plen;                       /* its length */
static int cmdname;                         /* the first word: no name with a space */
static char cand[SH_PATH + 2];              /* a match being offered: its name and its ':' or '/' */
static char dir[SH_PATH];                   /* the folder named so far */
static char nb[SH_LINE + SH_PATH + 4];      /* the line as Tab leaves it */
static struct fs_info tf;
static struct fs_volinfo tv;

static int up(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* How many characters a and b share from their start, ASCII letters in either case. */
static unsigned shared(const char *a, const char *b)
{
    unsigned n = 0;

    while (a[n] && up(a[n]) == up(b[n]))
        n++;
    return n;
}

/* The name's first n characters, then suffix (0 none), offered: kept if it starts with the leaf and is new. */
static void offer(const char *name, unsigned n, int suffix)
{
    unsigned i, m;
    char *p;

    if (n < plen || n > SH_PATH - 1)
        return;
    for (i = 0; i < n; i++) {
        if (i < plen && up(name[i]) != up(leaf[i]))
            return;
        if (name[i] == ' ' && cmdname)
            return;
        cand[i] = name[i];
    }
    m = n;
    if (suffix)
        cand[m++] = (char)suffix;
    cand[m] = 0;
    for (p = pool; p < pool + pool_n; p += slen(p) + 1)
        if (same(p, cand))
            return;                         /* found twice (the current folder is Commands, say) */
    if (pool_n + m + 1 <= POOL) {
        memcpy(pool + pool_n, cand, m + 1);
        pool_n += m + 1;
    } else
        lost = 1;
    if (!nmatch)
        common = m;
    else {
        i = shared(pool, cand);
        if (i < common)
            common = i;
    }
    nmatch++;
}

/* A program's name offered as the search finds it: without its .816 or .APP, unless the leaf reaches past that. */
static void offer_prog(const char *name)
{
    unsigned n = slen(name);

    if (n > 4 && (ends_with(name, ".816") || ends_with(name, ".APP")) && plen <= n - 4)
        n -= 4;
    offer(name, n, 0);
}

/* The entries of the folder at path offered. how: 0 every entry (a path's word); 1 the programs (a command's name,
 * on the search path); 2 the programs and the folders (a command's name given as a path). */
static void scan(const char *path, int how)
{
    unsigned h;

    if (fs_open(path, FSO_READ, &h))
        return;
    for (;;) {
        memset(&tf, 0, sizeof tf);
        tf.len = sizeof tf;
        tf.handle = (uint16_t)h;
        if (fs_readdir(&tf))
            break;
        if (tf.kind == FSK_FOLDER) {
            if (how && (tf.flags & FSF_BUNDLE))
                offer_prog(tf.name);
            else if (how != 1)
                offer(tf.name, slen(tf.name), '/');
        } else if (!how)
            offer(tf.name, slen(tf.name), 0);
        else if (ends_with(tf.name, ".816") || memcmp(tf.type, "X816", 4) == 0)
            offer_prog(tf.name);
    }
    fs_close(h);
}

/* (OOShell 22) The programs in each of PATH's folders, in order: a relative one's from the current folder. Each entry
 * is read where it is, in PATH's own block, 0-ended there (what follows it is read already), so that an entry as long
 * as a path may be (PATH_BUF) needs no copy. */
static void path_scan(void)
{
    char *b, *d;
    const char *v, *s;
    unsigned n, e;

    b = path_get(&e);
    for (v = b; path_next(&v, &s, &n); ) {
        if (!n)
            continue;
        d = (char *)s;
        if (n > 1 && d[n - 1] == '/' && d[n - 2] != ':' && d[n - 2] != '/')
            n--;                            /* (a folder named with a '/' at its end: as below) */
        d[n] = 0;
        scan(d, 1);
    }
    if (b)
        mem_free(b);
}

static void volumes(void)
{
    unsigned i;

    for (i = 0; i < FS_VOLUMES; i++) {
        memset(&tv, 0, sizeof tv);
        tv.len = sizeof tv;
        tv.index = i;
        if (fs_volinfo(&tv))
            return;
        offer(tv.name, slen(tv.name), ':');
    }
}

/* The matches under the line, in columns to the screen's width. */
static void list(void)
{
    unsigned w = 0, cols, c = 0, n;
    char *p, *next;

    for (p = pool; p < pool + pool_n; p += slen(p) + 1)
        if ((n = slen(p)) > w)
            w = n;
    w += 2;
    cols = sh_cols() / w;                   /* (OODOS 2.12) the terminal's width */
    if (!cols)
        cols = 1;
    outnl();
    for (p = pool; p < pool + pool_n; p = next) {
        next = p + slen(p) + 1;
        if (++c == cols || next >= pool + pool_n) {
            out(p);
            outnl();
            c = 0;
        } else
            outpad(p, w);
    }
    if (lost) {
        out("(and more)");
        outnl();
    }
}

static unsigned bel(unsigned len)
{
    outc(7);
    return len;
}

unsigned sh_tab(char *line, unsigned len, int again, int *listed, unsigned *kept)
{
    unsigned i, start, wstart, p, n = 0, quotes = 0, q = 0, d;
    int quoted, quote = 0;
    char last;

    *listed = 0;
    *kept = len;
    for (i = 0; i < len; i++)
        if (line[i] == '"') {
            quotes++;
            q = i;
        }
    quoted = quotes & 1;                    /* a quote left open: the word is what follows it */
    if (quoted)
        start = q + 1;
    else {
        for (start = len; start && line[start - 1] != ' ' && line[start - 1] != '\t'; start--)
            ;
        for (i = start; i < len; i++)
            if (line[i] == '"')
                return bel(len);            /* a quoted word closed: nothing to complete */
    }
    wstart = quoted ? start - 1 : start;
    for (i = 0; i < wstart && (line[i] == ' ' || line[i] == '\t'); i++)
        ;
    cmdname = i == wstart;
    if (cmdname && quoted)
        return bel(len);                    /* a command's name isn't read in quotes */
    for (p = len; p > start && line[p - 1] != '/' && line[p - 1] != ':'; p--)
        ;
    leaf = line + p;
    plen = len - p;
    pool_n = 0;
    nmatch = 0;
    common = 0;
    lost = 0;
    if (p == start) {
        if (cmdname) {
            const char *b;

            for (i = 0; (b = builtin_name(i)) != 0; i++)
                offer(b, slen(b), 0);
            path_scan();
        } else
            scan(".", 0);
        volumes();
    } else {
        n = p - start;
        memcpy(dir, line + start, n);
        if (n > 1 && dir[n - 1] == '/' && dir[n - 2] != ':' && dir[n - 2] != '/')
            n--;                            /* "System/" is listed as "System" */
        dir[n] = 0;
        scan(dir, cmdname ? 2 : 0);
    }
    if (!nmatch)
        return bel(len);
    if (again && nmatch > 1) {
        list();
        *listed = 1;
        return len;
    }
    /* The line again: up to the word, its quote, the folder as typed, then what the matches share as the first is
     * stored; one match ends with its '/', or with the quote closed and a space. */
    for (i = 0; i < common; i++)
        if (pool[i] == ' ')
            quote = 1;
    n = 0;
    memcpy(nb, line, wstart);
    n = wstart;
    if (quoted || quote)
        nb[n++] = '"';
    memcpy(nb + n, line + start, p - start);
    n += p - start;
    memcpy(nb + n, pool, common);
    n += common;
    if (nmatch == 1) {
        last = pool[common - 1];
        if (last != '/' && last != ':') {
            if (quoted || quote)
                nb[n++] = '"';
            nb[n++] = ' ';
        }
    }
    if (n > SH_LINE || (n == len && memcmp(nb, line, n) == 0))
        return bel(len);
    for (d = 0; d < len && d < n && nb[d] == line[d]; d++)
        ;
    *kept = d;                              /* (oodos#108) the editor draws the change, across the screen's rows */
    memcpy(line, nb, n);
    return n;
}
