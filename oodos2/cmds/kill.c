/* kill.c: KILL, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-kill), the shell's built-in until then, its form and messages as they were.
 *
 *   KILL n
 *
 * Process n is ended as Break would end it (PROC_KILL), at its next safe point; KILL waits a second at most for it to
 * end, so that a job's end is said by the shell before its next prompt. PROC_KILL ends any process but OODOS's own
 * and the caller, and KILL is a program now: it refuses its parent (the shell that runs it) itself, as the kernel
 * refused the shell's own ID when KILL was built in, so that "KILL n" of the shell says what it said then; and its own
 * ID, which no process had when the line was typed, is "not found", as it was then. */
#include "cmd.h"

#define PROCS   64u                         /* the processes listed at most (the kernel's K_PROCS) */

static char line[SH_LINE + 1];
static union {
    struct proc_list b;
    char room[4 + PROCS * sizeof(struct proc_entry)];
} pl;

/* 1 if process id is running, ready or waiting (not ended, not gone). */
static int alive(unsigned id)
{
    unsigned i, n;

    pl.b.len = sizeof pl;
    if (proc_list(&pl.b, &n))
        return 0;
    for (i = 0; i < pl.b.count; i++)
        if (pl.b.e[i].id == id)
            return pl.b.e[i].state != PLS_ENDED;
    return 0;
}

/* A process ID: the word's number, 1-255; 0 if it isn't one (said). */
static unsigned id_of(const char *w)
{
    unsigned n = 0, i;

    for (i = 0; w[i] >= '0' && w[i] <= '9' && n < 1000u; i++)
        n = n * 10u + (unsigned)(w[i] - '0');
    if (i == 0 || w[i] || n == 0 || n > 255u) {
        say_bad("KILL: ", w, "? (a process ID, as JOBS lists it)");
        return 0;
    }
    return n;
}

int main(void)
{
    char *a = line;
    const char *w;
    unsigned id, e, t, self, parent;

    scpy(line, proc_args(), sizeof line);
    w = word(&a);
    if (!*w)
        say_bad("KILL", ": what? (HELP says how)", "");
    else if ((id = id_of(w)) != 0) {
        e = proc_self(&self, &parent);
        if (!e && id == parent)
            e = E_BADARG;                   /* the shell: EXIT ends it */
        else if (!e && id == self)
            e = E_NOTFOUND;                 /* KILL's own ID, free when the line was typed */
        if (!e)
            e = proc_kill(id);
        if (e)
            say_err("KILL", w, e);
        else
            for (t = 0; t < 50u && alive(id); t++)
                tm_sleep(20);
    }
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
