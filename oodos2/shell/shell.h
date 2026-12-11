/* shell.h: OODOS 2.x's shell (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md), what shell.c and cmds.c
 * share. The user's book is the OODOS 2.x User's Guide (docs/oodos2-users-guide/).
 *
 * The shell is a .816 program like any other: the kernel runs SYSTEM:/System/SHELL.816 at boot, with the path of
 * /System/Startup as its command line, and again (with none) whenever it ends. Built by oocc
 * (oodos2/Makefile; D2): int is 16 bits. Its big buffers are static, not on its 4 KB stack. */
#ifndef OODOS2_SHELL_H
#define OODOS2_SHELL_H

#include "os.h"

#define SH_VERSION      8u      /* the shell's own version, VER's (2: REBOOT, build 9; 3: MOUNT's CP/M, build 10; 4: Tab, build 20;
                                   5: jobs, &, JOBS, FG and KILL, build 24: hw/future/sched.md, P4; redirection, P8,
                                   build 36; BUFFER, build 38; all first released in 2.3; 6: MOUNT's -RO, -U:n, -F:format
                                   and -D, for 2.6: hw/future/freeze-2.0.md, Deprecations; 7: MOUNT's "/" forms
                                   removed, for 2.7; 8: CLS and CLEAR, line editing, the USB keyboard's arrows, Esc
                                   and ^L, history of 10, for 2.8) */
#define SH_LINE         255u    /* a command line's characters at most (PROC_ARGMAX) */
#define SH_PATH         256u    /* a path the shell builds, its 0 included */

/* ---- output (shell.c): a buffer, written by CON_WRITE when full, at a line's end, or before the shell waits ---- */
void out(const char *s);
void outc(int c);
void outu(unsigned long n);                     /* decimal */
void outu2(unsigned n);                         /* two digits, a leading 0 */
void outpad(const char *s, unsigned width);     /* s, then spaces to width */
void outnl(void);
void oflush(void);
void oerr(int on);                              /* (P8) what follows to the errors stream (1), or the output again (0) */

/* ---- errors as words (shell.c) ---- */
const char *err_word(unsigned e);
void say_bad(const char *a, const char *b, const char *c);      /* the three, a line of the errors stream */
void say_err(const char *what, const char *name, unsigned e);   /* "WHAT: NAME: word" (name may be 0) */

/* ---- strings (shell.c): the C library has none but memcpy, memset and memcmp (D2) ---- */
unsigned slen(const char *s);
void scpy(char *d, const char *s, unsigned cap);    /* at most cap - 1 characters, 0-ended */
void scat(char *d, const char *s, unsigned cap);
int same(const char *a, const char *b);         /* equal, ASCII letters in either case */
int ends_with(const char *s, const char *tail); /* likewise */
char *word(char **p);                           /* the next word at *p, 0-ended in place ("" none); "..." quotes */

/* ---- the shell (shell.c) ---- */
void sh_status(void);                           /* STATUS's lines, ^T's too */
void sh_date(const struct os_time *t);          /* yyyy-mm-dd hh:mm:ss */
void sh_fatdate(unsigned long d);               /* FAT's packed date, as sh_date; "none" for 0 */
extern int sh_exiting;                          /* EXIT was given: the shell ends, its code sh_exit_code */
extern unsigned sh_exit_code;

/* ---- the built-ins (cmds.c) ---- */
int builtin(const char *name, char *args);      /* 1 if name is a built-in (run with args), else 0 */
const char *builtin_name(unsigned i);           /* the ith built-in's name, 0 past the last */
void help(void);

/* ---- jobs (shell.c, OODOS 2.3: hw/future/sched.md, P4): the programs this shell started with `&`, its children
 * running beside it. The table keeps each one's ID and its name as typed, for "[n] NAME" and FG with no n. ---- */
#define SH_PROCS        64u     /* the processes JOBS lists at most (the kernel's K_PROCS, OODOS 2.3) */
#define SH_JOBS         32u     /* the jobs whose names are kept (a job past them still runs, said by its ID) */
const char *job_name(unsigned id);              /* the name it was started by, or "" */
unsigned job_last(void);                        /* the last job started that hasn't been collected, or 0 */
void job_said(const struct proc_wait *w, int fg);  /* a job's end said, and its output lost (fg: as a program run in the
                                                   foreground, nothing for code 0), and its entry dropped */
void jobs_collect(void);                        /* the ended jobs collected and said (before each prompt) */

/* ---- Tab (tab.c, OODOS 2.2): the line's last word completed; echoed. The line's new length; *listed set if the
 * matches were listed under it, and the prompt and the line must be shown again. again: the key before was Tab. ---- */
unsigned sh_tab(char *line, unsigned len, int again, int *listed);

#endif
