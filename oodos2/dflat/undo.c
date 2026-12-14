/* ------------- undo.c ------------ */
/* (the OO-2's port, hw/future/undo.md) Undo and redo of many steps in the edit box: new, written for OODOS, under
   the repository's MIT licence (NOTICE).

   Each document (a multi-line edit box) has a log of its changes, one block of the heap made at its first change:
   undo records grow up from the block's start, redo records down from its end. A record says where the text changed
   (an offset), how many bytes the change took out and how many it put in, and holds only the bytes it took out: the
   bytes it put in are in the text. Undoing a record takes those out of the text into a redo record and puts the kept
   bytes back; redoing does the same the other way, so each byte is kept once.

   A record (the counts 16 bits, as the text is at most 65,000 bytes):
     2  the offset in the text
     2  the bytes the record holds (the change took out: undo puts them back)
     2  the bytes the change put in (in the text now: undo takes them out)
     1  flags: F_STEP, the record starts a step; F_REV, its bytes are backwards (a Backspace run)
    12  F_STEP's only: the cursor's line and column and the marked block's four ends, before the step
     n  the bytes it holds
     2  the record's whole length, so a stack can be walked down from its top

   A step is what Undo takes back at once: everything changed while D-Flat handled one event (message.c counts them,
   UndoSerial), and a run of keys after it, if they go on where it left off and are of its kind: a word typed and the
   blanks after it (Enter ends it, in the same step), a run of Del, of Backspace, of keys typed over. A cursor key or
   a click ends a step (UndoBreak). At 1,000 steps, or at 64 KB of log, the oldest steps go, a batch at a time.

   Every change to a document's text comes here first, so a compare of two texts (compare.c,
   hw/future/dflat-compare.md) is told of each, as it is made (CompareTouched) or as the whole text is new
   (CompareCleared). */

#ifdef UNDO_HOST
#include "undo_host.h"       /* (test/oo2/host: the test of the log on the host) */
#else
#include "dflat.h"
#endif

#define LOGMAX   65529U      /* a document's log at most: the largest object the heap gives */
#define LOGFIRST 1024U       /* its first size, doubled as it grows */
#define STEPMAX  1000        /* steps kept at most */
#define STEPKEEP 900         /* at a limit, the oldest dropped down to this, */
#define LOGFREE  (LOGMAX/4)  /* and until this much of the 64 KB is free */
#define NONE     0xFFFFU

#define R_POS    0           /* a record's fields */
#define R_HELD   2
#define R_PUT    4
#define R_FLAGS  6
#define HDR      7
#define INFO     12
#define TRAIL    2
#define F_STEP   1
#define F_REV    2

typedef unsigned short U16;
#define get16(p)    (*(U16 *)(p))
#define put16(p, v) (*(U16 *)(p) = (U16)(v))
#define reclen(r)   (HDR + (((r)[R_FLAGS] & F_STEP) ? INFO : 0) + get16((r)+R_HELD) + TRAIL)

typedef struct undolog {
    unsigned char *buf;      /* the log */
    unsigned size;           /* its size (0 until the first record) */
    unsigned top;            /* the undo records end here */
    unsigned rbot;           /* the redo records start here (size: there are none) */
    unsigned last;           /* the open step's last record, or NONE */
    unsigned steps;          /* undo steps held */
    unsigned long depth;     /* steps made: one more for each new step and Redo, one less for each Undo */
    unsigned long saved;     /* depth when the text was as last saved, */
    BOOL hassaved;           /* if that can still be reached */
    unsigned runpos;         /* where the open step's run goes on */
    unsigned serial;         /* the event in which the open step last changed */
    unsigned char kind;      /* the run's kind (UK_) */
    unsigned char open;      /* a step is open: a change may run on in it */
    unsigned char lost;      /* the history was cleared in event serial: nothing recorded until it ends */
} UNDOLOG;

static BOOL undoing;         /* the text being changed by the log itself: nothing recorded */
static WINDOW holdwnd;       /* UndoHold's document, */
static unsigned char *holdtext; /* its text as it was, */
static int holdinfo[6];      /* its cursor and block, */
static BOOL holdchanged;     /* and its TextChanged */

