/* info.c: INFO, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4; the User's Guide's
 * chapter 3, sh-info), the shell's built-in until then. Its lines from OODOS 2.9 (hw/future/command-output.md, the
 * design for tidier output): the entry's name, then a label and its value a line, indented two spaces, the values at
 * column 15.
 *
 *   INFO path or pattern
 *
 * The name (a volume's root as the volume: "SYSTEM:/"); its kind; a file's size, or a folder's or bundle's entries; a
 * file's or bundle's type and creator; its flags, with commas; its dates; and, only when it has any, its attribute
 * stream's items, one a line: the tag, OOFS's name for it if it is one of OOFS's (or OODOS's CPMF), and its value's
 * bytes, right-aligned. A pattern (files.h): each entry that matches, in the folder's order, a blank line between. */
#include <string.h>
#include "files.h"

#define COL     15u                     /* the value column: two past "  Attributes:" */

static void label(const char *l)
{
    out("  ");
    outpad(l, COL - 2u);
}

static void four(const uint8_t *c)
{
    unsigned i;

    for (i = 0; i < 4 && c[i]; i++)
        outc(c[i] >= 32 && c[i] < 127 ? c[i] : '?');
    if (!c[0])
        out("none");
}

static unsigned digits(unsigned long n)
{
    unsigned d = 1;

    while (n >= 10UL) {
        n /= 10UL;
        d++;
    }
    return d;
}

static const char *const flagn[] = { "locked", "hidden", "system", "bundle", "custom icon", "archived" };

/* The tags OOFS names (and OODOS's CPMF), with their names; an application's own tag has none. */
static const char tags[] = "ICONCMNTPREVBKUPCPMF";
static const char *const tagn[] = { "custom icon", "comment", "preview", "backup date", "CP/M bits" };

static struct fs_attr at;

/* The attribute stream's item after at.tag (0s: the first) into at: 0, or the error (E_NOTFOUND past the last). */
static unsigned next(const char *path)
{
    at.len = sizeof at;
    at.handle = 0;
    at.path = path;
    return fs_anext(&at);
}

/* The attribute lines: one an item, in the stream's order, its value's bytes right-aligned under each other (in 3
 * columns at least); none if there is no item. */
static void attributes(const char *path)
{
    unsigned i, n, w = 3;
    const char *name;

    memset(&at, 0, sizeof at);
    while (!next(path))
        if ((n = digits(at.vlen)) > w)
            w = n;
    memset(&at, 0, sizeof at);
    for (i = 0; !next(path); i++) {
        if (i == 0)
            label("Attributes:");
        else
            outpad("", COL);
        four(at.tag);
        out("  ");
        name = "";
        for (n = 0; n < 5u; n++)
            if (!memcmp(at.tag, tags + 4u * n, 4))
                name = tagn[n];
        outpad(name, 12);
        for (n = digits(at.vlen); n < w; n++)
            outc(' ');
        outu(at.vlen);
        out(at.vlen == 1UL ? " byte" : " bytes");
        outnl();
    }
}

static unsigned shown;                  /* the entries said so far: a blank line before each after the first */

/* An entry's lines. */
static unsigned show(const char *path, struct fs_info *f)
{
    char v[32];
    unsigned i, any = 0;
    int folder = f->kind == FSK_FOLDER, bundle = folder && (f->flags & FSF_BUNDLE);

    if (shown++)
        outnl();
    if (f->name[0]) {
        out(f->name);
        outc(':');
    } else {                                /* the root: named as its volume */
        volname(path, v);
        out(v);
        out(":/");
    }
    outnl();
    label("Kind:");
    out(bundle ? "bundle" : folder ? "folder" : "file");
    outnl();
    if (folder) {
        label("Entries:");
        outu(f->entries);
    } else {
        label("Size:");
        outu(f->length);
        out(f->length == 1UL ? " byte" : " bytes");
    }
    outnl();
    if (!folder || bundle) {
        label("Type:");
        four(f->type);
        outnl();
        label("Creator:");
        four(f->creator);
        outnl();
    }
    label("Flags:");
    for (i = 0; i < 6; i++)
        if (f->flags & (1u << i)) {
            if (any)
                out(", ");
            out(flagn[i]);
            any = 1;
        }
    if (!any)
        out("none");
    outnl();
    label("Created:");
    sh_fatdate(f->created);
    outnl();
    label("Modified:");
    sh_fatdate(f->modified);
    outnl();
    if (f->attr_length)                     /* (the catalog says whether there is a stream to look in) */
        attributes(path);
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
