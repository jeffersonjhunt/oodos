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
/* The device groups (S12, D10): each device opened, owned by its process, put back at its close or its end. */
#define IN_OPEN         0x1200u /* (S12a) own the input device: the kinds of event, INO_ flags */
#define IN_CLOSE        0x1201u /* give it back */
#define IN_READ         0x1202u /* events into a buffer */
#define IN_FLUSH        0x1203u /* the events waiting thrown away */
#define IN_STATUS       0x1204u /* the device's state, into a struct in_status */
#define IN_ENABLE       0x1205u /* the kinds of event wanted */
#define IN_CONFIG       0x1206u /* the keyboard's repeat, layout and lights, the mouse's mode */
#define TM_OPEN         0x1300u /* (S12a) own the VIA's timer 1 */
#define TM_CLOSE        0x1301u /* give it back */
#define TM_MS           0x1302u /* the milliseconds since the machine started */
#define TM_TICKS        0x1303u /* the kernel's ticks since then */
#define TM_SLEEP        0x1304u /* wait a number of milliseconds */
#define TM_INFO         0x1305u /* the tick's period, the VIA's clock, timer 1's owner */
#define SIO_OPEN        0x1400u /* (S12a) own COM2 */
#define SIO_CLOSE       0x1401u /* give it back */
#define SIO_CONFIG      0x1402u /* its speed, format and flow control */
#define SIO_READ        0x1403u /* bytes received */
#define SIO_WRITE       0x1404u /* bytes sent */
#define SIO_STATUS      0x1405u /* bytes waiting, line errors, the modem lines */

/* The groups and their interface versions, as OS_VERSION's table gives them. */
#define OS_GROUPS       0x15u   /* groups $00-$14: those with no functions yet have version 0 */
#define OS_IFACE_SYS    4u      /* 2: OS_TIME_GET and OS_TIME_SET; 3: OS_STATUS, OS_NOTICE, OS_MONITOR (S8); 4: OS_REBOOT */
#define OS_IFACE_CON    1u
#define OS_IFACE_FS     2u      /* group $03's, when OOFS.BIN is loaded (else 0); 2: CP/M volumes (S9) */
#define OS_IFACE_PROC   1u      /* group $04's, when OOFS.BIN is loaded (else 0) */
#define OS_IFACE_IN     1u      /* group $12's, input (S12a) */
#define OS_IFACE_TM     1u      /* group $13's, timing (S12a) */
#define OS_IFACE_SIO    1u      /* group $14's, serial (S12a) */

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
#define E_NODEV         0x0018u /* no such device: its card isn't fitted, or isn't a revision OODOS drives (S12) */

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

/* The device groups (S12): a device is opened by a program, which owns it until it closes it or ends; then OODOS puts
 * it back as it was. Another open of an exclusive device is E_BUSY; a call on a device the caller hasn't opened is
 * E_NOTFOUND (no one has) or E_BUSY (another has); a card that isn't there, E_NODEV at the open. The blocks are
 * os.inc's, byte for byte. */

/* Group $12, input (S12a). */
#define INK_KEY         0x01u   /* the kinds: the keyboard's keys, down and up */
#define INK_MOUSE       0x02u   /* the mouse */
#define INK_GAME        0x04u   /* the game port's buttons, with the paddles */
#define INK_DEVICE      0x08u   /* a device plugged in or out */
#define INK_PAD         0x10u   /* the gamepads */
#define INK_ALL         0x1Fu
#define INO_TAKE        0x0100u /* in_open: the USB keyboard's characters kept from the console while the owner runs */
#define IEK_KEY         1u      /* an event's kind */
#define IEK_MOUSE       2u
#define IEK_GAME        3u
#define IEK_DEVICE      4u
#define IEK_PAD         5u
#define IEF_UP          0x01u   /* its flags: a key's release */
#define IEF_REPEAT      0x02u   /* the keyboard's repeat of the key held */
#define IEF_CHAR        0x04u   /* ch holds the character the key made */
#define IEF_LOST        0x80u   /* events were lost to a full queue before this one */
#define IN_QUEUE        64u     /* events the queue holds */
#define IRF_WAIT        0x0001u /* in_read: wait for one */
#define ISF_TAKEN       0x01u   /* in_status's flags: the console's keys are taken */
#define ICW_REPEAT      0x0001u /* in_config's which */
#define ICW_LAYOUT      0x0002u
#define ICW_LEDS        0x0004u
#define ICW_MOUSE       0x0008u