/* ---- the cursor and the block, as a step's first record keeps them ---- */
static void getinfo(WINDOW wnd, int *info)
{
#ifndef UNDO_HOST
    int i;
#endif
    info[0] = wnd->CurrLine;
    info[1] = wnd->CurrCol;
    info[2] = wnd->BlkBegLine;
    info[3] = wnd->BlkBegCol;
    info[4] = wnd->BlkEndLine;
    info[5] = wnd->BlkEndCol;
#ifndef UNDO_HOST
    /* (oodos#11) with soft wrap, rows: kept as the text's lines, which a fold doesn't change */
    if (wnd->SoftWrap)
        for (i = 0; i < 6; i += 2)
            if (i == 0 || TextBlockMarked(wnd))
                SoftToText(wnd, info + i, info + i + 1);
#endif
}

#ifndef UNDO_HOST
/* ---- (oodos#11) a step's places, kept as the text's lines and columns, as rows with soft wrap ---- */
static void putinfo(WINDOW wnd, int *info)
{
    int i;
    if (wnd->SoftWrap)
        for (i = 0; i < 6; i += 2)
            if (i == 0 || info[2] || info[3] || info[4] || info[5])
                SoftFromText(wnd, info + i, info + i + 1);
}
#endif

/* ---- the cursor's line and column scrolled into view, if they aren't ---- */
static void showcursor(WINDOW wnd)
{
    int h = ClientHeight(wnd), w = ClientWidth(wnd);
    if (wnd->CurrLine < wnd->wtop || wnd->CurrLine >= wnd->wtop + h)
        wnd->wtop = wnd->CurrLine > h/2 ? wnd->CurrLine - h/2 : 0;
    if (wnd->CurrCol < wnd->wleft || wnd->CurrCol >= wnd->wleft + w)
        wnd->wleft = wnd->CurrCol >= w ? wnd->CurrCol - w + 1 : 0;
    wnd->WndRow = wnd->CurrLine - wnd->wtop;
}

/* ---- the text, tlen bytes long, changed at pos: out bytes taken out, inlen put in from ins; its new length ---- */
static unsigned splice(WINDOW wnd, unsigned tlen, unsigned pos, unsigned out, unsigned char *ins, unsigned inlen)
{
    unsigned nlen = tlen - out + inlen;
    unsigned char *at;
    if (nlen + 1 > wnd->textlen) {
        wnd->text = DFrealloc(wnd->text, nlen + 3);
        wnd->textlen = nlen + 1;
    }
    at = wnd->text + pos;
    memmove(at + inlen, at + out, tlen - pos - out + 1);
    memmove(at, ins, inlen);
    if (out > inlen)
        memset(wnd->text + nlen + 1, 0, out - inlen);  /* (as the edit box keeps it: nothing after the end) */
    return nlen;
}

/* ---- the redo records gone: a new change ends them ---- */
static void dropredo(UNDOLOG *u)
{
    if (u->hassaved && u->saved > u->depth)
        u->hassaved = FALSE;
    u->rbot = u->size;
}

/* ---- the oldest steps dropped until at most keep are left and want bytes of the 64 KB are free, but never the
        newest `protect` ---- */
static void dropold(UNDOLOG *u, unsigned keep, unsigned long want, unsigned protect)
{
    unsigned at = 0, n = u->steps;
    while (n > protect && (n > keep ||
            (long)LOGMAX - (long)(u->top - at) - (long)(u->size - u->rbot) < (long)want)) {
        /* the oldest step: its first record, and the rest up to the next step's */
        do
            at += reclen(u->buf + at);
        while (at < u->top && !(u->buf[at + R_FLAGS] & F_STEP));
        --n;
    }
    if (at == 0)
        return;
    memmove(u->buf, u->buf + at, u->top - at);
    u->top -= at;
    u->last = (u->last != NONE && u->last >= at) ? u->last - at : NONE;
    u->steps = n;
    if (u->hassaved && u->saved < u->depth - n)
        u->hassaved = FALSE;   /* the saved state was in a step dropped */
}

