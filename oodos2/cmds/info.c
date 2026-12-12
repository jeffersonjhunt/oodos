/* info.c: INFO, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-info), the shell's built-in until then, its form and output as they were.
 *
 *   INFO path or pattern
 *
 * An entry's name and kind (a file's length, type and creator; a folder's or bundle's entries), its flags, its dates
 * and its attribute stream's bytes. A pattern (files.h): each entry that matches, in the folder's order. */
#include "files.h"

static void four(const uint8_t *c)
{
    unsigned i;

    for (i = 0; i < 4 && c[i]; i++)
        outc(c[i]);
    if (!c[0])
        out("none");
}

static const char *const flagn[] = { "locked", "hidden", "system", "bundle", "custom icon", "archived" };

/* An entry's lines. */
static unsigned show(const char *path, struct fs_info *f)
{
    const char *n;
    unsigned i, any = 0;

    path = path;
    out(f->name[0] ? f->name : "(the root)");
    out(": ");
    if (f->kind == FSK_FOLDER) {
        out(f->flags & FSF_BUNDLE ? "a bundle, " : "a folder, ");
        outu(f->entries);
        out(f->entries == 1 ? " entry" : " entries");
    } else {
        out("a file, ");
        outu(f->length);
        out(" bytes; type ");
        four(f->type);
        out(", creator ");
        four(f->creator);
    }
    outnl();
    out("  flags:");
    for (i = 0; i < 6; i++)
        if (f->flags & (1u << i)) {
            n = flagn[i];
            outc(' ');
            out(n);
            any = 1;
        }
    if (!any)
        out(" none");
    outnl();
    out("  created ");
    sh_fatdate(f->created);
    out("; modified ");
    sh_fatdate(f->modified);
    outnl();
    out("  attributes: ");
    outu(f->attr_length);
    out(" bytes");
    outnl();
    return 0;
}

int main(void)
{
    char *a, *path;
    int q;
    unsigned e, n;

    start("INFO");
    a = line;
    path = wordq(&a, &q);
    if (!need(path)) {
        if (is_pattern(path, q)) {
            if (!each(path, show, &n) && !n)
                say_err(me, path, E_NOTFOUND);
        } else if ((e = info(path, &fi)) != 0)
            say_err(me, path, e);
        else
            show(path, &fi);
    }
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
