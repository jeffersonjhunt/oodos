/* ------------- softwrap.c ------------ */
/* (the OO-2's port, oodos#11) Soft wrap in the edit box: a long line shown folded at the window's edge, the text
   unchanged. New, written for OODOS, under the repository's MIT licence (NOTICE).

   While a window's SoftWrap is on, its TextPointers hold rows on the screen, not lines: a line longer than the window
   is several rows, each the offset of its first character, and RowLine says which line of the text each row is. So
   the text box's and the edit box's "lines" (wlines, wtop, CurrLine, WndRow, the marked block's lines) are rows,
   and scrolling, the scroll bar, the cursor's Up and Down, the mouse and the marked block work on the screen's rows
   as they are; a marked block's ends are offsets in the text all the same, so Cut, Copy, Paste and Search work on
   the text.

   Where a line folds: a row holds at most the window's width, its last character included, which is the blank it
   breaks at, or the line's end (so the cursor always has a cell on its row). A line that doesn't fit breaks after
   the last blank (a space or a tab) that does; a word longer than the row is cut at the edge. A row that goes on in
   the next is marked with SOFTMARK in the window's right frame (the left frame is Compare's).

   Compare (compare.c) keeps two windows' lines level: where a line takes more rows on one side than its partner on
   the other, the other gets padding rows after it (SoftPad), each marked ROWPAD in RowLine, its offset that of its
   line's end. They show nothing; the cursor steps over them going up and down.

   A key typed or deleted folds only its own line again (SoftEdit); anything else that changes the text makes all the
   rows again (SoftBuild, from BuildTextPointers), the cursor, the top row and a marked block kept at their places in
   the text. */

#include "dflat.h"

#define SOFTMARK  (unsigned char) 175   /* >> in code page 437 */
#define NOROW     0xFFFFU
#define BLANK(c)  ((c) == ' ' || (c) == '\t')

unsigned SoftRows;          /* one more each time any window's rows are made again (Compare pads after it) */

/* ---- the width a row may take ---- */
static int width(WINDOW wnd)
{
    int w = ClientWidth(wnd);
    return w > 1 ? w : 1;
}

/* ---- the row that starts at s: where the next one starts, and *ends whether this one is its line's last ---- */
static unsigned rowafter(unsigned char *t, unsigned s, int w, BOOL *ends)
{
    unsigned j, b = NOROW, lim = s + (unsigned) w;
    unsigned char c;
    for (j = s; j < lim; j++) {
        c = t[j];
        if (c == '\n') {
            *ends = TRUE;
            return j + 1;
        }
        if (c == '\0') {
            *ends = TRUE;
            return j;
        }
        if (BLANK(c))
            b = j;
    }
    *ends = FALSE;
    return b != NOROW ? b + 1 : lim;
}

/* ---- room for n rows ---- */
static void room(WINDOW wnd, int n)
{
    if (n <= wnd->RowCap && wnd->RowLine != NULL)
        return;
    n = n + n / 4 + 64;
    wnd->TextPointers = DFrealloc(wnd->TextPointers, n * sizeof(unsigned));
    wnd->RowLine = DFrealloc(wnd->RowLine, n * sizeof(unsigned));
    wnd->RowCap = n;
}

/* ---- the row an offset is on: the last that starts at it or before it, not a padding row ---- */
int SoftRowOf(WINDOW wnd, unsigned off)
{
    int lo = 0, hi = wnd->wlines, mid;
    if (hi <= 0)
        return 0;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (wnd->TextPointers[mid] <= off)
            lo = mid + 1;
        else
            hi = mid;
    }
    lo = lo > 0 ? lo - 1 : 0;
    while (lo > 0 && isPadRow(wnd, lo))
        --lo;
    return lo;
}

/* ---- the row's line goes on in the next row ---- */
BOOL SoftContinues(WINDOW wnd, int r)
{
    return r >= 0 && r + 1 < wnd->wlines && !isPadRow(wnd, r + 1) && RowLineOf(wnd, r + 1) == RowLineOf(wnd, r);
}

