/* os.h: OODOS 2.x's system call from C (stage S4; hw/future/oodos2.md, D1 and D2; hw/future/s4-oscall.md).
 *
 * C programs call these wrappers, never OS_CALL itself, so that vbcc's calling convention never becomes OODOS's
 * (D1): the wrappers (oodos2/lib/os.c, over oodos2/lib/oscall.s's os_call) turn the call's carry into a return
 * value. The book is the OODOS 2.x Programmer's Guide, docs/oodos2-programmers-guide/: its chapter 4 is these
 * wrappers, and each function's entry is 03-function-reference.md#os-XXXX.
 *
 * The numbers, codes and layouts below are oodos2/include/os.inc's, for ca65; tools/os_names.py holds the two
 * together. OODOS 2.0's development series: free to change until 2.0 freezes them (D1).
 */
#ifndef OODOS2_OS_H
#define OODOS2_OS_H

#include <stdint.h>

/* The functions: group in the high byte, operation in the low. */
#define OS_VERSION      0x0000u /* the versions, into a struct os_version */
#define OS_EXIT         0x0001u /* end the program with an exit code */
#define OS_TIME_GET     0x0002u /* the date and time now, into a struct os_time */
#define OS_TIME_SET     0x0003u /* set the real-time clock from a struct os_time */
#define OS_STATUS       0x0004u /* (S8) the uptime, interrupts, keys lost, programs and memory, into a struct os_status */
#define OS_NOTICE       0x0005u /* (S8) what the kernel has kept to say (an unclaimed IRQ, a card change), said now */
#define OS_MONITOR      0x0006u /* (S8) leave OODOS for the ROM's monitor; back only with an older ROM (E_NOFUNC) */
#define OS_REBOOT       0x0007u /* (build 9) the volumes unmounted, then the ROM's cold boot; never returns */
#define CON_OUT         0x0100u /* a character to the console */
#define CON_IN          0x0101u /* wait for a key */
#define CON_STATUS      0x0102u /* is a key waiting? */
#define CON_WRITE       0x0103u /* a 0-ended string to the console */
#define FS_MOUNT        0x0300u /* mount an OOFS volume: an image file on the card, or the whole card */
#define FS_UNMOUNT      0x0301u /* unmount a volume by its name */
#define FS_VOLINFO      0x0302u /* the nth mounted volume, into a struct fs_volinfo */
#define FS_SYNC         0x0303u /* every volume's changes durable on the card */
#define FS_OPEN         0x0304u /* open a file or a folder by its path; the handle */
#define FS_CLOSE        0x0305u /* close a handle */
#define FS_READ         0x0306u /* read from a file at its position */
#define FS_WRITE        0x0307u /* write to a file at its position */
#define FS_SEEK         0x0308u /* a handle's new position; the position */
#define FS_TRUNCATE     0x0309u /* a file's new length */
#define FS_INFO         0x030Au /* an entry's metadata, by path or handle, into a struct fs_info */
#define FS_SETINFO      0x030Bu /* change an entry's metadata */
#define FS_READDIR      0x030Cu /* a folder handle's next entry, into a struct fs_info */
#define FS_MKDIR        0x030Du /* make a folder */
#define FS_DELETE       0x030Eu /* delete a file or an empty folder */
#define FS_RENAME       0x030Fu /* rename or move an entry within its volume */
#define FS_CHDIR        0x0310u /* the program's current volume and folder */
#define FS_AGET         0x0311u /* an attribute stream item's value */
#define FS_ASET         0x0312u /* set an attribute stream item */
#define FS_ADEL         0x0313u /* remove an attribute stream item */
#define FS_ANEXT        0x0314u /* the attribute stream item after a tag */
#define PROC_RUN        0x0400u /* run a .816 program by its path, with a command line; its exit code */
#define PROC_ARGS       0x0401u /* the running program's command line */
#define PROC_SELF       0x0402u /* the running program's process ID, and its parent's */
#define PROC_CWD        0x0403u /* the current volume and folder, as a path */
#define VID_INFO        0x1000u /* the card and who holds the display, into a struct vid_info */
#define VID_OPEN        0x1001u /* take the display (exclusive: E_BUSY if it is held) */
#define VID_CLOSE       0x1002u /* give the display back: the console's screen restored, the caller's surfaces unmapped */
#define VID_ALLOC       0x1003u /* a surface, from a struct vid_surface; A its number */
#define VID_FREE        0x1004u /* free a surface */
#define VID_MAP         0x1005u /* a surface mapped into the aperture: its address */
#define VID_UNMAP       0x1006u /* a surface out of the aperture */
#define VID_PALSET      0x1007u /* palette entries set, from a struct vid_range */
#define VID_PALGET      0x1008u /* palette entries read, into a struct vid_range's buffer */
#define VID_LAYER       0x1009u /* a layer's surfaces, type, scroll and visibility, from a struct vid_layer */
#define VID_DISPLAY     0x100Au /* the border, the sprites on or off, their image surface, from a struct vid_display */
#define VID_SPRITES     0x100Bu /* sprite entries set, in the card's layout, from a struct vid_range */
#define VID_DRAW        0x100Cu /* one of the card's draw commands, from a struct vid_draw */

