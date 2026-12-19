/* --------------------- video.c -------------------- */

#include "dflat.h"

BOOL ClipString;
static BOOL snowy;

#ifdef OODOS2
/* (the OO-2's port) the screen's cells are the port's (port/oo2screen.c):
   a cell is read and written by its byte offset, as vad() gives it */
#undef peek
#undef poke
#define peek(seg, off)       dfp_getcell(off)
#define poke(seg, off, c)    dfp_putcell(off, c)
/* (oodos#126) and the pointer isn't hidden round each cell, as the PC's
   mouse driver needed: the terminal draws it apart from the cells, and the
   port sends it once a pass, so hiding it and showing it again did nothing
   but take time (a few hundred cycles a cell, a frame's edge moved by the
   keyboard) */
#define hide_mousecursor()
#define show_mousecursor()
#endif

static unsigned video_address;
static int near vpeek(int far *vp);
static void near vpoke(int far *vp, int c);
void movefromscreen(void *bf, int offset, int len);
void movetoscreen(void *bf, int offset, int len);

/* -- read a rectangle of video memory into a save buffer -- */
void getvideo(RECT rc, void far *bf)
{
    int ht = RectBottom(rc)-RectTop(rc)+1;
    int bytes_row = (RectRight(rc)-RectLeft(rc)+1) * 2;
    unsigned vadr = vad(RectLeft(rc), RectTop(rc));
    hide_mousecursor();
    while (ht--)    {
		movefromscreen(bf, vadr, bytes_row);
        vadr += SCREENWIDTH*2;
        bf = (char far *)bf + bytes_row;
    }
    show_mousecursor();
}

/* -- write a rectangle of video memory from a save buffer -- */
void storevideo(RECT rc, void far *bf)
{
    int ht = RectBottom(rc)-RectTop(rc)+1;
    int bytes_row = (RectRight(rc)-RectLeft(rc)+1) * 2;
    unsigned vadr = vad(RectLeft(rc), RectTop(rc));
    hide_mousecursor();
    while (ht--)    {
		movetoscreen(bf, vadr, bytes_row);
        vadr += SCREENWIDTH*2;
        bf = (char far *)bf + bytes_row;
    }
    show_mousecursor();
}

/* -------- read a character of video memory ------- */
unsigned int GetVideoChar(int x, int y)
{
    int c;
    hide_mousecursor();
	if (snowy)
	    c = vpeek(MK_FP(video_address, vad(x,y)));
	else
	    c = peek(video_address, vad(x,y));
    show_mousecursor();
    return c;
}

/* -------- write a character of video memory ------- */
void PutVideoChar(int x, int y, int c)
{
    if (x < SCREENWIDTH && y < SCREENHEIGHT)    {
        hide_mousecursor();
		if (snowy)
	        vpoke(MK_FP(video_address, vad(x,y)), c);
		else
	        poke(video_address, vad(x,y), c);
        show_mousecursor();
    }
}

#ifdef OODOS2
/* (the OO-2's port, oodos#143) CharInView's rectangles kept for one window
   while its frame is drawn a character at a time (window.c's RepaintBorder):
   whether its ancestors are all shown, the client rectangles of those it is
   clipped to, and the later windows' rectangles, each clipped as CharInView
   clips it. They were found again for every character, some four
   ClientRects each. Nothing moves or hides a window while a frame is drawn,
   so each character's answer is the same. */
#define VC_MAX 16
static WINDOW vc_wnd;			/* the window kept for, or NULL */
static BOOL vc_shown;			/* it and its ancestors (clipped to) shown */
static BOOL vc_all;				/* and nothing hides any of the window */
static int vc_l, vc_t, vc_r, vc_b;	/* its ancestors' client rectangles' common part */
static int vc_n;				/* the later windows' rectangles: */
static int vc_ol[VC_MAX], vc_ot[VC_MAX], vc_or[VC_MAX], vc_ob[VC_MAX];
static int vc_wl, vc_wt, vc_wr, vc_wb;	/* the window and its shadow, */
static unsigned vc_ww, vc_wh;	/* less 1 wide and high */

