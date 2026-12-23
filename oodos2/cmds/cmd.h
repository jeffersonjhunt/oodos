/* cmd.h: what the shell and its command programs share (OODOS 2.8: hw/future/shell-programs.md, section 4), cmd.c's:
 * the output buffer, errors as words, strings and words, and dates. The shell (oodos2/shell) links cmd.c, and so does
 * each program in oodos2/cmds, so that a command says its messages word for word as the built-in did.
 *
 * Built by oocc (oodos2/lib/Makefile): int is 16 bits. */
#ifndef OODOS2_CMD_H
#define OODOS2_CMD_H

#include "os.h"

#define SH_LINE         255u    /* a command line's characters at most (PROC_ARGMAX) */
#define SH_PATH         512u    /* a path built, its 0 included: (OODOS 2.15, oodos issue 224) OODOS's own limit, 511
                                   characters (fs.c's PATH_MAX_), as PATH_BUF; a path that wouldn't fit is refused
                                   (files.c's addname: E_BADNAME), never cut short */
#define PATH_BUF        512u    /* (OOShell 22) a path the PATH search builds, its 0 included: OODOS's own limit, 511
                                   characters (fs.c's PATH_MAX_); the shell's search, WHICH, Tab and HELP use it */

/* ---- output: a buffer, written by CON_WRITE when full, at a line's end, or before a wait ---- */
void out(const char *s);
void outc(int c);
void outu(unsigned long n);                     /* decimal */
void outu2(unsigned n);                         /* two digits, a leading 0 */
void outpad(const char *s, unsigned width);     /* s, then spaces to width */
void outnl(void);
void oflush(void);
void oerr(int on);                              /* what follows to the errors stream (1), or the output again (0) */

/* ---- errors as words ---- */
const char *err_word(unsigned e);
void say_bad(const char *a, const char *b, const char *c);      /* the three, a line of the errors stream */
void say_err(const char *what, const char *name, unsigned e);   /* "WHAT: NAME: word" (name may be 0) */

/* ---- strings: the C library has none but memcpy, memset and memcmp (D2) ---- */
unsigned slen(const char *s);
void scpy(char *d, const char *s, unsigned cap);    /* at most cap - 1 characters, 0-ended */
void scat(char *d, const char *s, unsigned cap);
int same(const char *a, const char *b);         /* equal, ASCII letters in either case */
int ends_with(const char *s, const char *tail); /* likewise */
char *word(char **p);                           /* the next word at *p, 0-ended in place ("" none); "..." quotes */
char *wordq(char **p, int *quoted);             /* the same; *quoted 1 if it was in double quotes */

/* ---- dates ---- */
void sh_date(const struct os_time *t);          /* yyyy-mm-dd hh:mm:ss */
void sh_fatdate(unsigned long d);               /* FAT's packed date, as sh_date; "none" for 0 */

/* ---- PATH (path.c, OOShell 22, OODOS 2.15, oodos issue 214: only the shell and HELP link it) ---- */
char *path_get(unsigned *e);    /* PATH's value in a block of its own (MEM_ALLOC), for mem_free; 0 if it isn't set,
                                   or (*e not 0) no memory for it */
int path_next(const char **p, const char **s, unsigned *n);     /* the entry at *p, its spaces at either end left
                                   out: its first character in *s and its length in *n (0: an empty one), and *p past
                                   it (0 after the last); 1, or 0 with none left (p 0: none at all) */
int path_empty(const char *v);  /* 1 if the value v (0: not set) has no entry that isn't empty */
int path_join(char *d, const char *s, unsigned n, const char *name, const char *tail);  /* into d (PATH_BUF bytes) the
                                   entry (s, n), a '/' unless it ends in '/' or ':', the name and tail (".": the bare
                                   name): 1, or 0 if it wouldn't fit with ".APP" as the tail (never cut short) */

/* ---- a program's own name (self.c: only the programs on the card under two names link it) ---- */
int started_as(const char *name);               /* 1 if its file's name starts with name (either case) */

#endif