/* The groups and their interface versions, as OS_VERSION's table gives them. */
#define OS_GROUPS       0x11u   /* groups $00-$10: $02 (memory) has no functions yet and $05-$0F are reserved, their versions 0 */
#define OS_IFACE_SYS    4u      /* 2: OS_TIME_GET and OS_TIME_SET; 3: OS_STATUS, OS_NOTICE, OS_MONITOR (S8); 4: OS_REBOOT */
#define OS_IFACE_CON    1u
#define OS_IFACE_FS     2u      /* group $03's, when OOFS.BIN is loaded (else 0); 2: CP/M volumes (S9) */
#define OS_IFACE_PROC   1u      /* group $04's, when OOFS.BIN is loaded (else 0) */
#define OS_IFACE_VID    1u      /* group $10's, when the video card is up (else 0) (S12b) */

/* Errors: one set for every group. 0 is success, never an error. */
#define E_NOFUNC        0x0001u /* no function has that number */
#define E_BADARG        0x0002u /* an argument is out of range */
#define E_NOMEM         0x0003u /* not enough memory */
#define E_NOTFOUND      0x0004u /* no such thing */
#define E_FULL          0x0005u /* a table OODOS keeps is full */
#define E_BUSY          0x0006u /* in use by another */
#define E_BREAK         0x0007u /* an exit code: Break ended the program */
#define E_FAULT         0x0008u /* an exit code: the program ran BRK or COP */
#define E_IO            0x0009u /* a device failed: a read or write error, or no answer in time (S5) */
#define E_NOMEDIA       0x000Au /* no card in the slot */
#define E_WPROT         0x000Bu /* write-protected, or mounted read-only */
#define E_CHANGED       0x000Cu /* the card was changed: what was cached of it is gone */
#define E_EXISTS        0x000Du /* the name is taken, in any case (S6, the file group) */
#define E_NOTEMPTY      0x000Eu /* the folder has entries */
#define E_NOTDIR        0x000Fu /* a file where a folder is needed */
#define E_ISDIR         0x0010u /* a folder where a file is needed */
#define E_BADNAME       0x0011u /* a name or path the rules refuse */
#define E_NOSPACE       0x0012u /* the volume is full */
#define E_BADFS         0x0013u /* no OOFS volume there, or one of a format version OODOS doesn't read */
#define E_DAMAGED       0x0014u /* the volume breaks the format's rules or is marked damaged: fsck.oofs first */
#define E_NOTIME        0x0015u /* the real-time clock has no time: never set, or its battery failed */
#define E_BADPROG       0x0016u /* not a program this OODOS runs: a .816 header, segment or relocation (S7) */
#define E_UNSUPP        0x0017u /* the volume can't do that: a folder or an item a CP/M volume doesn't keep (S9) */
#define E_NOTOPEN       0x0018u /* the device isn't open by the caller: open it first (VID_OPEN) (S12b) */
#define E_APERTURE      0x0019u /* no room in the video aperture: unmap a surface first (S12b) */

