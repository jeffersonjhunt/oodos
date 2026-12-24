/* oo2port.h: D-Flat on the OO-2 (hw/future/dflat.md). What dflat.h took from a DOS compiler's headers
 * (dos.h, conio.h, bios.h, dir.h and the rest), given in OODOS's and oocc's terms, and the port layer's own calls.
 * dflat.h includes this in place of those headers when OODOS2 is defined (the Makefile defines it).
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
 */
#ifndef OO2PORT_H
#define OO2PORT_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include <setjmp.h>
#include <unistd.h>

/* ---- the 16-bit x86's pointer words: a 65C816 pointer is 24 bits, its bank in place of a segment ---- */
#define far
#define near
#define huge
#define FP_SEG(p)    ((unsigned)((unsigned long)(p) >> 16))
#define FP_OFF(p)    ((unsigned)(unsigned long)(p))
#define MK_FP(s,o)   ((void *)(((unsigned long)(s) << 16) | (unsigned)(o)))

/* ---- Borland's stdlib.h had these ---- */
#ifndef min
#define min(a,b)     (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a,b)     (((a) > (b)) ? (a) : (b))
#endif

/* ---- dir.h's sizes (an OODOS path is longer than a DOS one) ---- */
/* (OODOS 2.15, oodos#229) a path as OODOS takes one: 511 characters at most (FS_OPEN's OPB_PATH), so a buffer of
   MAXPATH + 1 holds any; a path that would be longer is refused (oo2dir.c's CreatePath gives ""), never cut short.
   To 2.14 MAXPATH was 128, and EDIT and Basic lost the current folder in a deeper one. */
#define MAXPATH      512
#define MAXDRIVE     33              /* a volume's name, 31 at most, its ':' and the 0 */
#define MAXDIR       512
#define MAXFILE      32
#define MAXEXT       16
/* (OODOS 2.15, oodos#213) a path built beside a program's own file: argv[0], PROC_PATH's answer, is at most 511
   characters and its 0, and a file's name is put in place of its last part (BuildFileName, config.c) */
#define DFP_PATHMAX  (512 + MAXFILE)

/* ---- the screen: (OODOS 2.12) the terminal's cells, its size read at run time (CON_SIZE), 80 by 30 at least ---- */
#define DFP_MINCOLS  80
#define DFP_MINROWS  30
#define DFP_MAXCOLS  200                /* D-Flat's lines are 200 cells at most (video.c, textbox.c) */
#define DFP_MAXROWS  100
/* (oodos#136) and a RECT's coordinates are unsigned bytes, to RECT_MAX, 253 (rect.h): no more than 253 columns or rows */
extern int dfp_cols, dfp_rows;          /* SCREENWIDTH and SCREENHEIGHT (system.h) */
extern int dfp_cellw, dfp_cellh;        /* a cell, in pixels (the mouse's pixels made cells) */
#define DFP_COLS     dfp_cols
#define DFP_ROWS     dfp_rows
/* (oodos issue 126) Row y's first cell's byte offset, so that video.h's vad(x, y) needs no multiply: y * dfp_cols * 2
   for y within the screen, DFP_NOWHERE (past any cell, the cell read as blank and written nowhere) for any other */
extern unsigned dfp_rowoff[DFP_MAXROWS + 1];
#define DFP_NOWHERE  0xC000u
#define DFP_VAD(x,y) (((unsigned)(y) < DFP_MAXROWS ? dfp_rowoff[y] : DFP_NOWHERE) + (x)*2)

