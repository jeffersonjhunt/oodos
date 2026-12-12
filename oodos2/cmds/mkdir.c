/* mkdir.c: MKDIR, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-mkdir), the shell's built-in until then, its form and messages as they were. */
#include "cmd.h"

static char line[SH_LINE + 1];

int main(void)
{
    char *a = line;
    const char *path;
    unsigned e;

    scpy(line, proc_args(), sizeof line);
    path = word(&a);
    if (!*path)
        say_bad("MKDIR", ": what? (HELP says how)", "");
    else if ((e = fs_mkdir(path)) != 0)
        say_err("MKDIR", path, e);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