/* ---- room for n bytes between the undo records and the redo records: the log grown, then the oldest steps
        dropped (a batch more than n, and down to STEPKEEP, when batch), the newest `protect` kept ---- */
static BOOL room(UNDOLOG *u, unsigned n, BOOL batch, unsigned protect)
{
    unsigned rlen, used;
    unsigned long want;
    if (u->rbot - u->top >= n)
        return TRUE;
    if (u->size < LOGMAX) {
        rlen = u->size - u->rbot;
        used = u->top + rlen;
        want = u->size ? u->size : LOGFIRST;
        while (want < LOGMAX && want < (unsigned long)used + n)
            want = want >= LOGMAX/2 ? LOGMAX : want * 2;
        u->buf = DFrealloc(u->buf, (unsigned)want);
        if (rlen)
            memmove(u->buf + (unsigned)want - rlen, u->buf + u->rbot, rlen);
        u->rbot = (unsigned)want - rlen;
        u->size = (unsigned)want;
        if (u->rbot - u->top >= n)
            return TRUE;
    }
    dropold(u, batch ? STEPKEEP : NONE, batch ? (unsigned long)n + LOGFREE : n, protect);
    return u->rbot - u->top >= n;
}

/* ---- the history cleared: a step too large for the log. Nothing more is recorded while this event lasts, so
        no step undoes part of it ---- */
static void lose(UNDOLOG *u)
{
    if (u->buf != NULL)
        free(u->buf);
    u->buf = NULL;
    u->size = u->top = u->rbot = u->steps = 0;
    u->last = NONE;
    u->open = FALSE;
    u->hassaved = FALSE;
    u->lost = TRUE;
    u->serial = UndoSerial;
    beep();
}

/* ---- a new record of oldlen bytes from old: a step's first if step, with info's cursor (or the window's) ---- */
static BOOL newrec(WINDOW wnd, UNDOLOG *u, unsigned pos, unsigned oldlen, unsigned newlen, int kind, BOOL step,
                   unsigned char *old, int *info)
{
    unsigned len = HDR + (step ? INFO : 0), i;
    int here[6];
    unsigned char *r;
    if (!room(u, len + oldlen + TRAIL, TRUE, step ? 0 : 1)) {
        lose(u);
        return FALSE;
    }
    r = u->buf + u->top;
    put16(r + R_POS, pos);
    put16(r + R_HELD, oldlen);
    put16(r + R_PUT, newlen);
    r[R_FLAGS] = step ? F_STEP : 0;
    if (step) {
        if (info == NULL) {
            getinfo(wnd, info = here);
            if (kind == UK_BACK) {
                /* Backspace has moved the cursor onto the character it deletes: it was after it */
                if (wnd->text[pos] == '\n')
                    here[0]++, here[1] = 0;
                else
                    here[1]++;
            }
        }
        for (i = 0; i < 6; i++)
            put16(r + HDR + 2*i, info[i]);
        u->steps++;
        u->depth++;
    }
    memmove(r + len, old, oldlen);
    put16(r + len + oldlen, len + oldlen + TRAIL);
    u->last = u->top;
    u->top += len + oldlen + TRAIL;
    if (u->steps > STEPMAX)
        dropold(u, STEPKEEP, LOGFREE, 1);
    return TRUE;
}

