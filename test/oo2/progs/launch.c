/* launch.c: S7's launcher (hw/future/s7-loader.md, "The tests"): a .816 the shell runs as LAUNCH (build 9: until
 * then an S4 program at $020000, started by the debugging kernel's ^R) that runs .816 programs from a volume by
 * proc_run, as a shell would, by a script the test writes into ln_script. It first says where that is,
 * "launch: at script=XXXXXX", and waits for a key while the test writes it. Each line is a command; what it did goes
 * to the console:
 *
 *   mount NAME FILE          FILE (an image on the card) mounted as NAME:, left mounted at the end
 *   cd PATH                  its current folder (a child starts in it)
 *   run PATH [ARGS]          PATH run with ARGS: "run: code N how H", or "run: error E"
 *   say TEXT                 TEXT on the console
 *
 * No printf (vbcc's library kept out): its numbers by hand. */
#include "os.h"

/* The test writes the script here, once the program has said where. */
char ln_script[2048] = { '#' };

static struct fs_mount fm;

static void putn(unsigned n)
{
    char b[6];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i)
        con_putc(b[--i]);
}

static void say2(const char *a, unsigned n, const char *b, unsigned m)
{
    con_puts(a);
    putn(n);
    if (b) {
        con_puts(b);
        putn(m);
    }
    con_puts("\r\n");
}

/* The word at *p, 0-ended in place; *p past it and its spaces. */
static char *word(char **p)
{
    char *w = *p, *s = *p;

    while (*s && *s != ' ')
        s++;
    if (*s) {
        *s++ = 0;
        while (*s == ' ')
            s++;
    }
    *p = s;
    return w;
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

int main(void)
{
    char *line = ln_script, *next, *p, *c, *a1;
    unsigned e, code, how, vol;
    unsigned long at = (unsigned long)ln_script;
    int i;

    con_puts("launch: at script=");
    for (i = 20; i >= 0; i -= 4)
        con_putc("0123456789ABCDEF"[(unsigned)(at >> i) & 15u]);
    con_puts("\r\n");
    con_getc();                         /* the script written meanwhile */
    con_puts("launch: running\r\n");
    while (*line) {
        for (next = line; *next && *next != '\n'; next++)
            ;
        if (*next)
            *next++ = 0;
        p = line;
        c = word(&p);
        if (same(c, "mount")) {
            a1 = word(&p);
            fm.len = sizeof fm;
            fm.flags = 0;
            fm.name = a1;
            fm.path = word(&p);
            e = fs_mount(&fm, &vol);
            say2("mount: error ", e, 0, 0);
        } else if (same(c, "cd")) {
            say2("cd: error ", fs_chdir(word(&p)), 0, 0);
        } else if (same(c, "run")) {
            a1 = word(&p);
            e = proc_run(a1, *p ? p : 0, &code, &how);
            if (e)
                say2("run: error ", e, 0, 0);
            else
                say2("run: code ", code, " how ", how);
        } else if (same(c, "say")) {
            con_puts(p);
            con_puts("\r\n");
        }
        line = next;
    }
    con_puts("launch: done\r\n");
    return 0;
}
