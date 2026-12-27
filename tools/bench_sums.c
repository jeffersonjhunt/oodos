/* bench_sums.c: the answers BENCH's kernels must give (oodos issue 261), worked out on the host by the very kernels BENCH
 * runs (oodos2/cmds/benchk.c), for benchk.h's BK_SUM_* lines. The OO-AP's float is the same kernel on the host's own
 * IEEE single arithmetic (each operation rounded once, to nearest-even, as the card's C mode rounds) and its sin from
 * the C library's double, rounded once: the card's answer, which BENCH 1.0's reference card in the emulator gave too.
 * (A host whose float keeps extra precision, x87's, would differ: build it where float is SSE's or the like.)
 *
 *   cc -std=c99 -O2 -Wall -Wextra -o bench_sums tools/bench_sums.c oodos2/cmds/benchk.c -lm && ./bench_sums */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../oodos2/cmds/benchk.h"

static float f(uint32_t u)
{
    float x;

    memcpy(&x, &u, sizeof x);
    return x;
}

static uint32_t u(float x)
{
    uint32_t v;

    memcpy(&v, &x, sizeof v);
    return v;
}

static uint32_t h_add(uint32_t a, uint32_t b) { return u(f(a) + f(b)); }
static uint32_t h_sub(uint32_t a, uint32_t b) { return u(f(a) - f(b)); }
static uint32_t h_mul(uint32_t a, uint32_t b) { return u(f(a) * f(b)); }
static uint32_t h_sqrt(uint32_t x) { return u(sqrtf(f(x))); }
static uint32_t h_sin(uint32_t x) { return u((float)sin((double)f(x))); }
static uint32_t h_from(uint16_t n) { return u((float)n); }
static const struct bk_ops host = { h_add, h_sub, h_mul, h_sqrt, h_sin, h_from, 0 };

int main(void)
{
    /* (uint16_t, for mem's and frame's sums read them as words; the kernels write them as bytes) */
    static uint16_t a0[BK_BLOCK / 2], a1[BK_BLOCK / 2], b0[BK_BLOCK / 2], b1[BK_BLOCK / 2], fb[BK_FB_W * BK_FB_H / 2];
    static struct bk_rec recs[BK_RECS];
    static char text[BK_TEXT];
    struct bk_mem m = { (uint8_t *)a0, (uint8_t *)a1, (uint8_t *)b0, (uint8_t *)b1, recs, text, (uint8_t *)fb };

    printf("#define BK_SUM_INT      0x%08lXUL\n", (unsigned long)bk_int());
    printf("#define BK_SUM_MEM      0x%08lXUL\n", (unsigned long)bk_mem(&m));
    printf("#define BK_SUM_SORT     0x%08lXUL\n", (unsigned long)bk_sort(&m));
    printf("#define BK_SUM_STR      0x%08lXUL\n", (unsigned long)bk_str(&m));
    printf("#define BK_SUM_FIX      0x%08lXUL\n", (unsigned long)bk_fix());
    printf("#define BK_SUM_FLOAT    0x%08lXUL\n", (unsigned long)bk_float(&bk_soft));
    printf("#define BK_SUM_FLOAT_AP 0x%08lXUL\n", (unsigned long)bk_float(&host));
    printf("#define BK_SUM_FRAME    0x%08lXUL\n", (unsigned long)bk_frame(&m, &bk_soft));
    return 0;
}
