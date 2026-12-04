/* smoke.c: stage S1's C smoke test. Each line it prints is a value worked out by the compiled code; the harness
 * compares the emulator's lines with the same program's on the host (host_ref.c), so a wrong answer anywhere shows
 * as a line that differs. What it covers: 32-bit arithmetic (the library helpers), shifts, signed and unsigned
 * compares, 8- and 16-bit wrap, a switch, function pointers, pointers to the stack (bank 0) and to static data
 * (another bank), struct copies, memcpy, memset and memcmp, and the assembly routine's call into C and back. */
#include <string.h>
#include "s1.h"

struct pair {
    uint16_t a;
    uint32_t b;
    uint8_t  c[5];
};

static uint8_t big[3000];               /* static data: in a bank of its own on the 65C816 */
static const uint32_t table[4] = { 0x12345678UL, 0xFFFFFFFFUL, 0x80000000UL, 7UL };

static uint32_t f_add(uint32_t a, uint32_t b) { return a + b; }
static uint32_t f_mul(uint32_t a, uint32_t b) { return a * b; }
static uint32_t f_div(uint32_t a, uint32_t b) { return b ? a / b : 0xDEADu; }
static uint32_t f_mod(uint32_t a, uint32_t b) { return b ? a % b : 0xBEEFu; }

typedef uint32_t (*op_fn)(uint32_t, uint32_t);
static op_fn ops[4] = { f_add, f_mul, f_div, f_mod };

uint32_t s1_callback(uint32_t x)
{
    return x * 3u + 1u;
}

static void fill(uint8_t *p, uint16_t n, uint8_t seed)
{
    uint16_t i;

    for (i = 0; i < n; i++)
        p[i] = (uint8_t)(seed + i * 7u);
}

static int classify(int k)
{
    switch (k) {
    case 0: return 10;
    case 1: return 21;
    case 2: return 32;
    case 3: return 43;
    case 5: return 65;
    case 8: return 98;
    case 13: return 143;
    default: return -1;
    }
}

static uint32_t crc(const uint8_t *p, uint16_t n)
{
    uint32_t c = 0xFFFFFFFFUL;
    uint16_t i;
    int k;

    for (i = 0; i < n; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320UL & (0u - (c & 1u)));
    }
    return ~c;
}

void smoke(void)
{
    uint32_t acc = 1;
    uint8_t local[64];                  /* on the stack: bank 0 */
    struct pair p1, p2;
    int16_t s16;
    uint16_t u16;
    uint8_t u8;
    int i, j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            uint32_t r = ops[i](table[j], table[(j + 1) & 3]);
            acc = acc * 31u + r;
        }
    s1_say("smoke ops", (long)(acc & 0x7FFFFFFFUL));

    acc = 0;
    for (i = 0; i < 32; i++)
        acc ^= (0x9E3779B9UL << i) ^ (0x9E3779B9UL >> i);
    s1_say("smoke shifts", (long)(acc & 0x7FFFFFFFUL));

    s16 = -300;
    u16 = 65535u;
    u16 = (uint16_t)(u16 + 2u);
    u8 = 250;
    u8 = (uint8_t)(u8 + 10);
    s1_say("smoke wrap", (long)s16 * 1000L + (long)u16 * 100L + (long)u8);
    s1_say("smoke compare", (long)(((long)s16 < 0) * 4 + ((uint32_t)-1 > 5u) * 2 + (-1L < 5L)));
    s1_say("smoke divs", (-7L / 2L) * 100L + (-7L % 2L) * 10L + (7L / -2L));

    acc = 0;
    for (i = 0; i < 15; i++)
        acc = acc * 7u + (uint32_t)(classify(i) + 1);
    s1_say("smoke switch", (long)(acc & 0x7FFFFFFFUL));

    fill(big, sizeof big, 3);
    fill(local, sizeof local, 9);
    memcpy(big + 100, local, sizeof local);         /* bank 0 to the static bank */
    memcpy(local, big + 2000, 32);                  /* and back */
    memset(big + 500, 0xA5, 200);
    s1_say("smoke crc", (long)(crc(big, sizeof big) & 0x7FFFFFFFUL));
    s1_say("smoke crc local", (long)(crc(local, sizeof local) & 0x7FFFFFFFUL));
    s1_say("smoke memcmp", (long)((memcmp(big + 100, local + 32, 32) > 0) * 2 + (memcmp(big, big, 50) == 0)));

    p1.a = 0x1234;
    p1.b = 0xCAFEF00DUL;
    memcpy(p1.c, "abcde", 5);
    p2 = p1;
    p2.c[4] = 'z';
    s1_say("smoke struct", (long)(p2.a + (p2.b & 0xFFFFu) + p2.c[0] + p2.c[4] + p1.c[4]));

    s1_say("smoke asm", (long)s1_asm_sum(100000UL, 1000u, 7u));
}
