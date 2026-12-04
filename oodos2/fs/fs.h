/* fs.h: OODOS 2.x's file group in C (stage S6; hw/future/s6-oofs.md): what fs.c shares with the two things it runs
 * under, OOFS.BIN's head (head.s, the kernel's shim and imports) and the tests' host build (test/oo2/host/).
 *
 * fs.c is portable C99 to OOFS's rules (fs.md, "Rules for the C"): no malloc, no recursion, no floating point, a
 * small stack. It reaches the kernel only through the imports below: the block layer's far entries (S5's bkf_*,
 * a request each), the page allocator, and the real-time clock (s-rtc.md). Under OODOS the imports are head.s's thunks to JMLs the kernel patches at
 * load; in the tests' host build they are a RAM device and malloc. So the same fs.c, over the same liboofs, runs on
 * the OO-2 and on the host, and a test compares the two volume for volume. */
#ifndef OODOS2_FS_H
#define OODOS2_FS_H

#include <stdint.h>
#include "os.h"

/* The kernel's call into the image: kernel/fs.s's of_args, filled by the shim for each call. The layout is
 * kernel.inc's OFA_ (vbcc packs structs; on the host it is only ever a C struct). */
struct fs_args {
    uint16_t op;                /* group $03's operation: the function's low byte */
    uint16_t a;                 /* the caller's A */
    void *ptr;                  /* the caller's A and Y as a 24-bit pointer (its block, or its string) */
    uint8_t *proc;              /* the caller's process record (kernel.inc's PR_) */
    uint16_t ra, rx;            /* out: A and X, when the call returns 0 */
};

/* The entries (head.s's table): each returns 0 or D1's error. */
unsigned fs_init(void);                         /* the tables emptied; OS_IFACE_FS */
unsigned fs_call(struct fs_args *a);            /* a file call */
unsigned fs_end(struct fs_args *a);             /* a->a the owner whose program ended: its handles closed, every volume synced */

/* The process record's fields fs.c reads and writes (kernel.inc's PR_). */
#define FS_PR_ID        2       /* 1: the owner ID */
#define FS_PR_VOLUME    24      /* 2: the current volume: its slot + 1 in the low byte, its generation in the high */
#define FS_PR_FOLDER    26      /* 4: the current folder's ID */

/* The block layer's request (kernel.inc's BR_), and its errors (K_E_), as the far entries take and give them. */
struct kio_req {
    uint8_t unit, flags;
    uint32_t lba;
    uint16_t count;
    void *buf;
    uint8_t reserved[4];
};
#define KIO_RO          0x02    /* BRF_RO */
#define KIO_MAX         128     /* BLK_MAX: sectors a request */
#define K_E_BADARG      1
#define K_E_NOMEM       2
#define K_E_NOTFOUND    3
#define K_E_FULL        4
#define K_E_BUSY        5
#define K_E_IO          6
#define K_E_NOMEDIA     7
#define K_E_WPROT       8
#define K_E_CHANGED     9
#define K_E_NOTIME      10      /* the clock has no time (rtc.s) */

/* The imports: 0 or a K_E_ code. */
unsigned kb_info(struct kio_req *r);
unsigned kb_read(struct kio_req *r);
unsigned kb_write(struct kio_req *r);
unsigned kb_barrier(struct kio_req *r);
unsigned kb_mount(struct kio_req *r);
unsigned kb_unmount(struct kio_req *r);
void *kp_alloc(unsigned pages);                 /* pages of the CPU's RAM within one bank, the kernel's; 0 none */
void kp_free(void *p);
unsigned kt_time(struct os_time *t);            /* the time now, as OS_TIME_GET (t->len set); 0 or K_E_NOTIME */

#endif