/* ---- the row's last column the cursor can be in: its blank or its last character if it goes on, else its line's
        end ---- */
int SoftRowEnd(WINDOW wnd, int r)
{
    unsigned char *p;
    int n = 0;
    if (r < 0 || r >= wnd->wlines || isPadRow(wnd, r))
        return 0;
    if (SoftContinues(wnd, r))
        return (int) (wnd->TextPointers[r + 1] - wnd->TextPointers[r]) - 1;
    p = wnd->text + wnd->TextPointers[r];
    while (p[n] && p[n] != '\n')
        n++;
    return n;
}

/* ---- the characters the row shows ---- */
int SoftRowShown(WINDOW wnd, int r)
{
    if (r < 0 || r >= wnd->wlines || isPadRow(wnd, r))
        return 0;
    if (SoftContinues(wnd, r))
        return (int) (wnd->TextPointers[r + 1] - wnd->TextPointers[r]);
    return SoftRowEnd(wnd, r);
}

/* ---- a row and column as an offset in the text ---- */
static unsigned offset(WINDOW wnd, int row, int col)
{
    if (wnd->TextPointers == NULL || wnd->wlines <= 0)
        return 0;
    if (row < 0)
        row = 0;
    if (row >= wnd->wlines)
        row = wnd->wlines - 1;
    return wnd->TextPointers[row] + (col > 0 ? (unsigned) col : 0);
}

/* ---- an offset as a row and column ---- */
static void rowcol(WINDOW wnd, unsigned off, int *row, int *col)
{
    int r = SoftRowOf(wnd, off), e;
    *row = r;
    *col = 0;
    if (wnd->wlines <= 0)
        return;
    *col = (int) (off - wnd->TextPointers[r]);
    e = SoftRowEnd(wnd, r);
    if (*col > e)
        *col = e;
}

/* ---- where the cursor, the top row and a marked block are in the text ---- */
typedef struct place {
    unsigned cur, top, bb, be;
    BOOL marked, inview;
} PLACE;

static void keep(WINDOW wnd, PLACE *pl)
{
    pl->cur = offset(wnd, wnd->CurrLine, wnd->CurrCol);
    pl->top = offset(wnd, wnd->wtop, 0);
    pl->marked = TextBlockMarked(wnd);
    if (pl->marked) {
        pl->bb = offset(wnd, wnd->BlkBegLine, wnd->BlkBegCol);
        pl->be = offset(wnd, wnd->BlkEndLine, wnd->BlkEndCol);
    }
    pl->inview = wnd->CurrLine >= wnd->wtop && wnd->CurrLine < wnd->wtop + ClientHeight(wnd);
}

/* ---- ... and put back, by the rows as they are now (the text len bytes long) ---- */
static void putback(WINDOW wnd, PLACE *pl, unsigned len)
{
    int h = ClientHeight(wnd);
    if (pl->cur > len)
        pl->cur = len;
    if (pl->top > len)
        pl->top = len;
    if (wnd->wlines <= 0) {
        wnd->CurrLine = wnd->CurrCol = wnd->wtop = wnd->WndRow = 0;
        ClearTextBlock(wnd);
        return;
    }
    wnd->wtop = SoftRowOf(wnd, pl->top);
    rowcol(wnd, pl->cur, &wnd->CurrLine, &wnd->CurrCol);
    if (pl->marked) {
        rowcol(wnd, pl->bb > len ? len : pl->bb, &wnd->BlkBegLine, &wnd->BlkBegCol);
        rowcol(wnd, pl->be > len ? len : pl->be, &wnd->BlkEndLine, &wnd->BlkEndCol);
    }
    if (pl->inview && h > 0) {
        if (wnd->CurrLine < wnd->wtop)
            wnd->wtop = wnd->CurrLine;
        else if (wnd->CurrLine >= wnd->wtop + h)
            wnd->wtop = wnd->CurrLine - h + 1;
    }
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
}

