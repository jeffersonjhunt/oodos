/* ---------------- search.c ------------- */
#include "dflat.h"

extern DBOX SearchTextDB;
extern DBOX ReplaceTextDB;
static int CheckCase = TRUE;
static int Replacing = FALSE;
static int lastsize;
#ifdef OODOS2
/* (the OO-2's port) the dialogs' "Wrap around", on at first and kept for
   the session as Match case is */
static int WrapAround = TRUE;
#endif

/* - case-insensitive, white-space-normalized char compare - */
static BOOL SearchCmp(int a, int b)
{
    if (b == '\n')
        b = ' ';
    if (CheckCase)
        return a != b;
    return tolower(a) != tolower(b);
}

/* ----- replace a matching block of text ----- */
static void replacetext(WINDOW wnd, char *cp1, DBOX *db)
{
    char *cr = GetEditBoxText(db, ID_REPLACEWITH);
    char *cp = GetEditBoxText(db, ID_SEARCHFOR);
    int oldlen = strlen(cp); /* length of text being replaced */
    int newlen = strlen(cr); /* length of replacing text      */
    int dif;
	lastsize = newlen;
#ifdef OODOS2
	/* (the OO-2's port, hw/future/undo.md) recorded for Undo */
	UndoChange(wnd, (unsigned)(cp1 - (char *)wnd->text), oldlen, newlen, UK_OTHER);
#endif
    if (oldlen < newlen)    {
        /* ---- new text expands text size ---- */
        dif = newlen-oldlen;
        if (wnd->textlen < strlen(wnd->text)+dif)    {
            /* ---- need to reallocate the text buffer ---- */
            int offset = (int)((unsigned char *)cp1-wnd->text);
            wnd->textlen += dif;
            wnd->text = DFrealloc(wnd->text, wnd->textlen+2);
            cp1 = wnd->text + offset;
        }
        memmove(cp1+dif, cp1, strlen(cp1)+1);
    }
    else if (oldlen > newlen)    {
        /* ---- new text collapses text size ---- */
        dif = oldlen-newlen;
        memmove(cp1, cp1+dif, strlen(cp1)+1);
    }
    strncpy(cp1, cr, newlen);
}

#ifdef OODOS2
/* (the OO-2's port) a search that wraps around: from the cursor (past the
   last hit, with incr) to the end, then, with "Wrap around" on, from the top
   back to where it began. The wrapped part takes only a match that begins
   before that place, so one that spans it is found once; and with "replace
   every match", only one that ends before the first replacement made below
   it, so no replacement's text is searched again. A replacement's text is
   stepped over, and the place where it began moves with the text before it.
   When the match found, or a replacement made, is in the wrapped part, the
   status bar says so. With the box off it does as D-Flat did. */