/* Kept for wnd (TRUE), until EndView; FALSE if they are kept for another
   already, or there are more than VC_MAX later windows: CharInView as
   ever. */
BOOL BeginView(WINDOW wnd)
{
	WINDOW nwnd, pwnd;
	RECT rc;
	int i;

	if (vc_wnd != NULL)
		return FALSE;
	vc_n = 0;
	vc_l = vc_t = -0x7fff;
	vc_r = vc_b = 0x7fff;
	vc_shown = TestAttribute(wnd, VISIBLE) != 0;
    if (vc_shown && !TestAttribute(wnd, NOCLIP))    {
        WINDOW wnd1 = GetParent(wnd);
        while (wnd1 != NULL)    {
			if (!TestAttribute(wnd1, VISIBLE))	{
				vc_shown = FALSE;
				break;
			}
			rc = ClientRect(wnd1);
			if (RectLeft(rc) > vc_l)
				vc_l = RectLeft(rc);
			if (RectTop(rc) > vc_t)
				vc_t = RectTop(rc);
			if (RectRight(rc) < vc_r)
				vc_r = RectRight(rc);
			if (RectBottom(rc) < vc_b)
				vc_b = RectBottom(rc);
            wnd1 = GetParent(wnd1);
        }
    }
	for (nwnd = NextWindow(wnd); vc_shown && nwnd != NULL;
			nwnd = NextWindow(nwnd))	{
		if (isHidden(nwnd))
			continue;
		rc = WindowRect(nwnd);
		if (TestAttribute(nwnd, SHADOW))    {
			RectBottom(rc)++;
			RectRight(rc)++;
		}
		if (!TestAttribute(nwnd, NOCLIP))	{
			pwnd = nwnd;
			while (GetParent(pwnd))	{
				pwnd = GetParent(pwnd);
				rc = subRectangle(rc, ClientRect(pwnd));
			}
		}
		if (vc_n == VC_MAX)
			return FALSE;
		vc_ol[vc_n] = RectLeft(rc);
		vc_ot[vc_n] = RectTop(rc);
		vc_or[vc_n] = RectRight(rc);
		vc_ob[vc_n] = RectBottom(rc);
		vc_n++;
	}
	/* the window with its shadow, a column and a row more: all of it in
	   the common part and none of it under a later window, each of its
	   characters is in view if it is on the screen */
	vc_wl = GetLeft(wnd);
	vc_wt = GetTop(wnd);
	vc_wr = GetRight(wnd)+1;
	vc_wb = GetBottom(wnd)+1;
	vc_ww = vc_wr - vc_wl;
	vc_wh = vc_wb - vc_wt;
	vc_all = vc_shown && vc_wl >= vc_l && vc_wr <= vc_r &&
				vc_wt >= vc_t && vc_wb <= vc_b;
	for (i = 0; vc_all && i < vc_n; i++)
		if (vc_ol[i] <= vc_wr && vc_or[i] >= vc_wl &&
				vc_ot[i] <= vc_wb && vc_ob[i] >= vc_wt)
			vc_all = FALSE;
	vc_wnd = wnd;
	return TRUE;
}

void EndView(void)
{
	vc_wnd = NULL;
}

/* CharInView: by what BeginView kept for the window, or as ever
   (CharInView1, D-Flat's own) */
static BOOL CharInView1(WINDOW wnd, int x, int y);

BOOL CharInView(WINDOW wnd, int x, int y)
{
	int x1, y1, i;

	if (wnd != vc_wnd)
		return CharInView1(wnd, x, y);
	if (!vc_shown)
		return FALSE;
	x1 = GetLeft(wnd)+x;
	y1 = GetTop(wnd)+y;
	if (!vc_all || (unsigned) (x1 - vc_wl) > vc_ww ||
			(unsigned) (y1 - vc_wt) > vc_wh)	{
		if (x1 < vc_l || x1 > vc_r || y1 < vc_t || y1 > vc_b)
			return FALSE;
		for (i = 0; i < vc_n; i++)
			if (x1 >= vc_ol[i] && x1 <= vc_or[i] &&
					y1 >= vc_ot[i] && y1 <= vc_ob[i])
				return FALSE;
	}
	return (x1 < SCREENWIDTH && y1 < SCREENHEIGHT);
}
#define CharInView CharInView1
static
#endif

