/* ------------- compare.c ------------ */
/* (the OO-2's port, hw/future/dflat-compare.md, section 2) Window, Compare: two document windows' texts compared line
   by line, their differences coloured and marked, stepped through, scrolled together and matched again as they are
   edited. New, written for OODOS, under the repository's MIT licence (NOTICE). The methods are published algorithms
   (Myers's O(ND) difference algorithm, 1986; unique lines as anchors, the "patience" idea), written here from what
   they do.

   How lines are matched:
   1. Each line has a 16-bit hash (the port's dfp_linehash; blanks and case left out if asked), kept while comparing.
      For a match, a table gives each distinct line a number, confirming an equal hash by comparing the lines
      (dfp_lineeq), so two lines have one number only if they are the same.
   2. The lines the two begin and end with alike are set aside.
   3. Myers's difference, forward, allowed up to MAXD differing lines: the fewest lines out of one and into the other.
   4. Past that, the lines that occur once in each are paired, the longest chain of pairs in order in both is kept
      (patience sorting), and each gap between two of them is matched by 2-4 again.
   5. A gap with no such line that Myers can't match within MAXD is one changed block.
   A program may give a key for a line (CompareKeyed: Basic's, the line's number). Matching by key (CF_KEY), the lines
   whose key is once on each side are paired first, in the longest chain in order on both, each pair alike the same
   and otherwise one line changed against one, and the lines between pairs are matched by 2-5. Matching by text with a
   key (CF_SKIPKEY), the key's own characters at the line's start are left out of its hash and its comparing, so a
   renumbered copy matches line for line.

   The differences are a list of blocks ("hunks"), each the lines from at[0] (n[0] of them) of the first window and
   from at[1] (n[1]) of the second, in order, with at least one line alike between two. A side's lines in a block
   with lines on both sides are changed; with lines on one side only, they are only on that side.

   Editing while comparing: undo.c tells this file of each change to either text before it is made (CompareTouched:
   the first line touched, and how many bytes at the end are not), and after each event (message.c) the lines
   between the last unchanged line before the change and the first after it are hashed again and matched again
   against the other side's lines there. A whole new text (or a length that doesn't add up) is matched again whole.

   The rest is the window: colours (textbox.c's WriteTextLine asks CompareLineColor), marks in the left frame
   (window.c's RepaintBorder asks CompareFrame), the status bar's count (applicat.c's ADDSTATUS asks CompareStatus),
   Next and Previous difference, linked scrolling and the end of the compare (CompareAfter, after each event), Copy
   to the right and to the left (milestone C: a difference's lines put in place of the other side's), and the Compare
   dialog. Compiled for the host too (COMPARE_HOST, test/oo2's test of the matching), without the window
   part. */

#ifdef COMPARE_HOST
#include "compare_host.h"   /* (test/oo2/host: the test of the matching on the host) */
#else
#include "dflat.h"
#endif

#define MAXLINES 8000U      /* a side's lines at most (Basic's limit): every array under the heap's 64 KB */
#define MAXD     128        /* Myers's differing lines at most, before the anchors */
#define NONE     ((unsigned) -1) /* (all ones, as memset makes it) */
#define CH_SOME  1          /* dirty: a region of the text changed */
#define CH_ALL   2          /* the whole text */

typedef struct hunk {
    unsigned at[2];         /* the block's first line on each side */
    unsigned n[2];          /* and its lines there */
} HUNK;

BOOL CompareOn;             /* a compare is open: the hooks test this first */
static WINDOW cw[2];        /* the two windows, the first (on the left) the one Compare was chosen from */
static unsigned cmpflags;   /* CF_BLANKS, CF_CASE: as the lines were hashed */
static unsigned *lh[2];     /* each line's hash, */
static unsigned nl[2];      /* the lines, */
static unsigned lcap[2];    /* the room in lh, */
static unsigned tl[2];      /* the text's length, kept up to date by CompareTouched */
static unsigned char dirty[2]; /* CH_SOME or CH_ALL since the last match, */
static unsigned lo[2];      /* the first line changed, */
static unsigned tailb[2];   /* the bytes at the text's end not changed */
static HUNK *hk;            /* the differences, in order */
static unsigned nh;         /* how many */
static unsigned hcap;       /* room for */
static BOOL toomany;        /* a side has more than MAXLINES lines */
static unsigned (*keyfn)(const char *, unsigned *); /* the program's key for a line (CompareKeyed), or NULL */
static const char *keylabel; /* and its check box's label */

#ifdef COMPARE_HOST
/* the port's dfp_linehash and dfp_lineeq (port/oo2str.s), in C */
static int counts(int c, unsigned f)
{
    if ((f & CF_BLANKS) && (c == ' ' || c == '\t' || c == 137 || c == 140))
        return -1;
    if ((f & CF_CASE) && c >= 'a' && c <= 'z')
        c -= 32;
    return c;
}
static unsigned linehash(const char *s, unsigned f)
{
    unsigned h = 0;
    int c;
    for (; *s && *s != '\n'; s++)
        if ((c = counts(*s & 255, f)) >= 0)
            h = (h * 33 + (unsigned) c) & 0xFFFFU;
    return h;
}
static int lineeq(const char *p, const char *q, unsigned f)
{
    int c, d;
    for (;;) {
        while ((c = *p & 255) != 0 && c != '\n' && (c = counts(c, f)) < 0)
            p++;
        while ((d = *q & 255) != 0 && d != '\n' && (d = counts(d, f)) < 0)
            q++;
        if (c == '\n')
            c = 0;
        if (d == '\n')
            d = 0;
        if (c != d)
            return 0;
        if (c == 0)
            return 1;
        p++;
        q++;
    }
}
#else
#define linehash(s, f) dfp_linehash(s, f)
#define lineeq(p, q, f) dfp_lineeq(p, q, f)
#endif

/* (oodos#11) a window's lines: with soft wrap its TextPointers are rows on the screen, and softwrap.c gives its
   lines; ROWLINE is a row's line, LINEROW a line's first row */
#ifdef COMPARE_HOST
#define NLINES(w)     ((w)->wlines > 0 ? (unsigned) (w)->wlines : 0U)
#define LINEPOS(w, i) ((w)->TextPointers[i])
#else
#define NLINES(w)     ((w)->SoftWrap ? (unsigned) SoftLines(w) : (w)->wlines > 0 ? (unsigned) (w)->wlines : 0U)
#define LINEPOS(w, i) ((w)->SoftWrap ? SoftLinePos(w, i) : (w)->TextPointers[i])
#define ROWLINE(w, r) ((w)->SoftWrap && (r) >= 0 && (r) < (w)->wlines ? (int) RowLineOf(w, r) : (r))
#define LINEROW(w, i) ((w)->SoftWrap ? SoftLineRow(w, i) : (i))
#endif
#define TLINE(s, i) ((char *) cw[s]->text + LINEPOS(cw[s], i))
#define LF (cmpflags & (CF_BLANKS | CF_CASE)) /* the choices the line hash and compare take */

/* ---- (the program, once) its key for a line: the key, or CK_NONE, and in *skip the characters it takes at the line's
        start; and the label of the dialog's check box that matches by it ---- */
void CompareKeyed(unsigned (*key)(const char *, unsigned *), const char *label)
{
    keyfn = key;
    keylabel = label;
}

/* ---- side s's line i as it is compared: past its key's characters when they are set aside ---- */
static char *cmpline(int s, unsigned i)
{
    char *p = TLINE(s, i);
    unsigned skip = 0;
    if ((cmpflags & CF_SKIPKEY) && keyfn != NULL && keyfn(p, &skip) != CK_NONE)
        p += skip;
    return p;
}

/* ---- which of the two a window is: 0, 1, or -1 neither ---- */
static int side(WINDOW wnd)
{
    if (!CompareOn || wnd == NULL)
        return -1;
    return wnd == cw[0] ? 0 : wnd == cw[1] ? 1 : -1;
}