/* ---- the last record grown by the change, if it can hold it too ---- */
static BOOL grow(WINDOW wnd, UNDOLOG *u, unsigned pos, unsigned oldlen, unsigned newlen)
{
    unsigned char *r;
    unsigned p, held, put, info;
    if (u->last == NONE)
        return FALSE;
    r = u->buf + u->last;
    p = get16(r + R_POS);
    held = get16(r + R_HELD);
    put = get16(r + R_PUT);
    if (oldlen == 0) {
        /* an insert in or next to what the record put in */
        if (pos < p || pos > p + put)
            return FALSE;
        put16(r + R_PUT, put + newlen);
        return TRUE;
    }
    if (oldlen != 1 || newlen > 1)
        return FALSE;
    info = HDR + ((r[R_FLAGS] & F_STEP) ? INFO : 0);
    if (newlen == 0 && pos >= p && pos < p + put) {
        /* a byte the record put in, taken out again */
        put16(r + R_PUT, put - 1);
        return TRUE;
    }
    if (pos == p + put && !(r[R_FLAGS] & F_REV)) {
        /* Del, or a key typed over, just after it: its byte held at the end */
        if (!room(u, 1, FALSE, 1))
            return FALSE;
        r = u->buf + u->last;
        r[info + held] = wnd->text[pos];
        put16(r + R_HELD, held + 1);
        put16(r + R_PUT, put + newlen);
    }
    else if (newlen == 0 && pos + 1 == p && put == 0 && (held <= 1 || (r[R_FLAGS] & F_REV))) {
        /* Backspace, just before it: its byte held at the end too, the bytes backwards */
        if (!room(u, 1, FALSE, 1))
            return FALSE;
        r = u->buf + u->last;
        r[info + held] = wnd->text[pos];
        r[R_FLAGS] |= F_REV;
        put16(r + R_POS, pos);
        put16(r + R_HELD, held + 1);
    }
    else
        return FALSE;
    put16(r + info + held + 1, info + held + 1 + TRAIL);
    u->top++;
    return TRUE;
}

/* ---- a blank, between words ---- */
static BOOL blank(int c)
{
    c &= 0xff;
    return c == ' ' || c == '\t' || c == '\n' || c == '\t'+0x80 || c == '\f'+0x80;  /* (EDITOR's tab, filled out) */
}

/* ---- the change's step: where its run goes on ---- */
static unsigned nextpos(int kind, unsigned pos, unsigned newlen)
{
    return (kind == UK_DEL || kind == UK_BACK || kind == UK_AUX) ? pos : pos + newlen;
}

/* ---- the text is about to change at pos: oldlen bytes (from old) out, newlen in; c the key typed ---- */
static void record(WINDOW wnd, unsigned pos, unsigned oldlen, unsigned newlen, int kind, int c,
                   unsigned char *old, int *info)
{
    UNDOLOG *u;
    BOOL same, step, atrun;
    if (undoing || holdwnd == wnd || !isMultiLine(wnd))
        return;
    if ((u = wnd->undo) == NULL) {
        if (oldlen == 0 && newlen == 0)
            return;
        u = DFcalloc(1, sizeof(UNDOLOG));
        u->last = NONE;
        wnd->undo = u;
    }
    same = u->serial == UndoSerial && (u->open || u->lost);
    if (u->lost) {
        if (same)
            return;
        u->lost = FALSE;
    }
    if (!same && !wnd->TextChanged) {
        /* the text as saved: a step from here is a change from it */
        u->saved = u->depth;
        u->hassaved = TRUE;
        u->open = FALSE;
    }
    if (oldlen == 0 && newlen == 0)
        return;     /* (nothing changes, but a save before it is noted: the edit box marks the text changed) */
    if (u->rbot != u->size)
        dropredo(u);
    step = !same;
    if (!same && u->open && kind == u->kind) {
        /* a run going on from an event before */
        switch (kind) {
            case UK_TYPE:
            case UK_OVER:
                /* a word and the blanks after it; Enter is the last of a step */
                step = pos != u->runpos || pos == 0 || wnd->text[pos-1] == '\n' ||
                       (blank(wnd->text[pos-1]) && !blank(c));
                break;
            case UK_DEL:
                step = pos != u->runpos;
                break;
            case UK_BACK:
                step = pos + 1 != u->runpos;
                break;
            default:
                break;
        }
    }
    atrun = kind == UK_BACK ? pos + 1 == u->runpos : pos == u->runpos;
    if (step || !grow(wnd, u, pos, oldlen, newlen))
        if (!newrec(wnd, u, pos, oldlen, newlen, kind, step, old, info))
            return;
    if (step || (atrun && kind != UK_AUX) || !same) {
        /* the run is this change's */
        u->kind = kind;
        u->runpos = nextpos(kind, pos, newlen);
    }
    else if (pos < u->runpos)
        /* in the same event, before the run (a word wrapped, a tab filled out after it): the run moves with it */
        u->runpos += newlen - oldlen;
    u->open = TRUE;
    u->serial = UndoSerial;
}

