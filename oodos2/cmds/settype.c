/* settype.c: SETTYPE, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's
 * Guide's chapter 3, sh-settype), the shell's built-in until then, its form and messages as they were.
 *
 *   SETTYPE path type [creator]
 */
#include <string.h>
#include "cmd.h"

static char line[SH_LINE + 1];
static struct fs_info fi;

/* 1 if a word is needed and there is none (said). */
static int need(const char *w)
{
    if (*w)
        return 0;
    say_bad("SETTYPE", ": what? (HELP says how)", "");
    return 1;
}

static int code4(const char *w, uint8_t *c)
{
    unsigned i, n = slen(w);

    if (n < 1 || n > 4)
        return 0;
    for (i = 0; i < 4; i++)
        c[i] = (uint8_t)(i < n ? w[i] : ' ');
    return 1;
}

static void settype(char *a)
{
    const char *path = word(&a), *t = word(&a), *c = word(&a);
    unsigned e;

    if (need(path) || need(t))
        return;
    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = path;
    fi.which = FSW_TYPE;
    if (!code4(t, fi.type) || (*c && !code4(c, fi.creator))) {
        say_bad("SETTYPE: a type or creator is 1 to 4 characters", "", "");
        return;
    }
    if (*c)
        fi.which |= FSW_CREATOR;
    if ((e = fs_setinfo(&fi)) != 0)
        say_err("SETTYPE", path, e);
}

int main(void)
{
    scpy(line, proc_args(), sizeof line);
    settype(line);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