/* ---- the text's length, from its last line ---- */
static unsigned textlen(WINDOW wnd)
{
    char *p;
    unsigned n = 0;
    if (wnd->wlines <= 0 || wnd->TextPointers == NULL)
        return 0;
    p = (char *) wnd->text + wnd->TextPointers[wnd->wlines - 1];
    while (p[n] && p[n] != '\n')
        n++;
    if (p[n] == '\n')
        n++;
    return wnd->TextPointers[wnd->wlines - 1] + n;
}

/* ---- room in side s's hashes for n lines ---- */
static BOOL hashroom(int s, unsigned n)
{
    unsigned *p;
    if (n > MAXLINES) {
        toomany = TRUE;
        return FALSE;
    }
    if (n <= lcap[s] && lh[s] != NULL)
        return TRUE;
    n = n + 64 > MAXLINES ? MAXLINES : n + 64;
    p = realloc(lh[s], n * sizeof(unsigned));
    if (p == NULL)
        return FALSE;
    lh[s] = p;
    lcap[s] = n;
    return TRUE;
}

/* ---- side s's lines all hashed ---- */
static BOOL hashall(int s)
{
    unsigned n = NLINES(cw[s]), i;
    if (!hashroom(s, n))
        return FALSE;
    for (i = 0; i < n; i++)
        lh[s][i] = linehash(cmpline(s, i), LF);
    nl[s] = n;
    tl[s] = textlen(cw[s]);
    dirty[s] = 0;
    return TRUE;
}

/* ---- a region's matching: its lines as numbers, the gaps waiting, and what it found ---- */
static unsigned *ida, *idb;     /* the region's lines' numbers, each side's from 0 */
static unsigned nids;           /* the numbers given */
static unsigned oa, ob;         /* the region's first line on each side */
static HUNK *out;               /* the region's differences, in the windows' line numbers */
static unsigned nout;
static int *vv, *tr;            /* Myers's V, by diagonal, and the V of every step, for the way back */
static int ex[MAXD], ey[MAXD];  /* the way back's moves: the point before each, */
static unsigned char ek[MAXD];  /* and its kind: 1 a line of the second side's, 0 one of the first's */
static unsigned char *cnt;      /* the anchors': each number's count on each side (2 bits each, 2 = more than one), */
static unsigned *posb;          /* where on the second side, */
static unsigned *pa, *pb, *pv, *tails; /* the pairs, their chain's links and the piles */
static unsigned *sa, *sn, *sb, *sm, sp, smax; /* the gaps waiting: each side's first line and count */

/* ---- a difference found (lines from the region's first): merged with the one before if they touch ---- */
static void emit(unsigned a, unsigned na, unsigned b, unsigned nb)
{
    HUNK *h;
    if (na == 0 && nb == 0)
        return;
    a += oa;
    b += ob;
    if (nout > 0) {
        h = out + nout - 1;
        if (h->at[0] + h->n[0] == a && h->at[1] + h->n[1] == b) {
            h->n[0] += na;
            h->n[1] += nb;
            return;
        }
    }
    h = out + nout++;
    h->at[0] = a;
    h->n[0] = na;
    h->at[1] = b;
    h->n[1] = nb;
}

/* ---- a gap to match, unless it is empty ---- */
static void push(unsigned a, unsigned n, unsigned b, unsigned m)
{
    if (n == 0 && m == 0)
        return;
    sa[sp] = a;
    sn[sp] = n;
    sb[sp] = b;
    sm[sp] = m;
    sp++;
}

/* ---- the region's lines (na of the first side from oa, nb of the second from ob) as numbers ---- */
static BOOL number(unsigned na, unsigned nb)
{
    unsigned total = na + nb, buckets = 16, *heads, *rep, *nxt, i, ln, h, id, r, nn;
    int s;
    while (buckets < total && buckets < 8192)
        buckets <<= 1;
    heads = malloc(buckets * sizeof(unsigned));
    rep = malloc((total + 1) * sizeof(unsigned));
    nxt = malloc((total + 1) * sizeof(unsigned));
    if (heads == NULL || rep == NULL || nxt == NULL) {
        free(heads);
        free(rep);
        free(nxt);
        return FALSE;
    }
    memset(heads, 0xFF, buckets * sizeof(unsigned));
    nids = 0;
    for (s = 0; s < 2; s++) {
        nn = s ? nb : na;
        for (i = 0; i < nn; i++) {
            ln = (s ? ob : oa) + i;
            h = lh[s][ln];
            for (id = heads[h & (buckets - 1)]; id != NONE; id = nxt[id]) {
                r = rep[id];
                if (lh[r >> 15][r & 0x7FFF] == h &&
                        lineeq(cmpline(r >> 15, r & 0x7FFF), cmpline(s, ln), LF))
                    break;
            }
            if (id == NONE) {
                id = nids++;
                rep[id] = ((unsigned) s << 15) | ln;
                nxt[id] = heads[h & (buckets - 1)];
                heads[h & (buckets - 1)] = id;
            }
            (s ? idb : ida)[i] = id;
        }
    }
    free(heads);
    free(rep);
    free(nxt);
    return TRUE;
}

/* ---- Myers's step: the point reached on diagonal k from the step before's, down from diagonal k+1 (xd: a line of
        the second side's) or right from k-1 (xr: one of the first's), whichever goes further in the n by m grid;
        -1 if neither can. *down says which ---- */
static int choose(int xd, int xr, int k, int n, int m, int *down)
{
    int a = (xd >= 0 && xd - k - 1 < m) ? xd : -1;
    int b = (xr >= 0 && xr < n) ? xr + 1 : -1;
    if (b > a) {
        *down = 0;
        return b;
    }
    *down = 1;
    return a;
}

/* step d's point on diagonal k, from the trace (-1 off its diagonals) */
#define TV(d, k) (((k) < -(d) || (k) > (d)) ? -1 : tr[(d) * ((d) + 1) / 2 + ((k) + (d)) / 2])

/* ---- the way back from (n, m) at step d: the moves, then the differences they make ---- */
static void backtrack(unsigned a0, int n, unsigned b0, int m, int d)
{
    int x = n, y = m, k, down, ne = 0, i, x0, y0, dels, ins;
    while (d > 0) {
        k = x - y;
        choose(TV(d - 1, k + 1), TV(d - 1, k - 1), k, n, m, &down);
        if (down) {
            x = TV(d - 1, k + 1);
            y = x - k - 1;
        }
        else {
            x = TV(d - 1, k - 1);
            y = x - k + 1;
        }
        ex[ne] = x;
        ey[ne] = y;
        ek[ne] = (unsigned char) down;
        ne++;
        d--;
    }
    /* the moves in order, those that follow each other one block */
    i = ne - 1;
    while (i >= 0) {
        x0 = ex[i];
        y0 = ey[i];
        dels = ins = 0;
        for (;;) {
            if (ek[i])
                ins++;
            else
                dels++;
            i--;
            if (i < 0 || ex[i] != x0 + dels || ey[i] != y0 + ins)
                break;
        }
        emit(a0 + x0, dels, b0 + y0, ins);
    }
}

/* ---- Myers's difference of the gap: TRUE if it is within MAXD lines, the differences emitted ---- */
static BOOL myers(unsigned a0, unsigned n, unsigned b0, unsigned m)
{
    int d, k, x, y, xd, xr, *v = vv + MAXD + 1, *t = tr;
    const unsigned *A = ida + a0, *B = idb + b0;
    v[-1] = -1;
    v[1] = 0;
    for (d = 0; d <= MAXD; d++, t += d) {
        /* (step d reads diagonals -d-1 to d+1: the two at its ends not yet written) */
        if (d > 0)
            v[d + 1] = v[-d - 1] = -1;
        for (k = -d; k <= d; k += 2) {
            /* choose(), here for its speed: down from k+1 or right from k-1, whichever goes further */
            xd = v[k + 1];
            if (xd >= 0 && xd - k - 1 >= (int) m)
                xd = -1;
            xr = v[k - 1];
            x = (xr >= 0 && xr < (int) n && xr + 1 > xd) ? xr + 1 : xd;
            if (x >= 0) {
                y = x - k;
                while (x < (int) n && y < (int) m && A[x] == B[y])
                    x++, y++;
                if (x == (int) n && y == (int) m) {
                    t[(k + d) / 2] = x;
                    backtrack(a0, (int) n, b0, (int) m, d);
                    return TRUE;
                }
            }
            v[k] = x;
            t[(k + d) / 2] = x;
        }
    }
    return FALSE;
}

