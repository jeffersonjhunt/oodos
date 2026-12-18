/* ------------- arrange.c ------------ */
/* (the OO-2's port, hw/future/dflat-compare.md, section 1) The Window menu's Tile side by side, Tile stacked and
   Cascade, and the row of minimized windows' icons: new, written for OODOS, under the repository's MIT licence
   (NOTICE).

   The document windows are the application window's children but its menu bar and status bar. The commands place
   them once, in the application window's client area (78 x 27 cells when it fills the screen); nothing is kept as a
   mode, and a window opened afterwards opens as the program opens it.

   Minimized windows stay icons, lined up along the bottom of the client area, right to left, as many to a row as fit
   (seven at 78 columns); the windows are placed in the rows above them. A minimized window's icon takes the first
   free place in that row (IconPlace, normal.c's PositionIcon), so no two icons lie on one another.

   The Window menu (applicat.c's PrepWindowMenu) finds its slots by their commands (WindowMenuSlots), so a program
   puts these commands above them; they are dim with fewer than two windows (PrepArrangeItems).

   Tiling: the windows that aren't minimized, the active one first, then the others from front to back, in a grid
   (below) whose tiles are never smaller than 24 x 4 cells of text; past that, or past 12, the rest are left as they
   are, behind. A maximized window is restored first, and each tile becomes its window's restored place, so Maximize
   then Restore brings it back to its tile. Tiles have no shadow, as a maximized window has none, so neighbours don't
   overlap. Columns share the width and rows the height; a remainder goes to the last column or row, and a short last
   row's (or column's) windows share it.

     windows  side by side             stacked
     1        the whole area           the same
     2, 3     2, 3 columns             2, 3 rows
     4        2 x 2                    the same
     5, 6     3 columns, 2 rows        2 columns, 3 rows
     7-9      3 x 3                    as side by side
     10-12    3 columns, 4 rows        as side by side

   Cascade: every window that isn't minimized, the same size, each a row down and two columns right of the one behind
   it, the active one in front, with its shadow; past 8 the series starts again at the top left. */

#include "dflat.h"

#define MAXTILES  12
#define CASCADES  8
#define MINWIDTH  26   /* a tile's window: 24 columns of text and its frame */
#define MINHEIGHT 6    /* 4 rows of text and its frame */

/* The Window menu's slots, found by their commands, so that a program may put items above them: the first ID_WINDOW's
   index, and Close all's and More Windows' in *closeall and *more; -1 if the menu lacks any of them. */
int WindowMenuSlots(struct Menu *mnu, int *closeall, int *more)
{
    int i, first = -1, id;
    *closeall = *more = -1;
    for (i = 0; i < MAXSELECTIONS; i++)    {
        id = mnu->Selections[i].ActionId;
        if (id == ID_CLOSEALL && *closeall < 0)
            *closeall = i;
        else if (id == ID_WINDOW && first < 0)
            first = i;
        else if (id == ID_MOREWINDOWS && *more < 0)
            *more = i;
    }
    return *closeall < 0 || *more < 0 ? -1 : first;
}

/* The Window menu's items above Close all (at `closeall`), with `listed` windows: the separator just above it goes
   with it when there are none, and Tile and Cascade are dim with fewer than two. */
void PrepArrangeItems(struct Menu *mnu, int closeall, int listed)
{
    struct PopDown *pd = mnu->Selections;
    int i, id;
    if (closeall > 0 && pd[closeall - 1].ActionId == 0 && (pd[closeall - 1].SelectionTitle == NULL ||
            *pd[closeall - 1].SelectionTitle == (unsigned char) *SEPCHAR))
        pd[closeall - 1].SelectionTitle = listed ? SEPCHAR : NULL;
    for (i = 0; i < closeall; i++)    {
        id = pd[i].ActionId;
        if (id == ID_TILESIDE || id == ID_TILESTACK || id == ID_CASCADE)    {
            if (listed >= 2)
                pd[i].Attrib &= ~INACTIVE;
            else
                pd[i].Attrib |= INACTIVE;
        }
    }
    PrepCompareItems(mnu, closeall, listed);
}

