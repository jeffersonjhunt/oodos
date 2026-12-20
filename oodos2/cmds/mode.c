/* mode.c: MODE, a command program, new in OODOS 2.12 (oodos issue 121; the User's Guide's chapter 3, sh-mode).
 *
 *   MODE                       the video card's screen modes, the console's marked
 *   MODE n                     the console (terminal 0) in the card's mode n, an index into its list
 *   MODE WxH                   the same, the mode found by its width and height (MODE 800x600)
 *
 * The list is the card's own (VID_MODE, oodos issue 92): nothing here names a resolution. A line a mode, in the card's
 * order: its number, its size and its refresh; "(console)" after the console's. Then how many, and the console's
 * columns and rows (CON_SIZE). A change is CON_SCREEN: the terminal's size follows the mode and its font, as FONT's
 * follows the font (oodos issue 93): 800x600 in the built-in 8x16 is 100 x 37. The lines on the screen stay; a line
 * longer than a narrower screen is cut off at its edge. The choice lasts until the machine restarts.
 *
 * (OODOS 2.14, oodos issue 168) COM1's terminal has no screen modes: CON_SCREEN's E_UNSUPP there is said as that, not
 * in the error's general words. (oodos issue 159) MODE alone there asks the terminal at the other end its size (as
 * D-Flat's programs do, and the shell as it starts), and says it. */
#include "cmd.h"

static char line[SH_LINE + 1];
static struct vid_mode vm;

/* The mode's size, WxH. */
static void size(const struct vid_mode *m)
{
    outu(m->width);
    outc('x');
    outu(m->height);
}

/* The word's mode: a number below count, or WxH as one of the card's modes; VSM_CURRENT if it is neither. */
static unsigned find(const char *w, unsigned count)
{
    unsigned long n = 0, h = 0;
    const char *p = w;
    unsigned i;
    int x = 0;

    if (!*p)
        return VSM_CURRENT;
    for (; *p; p++) {
        if (*p == 'x' || *p == 'X') {
            if (x || p == w)
                return VSM_CURRENT;
            x = 1;
        } else if (*p >= '0' && *p <= '9') {
            if (x)
                h = h * 10u + (unsigned)(*p - '0');
            else
                n = n * 10u + (unsigned)(*p - '0');
            if (n > 0xFFFFu || h > 0xFFFFu)
                return VSM_CURRENT;
        } else
            return VSM_CURRENT;
    }
    if (!x)
        return n < count ? (unsigned)n : VSM_CURRENT;
    if (p[-1] == 'x' || p[-1] == 'X')
        return VSM_CURRENT;
    for (i = 0; i < count; i++)
        if (!vid_mode(i, &vm) && vm.width == n && vm.height == h)
            return i;
    return VSM_CURRENT;
}

/* (oodos issue 168) E_UNSUPP from a terminal with no cells (CON_SIZE's cell 0, which a video card's screen never has):
 * COM1's. The words are MODE's own; the error code is the same. */
static int no_screen(unsigned e)
{
    struct con_size z;

    return e == E_UNSUPP && !con_size(&z) && z.len >= 8 && !z.cellw;
}

static void list(unsigned count, unsigned con)
{
    struct con_size z;
    unsigned i, r;

    out("Mode  Screen     Refresh");
    outnl();
    for (i = 0; i < count; i++) {
        if (vid_mode(i, &vm))
            continue;
        outu(i);
        out(i < 10u ? "     " : "    ");
        size(&vm);
        r = (vm.width >= 1000u) + (vm.height >= 1000u);     /* the size's width: 7 to 9 */
        outpad("", 4u - r);
        outu(vm.refresh / 100u);
        outc('.');
        outu2(vm.refresh % 100u);
        out(" Hz");
        if (i == con)
            out("  (console)");
        outnl();
    }
    outu(count);
    out(count == 1u ? " mode" : " modes");
    if (!con_size(&z) && z.len >= 6) {
        out("; the console ");
        outu(z.cols);
        out(" x ");
        outu(z.rows);
    }
    outnl();
}

/* (oodos issue 159) MODE alone on a remote terminal: the far end asked, and what it said (or the size known before). */
static void far(const char *w)
{
    struct con_size z;

    if (*w || con_ask(&z) || z.len < 12 || !(z.flags & CSF_REMOTE))
        return;
    out("COM1's terminal: ");
    outu(z.cols);
    out(" x ");
    outu(z.rows);
    out(z.flags & CSF_ANSWERED ? (z.flags & CSF_UTF8 ? ", UTF-8" : ", ASCII") : " (it didn't answer)");
    outnl();
}

int main(void)
{
    char *a = line;
    const char *w, *more;
    unsigned e, con, m;

    scpy(line, proc_args(), sizeof line);
    w = word(&a);
    if (*w && *(more = word(&a))) {
        say_bad("MODE: ", more, "? (MODE, MODE n or MODE WxH)");
        oflush();
        return 0;
    }
    if ((e = vid_mode(VSM_CURRENT, &vm)) != 0 || (e = con_screen(VSM_CURRENT, &con)) != 0) {
        if (no_screen(e)) {
            say_bad("MODE: ", "", "COM1's terminal has no screen modes");
            far(w);
        }
        else
            say_err("MODE", 0, e);
        oflush();
        return 0;
    }
    if (!*w) {
        list(vm.count, con);
        oflush();
        return 0;
    }
    if ((m = find(w, vm.count)) == VSM_CURRENT) {
        say_bad("MODE: ", w, ": not one of the card's modes (MODE lists them)");
        oflush();
        return 0;
    }
    if ((e = con_screen(m, 0)) != 0)
        say_err("MODE", w, e);
    oflush();
    return 0;
}