/* ---- the gap's anchors: its lines that occur once on each side, the longest chain of them in order on both, and
        the gaps between them put on the stack. FALSE if there are none (or no room) ---- */
static BOOL anchors(unsigned a0, unsigned n, unsigned b0, unsigned m)
{
    unsigned i, id, np = 0, len = 0, lo2, hi, mid, p, t, ea, eb;
    for (i = 0; i < n; i++)
        cnt[ida[a0 + i]] = 0;
    for (i = 0; i < m; i++)
        cnt[idb[b0 + i]] = 0;
    for (i = 0; i < n; i++) {
        id = ida[a0 + i];
        if ((cnt[id] & 3) < 2)
            cnt[id]++;
    }
    for (i = 0; i < m; i++) {
        id = idb[b0 + i];
        if ((cnt[id] >> 2) < 2) {
            cnt[id] += 4;
            posb[id] = b0 + i;
        }
    }
    for (i = 0; i < n; i++) {
        id = ida[a0 + i];
        if (cnt[id] == 5) {
            pa[np] = a0 + i;
            pb[np] = posb[id];
            np++;
        }
    }
    if (np == 0)
        return FALSE;
    /* the longest chain in order on the second side: patience sorting */
    for (p = 0; p < np; p++) {
        lo2 = 0;
        hi = len;
        while (lo2 < hi) {
            mid = (lo2 + hi) / 2;
            if (pb[tails[mid]] < pb[p])
                lo2 = mid + 1;
            else
                hi = mid;
        }
        pv[p] = lo2 ? tails[lo2 - 1] : NONE;
        tails[lo2] = p;
        if (lo2 == len)
            len++;
    }
    if (sp + len + 1 > smax)
        return FALSE;
    p = tails[len - 1];
    for (t = len; t-- > 0; ) {
        tails[t] = p;
        p = pv[p];
    }
    /* the gaps, the last first, so the first is matched first */
    ea = a0 + n;
    eb = b0 + m;
    for (t = len; t-- > 0; ) {
        p = tails[t];
        push(pa[p] + 1, ea - pa[p] - 1, pb[p] + 1, eb - pb[p] - 1);
        ea = pa[p];
        eb = pb[p];
    }
    push(a0, ea - a0, b0, eb - b0);
    return TRUE;
}

/* ---- the gaps matched, until none waits ---- */
static void gaps(void)
{
    unsigned a0, n, b0, m;
    while (sp > 0) {
        sp--;
        a0 = sa[sp];
        n = sn[sp];
        b0 = sb[sp];
        m = sm[sp];
        while (n > 0 && m > 0 && ida[a0] == idb[b0])
            a0++, b0++, n--, m--;
        while (n > 0 && m > 0 && ida[a0 + n - 1] == idb[b0 + m - 1])
            n--, m--;
        /* (one side empty, or one line against one, unlike, is one block as it is: Myers would find the same) */
        if (n == 0 || m == 0 || (n == 1 && m == 1))
            emit(a0, n, b0, m);
        else if (!myers(a0, n, b0, m) && !anchors(a0, n, b0, m))
            emit(a0, n, b0, m);
    }
}

/* ---- by key: the region's lines whose key is once on each side paired, the longest chain of pairs in order on both
        kept (patience sorting, as anchors), and in order each gap before a pair matched by text, then the pair: alike,
        the same; else one line changed against one. FALSE if there was no room ---- */
static BOOL bykey(unsigned na, unsigned nb)
{
    unsigned total = na + nb, buckets = 16, *key, *heads, *kid, *nxt, *at, i, k, id, nk = 0, np = 0, len = 0, lo2, hi,
             mid, p, t, ea, eb, skip;
    unsigned char *kc;
    BOOL ok = FALSE;
    while (buckets < total && buckets < 8192)
        buckets <<= 1;
    key = malloc((total + 1) * sizeof(unsigned));   /* each key's value, by its number here */
    heads = malloc(buckets * sizeof(unsigned));
    kid = malloc((total + 1) * sizeof(unsigned));   /* each line's key's number, NONE without one */
    nxt = malloc((total + 1) * sizeof(unsigned));
    at = malloc((total + 1) * sizeof(unsigned));    /* where on the second side */
    kc = malloc(total + 1);                         /* the count on each side, as anchors' cnt */
    if (key == NULL || heads == NULL || kid == NULL || nxt == NULL || at == NULL || kc == NULL)
        goto done;
    memset(heads, 0xFF, buckets * sizeof(unsigned));
    for (i = 0; i < total; i++) {
        k = keyfn(i < na ? TLINE(0, oa + i) : TLINE(1, ob + i - na), &skip);
        kid[i] = NONE;
        if (k == CK_NONE)
            continue;
        for (id = heads[k & (buckets - 1)]; id != NONE && key[id] != k; id = nxt[id])
            ;
        if (id == NONE) {
            id = nk++;
            key[id] = k;
            kc[id] = 0;
            nxt[id] = heads[k & (buckets - 1)];
            heads[k & (buckets - 1)] = id;
        }
        kid[i] = id;
        if (i < na) {
            if ((kc[id] & 3) < 2)
                kc[id]++;
        }
        else if ((kc[id] >> 2) < 2) {
            kc[id] += 4;
            at[id] = i - na;
        }
    }
    for (i = 0; i < na; i++)
        if ((id = kid[i]) != NONE && kc[id] == 5) {
            pa[np] = i;
            pb[np] = at[id];
            np++;
        }
    for (p = 0; p < np; p++) {
        lo2 = 0;
        hi = len;
        while (lo2 < hi) {
            mid = (lo2 + hi) / 2;
            if (pb[tails[mid]] < pb[p])
                lo2 = mid + 1;
            else
                hi = mid;
        }
        pv[p] = lo2 ? tails[lo2 - 1] : NONE;
        tails[lo2] = p;
        if (lo2 == len)
            len++;
    }
    if (len > 0) {
        p = tails[len - 1];
        for (t = len; t-- > 0; ) {
            tails[t] = p;
            p = pv[p];
        }
    }
    ea = eb = 0;
    for (t = 0; t < len; t++) {
        p = tails[t];
        sp = 0;
        push(ea, pa[p] - ea, eb, pb[p] - eb);
        gaps();
        if (ida[pa[p]] != idb[pb[p]])
            emit(pa[p], 1, pb[p], 1);
        ea = pa[p] + 1;
        eb = pb[p] + 1;
    }
    sp = 0;
    push(ea, na - ea, eb, nb - eb);
    gaps();
    ok = TRUE;
done:
    free(key);
    free(heads);
    free(kid);
    free(nxt);
    free(at);
    free(kc);
    return ok;
}

#define FREE(p) (free(p), (p) = NULL)

/* ---- the lines a0.. (na of them) of the first side and b0.. (nb) of the second matched: their differences in out
        (nout of them). FALSE if the heap had no room ---- */
static BOOL region(unsigned a0, unsigned na, unsigned b0, unsigned nb)
{
    unsigned mn = (na < nb ? na : nb) + 1, total = na + nb + 1;
    BOOL ok = FALSE;
    oa = a0;
    ob = b0;
    nout = 0;
    out = malloc(mn * sizeof(HUNK));
    ida = malloc((na + 1) * sizeof(unsigned));
    idb = malloc((nb + 1) * sizeof(unsigned));
    if (out == NULL || ida == NULL || idb == NULL || !number(na, nb))
        goto done;
    vv = malloc((2 * MAXD + 3) * sizeof(int));
    tr = malloc((MAXD + 1) * (MAXD + 2) / 2 * sizeof(int));
    cnt = malloc(nids + 1);
    posb = malloc((nids + 1) * sizeof(unsigned));
    pa = malloc(mn * sizeof(unsigned));
    pb = malloc(mn * sizeof(unsigned));
    pv = malloc(mn * sizeof(unsigned));
    tails = malloc(mn * sizeof(unsigned));
    sa = malloc(total * sizeof(unsigned));
    sn = malloc(total * sizeof(unsigned));
    sb = malloc(total * sizeof(unsigned));
    sm = malloc(total * sizeof(unsigned));
    if (vv == NULL || tr == NULL || cnt == NULL || posb == NULL || pa == NULL || pb == NULL || pv == NULL ||
            tails == NULL || sa == NULL || sn == NULL || sb == NULL || sm == NULL)
        goto done;
    smax = total;
    sp = 0;
    if ((cmpflags & CF_KEY) && keyfn != NULL) {
        if (!bykey(na, nb))
            goto done;
    }
    else
        push(0, na, 0, nb);
    gaps();
    ok = TRUE;
done:
    FREE(ida);
    FREE(idb);
    FREE(vv);
    FREE(tr);
    FREE(cnt);
    FREE(posb);
    FREE(pa);
    FREE(pb);
    FREE(pv);
    FREE(tails);
    FREE(sa);
    FREE(sn);
    FREE(sb);
    FREE(sm);
    if (!ok)
        FREE(out);
    return ok;
}

