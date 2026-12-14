/* help.h: what HELP's two halves share (OODOS 2.9: hw/future/help-system.md, milestone 2): help.c, the books found,
 * a word looked up and a page read, and the text HELP writes when it hasn't the full screen; helpview.c, the full
 * screen's viewer, on D-Flat's port layer (oodos2/dflat/port: the text surface, the keys and the mouse), not on
 * D-Flat's windows. */
#ifndef OODOS2_HELP_H
#define OODOS2_HELP_H

#include "files.h"

#define BOOKS   24u                     /* books found at most */
#define PICKS   24u                     /* pages a word may find at most */
#define TEXT    160u                    /* a line, as D-Flat's help box's (helpbox.c's hline) */
#define NAME    30u                     /* a page's or book's name, as FixedHelp[30] */
#define HELPDIR "SYSTEM:/System/Help"

struct book {
    const char *path;
    char name[NAME];
    unsigned start, pages;              /* its first page; its page count */
    unsigned long table;                /* where its table starts */
    unsigned long block;                /* where its block starts (0: none) */
    unsigned long length;               /* the file's length */
    unsigned long recs, titles, buckets;    /* where the block's pages' records, titles and words' buckets start (0:
                                           no block) */
};

struct pick {
    unsigned char book;
    unsigned char named;                /* to be listed by its page's name: not found by the word in its book */
    unsigned page;
};

extern struct book books[BOOKS];
extern unsigned nbooks;
extern struct pick picks[PICKS];
extern unsigned npicks;
extern char text[TEXT];                 /* a line read, or a string */

/* ---- one file read at a time, through a buffer (help.c) ---- */
extern unsigned fh, rn, rp, rerr;
extern unsigned char rb[256];
int r_open(const char *p);
void r_seek(unsigned long at);
int r_byte(void);
#define R_BYTE() (rp < rn ? (int)rb[rp++] : r_byte())     /* (the buffer's next, without a call) */
unsigned r_u16(void);
int r_read(unsigned long at, void *dst, unsigned n);       /* n bytes from at, past the buffer: 1, or 0 */

/* ---- the books and their pages (help.c) ---- */
void look(unsigned b, const char *w, int titles);         /* book b's pages found by w, into picks */
void pick(unsigned b, unsigned page, int named);
int order(const char *a, const char *b);                  /* a's order against b's, in capitals, as strcmp */
void show(char *s);                                       /* a line's links' marks taken out, and its end's blanks */
/* Book b's page at place (byte, bit) of `height` lines: its title, then each line, raw, to fn (0 stops it). 1, or 0
 * if the book isn't a help file it can read. */
int decode(unsigned b, unsigned long place, unsigned bit, unsigned height, int (*fn)(char *line));

/* ---- the full screen (helpview.c) ---- */
#define V_INDEX 0                       /* HELP alone: the index */
#define V_PAGE  1                       /* the page picks[0] names */
#define V_PICK  2                       /* the pages picks names, to pick from (w the word) */
/* The full screen, until Esc: 1, or 0 if HELP can't have it (no video card, or the display not to be had), when
 * nothing has been shown and HELP writes text instead. */
int view(unsigned what, const char *w);

#endif