static void SearchTextBox(WINDOW wnd, int incr)
{
    char *s1, *s2 = NULL, *cp1, *text;
    DBOX *db = Replacing ? &ReplaceTextDB : &SearchTextDB;
    char *cp = GetEditBoxText(db, ID_SEARCHFOR);
    BOOL rpl, FoundOne = FALSE, wrapped = FALSE, round = FALSE;
    BOOL guarded = FALSE;
    unsigned at, end, len, begin, guard = 0;
    int dif;

    if (cp == NULL || *cp == '\0')    {
        MessageBox("Search/Replace Text", "No match found");
        return;
    }
    rpl = Replacing ? CheckBoxSetting(&ReplaceTextDB, ID_REPLACEALL) : FALSE;
    for (len = 0; cp[len] && cp[len] != '\n'; len++)
        ;
    text = (char *) wnd->text;
    end = strlen(text);
    at = (unsigned)((char *) CurrChar - text);
    if (incr)
        at += lastsize;     /* start past the last hit */
    if (at > end)
        at = end;
    begin = at;             /* where the search began */
    for (;;)    {
        /* --- compare at each character position --- */
        unsigned stop = end;
        if (TextBlockMarked(wnd))    {
            ClearTextBlock(wnd);
            SendMessage(wnd, PAINT, 0, 0);
        }
        if (round)  {
            stop = begin;
            if (guarded && (guard < len || guard - len + 1 < stop))
                stop = guard < len ? 0 : guard - len + 1;
        }
        cp1 = text + at;
        for (; at < stop; at++, cp1++)    {
            s1 = cp;
            s2 = cp1;
            while (*s1 && *s1 != '\n')    {
                if (SearchCmp(*s1, *s2))
                    break;
                s1++, s2++;
            }
            if (*s1 == '\0' || *s1 == '\n')
                break;
        }
        if (at >= stop)    {
            if (round || !WrapAround || begin == 0)
                break;
            round = TRUE;   /* on from the top */
            at = 0;
            continue;
        }
        /* ----- match at *cp1 ------- */
        FoundOne = TRUE;
        if (round)
            wrapped = TRUE;

        /* mark a block at beginning of matching text */
        wnd->BlkEndLine = TextLineNumber(wnd, s2);
        wnd->BlkBegLine = TextLineNumber(wnd, cp1);
        if (wnd->BlkEndLine < wnd->BlkBegLine)
            wnd->BlkEndLine = wnd->BlkBegLine;
        wnd->BlkEndCol =
            (int)((unsigned char *)s2 - TextLine(wnd, wnd->BlkEndLine));
        wnd->BlkBegCol =
            (int)((unsigned char *)cp1 - TextLine(wnd, wnd->BlkBegLine));

        /* position the cursor at the matching text */
        wnd->CurrCol = wnd->BlkBegCol;
        wnd->CurrLine = wnd->BlkBegLine;
        wnd->WndRow = wnd->CurrLine - wnd->wtop;

        /* -- remember the size of the matching text -- */
        lastsize = strlen(cp);

        /* align the window scroll to matching text */
        if (WndCol > ClientWidth(wnd)-1)
            wnd->wleft = wnd->CurrCol;
        if (wnd->WndRow > ClientHeight(wnd)-1)    {
            wnd->wtop = wnd->CurrLine;
            wnd->WndRow = 0;
        }

        SendMessage(wnd, PAINT, 0, 0);
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);

        if (Replacing)    {
            if (rpl || YesNoBox("Replace the text?"))  {
                replacetext(wnd, cp1, db);
                wnd->TextChanged = TRUE;
                BuildTextPointers(wnd);
                if (rpl)    {
                    dif = lastsize - (int) strlen(cp);
                    if (round)  {
                        /* the text from here on moved */
                        begin += dif;
                        guard += dif;
                    }
                    else if (!guarded)  {
                        guarded = TRUE;
                        guard = at;
                    }
                    at += lastsize; /* past the replacement */
                    text = (char *) wnd->text;
                    end = strlen(text);
                    continue;
                }
            }
            ClearTextBlock(wnd);
            SendMessage(wnd, PAINT, 0, 0);
        }
        break;
    }
    if (!FoundOne)
        MessageBox("Search/Replace Text", "No match found");
    else if (wrapped && ApplicationWindow != NULL)
        SendMessage(ApplicationWindow, ADDSTATUS,
            (PARAM) "Search wrapped to the top", 0);
}
#else
/* ------- search for the occurrance of a string ------- */
static void SearchTextBox(WINDOW wnd, int incr)
{
    char *s1 = NULL, *s2, *cp1;
    DBOX *db = Replacing ? &ReplaceTextDB : &SearchTextDB;
    char *cp = GetEditBoxText(db, ID_SEARCHFOR);
    BOOL rpl = TRUE, FoundOne = FALSE;

    while (rpl == TRUE && cp != NULL && *cp)    {
        rpl = Replacing ?
                CheckBoxSetting(&ReplaceTextDB, ID_REPLACEALL) :
                FALSE;
        if (TextBlockMarked(wnd))    {
            ClearTextBlock(wnd);
            SendMessage(wnd, PAINT, 0, 0);
        }
        /* search for a match starting at cursor position */
        cp1 = CurrChar;
        if (incr)
            cp1 += lastsize;    /* start past the last hit */
        /* --- compare at each character position --- */
        while (*cp1)    {
            s1 = cp;
            s2 = cp1;
            while (*s1 && *s1 != '\n')    {
                if (SearchCmp(*s1, *s2))
                    break;
                s1++, s2++;
            }
            if (*s1 == '\0' || *s1 == '\n')
                break;
            cp1++;
        }
        if (s1 != NULL && (*s1 == 0 || *s1 == '\n'))    {
            /* ----- match at *cp1 ------- */
            FoundOne = TRUE;

            /* mark a block at beginning of matching text */
            wnd->BlkEndLine = TextLineNumber(wnd, s2);
            wnd->BlkBegLine = TextLineNumber(wnd, cp1);
            if (wnd->BlkEndLine < wnd->BlkBegLine)
                wnd->BlkEndLine = wnd->BlkBegLine;
            wnd->BlkEndCol =
                (int)((unsigned char *)s2 - TextLine(wnd, wnd->BlkEndLine));
            wnd->BlkBegCol =
                (int)((unsigned char *)cp1 - TextLine(wnd, wnd->BlkBegLine));

            /* position the cursor at the matching text */
            wnd->CurrCol = wnd->BlkBegCol;
            wnd->CurrLine = wnd->BlkBegLine;
            wnd->WndRow = wnd->CurrLine - wnd->wtop;

			/* -- remember the size of the matching text -- */
			lastsize = strlen(cp);

            /* align the window scroll to matching text */
            if (WndCol > ClientWidth(wnd)-1)
                wnd->wleft = wnd->CurrCol;
            if (wnd->WndRow > ClientHeight(wnd)-1)    {
                wnd->wtop = wnd->CurrLine;
                wnd->WndRow = 0;
            }

            SendMessage(wnd, PAINT, 0, 0);
            SendMessage(wnd, KEYBOARD_CURSOR,
                WndCol, wnd->WndRow);

            if (Replacing)    {
                if (rpl || YesNoBox("Replace the text?"))  {
                    replacetext(wnd, cp1, db);
                    wnd->TextChanged = TRUE;
                    BuildTextPointers(wnd);
                	if (rpl)    {
                    	incr = TRUE;
                    	continue;
                	}
                }
                ClearTextBlock(wnd);
                SendMessage(wnd, PAINT, 0, 0);
            }
            return;
        }
        break;
    }
    if (!FoundOne)
        MessageBox("Search/Replace Text", "No match found");
}
#endif