/* A document window of the application window: its child, not the menu bar or status bar, shown, not closing. */
static BOOL isDocument(WINDOW wnd)
{
    return !isHidden(wnd) && GetClass(wnd) != MENUBAR && GetClass(wnd) != STATUSBAR &&
           wnd->condition != ISCLOSING;
}

/* The document windows, minimized or not. */
int DocumentWindows(WINDOW app)
{
    int n = 0;
    WINDOW wnd;
    for (wnd = FirstWindow(app); wnd != NULL; wnd = NextWindow(wnd))
        if (isDocument(wnd))
            n++;
    return n;
}

/* The icon row: how many icons a row holds (at least one) and how many rows the client area has room for. */
static int IconsAcross(RECT ca)
{
    int n = RectWidth(ca) / ICONWIDTH;
    return n < 1 ? 1 : n;
}

/* The area above the icons' rows in client area ca. (oodos#136) Its bottom no higher than its top: more rows of icons
   than the area has (some 60 minimized windows at 80 columns) took it below its top, and could take it below 0, which
   a RECTCOORD doesn't hold (rect.h); at its top it is still too small for a tile, as it was. */
static RECT AboveIcons(RECT ca, int icons)
{
    RECT a = ca;
    int bt = RectBottom(ca) - ((icons + IconsAcross(ca) - 1) / IconsAcross(ca)) * ICONHEIGHT;
    RectBottom(a) = bt < RectTop(ca) ? RectTop(ca) : bt;
    return a;
}

/* Icon place k: from the bottom right of the client area, right to left, then a row up. Past the room, the first. */
static RECT IconRect(RECT ca, int k)
{
    RECT rc;
    int across = IconsAcross(ca), row = k / across;
    if (row >= RectHeight(ca) / ICONHEIGHT)
        row = k = 0;
    RectRight(rc) = RectRight(ca) - (k % across) * ICONWIDTH;
    RectLeft(rc) = RectRight(rc) - ICONWIDTH + 1;
    RectBottom(rc) = RectBottom(ca) - row * ICONHEIGHT;
    RectTop(rc) = RectBottom(rc) - ICONHEIGHT + 1;
    return rc;
}

/* The place for wnd's icon as it is minimized: the first in the row that no other minimized sibling's icon covers. */
RECT IconPlace(WINDOW wnd)
{
    WINDOW pwnd = GetParent(wnd), cwnd;
    RECT ca, rc;
    int k, places;
    ca = ClientRect(pwnd);
    places = IconsAcross(ca) * (RectHeight(ca) / ICONHEIGHT);
    for (k = 0; k < places; k++)    {
        rc = IconRect(ca, k);
        for (cwnd = FirstWindow(pwnd); cwnd != NULL; cwnd = NextWindow(cwnd))
            if (cwnd != wnd && cwnd->condition == ISMINIMIZED &&
                    ValidRect(subRectangle(WindowRect(cwnd), rc)))
                break;
        if (cwnd == NULL)
            return rc;
    }
    return IconRect(ca, 0);
}

/* The grid for n tiles: `per` windows in each full line and `lines` lines; the lines are rows, or columns if `down`. */
struct grid {
    int n, per, lines;
    BOOL down;
};

static void Grid(struct grid *g, int n, BOOL stacked)
{
    g->n = n;
    g->down = stacked && (n == 2 || n == 3 || n == 5 || n == 6);
    if (g->down)    {
        g->per = n < 5 ? n : 3;
        g->lines = n < 5 ? 1 : 2;
    }
    else    {
        g->per = n == 1 ? 1 : n == 2 || n == 4 ? 2 : 3;
        g->lines = (n + g->per - 1) / g->per;
    }
}

/* One span of `len` cells from `from`, cut in `parts`: part i's first and last cell (the remainder to the last). */
static void Span(int from, int len, int parts, int i, RECTCOORD *first, RECTCOORD *last)
{
    int each = len / parts;
    *first = from + i * each;
    *last = i == parts - 1 ? from + len - 1 : *first + each - 1;
}

