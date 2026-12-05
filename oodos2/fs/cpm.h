/* cpm.h: OODOS 2.x's CP/M driver (stage S9; hw/future/s9-cpm.md; fs.md, "CP/M volumes"; oodos2.md, D4): a CP/M 3
 * file system (or CP/M 2.2's, apple-do) in an image file, read and written for data exchange, one user area a mount.
 *
 * Written to OOFS's rules for the C (fs.md): C99, no malloc, no recursion, no floating point, a small stack, bytes
 * on disk by accessors; and to vbcc's (s1-toolchain.md): int may be 16 bits, a 32-bit value is never masked to a
 * byte with &. It reaches the image only through a struct oofs_dev (512-byte sectors from the image's first byte),
 * and the time only through an oofs_clock_fn, so the same code runs in OOFS.BIN over the kernel's block layer and on
 * the host over an image in memory. The format's meaning is from the CP/M 3 manuals, read for meaning only, and
 * 1.x's hw/oodos.md ("Disk format"); no Digital Research text or code.
 *
 * One instance an image (the owner's decision 3, 2026-12-04): every mount of the image shares its struct cpm, so
 * its directory, its allocation vector and its buffers are one; each call names the user area it is for, and a scan
 * skips the other users' entries.
 *
 * What it keeps of CP/M 3 (the owner's decision 4, the keep/drop table in fs.md): the directory, extents and
 * allocation; user areas; the date stamps (SFCBs) as the dates, the label's mode honoured on write; R/O, SYS and
 * ARC (t1'-t3') as the locked, system and archive flags; f1'-f4' as one opaque attribute; passwords and XFCBs kept
 * on disk, never checked (deleted and renamed with their files, as CP/M 3 does); the directory label read only;
 * the exact length from the last record's byte count (S1, as CP/M 3 and cpmtools keep it); types from the
 * extension, by liboofs's table.
 *
 * Errors are liboofs's codes (oofs.h), so fs.c maps them once with OOFS's, and CPM_EUNSUPP for what a CP/M volume
 * can't do (a folder, an attribute item other than CPMF, a type or creator of its own, the hidden flag). */
#ifndef OODOS2_CPM_H
#define OODOS2_CPM_H

#include <stdint.h>
#include "oofs.h"

#define CPM_EUNSUPP     (-64)   /* the volume can't do that (fs.c: E_UNSUPP) */

#define CPM_FORMATS     4       /* oodos/diskdefs's three, and cpmtools's apple-do */
#define CPM_WIN         8u      /* a call's window: the file's directory entries it can touch at once */
#define CPM_ID_FIRST    2u      /* a file's ID: its extent 0 entry's index + 2 (1 is the root, OOFS_ID_ROOT) */
#define CPM_ATTR_TAG    "CPMF"  /* the one attribute item: f1'-f4', bits 0-3 of its one byte */

/* A format, as a diskdef has it (oodos/diskdefs; cpmtools's own apple-do). */
struct cpm_format {
    const char *name;
    uint32_t sectors;           /* the image's size in 512-byte sectors, the whole format */
    uint16_t seclen;            /* a CP/M sector's bytes: 512, or 256 (apple-do) */
    uint16_t sectrk;            /* sectors a track */
    uint16_t boottrk;           /* tracks before the directory */
    uint16_t bls;               /* a block's bytes */
    uint16_t maxdir;            /* directory entries */
    uint16_t dsm;               /* the last block's number */
    uint8_t skew;               /* 1: apple-do's sector skew */
    uint8_t os3;                /* 1: a CP/M 3 format (it may have SFCBs and a label) */
};
extern const struct cpm_format cpm_formats[CPM_FORMATS];

/* The format by an image's size in sectors, or by its name (any case): its index, or -1. */
int cpm_format_by_size(uint32_t sectors);
int cpm_format_by_name(const uint8_t *name, uint16_t len);
/* The directory's bytes for format i: the memory cpm_mount wants for it, within one bank. */
uint32_t cpm_dir_bytes(int i);

/* An image's instance. The caller gives the memory (this, and the directory's), and keeps it until the last mount
 * of the image has gone. */
