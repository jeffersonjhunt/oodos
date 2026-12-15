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

/* ---- dir.h's sizes (an OODOS path is longer than a DOS one: OODOS's own limit is os.h's) ---- */
#define MAXPATH      128
#define MAXDRIVE     33              /* a volume's name, 31 at most, its ':' and the 0 */
#define MAXDIR       128
#define MAXFILE      32
#define MAXEXT       16

/* ---- the screen: the console's 80 by 30 cells (OODOS 2.x Programmer's Guide, chapter 8) ---- */
#define DFP_COLS     80
#define DFP_ROWS     30

/* ---- the port layer (port/oo2screen.c, port/oo2input.c) ---- */
int dfp_open(void);                     /* the display held, the screen, the input device: 1, or 0 */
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
unsigned dfp_text_surface(void);        /* the text surface's number (a test reads its cells by it) */
void dfp_say(const char *s);            /* a line to the console: COM1's alone while the display is held */
int dfp_busy(int on);                   /* the pointer an hourglass (1) or the arrow (0); the setting before */
/* (OODOS 2.9, the font manager) the screen's font: "Family WxH" (or "Family", its 8x16), or "" (or NULL) for the
   console's, at each dfp_open; shown at once if the display is held. 0, or OODOS's error (E_NOTFOUND not installed,
   E_BADFONT, E_BADARG not 8 wide, E_NOFUNC an OODOS before 2.9), the font as it was */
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
#define strlen(s)          dfp_strlen(s)
#define strncpy(a, b, n)   dfp_strncpy(a, b, n)

/* ---- dir.h's calls, on OODOS's (port/oo2dos.c, port/oo2dir.c; getcwd and chdir are unistd.h's) ---- */
int getdisk(void);
void setdisk(int);
void fnsplit(const char *path, char *drive, char *dir, char *name, char *ext);
void fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext);

#endif
