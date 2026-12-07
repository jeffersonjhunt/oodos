/* echo.c: (P6b, hw/future/p6.md, section 8's second test) ECHO.816: "echo: ready", then each key read (CON_IN)
 * written back (CON_OUT) until a '.', then "echo: done". In the foreground beside a background printer, its echo
 * goes into COM1's ring and onto the screen at once. */
#include "os.h"

int main(void)
{
    int c;

    con_puts("echo: ready\r\n");
    while ((c = con_getc()) != '.')
        con_putc(c);
    con_puts("\r\necho: done\r\n");
    return 0;
}