/* ---- (BuildTextPointers) every row made again, the places kept ---- */
void SoftBuild(WINDOW wnd)
{
    unsigned char *t = wnd->text;
    unsigned s = 0, line = 0;
    int r = 0, w = width(wnd);
    BOOL ends;
    PLACE pl;
    /* a text of ROWPAD lines or more (lines of a byte or two: nothing to fold) is left as lines, soft wrap off */
    if (t != NULL) {
        for (; t[s]; s++)
            if (t[s] == '\n' && ++line >= ROWPAD) {
                SoftSet(wnd, FALSE);
                return;
            }
        s = line = 0;
    }
    keep(wnd, &pl);
    if (t != NULL)
        while (t[s]) {
            room(wnd, r + 1);
            wnd->TextPointers[r] = s;
            wnd->RowLine[r] = line;
            r++;
            s = rowafter(t, s, w, &ends);
            if (ends)
                line++;
        }
    if (wnd->TextPointers == NULL)
        room(wnd, 1);
    wnd->wlines = r;
    wnd->wleft = 0;
    wnd->textwidth = w;
    SoftRows++;
    putback(wnd, &pl, s);
}

/* ---- soft wrap on or off: the rows made again, the cursor, the top row and a marked block where they were ---- */
void SoftSet(WINDOW wnd, BOOL on)
{
    PLACE pl;
    unsigned len;
    if (!on == !wnd->SoftWrap)
        return;
    if (on) {
        wnd->RowCap = 0;
        wnd->SoftWrap = TRUE;
        SoftBuild(wnd);   /* (it keeps the places by the lines as they were) */
        return;
    }
    keep(wnd, &pl);
    wnd->SoftWrap = FALSE;
    if (wnd->RowLine != NULL) {
        free(wnd->RowLine);
        wnd->RowLine = NULL;
    }
    wnd->RowCap = 0;
    BuildTextPointers(wnd);
    len = wnd->text != NULL ? strlen((char *) wnd->text) : 0;
    if (pl.cur > len)
        pl.cur = len;
    if (pl.top > len)
        pl.top = len;
    wnd->wleft = 0;
    if (wnd->wlines <= 0) {
        wnd->CurrLine = wnd->CurrCol = wnd->wtop = wnd->WndRow = 0;
        return;
    }
    wnd->wtop = TextLineNumber(wnd, (char *) wnd->text + pl.top);
    wnd->CurrLine = TextLineNumber(wnd, (char *) wnd->text + pl.cur);
    wnd->CurrCol = (int) (pl.cur - wnd->TextPointers[wnd->CurrLine]);
    if (pl.marked) {
        wnd->BlkBegLine = TextLineNumber(wnd, (char *) wnd->text + pl.bb);
        wnd->BlkBegCol = (int) (pl.bb - wnd->TextPointers[wnd->BlkBegLine]);
        wnd->BlkEndLine = TextLineNumber(wnd, (char *) wnd->text + pl.be);
        wnd->BlkEndCol = (int) (pl.be - wnd->TextPointers[wnd->BlkEndLine]);
    }
    if (pl.inview) {
        if (wnd->CurrLine < wnd->wtop || wnd->CurrLine >= wnd->wtop + ClientHeight(wnd))
            wnd->wtop = wnd->CurrLine > ClientHeight(wnd) / 2 ? wnd->CurrLine - ClientHeight(wnd) / 2 : 0;
        if (wnd->CurrCol >= ClientWidth(wnd))
            wnd->wleft = wnd->CurrCol - ClientWidth(wnd) + 1;
    }
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
}

/* ---- (editbox.c) a key's change made at the cursor's row, the rows after it moved already: its line folded again
        (and the next, joined to it, if join), the cursor at offset off. Only the line's rows are drawn again, if they
        are as many as before and the view stays ---- */