/* ---- the two texts matched whole ---- */
static BOOL matchall(void)
{
    toomany = FALSE;
    if (!hashall(0) || !hashall(1) || !region(0, nl[0], 0, nl[1]))
        return FALSE;
    free(hk);
    hk = out;
    nh = hcap = nout;
    out = NULL;
    return TRUE;
}

/* ---- the line pos is in (by the line table, valid before pos) ---- */
static unsigned lineof(WINDOW wnd, unsigned pos)
{
    unsigned lo2 = 0, hi = wnd->wlines > 0 ? wnd->wlines : 0, mid;
    if (hi == 0 || wnd->TextPointers == NULL)
        return 0;
#ifndef COMPARE_HOST
    if (wnd->SoftWrap)
        return RowLineOf(wnd, SoftRowOf(wnd, pos));    /* (oodos#11) */
#endif
    while (lo2 < hi) {
        mid = (lo2 + hi) / 2;
        if (wnd->TextPointers[mid] <= pos)
            lo2 = mid + 1;
        else
            hi = mid;
    }
    return lo2 ? lo2 - 1 : 0;
}

/* ---- (undo.c) the text of wnd is about to change at pos: out bytes out, in bytes in ---- */
void CompareTouched(WINDOW wnd, unsigned pos, unsigned outb, unsigned inb)
{
    int s = side(wnd);
    unsigned ln, t;
    if (s < 0)
        return;
    if (dirty[s] != CH_ALL) {
        if (pos > tl[s] || outb > tl[s] - pos)
            dirty[s] = CH_ALL;
        else {
            t = tl[s] - pos - outb;
            ln = lineof(wnd, pos);
            if (!dirty[s]) {
                dirty[s] = CH_SOME;
                lo[s] = ln;
                tailb[s] = t;
            }
            else {
                if (ln < lo[s])
                    lo[s] = ln;
                if (t < tailb[s])
                    tailb[s] = t;
            }
        }
    }
    tl[s] = tl[s] - outb + inb;
}

/* ---- (undo.c) a whole new text, or none ---- */
void CompareCleared(WINDOW wnd)
{
    int s = side(wnd);
    if (s >= 0)
        dirty[s] = CH_ALL;
}

/* ---- side s matched again where its text changed: 1 if the differences changed, 0 if not, -1 if it can't be ---- */
static int rematch(int s)
{
    WINDOW w = cw[s];
    unsigned oldn = nl[s], newn = NLINES(w), a, k, x1, i0, i1, ra0, ra1, rb0, rb1, es, eo, i,
             cnt2, lo2, hi, mid;
    int o = 1 - s, changed;
    HUNK *h;
    if (!hashroom(s, newn))
        return -1;
    if (dirty[s] == CH_ALL || textlen(w) != tl[s]) {
        a = 0;
        k = 0;
    }
    else {
        a = lo[s] > 0 ? lo[s] - 1 : 0;
        if (a > oldn)
            a = oldn;
        if (a > newn)
            a = newn;
        /* the unchanged tail's lines: those whose first byte and the LF before it are both in it */
        es = tl[s] - tailb[s] + 1;
        lo2 = 0;
        hi = newn;
        while (lo2 < hi) {
            mid = (lo2 + hi) / 2;
            if (LINEPOS(w, mid) < es)
                lo2 = mid + 1;
            else
                hi = mid;
        }
        k = newn - lo2;
        if (k > newn - a)
            k = newn - a;
        if (k > oldn - a)
            k = oldn - a;
    }
    /* the hashes: old [a, oldn-k) out, new [a, newn-k) in */
    memmove(lh[s] + newn - k, lh[s] + oldn - k, k * sizeof(unsigned));
    for (i = a; i < newn - k; i++)
        lh[s][i] = linehash(cmpline(s, i), LF);
    nl[s] = newn;
    tl[s] = textlen(w);
    dirty[s] = 0;
    x1 = oldn - k;
    /* the differences that touch the change, and the other side's lines there */
    lo2 = 0;
    hi = nh;
    while (lo2 < hi) {
        mid = (lo2 + hi) / 2;
        if (hk[mid].at[s] + hk[mid].n[s] < a)
            lo2 = mid + 1;
        else
            hi = mid;
    }
    i0 = i1 = lo2;
    ra0 = a;
    ra1 = x1;
    while (i1 < nh && hk[i1].at[s] <= ra1) {
        if (hk[i1].at[s] < ra0)
            ra0 = hk[i1].at[s];
        if (hk[i1].at[s] + hk[i1].n[s] > ra1)
            ra1 = hk[i1].at[s] + hk[i1].n[s];
        i1++;
    }
    es = eo = 0;
    if (i0 > 0) {
        es = hk[i0 - 1].at[s] + hk[i0 - 1].n[s];
        eo = hk[i0 - 1].at[o] + hk[i0 - 1].n[o];
    }
    rb0 = eo + (ra0 - es);
    if (i1 > i0) {
        es = hk[i1 - 1].at[s] + hk[i1 - 1].n[s];
        eo = hk[i1 - 1].at[o] + hk[i1 - 1].n[o];
    }
    rb1 = eo + (ra1 - es);
    ra1 = ra1 + newn - oldn;
    if (!(s == 0 ? region(ra0, ra1 - ra0, rb0, rb1 - rb0) : region(rb0, rb1 - rb0, ra0, ra1 - ra0)))
        return -1;
    /* the new ones in place of the old */
    changed = newn != oldn || nout != i1 - i0 || (nout && memcmp(out, hk + i0, nout * sizeof(HUNK)) != 0);
    cnt2 = nh - (i1 - i0) + nout;
    if (cnt2 > hcap) {
        h = realloc(hk, cnt2 * sizeof(HUNK));
        if (h == NULL) {
            FREE(out);
            return -1;
        }
        hk = h;
        hcap = cnt2;
    }
    memmove(hk + i0 + nout, hk + i1, (nh - i1) * sizeof(HUNK));
    if (nout)
        memmove(hk + i0, out, nout * sizeof(HUNK));
    for (i = i0 + nout; i < cnt2; i++)
        hk[i].at[s] = hk[i].at[s] + newn - oldn;
    nh = cnt2;
    FREE(out);
    return changed;
}

/* ---- the changed sides matched again: 1 if the differences changed, 0 if not, -1 if they can't be ---- */
static int resync(void)
{
    int s, r, changed = 0;
    for (s = 0; s < 2; s++)
        if (dirty[s]) {
            if ((r = rematch(s)) < 0)
                return -1;
            changed |= r;
        }
    return changed;
}

/* ---- the compare's memory given back ---- */
static void release(void)
{
    int s;
    CompareOn = FALSE;
    for (s = 0; s < 2; s++) {
        FREE(lh[s]);
        lcap[s] = nl[s] = 0;
        dirty[s] = 0;
        cw[s] = NULL;
    }
    FREE(hk);
    nh = hcap = 0;
}

#ifdef COMPARE_HOST