/* OS_VERSION's block. Set len to its size before the call; OODOS fills as much as fits and sets len to the bytes it
 * filled. A later OODOS may make the block longer at its end, never otherwise. */
#define OSVF_DEV        0x01u   /* flags: a development build (2.0-dev) */
struct os_version {
    uint16_t len;               /* in: the room (2 at least); out: the bytes filled */
    uint8_t major, minor;       /* OODOS's version: 2.0 */
    uint16_t build;             /* the build number */
    uint8_t flags, reserved;    /* OSVF_ bits; 0 */
    uint8_t rom_major, rom_minor; /* the ROM BIOS's version */
    uint16_t record;            /* the boot record's version */
    uint16_t ngroups;           /* the groups in the table */
    uint16_t group[OS_GROUPS];  /* each group's interface version, from group 0 (0: no such group) */
};

/* OS_TIME_GET's and OS_TIME_SET's block (os.inc's TMB_): a date and time, local, as the real-time clock keeps it.
 * Set len to its size before the call; OS_TIME_GET sets it to the bytes it filled. */
struct os_time {
    uint16_t len;               /* in: the room (sizeof, 12, at least); out: the bytes filled */
    uint16_t year;              /* 2000-2199 */
    uint8_t month, day;         /* 1-12, 1-31 */
    uint8_t hour, minute, second; /* 0-23, 0-59, 0-59 */
    uint8_t weekday;            /* out: 1-7, 1 Sunday (OS_TIME_SET works it out) */
    uint16_t ms;                /* out: 0-999 (OS_TIME_SET starts the second at the call) */
};

/* OS_STATUS's block (S8, os.inc's STB_): what the kernel counts. Set len to its size before the call; OODOS fills as
 * much as fits and sets len to the bytes it filled. */
struct os_status {
    uint16_t len;               /* in: the room (2 at least); out: the bytes filled */
    uint16_t flags;             /* reserved, 0 */
    uint32_t ms;                /* the milliseconds since the machine started */
    uint32_t ticks;             /* the kernel's ticks since then */
    uint16_t spurious;          /* spurious interrupts */
    uint16_t unclaimed;         /* interrupts no driver claimed, their cards silenced */
    uint16_t keys_lost;         /* keys a full queue dropped (stops at 65,535) */
    uint16_t procs;             /* programs running, the caller among them */
    uint32_t free;              /* the memory free, in bytes */
    uint32_t pool;              /* bank 0's pool free, in bytes */
};

/* Group $03, files (S6): OOFS volumes, paths and handles (hw/future/s6-oofs.md). Every block below starts with its
 * length: set len to sizeof the struct (or less, for a shorter block OODOS reads or fills no more of) before the
 * call. The layouts are os.inc's FS block offsets, byte for byte: vbcc packs structs, and each field is at an even
 * offset. A pointer is 24 bits in 4 bytes, its top byte 0; a buffer never crosses a bank. */
#define FS_HANDLES      32u     /* handles open at once, every program's together */
#define FS_VOLUMES      8u      /* volumes mounted at once */
#define FS_NAME_MAX     255u    /* an entry's name, in characters (Latin-1) */
#define FS_VOLNAME_MAX  31u     /* a volume's name as mounted */