struct cpm {
    const struct cpm_format *f;
    struct oofs_dev *dev;
    oofs_clock_fn clock;
    void *clock_user;
    uint8_t *dir;               /* the whole directory, maxdir x 32 bytes, read at mount */
    uint32_t boot;              /* the boot tracks' bytes */
    uint32_t ebytes;            /* the bytes one directory entry addresses: 16 KB x (EXM + 1) */
    uint32_t change;            /* up by one at every change, any user's */
    uint16_t dirblocks;         /* the directory's blocks, the first of the allocation vector */
    uint16_t nfree;             /* blocks free */
    uint16_t label;             /* the label's entry, or 0xFFFF */
    uint8_t exs;                /* log2(EXM + 1) */
    uint8_t ptr16;              /* 1: 8 block pointers of 16 bits an entry; 0: 16 of 8 bits */
    uint8_t mode;               /* the label's stamp mode (byte 12), 0 without a label */
    uint8_t stamps;             /* 1: the directory has SFCBs (every fourth entry) */
    uint8_t rdonly;             /* mounted read-only: nothing is written */
    uint8_t pad;
    uint8_t dirty[16];          /* a bit a 512 bytes of the directory: written by cpm_sync */
    uint32_t k0;                /* the window: entries k0 to k0 + CPM_WIN - 1 of the file (win[], 0xFFFF none) */
    uint16_t win[CPM_WIN];
    uint8_t sec[512];           /* a sector, for pieces of one */
    uint8_t alv[512];           /* the allocation vector, a bit a block (bit 1 used): 4096 blocks at most */
    uint8_t held[512];          /* blocks freed since the directory was last written: not taken again until it is */
    uint8_t nheld;              /* 1: some are held */
};

/* Mount: the directory read (into dir, cpm_dir_bytes(fmt) bytes), the allocation vector built from it, the label
 * and SFCBs found. 0, or OOFS_EIO, or OOFS_ECORRUPT for a block pointer out of range or used twice. */
int cpm_mount(struct cpm *c, int fmt, struct oofs_dev *dev, uint8_t *dir, oofs_clock_fn clock, void *clock_user,
              int rdonly);
/* The directory's changed sectors written, then the device's barrier; the blocks freed before it free to take. */
int cpm_sync(struct cpm *c);

/* The entries, as liboofs's (kind, flags, type, dates, length, name), for user u. The root is OOFS_ID_ROOT, a
 * folder holding every file of the user; a file's ID is CPM_ID_FIRST + its extent 0 entry's index. */
int cpm_get(struct cpm *c, uint8_t u, uint32_t id, struct oofs_entry *e);
int cpm_lookup(struct cpm *c, uint8_t u, const uint8_t *name, uint16_t len, struct oofs_entry *e);
/* The next file of user u from entry *cursor on (0 the first), in the directory's order: OOFS_ENOENT past the last. */
int cpm_readdir(struct cpm *c, uint8_t u, uint16_t *cursor, struct oofs_entry *e);
/* The user's file count. */
uint16_t cpm_files(struct cpm *c, uint8_t u);
/* The label's name (up to 12 characters and the 0), "" without one. */
void cpm_label(struct cpm *c, char *out);

/* A new empty file (OOFS_EEXIST if the user has the name, OOFS_ENAME for one that isn't 8.3, OOFS_ENOSPC for a full
 * directory); e gets it. */
int cpm_create(struct cpm *c, uint8_t u, const uint8_t *name, uint16_t len, struct oofs_entry *e);
/* Bytes at pos: what was read (to the end) or written (on OOFS_ENOSPC, what fitted) in *done. A write past the end
 * fills the gap with zeros; the file's length is then the larger. */
int cpm_read(struct cpm *c, uint8_t u, uint32_t id, uint32_t pos, void *buf, uint32_t n, uint32_t *done);
int cpm_write(struct cpm *c, uint8_t u, uint32_t id, uint32_t pos, const void *buf, uint32_t n, uint32_t *done);
/* The length set: shorter frees the blocks and entries past it, longer adds zeros. */
int cpm_truncate(struct cpm *c, uint8_t u, uint32_t id, uint32_t len);
/* Every entry of the file freed, and its XFCB; its blocks free. */
int cpm_remove(struct cpm *c, uint8_t u, uint32_t id);
/* Every entry renamed (each keeping its attribute bits), and its XFCB. */
int cpm_rename(struct cpm *c, uint8_t u, uint32_t id, const uint8_t *name, uint16_t len);
/* FS_SETINFO's fields (which: os.h's FSW_ bits): the locked, system and archive flags (CPM_EUNSUPP for another
 * set), the dates (CPM_EUNSUPP without SFCBs, or the created date where the label stamps access); a type, creator or
 * Finder info CPM_EUNSUPP. */
int cpm_set(struct cpm *c, uint8_t u, uint32_t id, uint16_t which, const struct oofs_entry *e);
/* The file opened: its access stamp, if the label asks for them. */
int cpm_opened(struct cpm *c, uint8_t u, uint32_t id);
/* f1'-f4' as bits 0-3 of *bits; set: every entry's (bits 4-7 must be 0). */
int cpm_fattr_get(struct cpm *c, uint8_t u, uint32_t id, uint8_t *bits);
int cpm_fattr_set(struct cpm *c, uint8_t u, uint32_t id, uint8_t bits);

#endif