void UndoChange(WINDOW wnd, unsigned pos, unsigned oldlen, unsigned newlen, int kind)
{
    if (CompareOn)
        CompareTouched(wnd, pos, oldlen, newlen);  /* (hw/future/dflat-compare.md) a compare follows the change */
    record(wnd, pos, oldlen, newlen, kind, 0, wnd->text + pos, NULL);
}

/* ---- a key typed: put in at pos, or over the character there ---- */
void UndoKey(WINDOW wnd, unsigned pos, int c, BOOL over)
{
    UNDOLOG *u = wnd->undo;
    unsigned char *r;
    if (CompareOn)
        CompareTouched(wnd, pos, over ? 1 : 0, 1);
    /* the common case quickly: a key typed inside a word, just after the last */
    if (u != NULL && !over && u->open && u->kind == UK_TYPE && pos == u->runpos && pos > 0 &&
            wnd->TextChanged && holdwnd == NULL && !undoing) {
        r = u->buf + u->last;
        if (get16(r + R_POS) + get16(r + R_PUT) == pos && (u->serial == UndoSerial ||
                (wnd->text[pos-1] != '\n' && (!blank(wnd->text[pos-1]) || blank(c))))) {
            put16(r + R_PUT, get16(r + R_PUT) + 1);
            u->runpos++;
            u->serial = UndoSerial;
            return;
        }
    }
    record(wnd, pos, over ? 1 : 0, 1, over ? UK_OVER : UK_TYPE, c, wnd->text + pos, NULL);
}

/* ---- the open step ends: the cursor moved ---- */
void UndoBreak(WINDOW wnd)
{
    if (wnd->undo != NULL)
        ((UNDOLOG *)wnd->undo)->open = FALSE;
}

/* ---- the history gone: a new text, or the window closing ---- */
void UndoClear(WINDOW wnd)
{
    UNDOLOG *u = wnd->undo;
    if (CompareOn)
        CompareCleared(wnd);  /* (a new text: matched again whole) */
    if (holdwnd == wnd) {
        free(holdtext);
        holdwnd = NULL;
    }
    if (u != NULL) {
        if (u->buf != NULL)
            free(u->buf);
        free(u);
        wnd->undo = NULL;
    }
}

BOOL CanUndo(WINDOW wnd)
{
    UNDOLOG *u = wnd->undo;
    return u != NULL && u->steps != 0;
}

BOOL CanRedo(WINDOW wnd)
{
    UNDOLOG *u = wnd->undo;
    return u != NULL && u->rbot != u->size;
}

/* ---- after Undo or Redo: the lines, and whether the text is as saved ---- */
static void applied(WINDOW wnd, UNDOLOG *u)
{
    u->last = NONE;
    u->open = FALSE;
    BuildTextPointers(wnd);
    wnd->TextChanged = !(u->hassaved && u->saved == u->depth);
}

