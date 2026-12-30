/* benchk.h: BENCH's kernels (oodos issue 261; the oocs wiki's "OODOS BENCH (benchmark command)"), the work BENCH
 * times. Plain C on <stdint.h>'s types alone, so that the same file builds for the OO-2 by oocc (int 16 bits, no
 * floating point, no long long) and on the host (tools/bench_sums.c), which prints the answers BENCH checks against.
 *
 * Each kernel does a fixed amount of work, its passes, and returns a 32-bit checksum of everything it worked out. The
 * answer is known in advance (BK_SUM_*), so a wrong answer is caught however fast it came. The kernels are BENCH's
 * own code, written for it: nothing of Dhrystone's or any other benchmark's.
 *
 * The memory a kernel works in is the caller's (struct bk_mem): BENCH gives each copy of itself its own. */
#ifndef OODOS2_BENCHK_H
#define OODOS2_BENCHK_H

#include <stdint.h>

/* The passes each kernel makes: sized so that each takes about 4 seconds on one CPU of the OO-2 revision 5 (kit
 * oo2/0.15), BENCH 1.0's reference. Changing one changes its answer and its reference time: a new BENCH version. */
#define BK_INT_PASSES   20u
#define BK_MEM_PASSES   33u     /* (each a round of fills and copies) */
#define BK_SORT_PASSES  2u
#define BK_STR_PASSES   3u
#define BK_FIX_PASSES   9u
#define BK_FLOAT_PASSES 8u
#define BK_FRAME_PASSES 3u

/* The sizes of the caller's memory. */
#define BK_BLOCK        32768u  /* mem's blocks: four of them, A and B as two halves each */
#define BK_RECS         4000u   /* sort's records */
#define BK_TEXT         7000u   /* str's text */
#define BK_FB_W         320u    /* frame's bitmap: a byte a pixel */
#define BK_FB_H         200u

struct bk_rec {
    uint16_t key, val;
};

struct bk_mem {
    uint8_t *a0, *a1, *b0, *b1;         /* mem: four blocks of BK_BLOCK bytes */
    struct bk_rec *recs;                /* sort: BK_RECS records */
    char *text;                         /* str: BK_TEXT bytes */
    uint8_t *fb;                        /* frame: BK_FB_W * BK_FB_H bytes */
};

/* The arithmetic float and frame do, the software's (benchk.c's) or the OO-AP's (bench.c's). Values are IEEE single's
 * bits; fixed point is 16.16. */
struct bk_ops {
    uint32_t (*add)(uint32_t a, uint32_t b);
    uint32_t (*sub)(uint32_t a, uint32_t b);
    uint32_t (*mul)(uint32_t a, uint32_t b);
    uint32_t (*sqrt)(uint32_t x);
    uint32_t (*sin)(uint32_t x);        /* x in [0, pi] */
    uint32_t (*from)(uint16_t n);       /* n as a value */
    int32_t (*fxmul)(int32_t a, int32_t b);     /* FixedMul: ((int64_t)a * b) >> 16, its low 32 bits */
};
extern const struct bk_ops bk_soft;     /* the CPU's own, benchk.c's */

/* The int kernel's program starts with this marker (in a SKIP), its first instruction a literal after it: BENCH's
 * tests (test_oo2_bench's bench_catches_a_wrong_answer and ..._in_the_second_copy) find the marker in memory and alter
 * that literal. The second thread's copy (benchk2.c) has a marker of its own, so each test alters the copy it means
 * whatever the order the two are linked in. */
#define BK_INT_MARK     "BnchInt1"
#define BK_INT_MARK2    "BnchInt2"

/* mem's and frame's checks, every byte after each pass, are not part of the work timed: when bk_untimed is set (BENCH
 * sets it; the host tool doesn't), each kernel calls it with 1 before a check and 0 after it, for the caller to stop its
 * clock between. */
extern void (*bk_untimed)(int on);

uint32_t bk_int(void);
uint32_t bk_mem(const struct bk_mem *m);
uint32_t bk_sort(const struct bk_mem *m);
uint32_t bk_str(const struct bk_mem *m);
uint32_t bk_fix(void);
uint32_t bk_float(const struct bk_ops *o);
uint32_t bk_frame(const struct bk_mem *m, const struct bk_ops *o);

/* (OODOS 2.18, oodos issue 264, step B1) the same kernels again, benchk2.c's: their own statics, for BENCH's second
 * thread, which runs a kernel while the first runs it too. */
extern const struct bk_ops bk2_soft;
extern void (*bk2_untimed)(int on);
uint32_t bk2_int(void);
uint32_t bk2_mem(const struct bk_mem *m);
uint32_t bk2_sort(const struct bk_mem *m);
uint32_t bk2_str(const struct bk_mem *m);
uint32_t bk2_fix(void);
uint32_t bk2_float(const struct bk_ops *o);
uint32_t bk2_frame(const struct bk_mem *m, const struct bk_ops *o);

/* The answers, as tools/bench_sums.c prints them: it runs these very kernels on the host. The OO-AP's float has its
 * own, for the card's sin is correctly rounded where the software's series is within a few units of the last place:
 * the host works it out with its own IEEE single arithmetic and sin rounded once, which is what the card does (its
 * add, multiply and square root rounded to nearest-even, as the software's are). Its frame, FixedMul alone on the card,
 * is the software's bit for bit. */
#define BK_SUM_INT      0xA21273F2UL
#define BK_SUM_MEM      0x79AC801AUL
#define BK_SUM_SORT     0xCFDF98A0UL
#define BK_SUM_STR      0xB0DC4FA1UL
#define BK_SUM_FIX      0x6F61D677UL
#define BK_SUM_FLOAT    0x878D4554UL
#define BK_SUM_FLOAT_AP 0xAA9F07E0UL
#define BK_SUM_FRAME    0x9DEC9E22UL

#endif