/* ---- the port layer (port/oo2screen.c, port/oo2input.c) ---- */
int dfp_open(void);                     /* the terminal's second screen, its size, the input device: 1, or 0 */
void dfp_close(void);                   /* all given back (the program's end does it too) */
unsigned dfp_getcell(unsigned off);     /* a cell (character low, attribute high) at a byte offset */
void dfp_putcell(unsigned off, unsigned c);
void dfp_toscreen(const void *bf, unsigned off, unsigned len);   /* len bytes of cells */
void dfp_fromscreen(void *bf, unsigned off, unsigned len);
void dfp_scroll(int lf, int tp, int rt, int bt, int up, int attr); /* a rectangle one line, the new line blank */
void dfp_poll(void);                    /* the input device's events taken in: once a pass of collect_events */
void dfp_waitmouse(void);               /* until the mouse's buttons are up, as the card has them (WAITMOUSE) */
void dfp_waitinput(void);               /* until a key or a click (a help definition's box: helpbox.c) */
int dfp_ticks(void);                    /* the 18.2 Hz ticks since the last call, for D-Flat's timers */
void dfp_idle(void);                    /* nothing to do: asleep until input, a timer or the cursor's blink */
unsigned long dfp_blink_ms(void);       /* the milliseconds until the cursor's blink changes, or ~0 if it doesn't */
int dfp_timer_ticks(void);              /* (message.c) the ticks until D-Flat's soonest timer runs out, -1 none */
unsigned dfp_text_surface(void);        /* (before 2.12 the text surface's number) 0: the terminal's isn't the program's */
void dfp_say(const char *s);            /* a line for the debug channel (DBG_WRITE at DBG_INFO: COM1's by default) */
void dfp_sync(void);                    /* (2.12) what changed sent to the terminal: once a pass (dfp_poll, dfp_idle) */
int dfp_newsize(void);                  /* (2.12) 1 if the terminal's size changed since the last call: lay out again */
void dfp_sizecheck(void);               /* (2.12) the terminal's report of a new size taken (dfp_poll calls it) */
void dfp_pointer(int x, int y, int shown); /* (2.12) the pointer's place in pixels and shown or not, at the next sync */
int dfp_busy(int on);                   /* the pointer an hourglass (1) or the arrow (0); the setting before */
/* (OODOS 2.9, the font manager) the screen's font: "Family WxH" (or "Family", its 8x16), or "" (or NULL) for the
   console's, at each dfp_open; shown at once if the program has the screen (2.12: made the terminal's, any cell it
   shows, its size followed). 0, or OODOS's error (E_NOTFOUND not installed, E_BADFONT, E_BADARG), the font as it was */
unsigned dfp_font(const char *spec);
const char *dfp_fontname(void);         /* the one chosen: "Family WxH", or "" for the console's */
int dfp_clock(int *hour, int *minute);  /* (port/oo2dos.c) the clock's hour (0-23) and minute: 1, or 0 */

/* ---- a faster strlen and strncpy (port/oo2str.s): the same functions, some three times quicker than the library's ---- */
size_t dfp_strlen(const char *s);
char *dfp_strncpy(char *s1, const char *s2, size_t n);
int dfp_linelength(const char *s);       /* window.c's LineLength */
int dfp_cells(int *ln, const unsigned char *s, int attr); /* video.c's wputs's cells, up to a colour code */
/* src's characters to dst, each LF as CR LF, until src's 0 or room - 1 bytes written: the bytes written low, the
   characters taken high (a text written to a file: EDIT's save) */
unsigned long dfp_crlf(char *dst, const char *src, unsigned room);
/* (hw/future/dflat-compare.md) a line (to its LF or 0) for comparing two texts, with flags 1 (blanks left out) and 2
   (case left out): its 16-bit hash, and whether it is the same as another (compare.c) */
unsigned dfp_linehash(const char *s, unsigned flags);
int dfp_lineeq(const char *p, const char *q, unsigned flags);
/* (oodos#142) s's characters up to its LF, its 0 or max of them, or -1 if a colour code (174, 175) is among them */
int dfp_plainlen(const char *s, unsigned max);
/* (oodos#146) v added to each of the n words at p (editbox.c's ModTextPointers: a text's line offsets moved) */
void dfp_addwords(unsigned *p, unsigned n, int v);
#define strlen(s)          dfp_strlen(s)
#define strncpy(a, b, n)   dfp_strncpy(a, b, n)

/* ---- dir.h's calls, on OODOS's (port/oo2dos.c, port/oo2dir.c; getcwd and chdir are unistd.h's) ---- */
int getdisk(void);
void setdisk(int);
void fnsplit(const char *path, char *drive, char *dir, char *name, char *ext);
void fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext);

#endif