/* ---- Undo: the last step taken back, its records into the redo records ---- */
BOOL UndoStep(WINDOW wnd)
{
    UNDOLOG *u = wnd->undo;
    unsigned at, steplen, start, len, rl, pos, held, put, flags, tlen, i;
    unsigned long need = 0;
    unsigned char *r, *q;
    int info[6] = {0, 0, 0, 0, 0, 0};
    BOOL keep = TRUE;
    if (u == NULL || u->steps == 0 || holdwnd != NULL)
        return FALSE;
    if (!wnd->TextChanged) {
        u->saved = u->depth;
        u->hassaved = TRUE;
    }
    /* the step's records, and the room their redo records will take */
    at = u->top;
    do {
        at -= get16(u->buf + at - TRAIL);
        r = u->buf + at;
        need += HDR + ((r[R_FLAGS] & F_STEP) ? INFO : 0) + get16(r + R_PUT) + TRAIL;
    } while (!(r[R_FLAGS] & F_STEP));
    steplen = u->top - at;
    if (need > LOGMAX || !room(u, (unsigned)need, FALSE, 1)) {
        /* no room to redo it: the redo records go, and if that isn't enough it can't be redone */
        dropredo(u);
        keep = need <= LOGMAX && room(u, (unsigned)need, FALSE, 1);
    }
    start = u->top - steplen;
    tlen = strlen((char *)wnd->text);
    undoing = TRUE;
    while (u->top > start) {
        at = u->top - get16(u->buf + u->top - TRAIL);
        r = u->buf + at;
        flags = r[R_FLAGS];
        pos = get16(r + R_POS);
        held = get16(r + R_HELD);
        put = get16(r + R_PUT);
        len = HDR + ((flags & F_STEP) ? INFO : 0);
        if (flags & F_STEP)
            for (i = 0; i < 6; i++)
                info[i] = (short)get16(r + HDR + 2*i);
        if (keep) {
            /* the redo record: the bytes this takes out of the text */
            rl = len + put + TRAIL;
            q = u->buf + u->rbot - rl;
            put16(q + R_POS, pos);
            put16(q + R_HELD, put);
            put16(q + R_PUT, held);
            q[R_FLAGS] = flags & F_STEP;
            if (flags & F_STEP)
                memmove(q + HDR, r + HDR, INFO);
            memmove(q + len, wnd->text + pos, put);
            put16(q + len + put, rl);
            u->rbot -= rl;
        }
        if ((flags & F_REV) && held > 1) {
            unsigned char *a = r + len, *b = a + held - 1, t;
            while (a < b) {
                t = *a;
                *a++ = *b;
                *b-- = t;
            }
        }
        if (CompareOn)
            CompareTouched(wnd, pos, put, held);
        tlen = splice(wnd, tlen, pos, put, r + len, held);
        u->top = at;
    }
    undoing = FALSE;
    u->steps--;
    u->depth--;
    applied(wnd, u);
    /* the cursor and the block as they were before the step */
#ifndef UNDO_HOST
    putinfo(wnd, info);
#endif
    wnd->CurrLine = info[0];
    wnd->CurrCol = info[1];
    wnd->BlkBegLine = info[2];
    wnd->BlkBegCol = info[3];
    wnd->BlkEndLine = info[4];
    wnd->BlkEndCol = info[5];
    showcursor(wnd);
    return TRUE;
}

/* ---- Redo: the step undone last made again, its records back into the undo records ---- */
BOOL RedoStep(WINDOW wnd)
{
    UNDOLOG *u = wnd->undo;
    unsigned at, steplen, end, len, ul, pos, held, put, flags, tlen, endpos = 0;
    unsigned long need = 0;
    unsigned char *r, *q;
    char *lp, *nl;
    BOOL keep = TRUE;
    if (u == NULL || u->rbot == u->size || holdwnd != NULL)
        return FALSE;
    if (!wnd->TextChanged) {
        u->saved = u->depth;
        u->hassaved = TRUE;
    }
    /* the step's records: the first redo record, and those after it up to the next step's */
    at = u->rbot;
    do {
        q = u->buf + at;
        need += HDR + ((q[R_FLAGS] & F_STEP) ? INFO : 0) + get16(q + R_PUT) + TRAIL;
        at += reclen(q);
    } while (at < u->size && !(u->buf[at + R_FLAGS] & F_STEP));
    steplen = at - u->rbot;
    if (need > LOGMAX || !room(u, (unsigned)need, FALSE, 0)) {
        /* no room to undo it again: it can't be, nor anything before it */
        u->top = u->steps = 0;
        if (u->hassaved && u->saved <= u->depth)
            u->hassaved = FALSE;
        keep = FALSE;
    }
    end = u->rbot + steplen;
    tlen = strlen((char *)wnd->text);
    undoing = TRUE;
    while (u->rbot < end) {
        q = u->buf + u->rbot;
        flags = q[R_FLAGS];
        pos = get16(q + R_POS);
        held = get16(q + R_HELD);
        put = get16(q + R_PUT);
        len = HDR + ((flags & F_STEP) ? INFO : 0);
        if (keep) {
            /* the undo record again: the bytes this takes out of the text, the step's cursor */
            ul = len + put + TRAIL;
            r = u->buf + u->top;
            put16(r + R_POS, pos);
            put16(r + R_HELD, put);
            put16(r + R_PUT, held);
            r[R_FLAGS] = flags & F_STEP;
            if (flags & F_STEP)
                memmove(r + HDR, q + HDR, INFO);
            memmove(r + len, wnd->text + pos, put);
            put16(r + len + put, ul);
            u->top += ul;
        }
        if (CompareOn)
            CompareTouched(wnd, pos, put, held);
        tlen = splice(wnd, tlen, pos, put, q + len, held);
        endpos = pos + held;
        u->rbot += len + held + TRAIL;
    }
    undoing = FALSE;
    if (keep)
        u->steps++;
    u->depth++;
    applied(wnd, u);
    /* the cursor at the end of what it made again, no block */
    ClearTextBlock(wnd);
    wnd->CurrLine = wnd->CurrCol = 0;
    if (wnd->wlines > 0) {
        wnd->CurrLine = TextLineNumber(wnd, (char *)wnd->text + endpos);
        lp = (char *)TextLine(wnd, wnd->CurrLine);
        wnd->CurrCol = (int)((char *)wnd->text + endpos - lp);
        if ((nl = strchr(lp, '\n')) != NULL && wnd->CurrCol > (int)(nl - lp))
            wnd->CurrCol = (int)(nl - lp);
    }
    showcursor(wnd);
    return TRUE;
}

