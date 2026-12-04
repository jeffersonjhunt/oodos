/* host_ref.c: stage S1's trial on the host, the reference the 65C816's runs are held to: the same smoke test and
 * OOFS trial (smoke.c, trial.c) over liboofs built by the host's compiler, on OOFS's own RAM device.
 *
 *   host_ref IMAGE      prints the lines the 65C816 prints (CR LF, as COM1 has them) and writes the device's
 *                       1 MiB to IMAGE */
#include <stdio.h>
#include <stdlib.h>
#include "oofs.h"
#include "oofs_host.h"
#include "s1.h"

void smoke(void);
int trial(const struct oofs_dev *dev);

void s1_putc(int c) { putchar(c); }
void s1_mark(unsigned id) { (void)id; }
uint32_t s1_asm_sum(uint32_t a, uint16_t b, uint16_t c) { return s1_callback(a + b) + c; }

int main(int argc, char **argv)
{
    struct oofs_ramdev rd;
    FILE *f;
    int r;

    if (argc != 2) {
        fprintf(stderr, "usage: host_ref IMAGE\n");
        return 2;
    }
    if (oofs_ramdev_init(&rd, 2048) != 0)
        return 1;
    s1_nl();
    s1_puts("S1 BEGIN");
    s1_nl();
    smoke();
    r = trial(&rd.dev);
    s1_say("S1 END", r);
    f = fopen(argv[1], "wb");
    if (!f || fwrite(rd.data, 512, 2048, f) != 2048 || fclose(f) != 0) {
        fprintf(stderr, "host_ref: can't write %s\n", argv[1]);
        return 1;
    }
    oofs_ramdev_free(&rd);
    return r ? 1 : 0;
}
