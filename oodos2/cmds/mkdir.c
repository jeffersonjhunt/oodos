/* mkdir.c: MKDIR, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-mkdir), the shell's built-in until then, its form and messages as they were. */
#include <string.h>
#include "cmd.h"

static char line[SH_LINE + 1];
static char dir[SH_LINE + 1];
static char name[SH_LINE + 1];           /* the path, its trailing '/'s taken off */
static char cwd[SH_PATH];
static struct fs_info fi;

/* (OODOS 2.15, oodos issue 228) 1 if the kernel's E_BADNAME for path was the folder's whole path passing 511
 * characters, not its name: the folder it would be in is there, and that folder's path, a '/' and the name are longer
 * than 511 (or that folder's own path is). Found by going into that folder: MKDIR's current folder is its own. */
static int too_long(const char *path)
{
    const char *leaf, *p;
    unsigned n, len;
    unsigned e;

    scpy(name, path, sizeof name);
    n = slen(name);
    while (n > 1 && name[n - 1] == '/' && name[n - 2] != ':')
        name[--n] = 0;                      /* "name/" as "name" (the kernel takes it so); "/" and "V:/" as they are */
    for (leaf = p = name; *p; p++)
        if (*p == '/' || *p == ':')
            leaf = p + 1;
    if (!*leaf)
        return 0;
    n = (unsigned)(leaf - name);
    if (n) {
        memcpy(dir, name, n);
        dir[n] = 0;
        if (n > 1 && dir[n - 1] == '/' && dir[n - 2] != ':')
            dir[n - 1] = 0;                 /* "a/b/" to "a/b"; "/" and "V:/" as they are */
        if ((e = fs_chdir(dir)) != 0) {     /* a folder there whose own path passes 511 */
            if (e != E_BADNAME)
                return 0;
            fi.len = sizeof fi;
            fi.handle = 0;
            fi.path = dir;
            return fs_info(&fi) == 0 && fi.kind == FSK_FOLDER;
        }
    }
    if ((e = proc_cwd(cwd, sizeof cwd, &len)) != 0)
        return e == E_BADARG;               /* (the current folder past 511, a folder above it renamed longer) */
    if (len && cwd[len - 1] != '/')
        len++;
    return len + slen(leaf) > 511u;
}

int main(void)
{
    char *a = line;
    const char *path;
    unsigned e;

    scpy(line, proc_args(), sizeof line);
    path = word(&a);
    if (!*path)
        say_bad("MKDIR", ": what? (HELP says how)", "");
    else if ((e = fs_mkdir(path)) != 0) {
        if (e == E_BADNAME && too_long(path))
            say_bad("MKDIR: ", path, ": the folder's path would be longer than 511 characters");
        else
            say_err("MKDIR", path, e);
    }
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
