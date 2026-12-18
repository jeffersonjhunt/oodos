/* files.h: what the file commands share (OODOS 2.8: hw/future/shell-programs.md, section 4): DIR, COPY, DELETE,
 * MOVE (RENAME), HELP, TYPE, INFO and TREE link files.c; COPY, DELETE and MOVE tree.c too; DIR and HELP pager.c.
 * With cmd.h's output, errors and words.
 *
 * Wildcards: `*` any run of characters (none too), `?` one, in a path's last name only, letters in either case as
 * OOFS's names; a pattern ending in `.*` also matches a name with no dot, so `*.*` is every name. A word is a pattern
 * only if it has one of them in its last name, it wasn't in double quotes, and no entry has exactly that name. */
#ifndef OODOS2_FILES_H
#define OODOS2_FILES_H

#include "cmd.h"

extern const char *me;                  /* the command's name, as its messages say it */
extern char line[SH_LINE + 1];          /* the command line, a copy: words are cut out of it */
extern struct fs_info fi;               /* an entry, for whoever asks next */

void start(const char *name);           /* me and line set (the command line copied) */
unsigned info(const char *path, struct fs_info *f);    /* the entry at path into *f: 0 or the error */
int need(const char *w);                /* 1 if w is "" ("ME: what? (HELP says how)" said) */
void say_why(const char *path, const char *why);   /* "ME: PATH: why", a line of the errors stream */
int is_switch(const char *w, int quoted);   /* 1 if w is a switch: '-' first, not quoted */
int in_file(void);                      /* 1 if the input is a file, not the console */
int out_file(void);                     /* 1 if the output is */

/* ---- paths ---- */
const char *leaf(const char *p);        /* the last name of a path */
unsigned addname(char *path, const char *name);  /* path + '/' (if it needs one) + name: 0, or E_BADNAME if too long */
void folder_of(char *dir, const char *path);    /* the folder part of path ("" for none), its '/' kept */
int same_vol(const char *a, const char *b);     /* 1 if the two paths are on one volume */
void volname(const char *p, char *v);   /* the volume's name a path is on, into v (32 bytes): before its ':', or the
                                           current folder's */
unsigned vol_flags(const char *path, unsigned *flags);  /* the path's volume's FSV_ flags: 0 or the error */
int inside(unsigned long id, const char *src, const char *folder);   /* 1 if folder is entry id (at src) or within it */

/* ---- patterns ---- */
int match(const char *pat, const char *name);
int is_pattern(const char *w, int quoted);      /* as the header says */
/* Each entry of the pattern's folder that matches it: fn called with its path and its entry (in *e, which fn may use
 * until it returns; the folder stays open meanwhile). 0, or the first error that stopped it (said); *n the matches. */
unsigned each(const char *pat, unsigned (*fn)(const char *path, struct fs_info *e), unsigned *n);

/* ---- a stop after each screenful (pager.c, DIR's and HELP's): only when the input and the output are both the console ---- */
#define PAGE    (scr_rows() - 1u)       /* lines a screenful, the last row for the stop */
unsigned scr_cols(void);                /* (2.12) the terminal's columns and rows (CON_SIZE), 80 x 30 if it has no screen */
unsigned scr_rows(void);
extern int paging;                      /* 1: stop after each screenful */
extern int stopped;                     /* 1: ^C at a stop ended it */
extern unsigned plines;                 /* lines said since the last stop */
void pnl(void);                         /* a line ended (outnl) and counted */
int room_for_line(void);                /* 1 if a line may be said: after a stop, if a screenful has been; 0 once ^C ended it */

/* ---- yes or no ---- */
int ask(void);                          /* after a question said: a key; 1 for Y (either case), the key and a line said */

#endif
