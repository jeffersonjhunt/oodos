/* main816.c: stage S1's trial on the 65C816: the smoke test, then the OOFS trial on a block device of RAM at
 * RAMDISK_BASE, which the harness reads back and compares with the host's image. */
#include <string.h>
#include "oofs.h"
#include "s1.h"

#define RAMDISK_BASE    0x100000UL      /* banks $10-$1F */
#define RAMDISK_SECTORS 2048UL          /* 1 MiB */

void smoke(void);
int trial(const struct oofs_dev *dev);

/* A sector never crosses a bank (each starts on a 512-byte boundary), so each is one memcpy of a far pointer whose
 * low 16 bits don't wrap; the caller's buffer is one object, which never crosses a bank either. */
static int rd_read(void *user, uint32_t lba, uint32_t count, void *buf)
{
    uint8_t *dst = buf;

    if (lba > RAMDISK_SECTORS || count > RAMDISK_SECTORS - lba)
        return OOFS_EIO;
    while (count--) {
        memcpy(dst, (const void *)(RAMDISK_BASE + lba * OOFS_SECTOR), OOFS_SECTOR);
        dst += OOFS_SECTOR;
        lba++;
    }
    return OOFS_OK;
}

static int rd_write(void *user, uint32_t lba, uint32_t count, const void *buf)
{
    const uint8_t *src = buf;

    if (lba > RAMDISK_SECTORS || count > RAMDISK_SECTORS - lba)
        return OOFS_EIO;
    while (count--) {
        memcpy((void *)(RAMDISK_BASE + lba * OOFS_SECTOR), src, OOFS_SECTOR);
        src += OOFS_SECTOR;
        lba++;
    }
    return OOFS_OK;
}

static int rd_barrier(void *user)
{
    return OOFS_OK;
}

static struct oofs_dev ramdisk;

int main(void)
{
    int r;

    s1_mark(S1_MARK_START);
    s1_nl();
    s1_puts("S1 BEGIN");
    s1_nl();
    smoke();
    ramdisk.user = 0;
    ramdisk.read = rd_read;
    ramdisk.write = rd_write;
    ramdisk.barrier = rd_barrier;
    ramdisk.sectors = RAMDISK_SECTORS;
    r = trial(&ramdisk);
    s1_say("S1 END", r);
    s1_mark(S1_MARK_END);
    return r;
}