/* FS_MOUNT's flags */
#define FSM_RDONLY      0x0001u /* read-only */
#define FSM_CARD        0x0002u /* the whole card (unit 0), not an image file on it */
#define FSM_CPM         0x0004u /* a CP/M image: user and format say which (S9; FS_MOUNT's +12, +14) */
/* FS_OPEN's modes */
#define FSO_READ        0x0001u
#define FSO_WRITE       0x0002u
#define FSO_CREATE      0x0004u /* a file made if it isn't there */
#define FSO_TRUNC       0x0008u /* its length set to 0 (with FSO_WRITE) */
#define FSO_EXCL        0x0010u /* with FSO_CREATE: E_EXISTS if it is there */
#define FSO_APPEND      0x0020u /* each write at the end */
/* FS_SEEK's whence */
#define FSS_SET         0x0000u /* from the start */
#define FSS_CUR         0x0001u /* from the position (the offset signed) */
#define FSS_END         0x0002u /* from the end (the offset signed) */
/* fs_info's kind */
#define FSK_FOLDER      0x0001u
#define FSK_FILE        0x0002u
/* fs_info's flags (the volume's record's) */
#define FSF_LOCKED      0x0001u /* can't be written, truncated, renamed, moved or deleted */
#define FSF_HIDDEN      0x0002u
#define FSF_SYSTEM      0x0004u
#define FSF_BUNDLE      0x0008u /* a folder's only */
#define FSF_CUSTOMICON  0x0010u
#define FSF_ARCHIVED    0x0020u
/* FS_SETINFO's which */
#define FSW_FLAGS       0x0001u
#define FSW_CREATED     0x0002u
#define FSW_MODIFIED    0x0004u
#define FSW_ACCESSED    0x0008u
#define FSW_TYPE        0x0010u
#define FSW_CREATOR     0x0020u
#define FSW_FINDER      0x0040u
/* fs_volinfo's flags */
#define FSV_RDONLY      0x0001u /* mounted read-only */
#define FSV_CARD        0x0002u /* the whole card, unit 0 */
#define FSV_CPM         0x0004u /* a CP/M image's user area: user and format say which */

struct fs_mount {               /* FS_MOUNT: A the volume's number (0-7) */
    uint16_t len;
    uint16_t flags;             /* FSM_ */
    const char *path;           /* the image file's path on the card's FAT volume (not with FSM_CARD) */
    const char *name;           /* the name to mount it as (no ':'), or 0 for the volume's own */
    uint16_t user;              /* FSM_CPM: the user area, 0-15 (interface 2) */
    const char *format;         /* FSM_CPM: the format's name, or 0: found by the image's size (interface 2) */
};
struct fs_volinfo {             /* FS_VOLINFO: in index, the nth mounted volume from 0 */
    uint16_t len, index;
    uint16_t flags, unit;       /* FSV_; its block unit */
    uint32_t blocks, free, block_size;
    uint32_t files, folders, change;
    char name[32];              /* as mounted, 0-ended */
    char label[64];             /* the volume's own name, 0-ended */
    uint16_t user;              /* FSV_CPM: the user area (interface 2) */
    char format[14];            /* FSV_CPM: the format's name, 0-ended (interface 2) */
};
struct fs_open {                /* FS_OPEN: A the handle */
    uint16_t len, mode;         /* FSO_ */
    const char *path;
};
struct fs_rw {                  /* FS_READ, FS_WRITE: A (and done) the bytes moved */
    uint16_t len, handle;
    void *buf;
    uint16_t count, done;
};
struct fs_seek {                /* FS_SEEK: A and X the new position */
    uint16_t len, handle;
    int32_t offset;
    uint16_t whence;            /* FSS_ */
};
struct fs_trunc {               /* FS_TRUNCATE */
    uint16_t len, handle;
    uint32_t length;
};
struct fs_info {                /* FS_INFO, FS_SETINFO, FS_READDIR */
    uint16_t len;
    uint16_t handle;            /* in: the handle (FS_READDIR's folder; FS_INFO's and FS_SETINFO's when path is 0) */
    const char *path;           /* in: the entry's path, or 0 */
    uint16_t which;             /* in: FS_SETINFO's FSW_ bits */
    uint16_t reserved;
    uint32_t id, parent;
    uint16_t kind, flags;       /* FSK_, FSF_ */
    uint8_t type[4], creator[4];
    uint32_t created, modified, accessed;   /* FAT's packed form; 0 none */
    uint32_t length;            /* a file's data */
    uint32_t attr_length;       /* its attribute stream's bytes */
    uint32_t entries, change;   /* a folder's */
    uint8_t finder[32];
    uint16_t name_length;
    char name[256];             /* 0-ended; the root's is "" */
};
struct fs_rename {              /* FS_RENAME */
    uint16_t len, reserved;
    const char *from, *to;
};
struct fs_attr {                /* FS_AGET, FS_ASET, FS_ADEL, FS_ANEXT */
    uint16_t len, handle;       /* the handle when path is 0 */
    const char *path;
    uint8_t tag[4];             /* the item's tag; FS_ANEXT: in the one before (0 for the first), out the next */
    void *buf;                  /* FS_AGET: where the value goes; FS_ASET: the value */
    uint32_t cap;               /* FS_AGET: buf's room; FS_ASET: the value's bytes */
    uint32_t vlen;              /* out: the value's bytes */
};