/* ---- the host's test: the matching without the windows ---- */
BOOL CompareStart(WINDOW a, WINDOW b, unsigned flags)
{
    release();
    cw[0] = a;
    cw[1] = b;
    cmpflags = flags;
    CompareOn = TRUE;
    if (!matchall()) {
        release();
        return FALSE;
    }
    return TRUE;
}
void CompareStop(void) { release(); }
int CompareSync(void) { return resync(); }
unsigned CompareCount(void) { return nh; }
void CompareDiff(unsigned i, unsigned *a, unsigned *na, unsigned *b, unsigned *nb)
{
    *a = hk[i].at[0];
    *na = hk[i].n[0];
    *b = hk[i].at[1];
    *nb = hk[i].n[1];
}

#else

/* ---------------------------------- the window ---------------------------------- */

static BOOL working;        /* CompareAfter, or the match, at work: not again */
static unsigned padded;     /* (oodos#11) SoftRows when the two were last padded */
static int seen[2][3];      /* each window's top line, left column and cursor line, as last seen */
static int shown = -1;      /* the difference whose marks are reversed */
static int jumped = -1;     /* Next or Previous difference's, */
static int jl[2];           /* and the line each side's cursor went to */
static BOOL pickfile;       /* the dialog's File... */
static int chosen;          /* its list's choice */
static WINDOW first;        /* the window Compare was chosen from */
static char label[40];      /* "Compare NAME with:" */
BOOL CompareOwnStatus;      /* the program shows the count itself (CompareWhere): CompareStatus leaves the text */
static BOOL keyset;         /* the key's box set on, its first time */
static char st[100];        /* the status bar's text, with the count, */
static char right[20];      /* (oodos#11) and the program's part after a tab */
static unsigned stlen;      /* its own part's length */

DIALOGBOX( CompareDB )
    DB_TITLE(        "Compare",            -1,-1,15,44)
    CONTROL(TEXT,    NULL,                  2, 1, 1,38, ID_COMPARELIST)
    CONTROL(LISTBOX, NULL,                  2, 2, 8,28, ID_COMPARELIST)
    CONTROL(BUTTON,  " ~File...",          32, 2, 1, 8, ID_COMPAREFILE)
    CONTROL(BUTTON,  "   ~OK   ",          32, 5, 1, 8, ID_OK)
    CONTROL(BUTTON,  " ~Cancel ",          32, 7, 1, 8, ID_CANCEL)
    CONTROL(BUTTON,  "  ~Help  ",          32, 9, 1, 8, ID_HELP)
    CONTROL(TEXT,    "Ignore ~blanks:",     2,11, 1,15, ID_IGNOREBLANKS)
    CONTROL(CHECKBOX, NULL,                18,11, 1, 3, ID_IGNOREBLANKS)
    CONTROL(TEXT,    "Ignore c~ase:",       2,12, 1,13, ID_IGNORECASE)
    CONTROL(CHECKBOX, NULL,                18,12, 1, 3, ID_IGNORECASE)
    /* (KEYCTL) the program's key's box, only with a key (CompareKeyed): its label and place set by dialog() */
    CONTROL(TEXT,    NULL,                  2,13, 1,22, ID_COMPAREKEY)
    CONTROL(CHECKBOX, NULL,                25,13, 1, 3, ID_COMPAREKEY)
ENDDB
#define KEYCTL 10           /* the key's label's control; its box the next */

/* ---- a document window: the application window's child, but its menu bar, its status bar and a dialog, shown ---- */
static BOOL isDoc(WINDOW wnd)
{
    return wnd != NULL && GetParent(wnd) == ApplicationWindow && !isHidden(wnd) && GetClass(wnd) != MENUBAR &&
           GetClass(wnd) != STATUSBAR && GetClass(wnd) != DIALOG && wnd->condition != ISCLOSING;
}

/* ---- the document window with the focus, or NULL ---- */
static WINDOW docfocus(void)
{
    WINDOW wnd = inFocus;
    while (wnd != NULL && GetParent(wnd) != ApplicationWindow)
        wnd = GetParent(wnd);
    return isDoc(wnd) ? wnd : NULL;
}

/* ---- the difference line is in, or, if it has none of this side's lines, the one at line: its index, or -1 ---- */
static int finddiff(int s, int line)
{
    unsigned lo2 = 0, hi = nh, mid;
    HUNK *h;
    if (line < 0)
        return -1;
    while (lo2 < hi) {
        mid = (lo2 + hi) / 2;
        if (hk[mid].at[s] <= (unsigned) line)
            lo2 = mid + 1;
        else
            hi = mid;
    }
    if (lo2 == 0)
        return -1;
    h = hk + lo2 - 1;
    if ((unsigned) line < h->at[s] + h->n[s] || (h->n[s] == 0 && h->at[s] == (unsigned) line))
        return (int) lo2 - 1;
    return -1;
}

/* ---- the difference side s's cursor is at: in it, or on the line Next or Previous put it ---- */
static int atdiff(int s)
{
    int L = ROWLINE(cw[s], cw[s]->CurrLine), d = finddiff(s, L);
    if (d < 0 && jumped >= 0 && (unsigned) jumped < nh && L == jl[s])
        d = jumped;
    return d;
}

/* ---- side s's line L, on the other side: the same distance into a difference (its last line if shorter, the line
        after it if it has none there), or the line alike ---- */
static int mapline(int s, int L)
{
    int o = 1 - s, d;
    unsigned lo2 = 0, hi = nh, mid;
    HUNK *h;
    if (L < 0)
        L = 0;
    while (lo2 < hi) {
        mid = (lo2 + hi) / 2;
        if (hk[mid].at[s] <= (unsigned) L)
            lo2 = mid + 1;
        else
            hi = mid;
    }
    if (lo2 == 0)
        return L;
    h = hk + lo2 - 1;
    if ((unsigned) L < h->at[s] + h->n[s]) {
        d = L - (int) h->at[s];
        if (h->n[o] == 0)
            return (int) h->at[o];
        return (int) h->at[o] + (d < (int) h->n[o] ? d : (int) h->n[o] - 1);
    }
    return (int) (h->at[o] + h->n[o]) + (L - (int) (h->at[s] + h->n[s]));
}

/* ---- (textbox.c) line's colour, in a compared window: SetStandardColor's changed if it differs ---- */
void CompareLineColor(WINDOW wnd, int line)
{
    int s = side(wnd), d;
    if (s < 0 || wnd->condition == ISMINIMIZED)
        return;
    if (wnd->SoftWrap) {
        /* (oodos#11) a row: its line's colour, none on a padding row */
        if (line < 0 || line >= wnd->wlines || isPadRow(wnd, line))
            return;
        line = (int) RowLineOf(wnd, line);
    }
    d = finddiff(s, line);
    if (d < 0 || (unsigned) line >= hk[d].at[s] + hk[d].n[s])
        return;
    if (cfg.mono == 1)
        foreground = WHITE;                  /* monochrome: bright text */
    else if (cfg.mono == 2)
        background = WHITE;                  /* reverse: a bright ground */
    else
        background = hk[d].n[1 - s] ? CYAN : GREEN;
}

/* ---- (window.c) the left frame's character c at row y of a compared window: a difference's mark there ---- */
void CompareFrame(WINDOW wnd, int c, int y)
{
    int s = side(wnd), d, f, b, line;
    BOOL rev = FALSE, first = TRUE;
    if (s >= 0 && wnd->condition != ISMINIMIZED) {
        line = wnd->wtop + y - TopBorderAdj(wnd);
        if (wnd->SoftWrap) {
            /* (oodos#11) a row: its line's mark, ^ on its first row only, none on a padding row */
            if (line >= wnd->wlines)
                line = SoftLines(wnd) + line - wnd->wlines;
            else if (line < 0 || isPadRow(wnd, line))
                line = -1;
            else {
                first = line == 0 || RowLineOf(wnd, line - 1) != RowLineOf(wnd, line);
                line = (int) RowLineOf(wnd, line);
            }
        }
        d = finddiff(s, line);
        if (d >= 0 && hk[d].n[s] == 0 && !first)
            d = -1;
        if (d >= 0) {
            c = hk[d].n[s] == 0 ? '^' : hk[d].n[1 - s] == 0 ? '+' : '*';
            rev = d == shown;
        }
    }
    if (rev) {
        f = foreground;
        b = background;
        foreground = b;
        background = f;
        wputch(wnd, c, 0, y);
        foreground = f;
        background = b;
    }
    else
        wputch(wnd, c, 0, y);
}