void SoftEdit(WINDOW wnd, unsigned off, BOOL join)
{
    unsigned char *t = wnd->text;
    int row = wnd->CurrLine, r0, r1, n = 0, d, i, w = width(wnd), oldtop = wnd->wtop, h = ClientHeight(wnd);
    unsigned L, start, end, s, line, lines = 0, was;
    BOOL ends;
    if (wnd->wlines <= 0 || row < 0 || row >= wnd->wlines) {
        wnd->CurrLine = wnd->CurrCol = 0;
        SoftBuild(wnd);
        rowcol(wnd, off, &wnd->CurrLine, &wnd->CurrCol);
        wnd->WndRow = wnd->CurrLine - wnd->wtop;
        SendMessage(wnd, PAINT, 0, 0);
        return;
    }
    L = RowLineOf(wnd, row);
    r0 = row;
    while (r0 > 0 && RowLineOf(wnd, r0 - 1) == L)
        --r0;
    r1 = row + 1;
    while (r1 < wnd->wlines && RowLineOf(wnd, r1) == L)
        r1++;
    was = 1;
    if (join && r1 < wnd->wlines && RowLineOf(wnd, r1) == L + 1) {
        was = 2;
        while (r1 < wnd->wlines && RowLineOf(wnd, r1) == L + 1)
            r1++;
    }
    start = wnd->TextPointers[r0];
    end = r1 < wnd->wlines ? wnd->TextPointers[r1] : 0xFFFFU;
    /* the line's rows now */
    for (s = start; s < end && t[s]; n++) {
        s = rowafter(t, s, w, &ends);
        if (ends)
            lines++;
    }
    d = n - (r1 - r0);
    if (d > 0)
        room(wnd, wnd->wlines + d);
    if (d != 0 && r1 < wnd->wlines) {
        memmove(wnd->TextPointers + r1 + d, wnd->TextPointers + r1, (wnd->wlines - r1) * sizeof(unsigned));
        memmove(wnd->RowLine + r1 + d, wnd->RowLine + r1, (wnd->wlines - r1) * sizeof(unsigned));
    }
    wnd->wlines += d;
    for (i = r0, s = start, line = L; i < r0 + n; i++) {
        wnd->TextPointers[i] = s;
        wnd->RowLine[i] = line;
        s = rowafter(t, s, w, &ends);
        if (ends)
            line++;
    }
    if (lines != was)
        for (i = r0 + n; i < wnd->wlines; i++)
            wnd->RowLine[i] = wnd->RowLine[i] + lines - was;
    SoftRows++;
    /* the cursor, in view */
    if (wnd->wlines <= 0) {
        wnd->CurrLine = wnd->CurrCol = wnd->wtop = wnd->WndRow = 0;
        SendMessage(wnd, PAINT, 0, 0);
        return;
    }
    rowcol(wnd, off, &wnd->CurrLine, &wnd->CurrCol);
    if (wnd->CurrLine < wnd->wtop)
        wnd->wtop = wnd->CurrLine;
    else if (h > 0 && wnd->CurrLine >= wnd->wtop + h)
        wnd->wtop = wnd->CurrLine - h + 1;
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
    if (d != 0 || wnd->wtop != oldtop)
        SendMessage(wnd, PAINT, 0, 0);
    else {
        for (i = r0; i < r0 + n; i++)
            WriteTextLine(wnd, NULL, i, FALSE);
        SoftMarks(wnd);
    }
}

/* ---- the cursor off a padding row (to the end of its line), and its row in view ---- */
void SoftKeepCursor(WINDOW wnd)
{
    BOOL moved = FALSE;
    if (!wnd->SoftWrap || wnd->wlines <= 0 || wnd->CurrLine >= wnd->wlines)
        return;
    while (wnd->CurrLine > 0 && isPadRow(wnd, wnd->CurrLine)) {
        --wnd->CurrLine;
        moved = TRUE;
    }
    if (!moved)
        return;
    wnd->CurrCol = SoftRowEnd(wnd, wnd->CurrLine);
    if (wnd->CurrLine < wnd->wtop) {
        wnd->wtop = wnd->CurrLine;
        SendMessage(wnd, PAINT, 0, 0);
    }
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
}