/* Group $04, processes (S7): programs run from a path, in the .816 format (hw/future/s7-loader.md). */
#define PROC_ARGMAX     255u    /* a command line's characters at most */
#define PW_EXIT         0x0000u /* proc_run's how: OS_EXIT or RTL, the code the program's */
#define PW_BREAK        0x0001u /* Break ended it (the code E_BREAK) */
#define PW_FAULT        0x0002u /* it ran BRK or COP (the code E_FAULT) */

struct proc_run {               /* PROC_RUN: A the exit code, X how it ended (PW_) */
    uint16_t len, flags;        /* flags: reserved, 0 */
    const char *path;           /* a .816 file, or a bundle folder (its COMMAND.816) */
    const char *args;           /* the command line, 0-ended, or 0 for none */
};
struct proc_cwd {               /* PROC_CWD: A the path's length */
    uint16_t len, cap;          /* cap: buf's room, its 0 included */
    char *buf;
};

/* Group $10, video (S12b: the OO-2's video card; hw/future/s12b-video.md). The card's own terms throughout: the
 * surface formats, a layer's CONFIG byte, a sprite's 8-byte entry and the draw commands' arguments are the card's
 * (the Programmer's Guide, chapter 7). All but vid_info and vid_open need the display open by the caller (E_NOTOPEN). */
#define VID_SURFACES    32u     /* surfaces at once, every program's together */
#define VID_SURF_FIRST  0x0100u /* the first surface number (the card's handle); they run to 0x011F */
#define VFMT_I1         1u      /* the surface formats: 1 bit a pixel, the leftmost in bit 7 */
#define VFMT_I4         2u      /*   4 bits, the left pixel high */
#define VFMT_I8         3u      /*   a byte, a palette index */
#define VFMT_RGB444     4u      /*   a word, 0x0RGB (bit 15 transparent) */
#define VSF_CLEAR       0x0001u /* vid_surface's flags: zeroed */
#define VSF_MAPPABLE    0x0002u /*   placed in the aperture's run from the start (vid_map moves one that isn't) */
#define VLT_TEXT80      0x00u   /* a layer's CONFIG, bits 2-0 its type: text 80 x 30 (map the cells, tile the font) */
#define VLT_TEXT40      0x01u   /*   text 40 x 30 */
#define VLT_TILE        0x02u   /*   tiles (map the map, tile the tiles) */
#define VLT_BITMAP256   0x03u   /*   an I8 surface, at least 256 x 240, shown doubled */
#define VLT_BITMAP512   0x04u   /*   an I4 surface, at least 512 x 480 */
#define VLT_MONO        0x05u   /*   an I1 surface, at least 640 x 480 */
#define VLT_BITMAP640   0x06u   /*   an I8 surface, at least 640 x 480 */
#define VLT_DIRECT640   0x07u   /*   an RGB444 surface, at least 640 x 480 */
#define VCF_TILE16      0x08u   /* CONFIG: 16 x 16 tiles (else 8 x 8) */
#define VCF_TILE8BPP    0x10u   /*   tiles at 8 bits a pixel (else 4) */
#define VCF_MAPW64      0x20u   /*   a map 64 entries wide (else 32) */
#define VCF_MAPH64      0x40u   /*   64 high (else 32) */
#define VCF_BLINK       0x80u   /*   text: attribute bit 7 blinks */
#define VLW_ON          0x0001u /* vid_layer's which: what VID_LAYER changes: shown or not (flags) */
#define VLW_CONFIG      0x0002u /*   config */
#define VLW_MAP         0x0004u /*   map */
#define VLW_TILE        0x0008u /*   tile */
#define VLW_SCROLL      0x0010u /*   hscroll and vscroll */
#define VLW_PALOFS      0x0020u /*   palofs */
#define VLF_ON          0x0001u /* vid_layer's flags: the layer shown */
#define VDW_SPRITES     0x0001u /* vid_display's which: the sprites on or off, and FULL */
#define VDW_BORDER      0x0002u /*   the border's colour */
#define VDW_SPRIMG      0x0004u /*   the sprites' image surface */
#define VDF_SPRITES     0x0001u /* vid_display's flags: the sprites shown */
#define VDF_FULL        0x0002u /*   an entry's byte 3 bit 7 makes its sprite full resolution */
#define VIF_CARD        0x0001u /* vid_info's flags: the video card is up */
#define VIF_OPEN        0x0002u /*   a program holds the display (owner's) */
#define VOP_FILL        0x40u   /* vid_draw's operations, the card's opcodes: FILL, */
#define VOP_COPY        0x41u   /*   COPY, */
#define VOP_BLIT        0x42u   /*   BLIT, */
#define VOP_LINE        0x43u   /*   DRAWLINE, */
#define VOP_TEXT        0x44u   /*   DRAWTEXT (its font 0: the console's), */
#define VOP_VSYNC       0x50u   /*   VSYNC: back at the start of the next vertical blank */