/* ---- a change to the text from old to new, as one step of what differs: the bytes the two begin and end with
        alike left out ---- */
static BOOL differ(WINDOW wnd, unsigned char *ot, unsigned char *nt, int *info)
{
    unsigned olen = strlen((char *)ot), nlen = strlen((char *)nt), pre = 0, suf = 0;
    while (pre < olen && pre < nlen && ot[pre] == nt[pre])
        pre++;
    while (suf < olen - pre && suf < nlen - pre && ot[olen-1-suf] == nt[nlen-1-suf])
        suf++;
    if (pre == olen && pre == nlen) {
        record(wnd, 0, 0, 0, UK_OTHER, 0, ot, info);  /* (nothing differs: a save before it noted) */
        return FALSE;
    }
    UndoBreak(wnd);
    record(wnd, pre, olen - pre - suf, nlen - pre - suf, UK_OTHER, 0, ot + pre, info);
    UndoBreak(wnd);
    return TRUE;
}

/* ---- the whole text replaced by the program (Basic's sort and Renumber): one step, not a new history ---- */
void UndoSetText(WINDOW wnd, char *nt)
{
    unsigned olen = strlen((char *)wnd->text);
    if (!differ(wnd, wnd->text, (unsigned char *)nt, NULL))
        return;
    if (CompareOn)
        CompareCleared(wnd);
    undoing = TRUE;
    splice(wnd, olen, 0, olen, (unsigned char *)nt, strlen(nt));
    undoing = FALSE;
    BuildTextPointers(wnd);
    wnd->TextChanged = TRUE;
}

/* ---- a change to much of the text begins (Replace's "replace every match"): the text kept as it is, and nothing
        recorded until UndoHeld ---- */
void UndoHold(WINDOW wnd)
{
    if (holdwnd != NULL || !isMultiLine(wnd))
        return;
    holdtext = DFmalloc(strlen((char *)wnd->text) + 1);
    strcpy((char *)holdtext, (char *)wnd->text);
    getinfo(wnd, holdinfo);
    holdchanged = wnd->TextChanged;
    holdwnd = wnd;
}

/* ---- ... and ends: one step, of what differs from the text kept ---- */
void UndoHeld(WINDOW wnd)
{
    BOOL changed;
    if (holdwnd != wnd)
        return;
    holdwnd = NULL;
    changed = wnd->TextChanged;
    wnd->TextChanged = holdchanged;
    differ(wnd, holdtext, wnd->text, holdinfo);
    wnd->TextChanged = changed;
    free(holdtext);
    holdtext = NULL;
}
