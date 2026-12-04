/* os.c: OODOS 2.x's C wrappers (stage S4; os.h; hw/future/s4-oscall.md), each over os_call (oscall.s). Built by
 * vbcc at -O0 (D2), like all of OODOS's C. */
#include "os.h"

unsigned os_version(struct os_version *v)
{
    unsigned long p = (unsigned long)v;

    return os_call(OS_VERSION, (unsigned)p, (unsigned)(p >> 16), 0);
}

void os_exit(unsigned code)
{
    os_call(OS_EXIT, code, 0, 0);
    for (;;)
        ;
}

void con_putc(int c)
{
    os_call(CON_OUT, (unsigned)c & 0xFFu, 0, 0);
}

int con_getc(void)
{
    struct os_regs r;

    os_call(CON_IN, 0, 0, &r);
    return (int)r.a;
}

int con_status(void)
{
    struct os_regs r;

    os_call(CON_STATUS, 0, 0, &r);
    return (int)r.a;
}

unsigned con_puts(const char *s)
{
    unsigned long p = (unsigned long)s;
    struct os_regs r;

    if (os_call(CON_WRITE, (unsigned)p, (unsigned)(p >> 16), &r))
        return 0;
    return r.a;
}