/* Tile i of grid g in area a. */
static RECT TileRect(struct grid *g, RECT a, int i)
{
    RECT rc;
    int line = i / g->per, inLine = line == g->lines - 1 ? g->n - g->per * (g->lines - 1) : g->per;
    if (g->down)    {
        Span(RectLeft(a), RectWidth(a), g->lines, line, &RectLeft(rc), &RectRight(rc));
        Span(RectTop(a), RectHeight(a), inLine, i % g->per, &RectTop(rc), &RectBottom(rc));
    }
    else    {
        Span(RectTop(a), RectHeight(a), g->lines, line, &RectTop(rc), &RectBottom(rc));
        Span(RectLeft(a), RectWidth(a), inLine, i % g->per, &RectLeft(rc), &RectRight(rc));
    }
    return rc;
}

/* The grid for n tiles, stacked or not, has no tile smaller than the rule in area a. */
static BOOL Fits(int n, BOOL stacked, RECT a)
{
    struct grid g;
    int across, high;
    Grid(&g, n, stacked);
    across = g.down ? g.lines : g.per;
    high = g.down ? g.per : g.lines;
    return RectWidth(a) / across >= MINWIDTH && RectHeight(a) / high >= MINHEIGHT;
}

/* The active document window (the one holding the focus), or else the frontmost; not a minimized one. */
static WINDOW ActiveDocument(WINDOW app)
{
    WINDOW wnd = inFocus;
    while (wnd != NULL && GetParent(wnd) != app)
        wnd = GetParent(wnd);
    if (wnd != NULL && isDocument(wnd) && wnd->condition != ISMINIMIZED)
        return wnd;
    for (wnd = LastWindow(app); wnd != NULL; wnd = PrevWindow(wnd))
        if (isDocument(wnd) && wnd->condition != ISMINIMIZED)
            return wnd;
    return NULL;
}

/* The i'th window in tiling's order: the active one, then the others from front to back. */
static WINDOW TileOrder(WINDOW app, WINDOW act, int i)
{
    WINDOW wnd;
    if (i == 0)
        return act;
    for (wnd = LastWindow(app); wnd != NULL; wnd = PrevWindow(wnd))
        if (wnd != act && isDocument(wnd) && wnd->condition != ISMINIMIZED && --i == 0)
            break;
    return wnd;
}

/* A window to rc, restored if it was maximized, with or without its shadow. */
static void Place(WINDOW wnd, RECT rc, BOOL shadow)
{
    if (wnd->condition == ISMAXIMIZED)    {
        /* as RESTORE does, but to rc rather than to where it was */
        wnd->oldcondition = ISMAXIMIZED;
        wnd->condition = ISRESTORED;
        if (wnd->restored_attrib != 0)
            wnd->attrib = (wnd->restored_attrib & ~VISIBLE) | (wnd->attrib & VISIBLE);
        wnd->restored_attrib = 0;
    }
    if (shadow)
        AddAttribute(wnd, SHADOW);
    else
        ClearAttribute(wnd, SHADOW);
    wnd->wasCleared = FALSE;
    SendMessage(wnd, MOVE, RectLeft(rc), RectTop(rc));
    SendMessage(wnd, SIZE, RectRight(rc), RectBottom(rc));
}

/* Compare's two windows (compare.c) side by side, the first on the left, restored if minimized or maximized, in the
   area above the icons; the other windows left as they are, behind them. */
void ArrangePair(WINDOW app, WINDOW a, WINDOW b)
{
    WINDOW wnd;
    RECT ca, ar;
    struct grid g;
    int icons = 0;
    if (a->condition == ISMINIMIZED)
        SendMessage(a, RESTORE, 0, 0);
    if (b->condition == ISMINIMIZED)
        SendMessage(b, RESTORE, 0, 0);
    ca = ClientRect(app);
    for (wnd = FirstWindow(app); wnd != NULL; wnd = NextWindow(wnd))
        if (isDocument(wnd) && wnd->condition == ISMINIMIZED)
            icons++;
    ar = icons ? AboveIcons(ca, icons) : ca;
    Grid(&g, 2, FALSE);
    SendMessage(app, HIDE_WINDOW, 0, 0);
    Place(a, TileRect(&g, ar, 0), FALSE);
    Place(b, TileRect(&g, ar, 1), FALSE);
    SendMessage(app, SHOW_WINDOW, 0, 0);
    SendMessage(b, SETFOCUS, TRUE, 0);
    SendMessage(a, SETFOCUS, TRUE, 0);
}