/* ---- a compared window's left frame drawn again: its marks ---- */
static void marks(WINDOW wnd)
{
    int y;
    if (!isVisible(wnd) || wnd->condition == ISMINIMIZED || !TestAttribute(wnd, HASBORDER))
        return;
    foreground = FrameForeground(wnd);
    background = FrameBackground(wnd);
    for (y = 1; y < WindowHeight(wnd) - 1; y++)
        CompareFrame(wnd, wnd == inFocus ? FOCUS_SIDE : SIDE, y);
}

/* ---- a compared window drawn again, its text and its marks ---- */
static void repaint(WINDOW wnd)
{
    if (!isVisible(wnd) || wnd->condition == ISMINIMIZED)
        return;
    SendMessage(wnd, PAINT, 0, 0);
    marks(wnd);
}

/* ---- the status bar's line again, by the window with the focus (EDIT's own text, then the count) ---- */
static void restatus(void)
{
    WINDOW wnd = docfocus();
    if (wnd != NULL)
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
}

/* ---- each window's place, as last seen ---- */
static void see(int s)
{
    seen[s][0] = cw[s]->wtop;
    seen[s][1] = cw[s]->wleft;
    seen[s][2] = cw[s]->CurrLine;
}

/* ---- the other window scrolled to follow side s's: the line matching s's cursor line (or its top line, if the
        cursor is out of sight) on the same row, from the same column; its cursor on the matching line ---- */
/* ---- (oodos#11) the row of w that matches row r of the other window: the same row into the matching line (its
        last row if it has fewer), by mapline; a line's row with soft wrap off ---- */
static int matchrow(int s, int r)
{
    WINDOW w = cw[s], f = cw[1 - s];
    int L = ROWLINE(w, r), M, sub, fr, maxrow = f->wlines > 0 ? f->wlines - 1 : 0;
    sub = w->SoftWrap ? r - LINEROW(w, L) : 0;
    M = mapline(s, L);
    if (!f->SoftWrap)
        return M > maxrow ? maxrow : M;
    fr = LINEROW(f, M);
    if (fr > maxrow)
        return maxrow;
    while (sub > 0 && fr < maxrow && RowLineOf(f, fr + 1) == (unsigned) M) {
        fr++;
        sub--;
    }
    return fr;
}

static void follow(int s)
{
    WINDOW w = cw[s], f = cw[1 - s];
    int row = w->CurrLine - w->wtop, L, M, top, maxtop, len;
    char *p;
    if (row < 0 || row >= ClientHeight(w)) {
        L = w->wtop;
        row = 0;
    }
    else
        L = w->CurrLine;
    top = matchrow(s, L) - row;
    maxtop = f->wlines > 0 ? f->wlines - 1 : 0;
    if (top > maxtop)
        top = maxtop;
    if (top < 0)
        top = 0;
    /* its cursor on the line matching s's cursor's */
    M = matchrow(s, w->CurrLine);
    if (M > maxtop)
        M = maxtop;
    f->CurrLine = M;
    len = 0;
    if (f->SoftWrap)
        len = SoftRowEnd(f, M);
    else if (f->wlines > 0) {
        p = TLINE(1 - s, M);
        while (p[len] && p[len] != '\n')
            len++;
    }
    f->CurrCol = w->CurrCol < len ? w->CurrCol : len;
    if (top != f->wtop || w->wleft != f->wleft) {
        f->wtop = top;
        f->wleft = w->wleft;
        f->WndRow = f->CurrLine - f->wtop;
        repaint(f);
    }
    else
        f->WndRow = f->CurrLine - f->wtop;
    see(1 - s);
}

/* ---- the compare ended: the colours and marks gone (from the windows that stay) ---- */
static void finish(WINDOW gone)
{
    WINDOW a = cw[0], b = cw[1];
    /* (oodos#11) their padding rows out */
    if (a != gone && a != NULL)
        SoftPad(a, NULL);
    if (b != gone && b != NULL)
        SoftPad(b, NULL);
    release();
    jumped = shown = -1;
    if (a != gone && a != NULL)
        repaint(a);
    if (b != gone && b != NULL)
        repaint(b);
    restatus();
}

/* ---- (normal.c) a window closing: if it is one of the two, the compare ends ---- */
void CompareGone(WINDOW wnd)
{
    if (side(wnd) >= 0)
        finish(wnd);
}

/* ---- a number in the status bar's text ---- */
static char *putnum(char *p, unsigned n)
{
    char d[6];
    int i = 0;
    do {
        d[i++] = (char) ('0' + n % 10);
        n /= 10;
    } while (n);
    while (i)
        *p++ = d[--i];
    return p;
}

/* ---- (applicat.c) the status bar's text, with the count after it while a compared window has the focus ---- */
PARAM CompareStatus(PARAM p1)
{
    char *p, *tab;
    int s, d;
    unsigned len;
    if (!CompareOn || CompareOwnStatus || working || p1 == 0 || *(char *) p1 == '\0' || (s = side(docfocus())) < 0)
        return p1;
    /* (oodos#11) the program's text after a tab (statbar.c's right-hand part) is kept for after the count */
    tab = strchr((char *) p1, '\t');
    len = tab != NULL ? (unsigned) (tab - (char *) p1) : strlen((char *) p1);
    if (len > 50)
        len = 50;
    if ((char *) p1 != st) {
        memmove(st, (char *) p1, len);
        right[0] = '\0';
        if (tab != NULL && strlen(tab) < sizeof right)
            strcpy(right, tab);
    }
    else
        len = stlen;
    stlen = len;
    p = st + len;
    *p++ = ' ';
    *p++ = ' ';
    d = atdiff(s);
    if (nh == 0) {
        strcpy(p, "No differences");
        p += 14;
    }
    else if (d >= 0) {
        strcpy(p, "Difference ");
        p = putnum(p + 11, (unsigned) d + 1);
        strcpy(p, " of ");
        p = putnum(p + 4, nh);
    }
    else {
        p = putnum(p, nh);
        strcpy(p, nh == 1 ? " difference" : " differences");
        p += nh == 1 ? 11 : 12;
    }
    strcpy(p, right);
    return (PARAM) st;
}

/* ---- (the program) the difference wnd's cursor is at, or -1 if none; -2 if wnd isn't one of a compare's two. The
        differences in *count ---- */
int CompareWhere(WINDOW wnd, unsigned *count)
{
    int s = side(wnd);
    *count = CompareOn ? nh : 0;
    return s < 0 ? -2 : atdiff(s);
}

/* ---- (oodos#11) the real rows line i of side s takes ---- */
static unsigned rowsof(int s, unsigned i)
{
    WINDOW w = cw[s];
    int r = SoftLineRow(w, (int) i);
    unsigned n = 0;
    while (r < w->wlines && RowLineOf(w, r) == i && !isPadRow(w, r)) {
        n++;
        r++;
    }
    return n;
}

/* ---- (oodos#11) the padding rows a window has after each line are pads's ---- */
static BOOL samepads(WINDOW w, unsigned char *pads, unsigned n)
{
    int r = 0;
    unsigned L, c;
    for (L = 0; L < n; L++) {
        while (r < w->wlines && RowLineOf(w, r) == L && !isPadRow(w, r))
            r++;
        for (c = 0; r < w->wlines && isPadRow(w, r); r++)
            c++;
        if (c != pads[L])
            return FALSE;
    }
    return TRUE;
}

/* ---- (oodos#11) the window has padding rows ---- */
static BOOL haspads(WINDOW w)
{
    int r;
    for (r = 0; r < w->wlines; r++)
        if (isPadRow(w, r))
            return TRUE;
    return FALSE;
}

/* ---- (oodos#11) a pair of lines, i on the left and j on the right, made level: padding after the shorter ---- */
static void level(unsigned char **p, unsigned i, unsigned j)
{
    unsigned a = rowsof(0, i), b = rowsof(1, j);
    if (a < b)
        p[0][i] = (unsigned char) (b - a > 255 ? 255 : b - a);
    else if (b < a)
        p[1][j] = (unsigned char) (a - b > 255 ? 255 : a - b);
}

