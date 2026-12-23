/* envt.c: (OODOS 2.14, oodos issue 40) a program's path and its environment, group $04's interface 4, from C:
 * test_oo2_run's. Its command line is a script: its first character the separator, then the steps between
 * separators. A child's command line (run, start) is the rest of the step, so it carries its own script with another
 * separator. Each step says what it did, a line each, "envt: ...":
 *
 *   path [ID]            PROC_PATH for ID (0 or none: its own): "envt: path P", or "envt: path error E"
 *   get NAME             PROC_ENVGET: "envt: get NAME=VALUE", or "envt: get NAME error E"
 *   set NAME=VALUE       PROC_ENVSET (VALUE may be empty): "envt: set NAME error E"
 *   unset NAME           PROC_ENVSET with no value, the variable removed: "envt: unset NAME error E"
 *   big NAME N C         NAME set to N characters C: "envt: big NAME error E"
 *   add NAME N TEXT      (oodos issue 214) TEXT put N times after NAME's value (none if it isn't set), so a value
 *                        longer than a command line can be built: "envt: add NAME error E"
 *   list                 PROC_ENVLIST: "envt: var NAME=VALUE" for each, then "envt: list N" (its length)
 *   getn NAME CAP        PROC_ENVGET into a buffer of CAP bytes, the bytes after it marked first:
 *                        "envt: getn NAME error E len L past ok" (past: "bad" if a byte past CAP was written)
 *   listn CAP            PROC_ENVLIST into CAP bytes, likewise: "envt: listn error E len L past ok"
 *   fill                 V00, V01 and on set to 200 characters each ('a' for V00, 'b' for V01, ...) until one
 *                        fails: "envt: fill N error E", N the variables set
 *   churn N              N times: eight variables set, each grown past a page, the first removed and set again,
 *                        then all removed: "envt: churn error E", the first failure's (0 none)
 *   run PATH [ARGS]      PROC_RUN: "envt: run code C how H", or "envt: run error E"
 *   start PATH [ARGS]    PROC_START, then PROC_WAIT for it: "envt: start code C how H", or "envt: start error E"
 *   umount NAME          FS_UNMOUNT: "envt: umount error E"
 *   mount NAME FILE      FS_MOUNT: "envt: mount vol N error E"
 *   say TEXT             TEXT
 *
 * No printf (the C library kept out): its numbers by hand. */
#include "os.h"

static char ob[ENV_VALUE_MAX + 80];
static unsigned on;
static char vb[ENV_VALUE_MAX + 1 + 16];  /* (16 more: getn's and listn's marks past the cap) */
static char lb[ENV_MAX + 1];
static char pb[512];
static char nb[ENV_NAME_MAX + 1];
static char sb[600];                    /* (room past ENV_VALUE_MAX, for a value that's too long) */

static void adds(const char *s)
{
    while (*s && on < sizeof ob - 3)
        ob[on++] = *s++;
}