#ifdef OODOS2
/* (the OO-2's port) the dialog's "Wrap around" box set as the session has
   it, before the dialog opens; OK keeps what it was left at */
static void WrapBox(DBOX *db)
{
    ControlSetting(db, ID_WRAPAROUND, CHECKBOX, WrapAround ? ON : OFF);
}

/* (the OO-2's port, hw/future/undo.md) a search, and with "replace every
   match" one step of Undo for all of them: the text kept as it was and the
   matches not recorded, then one record of what differs */
static void ReplaceAllHeld(WINDOW wnd, int incr)
{
    BOOL all = Replacing && CheckBoxSetting(&ReplaceTextDB, ID_REPLACEALL);
    if (all)
        UndoHold(wnd);
    SearchTextBox(wnd, incr);
    if (all)
        UndoHeld(wnd);
}
#endif

/* ------- search for the occurrance of a string,
        replace it with a specified string ------- */
void ReplaceText(WINDOW wnd)
{
	Replacing = TRUE;
	lastsize = 0;
    if (CheckCase)
        SetCheckBox(&ReplaceTextDB, ID_MATCHCASE);
#ifdef OODOS2
    WrapBox(&ReplaceTextDB);
#endif
    if (DialogBox(NULL, &ReplaceTextDB, TRUE, NULL))    {
        CheckCase=CheckBoxSetting(&ReplaceTextDB,ID_MATCHCASE);
#ifdef OODOS2
        WrapAround = CheckBoxSetting(&ReplaceTextDB, ID_WRAPAROUND);
        ReplaceAllHeld(wnd, FALSE);
#else
        SearchTextBox(wnd, FALSE);
#endif
    }
}

/* ------- search for the first occurrance of a string ------ */
void SearchText(WINDOW wnd)
{
	Replacing = FALSE;
	lastsize = 0;
    if (CheckCase)
        SetCheckBox(&SearchTextDB, ID_MATCHCASE);
#ifdef OODOS2
    WrapBox(&SearchTextDB);
#endif
    if (DialogBox(NULL, &SearchTextDB, TRUE, NULL))    {
        CheckCase=CheckBoxSetting(&SearchTextDB,ID_MATCHCASE);
#ifdef OODOS2
        WrapAround = CheckBoxSetting(&SearchTextDB, ID_WRAPAROUND);
#endif
        SearchTextBox(wnd, FALSE);
    }
}

/* ------- search for the next occurrance of a string ------- */
void SearchNext(WINDOW wnd)
{
#ifdef OODOS2
    ReplaceAllHeld(wnd, TRUE);
#else
    SearchTextBox(wnd, TRUE);
#endif
}