/* Window, Tile side by side (ID_TILESIDE), Tile stacked (ID_TILESTACK) or Cascade (ID_CASCADE). By Shift+F4
   (`toggle`), side by side when the windows are already so is stacked. */
void ArrangeWindows(WINDOW app, int how, BOOL toggle)
{
    WINDOW wnd, act;
    RECT ca, a, rc, wr;
    int n = 0, icons = 0, k, i;
    struct grid g;

    if (DocumentWindows(app) < 2)    {
        beep();
        return;
    }
    act = ActiveDocument(app);
    ca = ClientRect(app);
    for (wnd = FirstWindow(app); wnd != NULL; wnd = NextWindow(wnd))
        if (isDocument(wnd))    {
            if (wnd->condition == ISMINIMIZED)
                icons++;
            else
                n++;
        }
    /* the area above the icons' rows */
    a = icons ? AboveIcons(ca, icons) : ca;

    /* how many tiles fit, and by Shift+F4 a second time, stacked */
    k = n < MAXTILES ? n : MAXTILES;
    if (how != ID_CASCADE)    {
        while (k > 0 && !Fits(k, how == ID_TILESTACK, a))
            k--;
        if (toggle && k > 0)    {
            Grid(&g, k, FALSE);
            for (i = 0; i < k; i++)    {
                rc = TileRect(&g, a, i);
                wnd = TileOrder(app, act, i);
                wr = WindowRect(wnd);
                if (wnd->condition != ISRESTORED || RectLeft(wr) != RectLeft(rc) ||
                        RectTop(wr) != RectTop(rc) || RectRight(wr) != RectRight(rc) ||
                        RectBottom(wr) != RectBottom(rc))
                    break;
            }
            if (i == k)    {
                how = ID_TILESTACK;
                while (k > 0 && !Fits(k, TRUE, a))
                    k--;
            }
        }
    }

    /* everything placed while the application window is hidden, then shown once */
    SendMessage(app, HIDE_WINDOW, 0, 0);
    i = 0;
    for (wnd = FirstWindow(app); wnd != NULL; wnd = NextWindow(wnd))
        if (isDocument(wnd) && wnd->condition == ISMINIMIZED)    {
            rc = IconRect(ca, i++);
            SendMessage(wnd, MOVE, RectLeft(rc), RectTop(rc));
        }
    if (how == ID_CASCADE)    {
        /* back to front, the active window last; k windows in a series */
        int w, h;
        WINDOW next = FirstWindow(app);
        k = n < CASCADES ? n : CASCADES;
        while (k > 1 && (RectWidth(a) - 2 * (k - 1) - 1 < MINWIDTH || RectHeight(a) - (k - 1) - 1 < MINHEIGHT))
            k--;
        w = RectWidth(a) - 2 * (k - 1) - 1;
        h = RectHeight(a) - (k - 1) - 1;
        if (w >= MINWIDTH && h >= MINHEIGHT)
            for (i = 0; i < n; i++)    {
                if (i == n - 1)
                    wnd = act;
                else    {
                    while (next == act || !isDocument(next) || next->condition == ISMINIMIZED)
                        next = NextWindow(next);
                    wnd = next;
                    next = NextWindow(next);
                }
                RectLeft(rc) = RectLeft(a) + 2 * (i % k);
                RectTop(rc) = RectTop(a) + i % k;
                RectRight(rc) = RectLeft(rc) + w - 1;
                RectBottom(rc) = RectTop(rc) + h - 1;
                Place(wnd, rc, TRUE);
            }
    }
    else if (k > 0)    {
        Grid(&g, k, how == ID_TILESTACK);
        for (i = 0; i < k; i++)
            Place(TileOrder(app, act, i), TileRect(&g, a, i), FALSE);
    }
    SendMessage(app, SHOW_WINDOW, 0, 0);
    if (act != NULL)
        SendMessage(act, SETFOCUS, TRUE, 0);
}