BOOL CharInView(WINDOW wnd, int x, int y)
{
	WINDOW nwnd = NextWindow(wnd);
	WINDOW pwnd;
	RECT rc;
    int x1 = GetLeft(wnd)+x;
    int y1 = GetTop(wnd)+y;

	if (!TestAttribute(wnd, VISIBLE))
		return FALSE;
    if (!TestAttribute(wnd, NOCLIP))    {
        WINDOW wnd1 = GetParent(wnd);
        while (wnd1 != NULL)    {
            /* --- clip character to parent's borders -- */
			if (!TestAttribute(wnd1, VISIBLE))
				return FALSE;
			if (!InsideRect(x1, y1, ClientRect(wnd1)))
                return FALSE;
            wnd1 = GetParent(wnd1);
        }
    }
	while (nwnd != NULL)	{
		if (!isHidden(nwnd) /* && !isAncestor(wnd, nwnd) */ )	{
			rc = WindowRect(nwnd);
    		if (TestAttribute(nwnd, SHADOW))    {
        		RectBottom(rc)++;
        		RectRight(rc)++;
    		}
			if (!TestAttribute(nwnd, NOCLIP))	{
				pwnd = nwnd;
				while (GetParent(pwnd))	{
					pwnd = GetParent(pwnd);
					rc = subRectangle(rc, ClientRect(pwnd));
				}
			}
			if (InsideRect(x1,y1,rc))
				return FALSE;
		}
		nwnd = NextWindow(nwnd);
	}
    return (x1 < SCREENWIDTH && y1 < SCREENHEIGHT);
}
#ifdef OODOS2
#undef CharInView
#endif

#ifdef OODOS2
/* (the OO-2's port) CharInView for a run of n characters of one row at once:
   vis[i] is what CharInView(wnd, x+i, y) gives, for i from 0 to n-1. The
   ancestors' client rectangles and the later windows' rectangles are found
   once for the run, not once for each character, which on the OO-2 took most
   of the time of a key typed in an edit box (the status bar's line, written
   clipped, was 70 calls of CharInView) */
static void RunInView(WINDOW wnd, int x, int y, int n, char *vis)
{
	WINDOW nwnd = NextWindow(wnd);
	WINDOW pwnd;
	RECT rc;
    int x1 = GetLeft(wnd)+x;
    int y1 = GetTop(wnd)+y;
	int lo = x1;				/* the columns still in view, lo to hi */
	int hi = x1+n-1;
	int a, b;

	memset(vis, 0, n);
	if (!TestAttribute(wnd, VISIBLE) || y1 >= SCREENHEIGHT)
		return;
	if (hi > SCREENWIDTH-1)
		hi = SCREENWIDTH-1;
    if (!TestAttribute(wnd, NOCLIP))    {
        WINDOW wnd1 = GetParent(wnd);
        while (wnd1 != NULL)    {
			if (!TestAttribute(wnd1, VISIBLE))
				return;
			rc = ClientRect(wnd1);
			if (!within(y1, RectTop(rc), RectBottom(rc)))
				return;
			if (lo < RectLeft(rc))
				lo = RectLeft(rc);
			if (hi > RectRight(rc))
				hi = RectRight(rc);
            wnd1 = GetParent(wnd1);
        }
    }
	if (lo > hi)
		return;
	memset(vis+(lo-x1), 1, hi-lo+1);
	while (nwnd != NULL)	{
		if (!isHidden(nwnd))	{
			rc = WindowRect(nwnd);
    		if (TestAttribute(nwnd, SHADOW))    {
        		RectBottom(rc)++;
        		RectRight(rc)++;
    		}
			if (!TestAttribute(nwnd, NOCLIP))	{
				pwnd = nwnd;
				while (GetParent(pwnd))	{
					pwnd = GetParent(pwnd);
					rc = subRectangle(rc, ClientRect(pwnd));
				}
			}
			if (within(y1, RectTop(rc), RectBottom(rc)))	{
				a = RectLeft(rc) < lo ? lo : RectLeft(rc);
				b = RectRight(rc) > hi ? hi : RectRight(rc);
				if (a <= b)
					memset(vis+(a-x1), 0, b-a+1);
			}
		}
		nwnd = NextWindow(nwnd);
	}
}
#endif

