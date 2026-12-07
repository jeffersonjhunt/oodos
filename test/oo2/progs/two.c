/* two.c: S7's .816 program in C (hw/future/s7-loader.md, "The tests"), with two_far.c: built into TWO.816 with
 * two_far.c's code in a second code segment (oocc.sh prog816 ... -far two_far.c: --code-name CODE2), so that a call
 * to two_far.c's functions goes to another segment, which the loader places, and its data a third. (Until DS3,
 * hw/future/d2-switch.md, vbcc's build put the second code segment and the data on banks of their own, -databank;
 * oocc's o816 bank-aligns no segment smaller than a bank, so which banks they share is now the allocator's.) Its
 * initialised data holds pointers: to strings in its constants, and to functions in both code segments; each is a
 * relocation the loader must make.
 *
 * What it does is said by its command line (proc_args):
 *   (none) or anything else   its lines (below), then exit code 5
 *   exit N                    the same, exit code N
 *   run PATH [ARGS]           the lines, then PATH run with ARGS (proc_run), and what came back said; exit code 6
 *   nest N                    run itself ("nest N-1") until N is 0, each saying its depth; the deepest says so
 * Its lines: its command line, its process ID and its parent's, its current folder, what its pointers in data
 * reach, and its banks compared (not their numbers, which the allocator chooses). */
#include "os.h"

unsigned far_add(unsigned a, unsigned b);       /* two_far.c: in the second code segment */
unsigned far_count(void);
const char *far_word(unsigned i);

static unsigned near_twice(unsigned a)
{
    return a * 2u;
}

/* Initialised data with pointers in it, in the data segment (vlink's o65 refuses these): the loader relocates each. */
static const char *words[] = { "alpha", "beta", "gamma" };
static unsigned (*fns[])(unsigned, unsigned) = { far_add };
static unsigned (*fns1[])(unsigned) = { near_twice };
unsigned counter = 40;
static unsigned zeroed[64];                     /* its BSS: zero at the start */

static void putn(unsigned long n)
{
    char b[12];
    int i = 0;

    do {
        b[i++] = (char)('0' + (unsigned)(n % 10u));
        n /= 10u;
    } while (n);
    while (i)
        con_putc(b[--i]);
}

static void line(const char *a, unsigned long n)
{
    con_puts(a);
    putn(n);
    con_puts("\r\n");
}

static int starts(const char *s, const char *p)
{
    while (*p)
        if (*s++ != *p++)
            return 0;
    return 1;
}

static unsigned number(const char *s)
{
    unsigned n = 0;

    while (*s >= '0' && *s <= '9')
        n = n * 10u + (unsigned)(*s++ - '0');
    return n;
}

/* A pointer's bank, from its integer: a data pointer, or a function's (oocc converts no function pointer to a data
 * pointer, nor takes main's address: near_twice stands for this file's code). */
static unsigned bank(unsigned long p)
{
    return (unsigned)(p >> 16);
}

int main(void)
{
    const char *args = proc_args();
    unsigned id = 0, parent = 0, e, code = 0, how = 0, i, z = 0, len = 0;
    char buf[64];
    char nest[8];

    con_puts("two: args [");
    con_puts(args);
    con_puts("]\r\n");
    proc_self(&id, &parent);
    line("two: id ", id);
    line("two: parent ", parent);
    e = proc_cwd(buf, sizeof buf, &len);
    if (e)
        line("two: cwd error ", e);
    else {
        con_puts("two: cwd ");
        con_puts(buf);
        con_puts("\r\n");
    }
    if (starts(args, "nest ")) {
        i = number(args + 5);
        line("two: depth ", i);
        if (i == 0) {
            con_puts("two: deepest\r\n");
            return 0;
        }
        nest[0] = 'n';
        nest[1] = 'e';
        nest[2] = 's';
        nest[3] = 't';
        nest[4] = ' ';
        nest[5] = (char)('0' + i - 1);
        nest[6] = 0;
        e = proc_run("/BIN/TWO.816", nest, &code, &how);
        if (e) {
            line("two: nest error ", e);
            return 70;
        }
        line("two: nested code ", code);
        return (int)code + 1;
    }
    /* Its pointers in data, its calls across banks. */
    con_puts("two: words ");
    con_puts(words[0]);
    con_puts(" ");
    con_puts(words[2]);
    con_puts(" ");
    con_puts(far_word(1));
    con_puts("\r\n");
    line("two: far_add ", fns[0](counter, 2));
    line("two: near_twice ", fns1[0](21));
    line("two: far_count ", far_count());
    line("two: far_count again ", far_count());
    for (i = 0; i < 64; i++)
        z |= zeroed[i];
    line("two: bss ", z);
    con_puts("two: banks ");
    con_puts(bank((unsigned long)near_twice) != bank((unsigned long)far_add) ? "code/code2 differ, "
                                                                              : "code/code2 SAME, ");
    con_puts(bank((unsigned long)near_twice) != bank((unsigned long)&counter) ? "code/data differ, "
                                                                              : "code/data SAME, ");
    con_puts(bank((unsigned long)far_add) != bank((unsigned long)&counter) ? "code2/data differ" : "code2/data SAME");
    con_puts("\r\n");
    if (starts(args, "exit "))
        return (int)number(args + 5);
    if (starts(args, "run ")) {
        const char *p = args + 4, *a = 0;
        char path[48];

        for (i = 0; p[i] && p[i] != ' ' && i < sizeof path - 1; i++)
            path[i] = p[i];
        path[i] = 0;
        if (p[i] == ' ')
            a = p + i + 1;
        e = proc_run(path, a, &code, &how);
        if (e)
            line("two: run error ", e);
        else {
            line("two: child code ", code);
            line("two: child how ", how);
        }
        return 6;
    }
    return 5;
}
