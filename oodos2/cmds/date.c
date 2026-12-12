/* date.c: DATE, and TIME its second name, a command program (OODOS 2.8: hw/future/shell-programs.md, sections 3 and 4;
 * the User's Guide's chapter 3, sh-date and sh-time), the shell's built-ins until then, their forms and messages as
 * they were. The card holds this program twice, as DATE.816 and TIME.816, and it speaks as the name it was started by
 * (self.c).
 *
 *   DATE [yyyy-mm-dd [hh:mm[:ss]]]          TIME [hh:mm[:ss]]
 */
#include <string.h>
#include "cmd.h"

static char line[SH_LINE + 1];
static struct os_time tm;
static const char *const wdays[] = { "", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

/* The number at *p (up to `digits` digits), then the character sep (0 for none, the end). -1 if not. */
static long num(const char **p, unsigned digits, char sep)
{
    long n = 0;
    unsigned i = 0;

    while (**p >= '0' && **p <= '9' && i < digits) {
        n = n * 10 + (**p - '0');
        (*p)++;
        i++;
    }
    if (!i)
        return -1;
    if (sep) {
        if (**p != sep)
            return -1;
        (*p)++;
    }
    return n;
}

/* hh:mm[:ss] at w into tm: 1, or 0 if it isn't one. */
static int hms(const char *w)
{
    long h, m, s = 0;

    if ((h = num(&w, 2, ':')) < 0 || (m = num(&w, 2, 0)) < 0)
        return 0;
    if (*w == ':') {
        w++;
        if ((s = num(&w, 2, 0)) < 0)
            return 0;
    }
    if (*w)
        return 0;
    tm.hour = (uint8_t)h;
    tm.minute = (uint8_t)m;
    tm.second = (uint8_t)s;
    return 1;
}

static void show_time(int date)
{
    unsigned e = os_time_get(&tm);
    const char *d;

    if (e) {
        say_err(date ? "DATE" : "TIME", 0, e);
        return;
    }
    if (date) {
        sh_date(&tm);
        d = wdays[tm.weekday < 8 ? tm.weekday : 0];
        outc(' ');
        out(d);
    } else {
        outu2(tm.hour);
        outc(':');
        outu2(tm.minute);
        outc(':');
        outu2(tm.second);
    }
    outnl();
}

static int set_time(const char *cmd)
{
    unsigned e;

    tm.len = sizeof tm;
    if ((e = os_time_set(&tm)) != 0) {
        say_err(cmd, 0, e);
        return 0;
    }
    return 1;
}

static void c_date(char *a)
{
    const char *d = word(&a), *t = word(&a), *p = d;
    long y, mo, dd;

    if (!*d) {
        show_time(1);
        return;
    }
    memset(&tm, 0, sizeof tm);
    if ((y = num(&p, 4, '-')) < 0 || (mo = num(&p, 2, '-')) < 0 || (dd = num(&p, 2, 0)) < 0 || *p
        || (*t && !hms(t))) {
        say_bad("DATE: yyyy-mm-dd, then hh:mm or hh:mm:ss if the time too", "", "");
        return;
    }
    if (!*t) {                              /* the date alone: the time kept, if the clock has one */
        struct os_time now;
        if (!os_time_get(&now)) {
            tm.hour = now.hour;
            tm.minute = now.minute;
            tm.second = now.second;
        }
    }
    tm.year = (uint16_t)y;
    tm.month = (uint8_t)mo;
    tm.day = (uint8_t)dd;
    if (set_time("DATE"))
        show_time(1);
}

static void c_time(char *a)
{
    const char *t = word(&a);
    struct os_time now;
    unsigned e;

    if (!*t) {
        show_time(0);
        return;
    }
    if ((e = os_time_get(&now)) != 0) {
        say_err("TIME", 0, e);
        say_bad("TIME: set the date with it first: DATE yyyy-mm-dd hh:mm", "", "");
        return;
    }
    tm = now;
    if (!hms(t)) {
        say_bad("TIME: hh:mm or hh:mm:ss", "", "");
        return;
    }
    if (set_time("TIME"))
        show_time(0);
}

int main(void)
{
    scpy(line, proc_args(), sizeof line);
    if (started_as("TIME"))
        c_time(line);
    else
        c_date(line);
    oflush();
    return 0;                               /* (an error said: code 0, so the shell adds nothing) */
}