/* -------- write a character to a window ------- */
void wputch(WINDOW wnd, int c, int x, int y)
{
	if (CharInView(wnd, x, y))	{
		int ch = (c & 255) | (clr(foreground, background) << 8);
		int xc = GetLeft(wnd)+x;
		int yc = GetTop(wnd)+y;
        hide_mousecursor();
		if (snowy)
        	vpoke(MK_FP(video_address, vad(xc, yc)), ch);
		else
        	poke(video_address, vad(xc, yc), ch);
        show_mousecursor();
	}
}

/* ------- write a string to a window ---------- */
void wputs(WINDOW wnd, void *s, int x, int y)
{
	int x1 = GetLeft(wnd)+x;
	int x2 = x1;
	int y1 = GetTop(wnd)+y;
    if (x1 < SCREENWIDTH && y1 < SCREENHEIGHT && isVisible(wnd))	{
#ifdef OODOS2
		/* (the OO-2's port) oocc reaches a local only within 255
		   bytes of the stack pointer: the line kept static */
		static int ln[200];
		static char vis[200];
		int x0 = x;
#else
		int ln[200];
#endif
		int *cp1 = ln;
	    unsigned char *str = s;
	    int fg = foreground;
    	int bg = background;
	    int len;
		int off = 0;
#ifdef OODOS2
		/* (the OO-2's port) the same line, built with the attribute
		   worked out at each change of colour, not for each character,
		   and the clipping done after it for the run (RunInView) */
		int attr = clr(foreground, background) << 8;
		int n = 0, k;
		unsigned char c;
        while ((c = *str) != 0)    {
            if (c == CHANGECOLOR)    {
                str++;
                foreground = (*str++) & 0x7f;
                background = (*str++) & 0x7f;
				attr = clr(foreground, background) << 8;
                continue;
            }
            if (c == RESETCOLOR)    {
                foreground = fg & 0x7f;
                background = bg & 0x7f;
				attr = clr(foreground, background) << 8;
                str++;
                continue;
            }
			/* a run of characters to the next colour code or the end
			   (port/oo2str.s): a tab or form feed mark as a space */
			k = dfp_cells(ln+n, str, attr);
			n += k;
			str += k;
        }
		cp1 = ln+n;
#else
        while (*str)    {
            if (*str == CHANGECOLOR)    {
                str++;
                foreground = (*str++) & 0x7f;
                background = (*str++) & 0x7f;
                continue;
            }
            if (*str == RESETCOLOR)    {
                foreground = fg & 0x7f;
                background = bg & 0x7f;
                str++;
                continue;
            }
			if (*str == ('\t' | 0x80) || *str == ('\f' | 0x80))
	   	        *cp1 = ' ' | (clr(foreground, background) << 8);
			else 
	   	        *cp1 = (*str & 255) | (clr(foreground, background) << 8);
			if (ClipString)
				if (!CharInView(wnd, x, y))
					*cp1 = peek(video_address, vad(x2,y1));
			cp1++;
			str++;
			x++;
			x2++;
        }
#endif
        foreground = fg;
        background = bg;
   		len = (int)(cp1-ln);
#ifdef OODOS2
		if (ClipString)	{
			/* (the OO-2's port) the characters out of view, found for the
			   run at once (RunInView), keep what the screen has there:
			   the runs in view are written, the rest left as they are */
			int i = 0, j;
			if (len > 0)
				RunInView(wnd, x0, y, len, vis);
			if (x1+len > SCREENWIDTH)
				len = SCREENWIDTH-x1;
			if (len <= 0)
				return;
        	hide_mousecursor();
			while (i < len)	{
				if (!vis[i])	{
					i++;
					continue;
				}
				for (j = i; j < len && vis[j]; j++)
					;
				movetoscreen(ln+i, vad(x1+i,y1), (j-i)*2);
				i = j;
			}
        	show_mousecursor();
			return;
		}
#endif
   		if (x1+len > SCREENWIDTH)
       		len = SCREENWIDTH-x1;

		if (!ClipString && !TestAttribute(wnd, NOCLIP))	{
			/* -- clip the line to within ancestor windows -- */
			RECT rc;
			WINDOW nwnd = GetParent(wnd);
			rc = WindowRect(wnd);
			while (len > 0 && nwnd != NULL)	{
				if (!isVisible(nwnd))	{
					len = 0;
					break;
				}
				rc = subRectangle(rc, ClientRect(nwnd));
				nwnd = GetParent(nwnd);
			}
			while (len > 0 && !InsideRect(x1+off,y1,rc))	{
				off++;
				--len;
			}
			if (len > 0)	{
				x2 = x1+len-1;
				while (len && !InsideRect(x2,y1,rc))	{
					--x2;
					--len;
				}
			}
		}
		if (len > 0)	{
        	hide_mousecursor();
			movetoscreen(ln+off, vad(x1+off,y1), len*2);
        	show_mousecursor();
		}
    }
}