struct in_event {               /* 16 bytes (os.inc's IE_) */
    uint8_t kind, flags;        /* IEK_, IEF_ */
    uint8_t unit, mods;         /* a gamepad's number; the modifiers held (USB HID's order) */
    uint32_t time;              /* milliseconds since the machine started */
    uint16_t code;              /* key: its HID usage; mouse, game, pad: buttons; device: DEVICES, PADS << 8 */
    int16_t x, y;               /* mouse: movement or position; game: paddles 0|1<<8, 2|3<<8; pad: buttons changed */
    int8_t z;                   /* mouse: the wheel */
    uint8_t ch;                 /* key: its character, with IEF_CHAR */
};
struct in_read {                /* IN_READ: A (and done) the events read */
    uint16_t len, flags;        /* IRF_ */
    struct in_event *buf;
    uint16_t max, done;
};
struct in_status {              /* IN_STATUS */
    uint16_t len;               /* in: the room; out: the bytes filled */
    uint16_t owner, kinds, waiting, lost;
    uint8_t devices, pads, mods, mbuttons, game, flags; /* flags: ISF_ */
    uint8_t paddle[4];
};
struct in_config {              /* IN_CONFIG: which names what is set; every field comes back as it is now */
    uint16_t len, which;        /* ICW_ */
    uint8_t repeat, layout, leds, mouse;
    uint16_t maxx, maxy;
};

/* Group $13, timing (S12a). */
#define TM_T1           1u      /* the VIA's timer 1 */
struct tm_info {                /* TM_INFO */
    uint16_t len;               /* in: the room; out: the bytes filled */
    uint16_t tick_ms;           /* the kernel's tick */
    uint32_t via_hz;            /* the VIA's clock */
    uint16_t t1_owner;          /* timer 1's owner's process ID, 0 for none */
};

/* Group $14, serial (S12a). */
#define SIO_COM1        1u      /* the console's: SIO_OPEN is E_BUSY */
#define SIO_COM2        2u
#define SIO_PAR_NONE    0u
#define SIO_PAR_ODD     1u
#define SIO_PAR_EVEN    2u
#define SIO_PAR_MARK    3u
#define SIO_PAR_SPACE   4u
#define SIO_FLOW_NONE   0u
#define SIO_FLOW_RTS    1u      /* RTS dropped while OODOS's buffer is full; sending while CTS is asserted */
#define SIO_BUFFER      128u    /* bytes received OODOS holds */
#define SRF_WAIT        0x0001u /* sio_read: wait for one byte */
#define SSE_OVERRUN     0x02u   /* sio_status's errors */
#define SSE_PARITY      0x04u
#define SSE_FRAMING     0x08u
#define SSE_BREAK       0x10u
#define SSF_HELD        0x01u   /* sio_status's flags: OODOS's buffer full, the UART holding the rest */
struct sio_config {             /* SIO_CONFIG */
    uint16_t len, port;
    uint32_t baud;              /* 50 to 115,200: a standard rate */
    uint8_t bits, parity, stop, flow; /* 5-8; SIO_PAR_; 1 or 2; SIO_FLOW_ */
};
struct sio_rw {                 /* SIO_READ, SIO_WRITE: A (and done) the bytes moved */
    uint16_t len, port, flags;  /* flags: SIO_READ's SRF_ */
    void *buf;
    uint16_t count, done;
};
struct sio_status {             /* SIO_STATUS */
    uint16_t len, port;         /* len: in, the room; out, the bytes filled */
    uint16_t waiting;
    uint8_t errors, msr, lsr, flags; /* SSE_; the UART's MSR and LSR; SSF_ */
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

/* Group $12, input. Each returns 0 or the error (E_). */
unsigned in_open(unsigned kinds, unsigned flags);       /* kinds INK_, flags INO_ */
unsigned in_close(void);
unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done);
unsigned in_flush(unsigned *thrown);
unsigned in_status(struct in_status *s);        /* s->len set to sizeof first */
unsigned in_enable(unsigned kinds, unsigned *now);
unsigned in_config(struct in_config *c);        /* c->which and the fields it names set first */

/* Group $13, timing. */
unsigned tm_open(unsigned timer);
unsigned tm_close(unsigned timer);
unsigned long tm_ms(void);                      /* never fails */
unsigned long tm_ticks(void);
unsigned tm_sleep(unsigned ms);
unsigned tm_info(struct tm_info *t);            /* t->len set to sizeof first */

/* Group $14, serial. */
unsigned sio_open(unsigned port);
unsigned sio_close(unsigned port);
unsigned sio_config(struct sio_config *c);      /* c->len set to sizeof first */
unsigned sio_read(unsigned port, void *buf, unsigned count, unsigned flags, unsigned *done);
unsigned sio_write(unsigned port, const void *buf, unsigned count, unsigned *done);
unsigned sio_status(struct sio_status *s);      /* s->len and s->port set first */

#endif