/* ---- (oodos#11) with soft wrap on in both, each pair of lines (alike, or a changed line and its partner) kept level
        by padding rows after the one with fewer rows: TRUE if either window's rows changed ---- */
static BOOL padrows(void)
{
    unsigned char *p[2];
    unsigned n[2], i = 0, j = 0, h = 0, k, t;
    int s;
    BOOL changed = FALSE;
    padded = SoftRows;
    if (!cw[0]->SoftWrap || !cw[1]->SoftWrap) {
        for (s = 0; s < 2; s++)
            if (cw[s]->SoftWrap && haspads(cw[s])) {
                SoftPad(cw[s], NULL);
                changed = TRUE;
            }
        padded = SoftRows;
        return changed;
    }
    for (s = 0; s < 2; s++) {
        n[s] = NLINES(cw[s]);
        p[s] = calloc(n[s] + 1, 1);
    }
    if (p[0] == NULL || p[1] == NULL) {
        FREE(p[0]);
        FREE(p[1]);
        return FALSE;
    }
    while (i < n[0] && j < n[1]) {
        if (h < nh && hk[h].at[0] <= i && hk[h].at[1] <= j) {
            k = hk[h].n[0] < hk[h].n[1] ? hk[h].n[0] : hk[h].n[1];
            for (t = 0; t < k && i + t < n[0] && j + t < n[1]; t++)
                level(p, i + t, j + t);
            i = hk[h].at[0] + hk[h].n[0];
            j = hk[h].at[1] + hk[h].n[1];
            h++;
        }
        else {
            level(p, i, j);
            i++;
            j++;
        }
    }
    for (s = 0; s < 2; s++) {
        if (!samepads(cw[s], p[s], n[s])) {
            SoftPad(cw[s], p[s]);
            changed = TRUE;
        }
        free(p[s]);
    }
    padded = SoftRows;
    return changed;
}

/* ---- (message.c) after each event: the texts matched again where they changed, the other window following the
        one with the focus, the current difference's marks reversed, the count said ---- */
void CompareAfter(void)
{
    int s, r, d;
    WINDOW w;
    if (!CompareOn || working)
        return;
    working = TRUE;
    r = resync();
    if (r < 0) {
        working = FALSE;
        finish(NULL);
        ErrorMessage(toomany ? "Too many lines to compare:\nat most 8,000 in each." : "Not enough memory to compare.");
        return;
    }
    if (r)
        jumped = -1;
    /* (oodos#11) with soft wrap, the two padded to keep their lines level, again when their rows changed */
    if ((r || SoftRows != padded) && padrows())
        r = 1;
    if (r) {
        repaint(cw[0]);
        repaint(cw[1]);
    }
    w = docfocus();
    s = side(w);
    if (s >= 0) {
        if (r || w->wtop != seen[s][0] || w->wleft != seen[s][1] || w->CurrLine != seen[s][2]) {
            if (w->wtop != seen[s][0] && !r)
                marks(w);
            follow(s);
            see(s);
        }
        d = atdiff(s);
        if (d != shown || r) {
            shown = d;
            marks(cw[0]);
            marks(cw[1]);
            working = FALSE;
            restatus();
        }
    }
    working = FALSE;
}

/* ---- Next difference (next) or Previous difference: the cursor to its first line, a few rows below the top ---- */
static void step(BOOL next)
{
    WINDOW w = docfocus();
    int s = side(w), o, at, d, L, target, top, maxtop;
    unsigned lo2, hi, mid;
    if (s < 0) {
        s = 0;
        w = cw[0];
    }
    o = 1 - s;
    L = ROWLINE(w, w->CurrLine);
    at = atdiff(s);
    /* the first difference starting after L (next), or the count starting before it */
    lo2 = 0;
    hi = nh;
    while (lo2 < hi) {
        mid = (lo2 + hi) / 2;
        if ((next && hk[mid].at[s] <= (unsigned) L) || (!next && (int) hk[mid].at[s] < L))
            lo2 = mid + 1;
        else
            hi = mid;
    }
    if (next)
        d = at >= 0 ? at + 1 : (int) lo2;
    else
        d = at >= 0 ? at - 1 : (int) lo2 - 1;
    if (d < 0 || (unsigned) d >= nh) {
        beep();
        return;
    }
    target = (int) hk[d].at[s];
    if (target >= (int) NLINES(w))
        target = NLINES(w) > 0 ? (int) NLINES(w) - 1 : 0;
    jumped = d;
    jl[s] = target;
    jl[o] = hk[d].at[o] < NLINES(cw[o]) ? (int) hk[d].at[o] : (NLINES(cw[o]) > 0 ? (int) NLINES(cw[o]) - 1 : 0);
    target = LINEROW(w, target);    /* (oodos#11) its first row */
    if (target >= w->wlines)
        target = w->wlines > 0 ? w->wlines - 1 : 0;
    maxtop = w->wlines - ClientHeight(w);
    if (maxtop < 0)
        maxtop = 0;
    top = target > 3 ? target - 3 : 0;
    if (top > maxtop)
        top = maxtop;
    if (top > target)
        top = target;
    w->wtop = top;
    w->CurrLine = target;
    w->CurrCol = 0;
    w->WndRow = target - top;
    if (w->wleft != 0)
        w->wleft = 0;
    if (inFocus != w)
        SendMessage(w, SETFOCUS, TRUE, 0);
    SendMessage(w, PAINT, 0, 0);
    marks(w);
    SendMessage(w, KEYBOARD_CURSOR, w->CurrCol - w->wleft, w->WndRow);
}

/* ---- wnd's line i's first byte in its text: the text's end past its last line ---- */
static unsigned lineat(WINDOW wnd, unsigned i)
{
    return i < NLINES(wnd) ? LINEPOS(wnd, i) : textlen(wnd);
}

/* ---- Copy to the right (right) or to the left: the current difference's lines on one side put in place of the
        other's, through the edit box's own way of changing a text, so it is one step of Undo in the window that takes
        them (the event's only change there). Right is the window further right, or lower when the two are level
        (stacked). With no lines on the copying side the other's are deleted; with none on the other, they are put in
        at the place its ^ marks. The window that takes them read-only, or too full: a beep ---- */
static void copyacross(BOOL right)
{
    WINDOW f, r;
    int s = side(docfocus()), d, from;
    unsigned a, n, p, q, tlen, lead = 0, trail = 0, len, at, rest;
    unsigned char *t;
    HUNK h;
    if (s < 0 || (d = atdiff(s)) < 0) {
        beep();
        return;
    }
    h = hk[d];
    /* which is left (or above) */
    f = cw[0];
    r = cw[1];
    from = GetLeft(r) < GetLeft(f) || (GetLeft(r) == GetLeft(f) && GetTop(r) < GetTop(f));
    if (from != !right) {
        f = cw[1];
        r = cw[0];
        from = 1;
    }
    else
        from = 0;
    if (TestAttribute(r, READONLY)) {
        beep();
        return;
    }
    a = lineat(f, h.at[from]);
    n = lineat(f, h.at[from] + h.n[from]) - a;
    at = h.at[1 - from];
    p = lineat(r, at);
    q = lineat(r, at + h.n[1 - from]);
    tlen = (unsigned) strlen((char *) r->text);
    if (q > tlen)
        q = tlen;
    if (p > q)
        p = q;
    if (n > 0) {
        /* lines put in after a last line without its LF: one first; the copying side's last line without one, put
           in before more lines: one after */
        if (p == tlen && p > 0 && r->text[p - 1] != '\n')
            lead = 1;
        else if (q < tlen && f->text[a + n - 1] != '\n')
            trail = 1;
    }
    len = lead + n + trail;
    rest = tlen - (q - p);
    if ((unsigned long) rest + len > (unsigned long) r->MaxTextLength) {
        beep();
        return;
    }
    UndoChange(r, p, q - p, len, UK_OTHER);
    if (rest + len + 1 > r->textlen) {
        r->text = DFrealloc(r->text, rest + len + 3);
        r->textlen = rest + len + 1;
    }
    t = r->text + p;
    memmove(t + len, r->text + q, tlen - q + 1);
    if (lead)
        *t++ = '\n';
    memmove(t, f->text + a, n);
    if (trail)
        t[n] = '\n';
    ClearTextBlock(r);
    BuildTextPointers(r);
    r->TextChanged = TRUE;
    /* its cursor on the lines put in (or where they were); the window that leads places the other's after */
    if (at >= NLINES(r))
        at = NLINES(r) > 0 ? NLINES(r) - 1 : 0;
    at = (unsigned) LINEROW(r, (int) at);  /* (oodos#11) its first row */
    if ((int) at >= r->wlines)
        at = r->wlines > 0 ? r->wlines - 1 : 0;
    r->CurrLine = at;
    r->CurrCol = 0;
    if (r->wtop > (int) at || (int) at >= r->wtop + ClientHeight(r))
        r->wtop = at > 3 ? at - 3 : 0;
    r->WndRow = at - r->wtop;
    if (r == inFocus)
        SendMessage(r, KEYBOARD_CURSOR, 0 - r->wleft, r->WndRow);
}