struct vid_info {               /* VID_INFO: len in, the room; out, the bytes filled */
    uint16_t len, flags;        /* flags: VIF_ */
    uint16_t owner;             /* the process ID holding the display, 0 none */
    uint8_t fw_major, fw_minor; /* the card's firmware */
    uint16_t memsize;           /* card memory, in 64 KB units */
    uint8_t features, vfeatures; /* DP_FEATURES's byte 0 (the protocol's), then byte 2 (the video class's) */
    uint32_t aperture, apsize;  /* the aperture's address and bytes */
    uint32_t free;              /* card memory free, in bytes */
};
struct vid_surface {            /* VID_ALLOC: A the surface's number */
    uint16_t len;
    uint16_t width, height;     /* 1-4,096 pixels each */
    uint16_t format, flags;     /* VFMT_, VSF_ */
    uint16_t pitch;             /* out: a row's bytes */
    uint32_t size;              /* out: its bytes */
};
struct vid_range {              /* VID_PALSET, VID_PALGET (2-byte 0x0RGB entries), VID_SPRITES (8-byte entries) */
    uint16_t len, first, count;
    void *buf;                  /* count entries (not crossing a bank) */
};
struct vid_layer {              /* VID_LAYER */
    uint16_t len, layer;        /* layer: 0 or 1 */
    uint16_t which, flags;      /* VLW_, VLF_ */
    uint16_t config;            /* the card's CONFIG byte: VLT_ | VCF_ */
    uint16_t map, tile;         /* surfaces, or 0 for none */
    uint16_t hscroll, vscroll;  /* 0-1,023 */
    uint16_t palofs;            /* 0-255 */
};
struct vid_display {            /* VID_DISPLAY */
    uint16_t len, which, flags; /* VDW_, VDF_ */
    uint16_t border;            /* a palette index */
    uint16_t sprimg;            /* a surface (an entry's image is its offset in 256-byte units), or 0 */
};
struct vid_draw {               /* VID_DRAW */
    uint16_t len, op, arglen;   /* op: VOP_; arglen: 0-252 */
    const void *args;           /* the card's arguments (not crossing a bank) */
};

/* What the raw call gives back on success: A, and X for a 32-bit result. */
struct os_regs {
    uint16_t a, x;
};

