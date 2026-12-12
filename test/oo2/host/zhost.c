/**
 * @file zhost.c
 * @brief oodos2/cmds's DEFLATE on the host, for test_oo2_zip's check of it against Python's zlib (zip_host.py):
 * deflate.c and inflate.c with zcore.c, the hot loops in C, as the OO-2 has them in zcore.s.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 *   zhost deflate IN OUT     IN compressed to OUT, a raw DEFLATE stream; says "crc LEN OUTLEN"
 *   zhost inflate IN OUT     IN, a raw DEFLATE stream, expanded to OUT; says "crc LEN", or "error N" (exit 1)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zcodec.h"

static FILE *in, *out;
static uint8_t win[65536];

static unsigned rd(uint8_t *buf, unsigned n)
{
    /* (a few bytes at a time now and then, as a file may come) */
    static unsigned turn;
    if (++turn % 7u == 0 && n > 3u)
        n = 3;
    return (unsigned)fread(buf, 1, n, in);
}

static unsigned wr(const uint8_t *buf, unsigned n)
{
    return fwrite(buf, 1, n, out) == n ? n : 0;
}

int main(int argc, char **argv)
{
    uint32_t crc, len, olen;
    unsigned e;

    if (argc != 4 || (strcmp(argv[1], "deflate") && strcmp(argv[1], "inflate"))) {
        fprintf(stderr, "usage: zhost deflate|inflate IN OUT\n");
        return 2;
    }
    if (!(in = fopen(argv[2], "rb")) || !(out = fopen(argv[3], "wb"))) {
        perror("zhost");
        return 2;
    }
    crc_init();
    memset(win, 0xA5, sizeof win);      /* (nothing read before it is written) */
    if (!strcmp(argv[1], "deflate")) {
        e = deflate(win, rd, wr, &crc, &len, &olen);
        if (!e)
            printf("%08lx %lu %lu\n", (unsigned long)crc, (unsigned long)len, (unsigned long)olen);
    } else {
        e = inflate(win, rd, wr, &crc, &len);
        if (!e)
            printf("%08lx %lu\n", (unsigned long)crc, (unsigned long)len);
    }
    fclose(in);
    if (fclose(out))
        e = Z_WRITE;
    if (e) {
        printf("error %u\n", e);
        return 1;
    }
    return 0;
}