/* --------- get the current video mode -------- */
void get_videomode(void)
#ifdef OODOS2
{
    /* (the OO-2's port) colour text, never snowy */
    videomode();
    snowy = FALSE;
    video_address = 0;
}
#else
{
    videomode();
    /* ---- Monochrome Display Adaptor or text mode ---- */
	snowy = FALSE;
    if (ismono())
        video_address = 0xb000;
    else	{
        /* ------ Text mode -------- */
        video_address = 0xb800 + video_page;
		if (!isEGA() && !isVGA())
			/* -------- CGA --------- */
			snowy = cfg.snowy;
	}
}
#endif

/* --------- scroll the window. d: 1 = up, 0 = dn ---------- */
void scroll_window(WINDOW wnd, RECT rc, int d)
#ifdef OODOS2
{
	/* (the OO-2's port) as the video BIOS's scroll by one line */
	if (RectTop(rc) != RectBottom(rc))
		dfp_scroll(RectLeft(rc), RectTop(rc), RectRight(rc), RectBottom(rc),
			d, clr(WndForeground(wnd),WndBackground(wnd)));
}
#else
{
	if (RectTop(rc) != RectBottom(rc))	{
		union REGS regs;
		regs.h.cl = RectLeft(rc);
		regs.h.ch = RectTop(rc);
		regs.h.dl = RectRight(rc);
		regs.h.dh = RectBottom(rc);
		regs.h.bh = clr(WndForeground(wnd),WndBackground(wnd));
		regs.h.ah = 7 - d;
		regs.h.al = 1;
    	hide_mousecursor();
    	int86(VIDEO, &regs, &regs);
    	show_mousecursor();
	}
}
#endif


static void near waitforretrace(void)
{
#if !defined(WATCOM) && !defined(OODOS2)
asm		mov		dx,3dah
loop1:
asm		mov		cx,6
loop2:
asm		in		al,dx
asm		test	al,8
asm		jnz		loop2
asm		test	al,1
asm		jz		loop2
asm		cli
loop3:
asm		in		al,dx
asm		test	al,1
asm		loopnz	loop3
asm		sti
asm		jz		loop1
#endif
}

void movetoscreen(void *bf, int offset, int len)
{
	if (snowy)
		waitforretrace();
#ifdef OODOS2
	dfp_toscreen(bf, offset, len);
#else
	movedata(FP_SEG(bf), FP_OFF(bf), video_address, offset, len);
#endif
}

void movefromscreen(void *bf, int offset, int len)
{
	if (snowy)
		waitforretrace();
#ifdef OODOS2
	dfp_fromscreen(bf, offset, len);
#else
	movedata(video_address, offset,	FP_SEG(bf), FP_OFF(bf),	len);
#endif
}


static int near vpeek(int far *vp)
{
	int c;
	waitforretrace();
	c = *vp;
	return c;
}

static void near vpoke(int far *vp, int c)
{
	waitforretrace();
	*vp = c;
}