/* ---- row r's line's first row ---- */
static int linestart(WINDOW wnd, int r)
{
    unsigned L = RowLineOf(wnd, r);
    while (r > 0 && RowLineOf(wnd, r - 1) == L)
        --r;
    return r;
}

/* ---- Home (home) or End: to the row's start or end, and pressed there, to the line's ---- */
void SoftHomeEnd(WINDOW wnd, BOOL home)
{
    int r = wnd->CurrLine, top = wnd->wtop, h = ClientHeight(wnd);
    if (wnd->wlines <= 0)
        return;
    if (home) {
        if (wnd->CurrCol == 0)
            r = linestart(wnd, r);
        wnd->CurrLine = r;
        wnd->CurrCol = 0;
    }
    else {
        if (wnd->CurrCol >= SoftRowEnd(wnd, r))
            while (SoftContinues(wnd, r))
                r++;
        wnd->CurrLine = r;
        wnd->CurrCol = SoftRowEnd(wnd, r);
    }
    if (wnd->CurrLine < wnd->wtop)
        wnd->wtop = wnd->CurrLine;
    else if (h > 0 && wnd->CurrLine >= wnd->wtop + h)
        wnd->wtop = wnd->CurrLine - h + 1;
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
    if (wnd->wtop != top)
        SendMessage(wnd, PAINT, 0, 0);
}

/* ---- the cursor's column in its line of the text (for the Tab key's stops); a padding row's offset is its line's
        end ---- */
int SoftFileCol(WINDOW wnd)
{
    int r = wnd->CurrLine;
    if (wnd->wlines <= 0 || r < 0 || r >= wnd->wlines)
        return wnd->CurrCol;
    return (int) (wnd->TextPointers[r] - wnd->TextPointers[linestart(wnd, r)]) + wnd->CurrCol;
}

/* ---- the cursor's line and column in the text, from 0 (the status bar's) ---- */
void SoftCursorLine(WINDOW wnd, int *line, int *col)
{
    *line = wnd->wlines > 0 && wnd->CurrLine < wnd->wlines ? (int) RowLineOf(wnd, wnd->CurrLine) : 0;
    *col = SoftFileCol(wnd);
}

/* ---- the text's lines ---- */
int SoftLines(WINDOW wnd)
{
    return wnd->wlines > 0 ? (int) RowLineOf(wnd, wnd->wlines - 1) + 1 : 0;
}