/* ---- the Compare dialog's window ---- */
static int CompareProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    WINDOW lb, w, pre;
    int n = 0, sel = 0, i;
    switch (msg) {
        case INITIATE_DIALOG:
            lb = ControlWindow(&CompareDB, ID_COMPARELIST);
            if (lb == NULL)
                return FALSE;
            /* the other document windows, the one being compared with chosen first; else the next after this */
            pre = CompareOn && side(first) >= 0 ? cw[1 - side(first)] : NULL;
            i = 0;
            for (w = FirstWindow(ApplicationWindow); w != NULL; w = NextWindow(w))
                if (isDoc(w)) {
                    if (w == first)
                        i = n;
                    else {
                        SendMessage(lb, ADDTEXT, (PARAM) (GetTitle(w) ? GetTitle(w) : "Untitled"), 0);
                        if (w == pre)
                            sel = n;
                        n++;
                    }
                }
            if (pre == NULL && n > 0)
                sel = i < n ? i : 0;
            if (n > 0)
                SendMessage(lb, LB_SETSELECTION, sel, 0);
            AddAttribute(lb, VSCROLLBAR);
            PostMessage(lb, SHOW_WINDOW, 0, 0);
            break;
        case COMMAND:
            switch ((int) p1) {
                case ID_OK:
                    if ((int) p2 == 0 && !pickfile)
                        chosen = (int) SendMessage(ControlWindow(&CompareDB, ID_COMPARELIST),
                                                   LB_CURRENTSELECTION, 0, 0);
                    break;
                case ID_COMPARELIST:
                    if ((int) p2 == LB_CHOOSE)
                        SendMessage(wnd, COMMAND, ID_OK, 0);
                    break;
                case ID_COMPAREFILE:
                    if ((int) p2 == 0) {
                        pickfile = TRUE;
                        SendMessage(wnd, COMMAND, ID_OK, 0);
                        return TRUE;
                    }
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* ---- the listed window: the n'th document window but the first ---- */
static WINDOW listed(int n)
{
    WINDOW w;
    for (w = FirstWindow(ApplicationWindow); w != NULL; w = NextWindow(w))
        if (isDoc(w) && w != first && n-- == 0)
            return w;
    return NULL;
}

/* ---- the two compared: matched (busy meanwhile), tiled side by side, coloured ---- */
static void start(WINDOW app, WINDOW a, WINDOW b, unsigned flags)
{
    WINDOW busy;
    BOOL ok;
    if (CompareOn)
        finish(NULL);
    cw[0] = a;
    cw[1] = b;
    cmpflags = flags;
    CompareOn = TRUE;
    working = TRUE;
    busy = WatchIconMessage("Comparing...");
    ok = matchall();
    SendMessage(busy, CLOSE_WINDOW, 0, 0);
    working = FALSE;
    if (!ok) {
        release();
        ErrorMessage(toomany ? "Too many lines to compare:\nat most 8,000 in each." : "Not enough memory to compare.");
        return;
    }
    jumped = shown = -1;
    seen[0][0] = seen[1][0] = -1;
    ArrangePair(app, a, b);
    marks(a);
    marks(b);
    CompareAfter();
    restatus();
}

/* ---- Window, Compare... ---- */
static void dialog(WINDOW app)
{
    WINDOW other = NULL, w;
    const char *name;
    unsigned len;
    CTLWINDOW *kt;
    first = docfocus();
    if (first == NULL)    {
        beep();
        return;
    }
    name = GetTitle(first) ? GetTitle(first) : "Untitled";
    len = strlen(name);
    if (len > sizeof label - 16)
        len = sizeof label - 16;
    strcpy(label, "Compare ");
    memmove(label + 8, name, len);
    strcpy(label + 8 + len, " ~with:");
    SetDlgText(&CompareDB, ID_COMPARELIST, label);
    pickfile = FALSE;
    chosen = -1;
    /* the program's key's box, below the others, if it gave a key; on at first */
    kt = CompareDB.ctl + KEYCTL;
    if (keyfn != NULL && keylabel != NULL) {
        len = strlen(keylabel);
        kt[0].Class = TEXT;
        kt[0].itext = (char *) keylabel;
        kt[0].dwnd.w = (int) len;
        kt[1].dwnd.x = 3 + (int) len;
        CompareDB.dwnd.h = 16;
        if (!keyset) {
            SetCheckBox(&CompareDB, ID_COMPAREKEY);
            keyset = TRUE;
        }
    }
    else {
        kt[0].Class = 0;    /* (the controls' end) */
        CompareDB.dwnd.h = 15;
    }
    if (!DialogBox(app, &CompareDB, TRUE, CompareProc))
        return;
    if (pickfile) {
        /* File, Open, as the program does it: the window it opens is the other */
        SendMessage(app, COMMAND, ID_OPEN, 0);
        w = docfocus();
        if (w != NULL && w != first && isDoc(first))
            other = w;
    }
    else if (chosen >= 0)
        other = listed(chosen);
    if (other == NULL)
        return;
    start(app, first, other, (CheckBoxSetting(&CompareDB, ID_IGNOREBLANKS) ? CF_BLANKS : 0) |
                             (CheckBoxSetting(&CompareDB, ID_IGNORECASE) ? CF_CASE : 0) |
                             (keyfn == NULL ? 0 : CheckBoxSetting(&CompareDB, ID_COMPAREKEY) ? CF_KEY : CF_SKIPKEY));
}

/* ---- (applicat.c) the Window menu's compare commands ---- */
void CompareCommand(WINDOW app, int cmd)
{
    switch (cmd) {
        case ID_COMPARE:
            dialog(app);
            break;
        case ID_NEXTDIFF:
        case ID_PREVDIFF:
            if (CompareOn)
                step(cmd == ID_NEXTDIFF);
            else
                beep();
            break;
        case ID_ENDCOMPARE:
            if (CompareOn)
                finish(NULL);
            break;
        case ID_COPYTORIGHT:
        case ID_COPYTOLEFT:
            if (CompareOn)
                copyacross(cmd == ID_COPYTORIGHT);
            else
                beep();
            break;
        default:
            break;
    }
}

/* ---- (arrange.c) the Window menu's compare items: Compare (again) with a window, the rest while comparing ---- */
void PrepCompareItems(struct Menu *mnu, int closeall, int listed)
{
    struct PopDown *pd = mnu->Selections;
    int i;
    for (i = 0; i < closeall; i++)
        switch (pd[i].ActionId) {
            case ID_COMPARE:
                pd[i].SelectionTitle = (unsigned char *) (CompareOn ? "Co~mpare again..." : "Co~mpare...");
                if (listed >= 1)
                    pd[i].Attrib &= ~INACTIVE;
                else
                    pd[i].Attrib |= INACTIVE;
                break;
            case ID_NEXTDIFF:
            case ID_PREVDIFF:
            case ID_ENDCOMPARE:
            case ID_COPYTORIGHT:
            case ID_COPYTOLEFT:
                if (CompareOn)
                    pd[i].Attrib &= ~INACTIVE;
                else
                    pd[i].Attrib |= INACTIVE;
                break;
            default:
                break;
        }
}

#endif
