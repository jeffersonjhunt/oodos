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
 * kernel.inc's OFA_ (oocc packs structs; on the host it is only ever a C struct). */
struct fs_args {
    uint16_t op;                /* group $03's operation: the function's low byte; or the kernel's own, FSK_ */
    uint16_t a;                 /* the caller's A */
    void *ptr;                  /* the caller's A and Y as a 24-bit pointer (its block, or its string) */
    uint8_t *proc;              /* the caller's process record (kernel.inc's PR_) */
    uint16_t ra, rx;            /* out: A and X, when the call returns 0 */
};

/* The kernel's own operations, past any of group $03's (kernel.inc's). */
#define FSK_STREAM      0x80u   /* console output to a file (console.s's cf_put): FS_WRITE's block, through the buffer */
#define FSK_SYNC        0x81u   /* FS_SYNC, its A the error of any stream's failed write (k_leave's) */

/* The entries (head.s's table): each returns 0 or D1's error. */
unsigned fs_init(void);                         /* the tables emptied; OS_IFACE_FS */
unsigned fs_call(struct fs_args *a);            /* a file call */
unsigned fs_end(struct fs_args *a);             /* a->a the owner whose program ended: its handles closed, every volume synced;
                                                   a->ra the error of a stream's bytes lost with the last use of it */

/* The process record's fields fs.c reads and writes (kernel.inc's PR_). */
#define FS_PR_ID        2       /* 1: the owner ID */
#define FS_PR_VOLUME    24      /* 2: the current volume: its slot + 1 in the low byte, its generation in the high */
#define FS_PR_FOLDER    26      /* 4: the current folder's ID */
#define FS_PR_STDIO     76      /* 2 each: (P8) the input, output and errors streams: a handle, 0 the console */
#define FS_PROCS        64      /* (P8) the owner IDs there are, 1 to this (kernel.inc's K_PROCS) */
#define FS_PR_STATE     3       /* 1: (2.14, oodos issue 40) the record's state: */
#define FS_PS_FREE      0       /*   free (PS_FREE), */
#define FS_PS_LOADING   2       /*   taken by the loader, not yet started (PS_LOADING) */
#define FS_PR_PVOL      85      /* 2: (2.14) the program's file's volume, as FS_PR_VOLUME encodes it; 0 none */
#define FS_PR_PFILE     87      /* 4: (2.14) its ID */
#define FS_PR_ENV       91      /* 2: (2.14) the environment's first page ($bbpp) */
#define FS_PR_ENVN      93      /* 1: (2.14) its pages, 0 for none */
#define FS_PR_SIZE      114     /* ((2.17) 114; 2.14) a record's bytes (kernel.inc's PR_SIZE): ID n's is the table's nth */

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

/* (S7) pages for an owner, KP_ flags in owner's high byte: the address of the first, 0 none. Freed by the owner's
 * end, never by the image. */
uint32_t kp_own(unsigned pages, unsigned owner);
#define KP_NOCROSS      0x0100u /* MF_NOCROSS: within one bank */
#define KP_BANK         0x0200u /* MF_BANK: from a bank's start */
/* (2.14, oodos issue 40) the run at p, owner's (kp_own's), given up: 0 or a K_E_ code. */
unsigned kp_ofree(void *p, unsigned owner);

/* ---- the loader (stage S7, hw/future/s7-loader.md): ld.c, the image's fourth entry ---- */

/* The kernel's call into the loader: kernel/run.s's ld_args, kernel.inc's LDA_. */
struct ld_args {
    uint16_t op;                /* LD_ */
    uint16_t owner;             /* LD_LOAD: the new program's ID, which its memory is given to */
    void *ptr;                  /* LD_LOAD: the caller's path; LD_CWD: the caller's block */
    uint8_t *proc;              /* the caller's process record */
    uint8_t *child;             /* LD_LOAD: the new program's record: its current volume and folder set here */
    uint32_t entry;             /* out: where it starts */
    uint16_t stack, dp;         /* out: its stack's and direct page's bytes */
    uint8_t dbr, flags;         /* out: its data bank; in: flags, reserved, 0 */
    uint16_t ra;                /* out: LD_CWD's A */
};
#define LD_LOAD         0       /* a program loaded: its segments allocated, read, relocated, its BSS zeroed */
#define LD_CWD          1       /* PROC_CWD */
#define LD_STDIO        2       /* (P8) PROC_STDIO: ptr the caller's block */
#define LD_OUTBUF       4       /* PROC_OUTBUF: ptr the caller's A, the size */
#define LD_INHERIT      3       /* (P8) proc's streams given to child, a user of their handles from here */
#define LD_PATH         5       /* (2.14, oodos issue 40) PROC_PATH: ptr the caller's block */
#define LD_ENVGET       6       /*   PROC_ENVGET: ptr the caller's block */
#define LD_ENVSET       7       /*   PROC_ENVSET */
#define LD_ENVLIST      8       /*   PROC_ENVLIST */
unsigned ld_call(struct ld_args *a);            /* 0 or D1's error */

/* What fs.c gives the loader: one file open at a time, the program's. */
unsigned fs_lopen(uint8_t *proc, const char *path, uint32_t *length);   /* a bundle's COMMAND.816 for a bundle */
unsigned fs_lread(uint32_t pos, void *buf, uint16_t n);                 /* exactly n bytes, or E_BADPROG */
unsigned fs_cwd(uint8_t *proc, char *buf, uint16_t cap, uint16_t *len);
unsigned fs_stdio(uint8_t *proc, void *block);                          /* (P8) */
unsigned fs_outbuf(uint16_t size, uint16_t *was);                       /* a redirected output's buffer */
void fs_inherit(const uint8_t *proc, uint8_t *child);                   /* (P8) */
void fs_lwhere(uint8_t *child);                         /* (2.14) the file fs_lopen opened, in child's record */
unsigned fs_path(uint8_t *proc, void *block, uint16_t *len);            /* (2.14) PROC_PATH */

#endif
