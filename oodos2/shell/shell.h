/* shell.h: OODOS 2.x's shell (stage S8; hw/future/oodos2.md, D6; hw/future/s8-shell.md), what shell.c, cmds.c and
 * tab.c share; with the command programs, what ../cmds/cmd.h declares (cmd.c, linked into the shell too). The user's book is the OODOS 2.x User's Guide (docs/oodos2-users-guide/).
 *
 * The shell is a .816 program like any other: the kernel runs SYSTEM:/System/SHELL.816 at boot, with the path of
 * /System/Startup as its command line, and again (with none) whenever it ends. Built by oocc
 * (oodos2/Makefile; D2): int is 16 bits. Its big buffers are static, not on its 4 KB stack. */
#ifndef OODOS2_SHELL_H
#define OODOS2_SHELL_H

#include "../cmds/cmd.h"         /* the output, errors, strings and dates, shared with the commands */

#define SH_VERSION      24u      /* the shell's own version, VER's (2: REBOOT, build 9; 3: MOUNT's CP/M, build 10; 4: Tab, build 20;
                                   5: jobs, &, JOBS, FG and KILL, build 24: hw/future/sched.md, P4; redirection, P8,
                                   build 36; BUFFER, build 38; all first released in 2.3; 6: MOUNT's -RO, -U:n, -F:format
                                   and -D, for 2.6: hw/future/freeze-2.0.md, Deprecations; 7: MOUNT's "/" forms
                                   removed, for 2.7; 8: CLS and CLEAR, line editing, the USB keyboard's arrows, Esc
                                   and ^L, history of 10, for 2.8; 9: DIR, COPY, DELETE, MKDIR and RENAME programs,
                                   not built in, with MOVE, patterns, folders and DIR's and DELETE's switches, for
                                   2.8: hw/future/shell-programs.md, milestone 2; HELP a program too, with HELP word,
                                   HELP book/word and -T, for 2.8: hw/future/help-system.md, milestone 1; 10: DATE,
                                   TIME, MOUNT, TYPE, INFO, SETTYPE and KILL programs, not built in, with TREE and
                                   TYPE's and INFO's patterns, for 2.8: hw/future/shell-programs.md, milestone 3; 11:
                                   ZIP and UNZIP, for 2.8: hw/future/shell-programs.md, milestone 4; 12: STATUS -v,
                                   and VER's and STATUS's tidier lines, the shell named OOShell, for 2.9:
                                   hw/future/command-output.md; FONT, a program, for 2.9: hw/future/font-manager.md,
                                   milestone 1; 13: CLEAR and ^L throw away the console's scrollback, CON_FORGET,
                                   for 2.10: oodos issue 28; 14: CARDS, a program, for 2.10: oodos issue 32; 15: MODE, a
                                   program, for 2.12: oodos issue 121; 16: ^D on an empty line ends the shell, for
                                   2.13: oodos issue 158; 17: VER names group $15, the OO-AP, for 2.14: oodos issue
                                   13; 18: DEBUG, a program, for 2.14: oodos issue 169; 19: LOGO and the boot's
                                   plates, for 2.14: oodos issue 186; 20: VIEW, a program, for 2.14: oodos issue
                                   179; 21: SET and SYSTEM:/System/Environment, for 2.16: oodos issue 212; 22: PATH alone finds
                                   programs, and WHICH, for 2.16: oodos issue 214; 23: BENCH, a
                                   program, for 2.16: oodos issue 261; 24: PLAY, a program, and Break's
                                   line on a row of its own, for 2.17: oodos issue 269) */
/* ---- the shell (shell.c) ---- */
void sh_status(int v);                          /* STATUS's lines (v: STATUS -v's), ^T's too (v 0) */
int sh_cpus(unsigned *n);                       /* (OOShell 19) OS_STATUS's cpus into *n: 1, or 0 if it can't say */
/* ---- uptime.c (OOShell 12): OS_STATUS's milliseconds and ticks said as a time; with secs, its seconds too ---- */
void sh_uptime(uint32_t ms, uint32_t ticks, unsigned tick_ms, int secs);
unsigned sh_cols(void);                         /* (OODOS 2.12) the terminal's width, in columns */
extern int sh_logo;                             /* (OOShell 19) 1: the boot's plates drawn (LOGO ON), 0: not (LOGO OFF) */
int sh_logo_word(const char *w);                /* (OOShell 19) LOGO's ON or OFF taken: 1, or 0 for another word */
extern int sh_exiting;                          /* EXIT was given: the shell ends, its code sh_exit_code */
extern unsigned sh_exit_code;
/* (OOShell 22) the search: PATH's folders (shell.c, with ../cmds/path.c) */
extern char ppath[PATH_BUF];                    /* the program sh_find found */
extern unsigned sh_miss;                        /* why it found none: 0, SH_NOPATH, or an error */
#define SH_NOPATH       0xFFFFu                 /*   PATH has no entry that isn't empty */
int sh_find(const char *name);                  /* the program a command names, into ppath: 1, or 0 */
const char *sh_found(void);                     /* its entry's name, as the volume keeps it */
void sh_notfound(const char *name);             /* "NAME: no such command or program", and why */
unsigned sh_folder(const char *p);              /* 0 if p is a folder; E_NOTDIR, or the error FS_INFO gave */

/* ---- the built-ins (cmds.c) ---- */
int builtin(const char *name, char *args);      /* 1 if name is a built-in (run with args), else 0 */
const char *builtin_name(unsigned i);           /* the ith built-in's name, 0 past the last */
unsigned sh_setvar(const char *who, char *nv);  /* (OOShell 21) NAME=VALUE set (an empty VALUE: removed), nv changed; an
                                                   error said as "WHO: NAME: why": 0, or the error */

/* ---- jobs (shell.c, OODOS 2.3: hw/future/sched.md, P4): the programs this shell started with `&`, its children
 * running beside it. The table keeps each one's ID and its name as typed, for "[n] NAME" and FG with no n. ---- */
#define SH_PROCS        64u     /* the processes JOBS lists at most (the kernel's K_PROCS, OODOS 2.3) */
#define SH_JOBS         32u     /* the jobs whose names are kept (a job past them still runs, said by its ID) */
const char *job_name(unsigned id);              /* the name it was started by, or "" */
unsigned job_last(void);                        /* the last job started that hasn't been collected, or 0 */
void job_said(const struct proc_wait *w, int fg);  /* a job's end said, and its output lost (fg: as a program run in the
                                                   foreground, nothing for code 0), and its entry dropped */
void jobs_collect(void);                        /* the ended jobs collected and said (before each prompt) */

/* ---- Tab (tab.c, OODOS 2.2): the line's last word completed. The line's new length; *kept the characters at its
 * start that are unchanged (the editor shows the rest: oodos#108); *listed set if the matches were listed under it,
 * and the prompt and the line must be shown again. again: the key before was Tab. ---- */
unsigned sh_tab(char *line, unsigned len, int again, int *listed, unsigned *kept);

#endif