/* ---- line i's first row (the rows' count past the last line) ---- */
int SoftLineRow(WINDOW wnd, int i)
{
    int lo = 0, hi = wnd->wlines, mid;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if ((int) RowLineOf(wnd, mid) < i)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* ---- line i's first byte ---- */
unsigned SoftLinePos(WINDOW wnd, int i)
{
    int r = SoftLineRow(wnd, i);
    return r < wnd->wlines ? wnd->TextPointers[r] : 0;
}

/* ---- the character for the right frame at row y of the window (1 the first below the title): ch, or SOFTMARK where
        the row's line goes on and ch is the frame's side or the scroll bar's track ---- */
int SoftFrameChar(WINDOW wnd, int ch, int y)
{
    if (wnd->SoftWrap && wnd->condition != ISMINIMIZED &&
            (ch == SCROLLBARCHAR || ch == SIDE || ch == FOCUS_SIDE) &&
            SoftContinues(wnd, wnd->wtop + y - TopBorderAdj(wnd)))
        return SOFTMARK;
    return ch;
}

/* ---- the right frame's marks drawn again (after the rows scroll or fold again) ---- */
void SoftMarks(WINDOW wnd)
{
    int y, ch, side;
    if (!wnd->SoftWrap || !isVisible(wnd) || wnd->condition == ISMINIMIZED || !TestAttribute(wnd, HASBORDER))
        return;
    side = wnd == inFocus ? FOCUS_SIDE : SIDE;
    foreground = FrameForeground(wnd);
    background = FrameBackground(wnd);
    for (y = 1; y < WindowHeight(wnd) - 1; y++) {
        if (TestAttribute(wnd, VSCROLLBAR))
            ch = y == 1 ? UPSCROLLBOX : y == WindowHeight(wnd) - 2 ? DOWNSCROLLBOX :
                 y - 1 == wnd->VScrollBox ? SCROLLBOXCHAR : SCROLLBARCHAR;
        else
            ch = side;
        wputch(wnd, SoftFrameChar(wnd, ch, y), WindowWidth(wnd) - 1, y);
    }
}

/* ---- (compare.c) padding rows: pads[i] after line i, or none at all (pads NULL); the places kept ---- */
void SoftPad(WINDOW wnd, unsigned char *pads)
{
    PLACE pl;
    int r, k, add = 0, n, lines;
    unsigned end, line;
    if (!wnd->SoftWrap || wnd->RowLine == NULL)
        return;
    keep(wnd, &pl);
    /* the old padding out */
    for (r = k = 0; r < wnd->wlines; r++)
        if (!isPadRow(wnd, r)) {
            wnd->TextPointers[k] = wnd->TextPointers[r];
            wnd->RowLine[k++] = wnd->RowLine[r];
        }
    wnd->wlines = k;
    lines = SoftLines(wnd);
    if (pads != NULL) {
        for (line = 0; line < (unsigned) lines; line++)
            add += pads[line];
        if (add > 0) {
            room(wnd, wnd->wlines + add);
            /* from the end down: each line's rows moved up by the padding still to come, its own after them */
            n = wnd->wlines + add;
            r = wnd->wlines - 1;
            while (r >= 0) {
                line = RowLineOf(wnd, r);
                for (end = wnd->TextPointers[r]; wnd->text[end] && wnd->text[end] != '\n'; end++)
                    ;
                for (k = pads[line]; k > 0; k--) {
                    --n;
                    wnd->TextPointers[n] = end;
                    wnd->RowLine[n] = line | ROWPAD;
                }
                do {
                    --n;
                    wnd->TextPointers[n] = wnd->TextPointers[r];
                    wnd->RowLine[n] = wnd->RowLine[r];
                    --r;
                } while (r >= 0 && RowLineOf(wnd, r) == line);
            }
            wnd->wlines += add;
        }
    }
    SoftRows++;
    putback(wnd, &pl, wnd->text != NULL ? strlen((char *) wnd->text) : 0);
}

/* ---- (undo.c) a row and column as the text's line and column, in place ---- */
void SoftToText(WINDOW wnd, int *row, int *col)
{
    int r = *row;
    unsigned off;
    if (wnd->wlines <= 0) {
        *row = *col = 0;
        return;
    }
    if (r < 0)
        r = 0;
    if (r >= wnd->wlines)
        r = wnd->wlines - 1;
    off = wnd->TextPointers[r] + (*col > 0 ? (unsigned) *col : 0);
    *row = (int) RowLineOf(wnd, r);
    *col = (int) (off - wnd->TextPointers[linestart(wnd, r)]);
}

/* ---- ... and back, by the rows as they are now ---- */
void SoftFromText(WINDOW wnd, int *line, int *col)
{
    int n = SoftLines(wnd), i = *line;
    if (n <= 0) {
        *line = *col = 0;
        return;
    }
    if (i < 0)
        i = 0;
    if (i >= n)
        i = n - 1;
    rowcol(wnd, SoftLinePos(wnd, i) + (*col > 0 ? (unsigned) *col : 0), line, col);
}