/* The raw call: function fn, with A = a and Y = y. Returns 0 and fills *r (if r isn't 0) on success, or the error
 * (E_). For a function with no wrapper, and for testing: os_call(0x7F00, 0, 0, 0) is E_NOFUNC. */
unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r);

/* Group 0, the system. */
unsigned os_version(struct os_version *v);      /* 0 or the error; v->len set first */
void os_exit(unsigned code);                    /* never returns */
unsigned os_time_get(struct os_time *t);        /* 0 or the error (E_NOTIME: the clock isn't set); t->len set */
unsigned os_time_set(const struct os_time *t);  /* 0 or the error; year to second read, t->len set to sizeof first */
unsigned os_status(struct os_status *s);        /* (S8) 0 or the error; s->len set to sizeof first */
void os_notice(void);                           /* (S8) the kernel's notices said on the console now */
unsigned os_monitor(void);                      /* (S8) never returns, but E_NOFUNC with a ROM older than BIOS 0.8 */
void os_reboot(void);                           /* (build 9) never returns */

/* Group 1, the console. */
void con_putc(int c);                           /* c's low 8 bits */
int con_getc(void);                             /* waits; the character, 0-255 */
int con_status(void);                           /* 1 if a key is waiting, else 0 */
unsigned con_puts(const char *s);               /* the characters written */

/* Group 3, files. Each returns 0 or the error (E_); a result goes where its comment says. */
unsigned fs_mount(struct fs_mount *b, unsigned *vol);
unsigned fs_unmount(const char *name);
unsigned fs_volinfo(struct fs_volinfo *b);
unsigned fs_sync(void);
unsigned fs_open(const char *path, unsigned mode, unsigned *handle);
unsigned fs_close(unsigned handle);
unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done);
unsigned fs_write(unsigned handle, const void *buf, unsigned count, unsigned *done);
unsigned fs_seek(unsigned handle, long offset, unsigned whence, unsigned long *pos);
unsigned fs_truncate(unsigned handle, unsigned long length);
unsigned fs_info(struct fs_info *b);            /* b->len, and b->path or b->handle, set first */
unsigned fs_setinfo(struct fs_info *b);         /* b->which too */
unsigned fs_readdir(struct fs_info *b);         /* b->handle a folder's; E_NOTFOUND past the last */
unsigned fs_mkdir(const char *path);
unsigned fs_delete(const char *path);
unsigned fs_rename(const char *from, const char *to);
unsigned fs_chdir(const char *path);
unsigned fs_aget(struct fs_attr *b);
unsigned fs_aset(struct fs_attr *b);
unsigned fs_adel(struct fs_attr *b);
unsigned fs_anext(struct fs_attr *b);

/* Group 4, processes. Each returns 0 or the error (E_). */
unsigned proc_run(const char *path, const char *args, unsigned *code, unsigned *how);  /* waits for its end */
const char *proc_args(void);                    /* the command line ("" for none) */
unsigned proc_self(unsigned *id, unsigned *parent);
unsigned proc_cwd(char *buf, unsigned cap, unsigned *len);

/* Group $10, video (S12b). Each returns 0 or the error (E_); a result goes where its comment says. */
unsigned vid_info(struct vid_info *b);          /* b->len set first */
unsigned vid_open(void);
unsigned vid_close(void);
unsigned vid_alloc(struct vid_surface *b, unsigned *surf);
unsigned vid_free(unsigned surf);
unsigned vid_map(unsigned surf, void **addr);   /* the surface's bytes in the aperture */
unsigned vid_unmap(unsigned surf);
unsigned vid_palset(unsigned first, unsigned count, const uint16_t *rgb);
unsigned vid_palget(unsigned first, unsigned count, uint16_t *rgb);
unsigned vid_layer(struct vid_layer *b);
unsigned vid_display(struct vid_display *b);
unsigned vid_sprites(unsigned first, unsigned count, const void *entries);
unsigned vid_draw(unsigned op, const void *args, unsigned arglen);
unsigned vid_fill(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, unsigned value);
unsigned vid_vsync(void);

#endif