static void addn(unsigned n)
{
    char b[6];
    int i = 0;

    do {
        b[i++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    while (i && on < sizeof ob - 3)
        ob[on++] = b[--i];
}

static void eol(void)
{
    ob[on++] = '\r';
    ob[on++] = '\n';
    ob[on] = 0;
    con_puts(ob);
    on = 0;
}

static void err(const char *what, const char *name, unsigned e)
{
    adds("envt: ");
    adds(what);
    if (name) {
        adds(" ");
        adds(name);
    }
    adds(" error ");
    addn(e);
    eol();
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

static unsigned num(const char *w)
{
    unsigned n = 0;

    while (*w >= '0' && *w <= '9')
        n = n * 10u + (unsigned)(*w++ - '0');
    return n;
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static unsigned fill(unsigned *n)
{
    unsigned e, i;

    for (*n = 0; ; ++*n) {
        nb[0] = 'V';
        nb[1] = (char)('0' + *n / 10u);
        nb[2] = (char)('0' + *n % 10u);
        nb[3] = 0;
        for (i = 0; i < 200; i++)
            sb[i] = (char)('a' + *n % 26u);
        sb[200] = 0;
        if ((e = proc_envset(nb, sb)) != 0)
            return e;
    }
}

static unsigned churn(unsigned times)
{
    unsigned t, k, i, e;

    for (t = 0; t < times; t++) {
        for (k = 0; k < 8; k++) {
            nb[0] = 'C';
            nb[1] = (char)('0' + k);
            nb[2] = 0;
            for (i = 0; i < 300; i++)
                sb[i] = (char)('A' + k);
            sb[k == 0 ? 20 : 300] = 0;
            if ((e = proc_envset(nb, sb)) != 0)
                return e;
        }
        sb[300] = 0;
        if ((e = proc_envset("C0", sb)) != 0)       /* the first grown in place of a short one */
            return e;
        if ((e = proc_envset("c0", 0)) != 0 || (e = proc_envset("C0", "again")) != 0)
            return e;
        for (k = 0; k < 8; k++) {
            nb[0] = 'C';
            nb[1] = (char)('0' + k);
            nb[2] = 0;
            if ((e = proc_envset(nb, 0)) != 0)
                return e;
        }
    }
    return 0;
}

/* (the review's R215-3) "past ok", or "past bad" if the call wrote any of the 16 bytes after its cap in vb (marked). */
static void cap_said(const char *what, const char *name, unsigned e, unsigned len, unsigned cap)
{
    unsigned i, bad = 0;

    for (i = cap; i < cap + 16u; i++)
        bad |= (unsigned char)vb[i] != 0xA5u;
    adds("envt: ");
    adds(what);
    if (name) {
        adds(" ");
        adds(name);
    }
    adds(" error ");
    addn(e);
    adds(" len ");
    addn(e ? 0 : len);
    adds(bad ? " past bad" : " past ok");
    eol();
}

static void mark(void)
{
    unsigned i;

    for (i = 0; i < sizeof vb; i++)
        vb[i] = (char)0xA5;
}

static void step(char *p)
{
    char *c = word(&p), *a1, *q;
    unsigned e, n, code, how, id, len;
    struct fs_mount fm;

    if (same(c, "path")) {
        e = proc_path(num(p), pb, sizeof pb, &len);
        if (e)
            err("path", 0, e);
        else {
            adds("envt: path ");
            adds(pb);
            eol();
        }
    } else if (same(c, "get")) {
        e = proc_envget(p, vb, sizeof vb, &len);
        if (e)
            err("get", p, e);
        else {
            adds("envt: get ");
            adds(p);
            adds("=");
            adds(vb);
            eol();
        }
    } else if (same(c, "set")) {
        for (q = p; *q && *q != '='; q++)
            ;
        if (*q)
            *q++ = 0;
        err("set", p, proc_envset(p, q));
    } else if (same(c, "unset")) {
        err("unset", p, proc_envset(p, 0));
    } else if (same(c, "big")) {
        a1 = word(&p);
        n = num(word(&p));
        for (len = 0; len < n && len < sizeof sb - 1; len++)
            sb[len] = *p;
        sb[len] = 0;
        err("big", a1, proc_envset(a1, sb));
    } else if (same(c, "add")) {
        a1 = word(&p);
        n = num(word(&p));
        if (proc_envget(a1, sb, sizeof sb, &len))
            len = 0;
        for (; n; n--)
            for (q = p; *q && len < sizeof sb - 1; q++)
                sb[len++] = *q;
        sb[len] = 0;
        err("add", a1, proc_envset(a1, sb));
    } else if (same(c, "getn")) {
        a1 = word(&p);
        n = num(p);
        mark();
        len = 0;
        e = proc_envget(a1, vb, n, &len);
        cap_said("getn", a1, e, len, n);
    } else if (same(c, "listn")) {
        n = num(p);
        mark();
        len = 0;
        e = proc_envlist(vb, n, &len);
        cap_said("listn", 0, e, len, n);
    } else if (same(c, "list")) {
        e = proc_envlist(lb, sizeof lb, &len);
        if (e) {
            err("list", 0, e);
            return;
        }
        for (q = lb; *q; ) {
            adds("envt: var ");
            adds(q);
            eol();
            while (*q)
                q++;
            q++;
        }
        adds("envt: list ");
        addn(len);
        eol();
    } else if (same(c, "fill")) {
        e = fill(&n);
        adds("envt: fill ");
        addn(n);
        adds(" error ");
        addn(e);
        eol();
    } else if (same(c, "churn")) {
        err("churn", 0, churn(num(p)));
    } else if (same(c, "run") || same(c, "start")) {
        a1 = word(&p);
        if (c[0] == 'r')
            e = proc_run(a1, *p ? p : 0, &code, &how);
        else if ((e = proc_start(a1, *p ? p : 0, &id)) == 0)
            e = proc_wait(id, 0, &id, &code, &how);
        if (e)
            err(c, 0, e);
        else {
            adds("envt: ");
            adds(c);
            adds(" code ");
            addn(code);
            adds(" how ");
            addn(how);
            eol();
        }
    } else if (same(c, "umount")) {
        err("umount", 0, fs_unmount(p));
    } else if (same(c, "mount")) {
        fm.len = sizeof fm;
        fm.flags = 0;
        fm.name = word(&p);
        fm.path = word(&p);
        fm.user = 0;
        fm.format = 0;
        n = 0;
        e = fs_mount(&fm, &n);
        adds("envt: mount vol ");
        addn(n);
        adds(" error ");
        addn(e);
        eol();
    } else if (same(c, "say")) {
        adds(p);
        eol();
    } else {
        adds("envt: what? ");
        adds(c);
        eol();
    }
}

int main(void)
{
    static char line[PROC_ARGMAX + 1];
    const char *a = proc_args();
    char *p = line, *s;
    char sep;
    unsigned i;

    for (i = 0; a[i] && i < PROC_ARGMAX; i++)
        line[i] = a[i];
    line[i] = 0;
    sep = *p;
    if (!sep)
        return 0;
    p++;
    while (*p) {
        s = p;
        while (*p && *p != sep)
            p++;
        if (*p)
            *p++ = 0;
        step(s);
    }
    return 0;
}
