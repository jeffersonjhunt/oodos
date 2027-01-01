/* os.h: OODOS 2.x's system call from C (stage S4; hw/future/oodos2.md, D1 and D2; hw/future/s4-oscall.md).
 *
 * C programs call these wrappers, never OS_CALL itself, so that a compiler's calling convention never becomes OODOS's
 * (D1): the wrappers (oodos2/lib/os.c, over oodos2/lib/oscall.s's os_call) turn the call's carry into a return
 * value. The book is the OODOS 2.x Programmer's Guide, docs/oodos2-programmers-guide/: its chapter 4 is these
 * wrappers, and each function's entry is 03-function-reference.md#os-XXXX.
 *
 * The numbers, codes and layouts below are oodos2/include/os.inc's, for ca65; tools/os_names.py holds the two
 * together. Frozen at OODOS 2.0: they only grow (AGENTS.md, "OODOS 2.0's interfaces are stable";
 * hw/future/freeze-2.0.md).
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
#define OS_CARDS        0x0008u /* (interface 6, OODOS 2.10) the cards fitted, into a struct os_cards */
#define CON_OUT         0x0100u /* a character to the console */
#define CON_IN          0x0101u /* wait for a key */
#define CON_STATUS      0x0102u /* is a key waiting? */
#define CON_WRITE       0x0103u /* a 0-ended string to the console */
#define CON_EWRITE      0x0104u /* (interface 2) the same, to the errors stream */
#define CON_FG          0x0105u /* (interface 3) wait until the caller has the console */
#define CON_CLEAR       0x0106u /* (interface 4) clear the screen, and a terminal on COM1 */
#define CON_MODE        0x0107u /* (interface 4) the caller's console mode (CNM_), or 0xFFFF to ask; the mode as it was */
#define CON_FORGET      0x0108u /* (interface 5) empty the screen's scrollback, the lines kept that scrolled off it */
#define CON_SIZE        0x0109u /* (interface 6) the terminal's size, its cell and its font, into a struct con_size */
#define CON_FONT        0x010Au /* (interface 6) the terminal's font, of any cell the screen shows; 0xFFFF to ask */
#define CON_CELLS       0x010Bu /* (interface 6) a rectangle of cells written to the terminal (struct con_cells) */
#define CON_SCREEN      0x010Cu /* (interface 6) the terminal's screen mode, an index into the video card's list (VID_MODE's);
                                   VSM_CURRENT to ask; the one before */
#define CON_POINTER     0x010Du /* (interface 7) the mouse's pointer shown by the terminal, or hidden (struct con_pointer) */
#define CON_PTRSHAPE    0x010Eu /* (interface 8) the program's own arrow for the pointer, or the card's (struct con_ptrshape) */
#define MEM_ALLOC       0x0200u /* (S12f) a block of pages, the caller's until it frees it or ends; its address */
#define MEM_FREE        0x0201u /* free a block MEM_ALLOC gave the caller */
#define MEM_INFO        0x0202u /* the memory free, the longest runs, what the caller holds: a struct mem_info */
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
#define PROC_START      0x0404u /* (interface 2) run a program beside the caller, not waiting; its ID */
#define PROC_WAIT       0x0405u /*   wait for a child's end and collect it; its ID */
#define PROC_KILL       0x0406u /*   end a process, as Break would */
#define PROC_LIST       0x0407u /*   the processes, into a block; how many there are */
#define PROC_YIELD      0x0408u /*   the rest of the caller's slice given up */
#define PROC_FG         0x0409u /*   the console given to a process (by the foreground); the ID that had it */
#define PROC_HOLD       0x040Au /*   the CPU kept for some milliseconds (0: a hold ended); those granted */
#define PROC_ADOPT      0x040Bu /*   the caller takes its descendants' orphans (1) or stops (0); the old setting */
#define PROC_KILLTREE   0x040Cu /*   end a process and its descendants (0: the caller's); how many */
#define PROC_STDIO      0x040Du /*   the caller's input, output and errors streams, told and set */
#define PROC_OUTBUF     0x040Eu /*   the bytes of a redirected output's buffer, told and set */
#define PROC_PATH       0x040Fu /* (interface 4) a process's program file as a full path */
#define PROC_ENVGET     0x0410u /*   a variable of the caller's environment, by its name */
#define PROC_ENVSET     0x0411u /*   set a variable of the caller's environment, or remove it */
#define PROC_ENVLIST    0x0412u /*   the caller's whole environment */
#define TH_START        0x0413u /* (interface 5, OODOS 2.17) start a thread in the program; its ID */
#define TH_EXIT         0x0414u /*   end the calling thread (not the main one) */
#define TH_JOIN         0x0415u /*   wait for a thread's end and collect it; its exit code and how it ended */
#define TH_SELF         0x0416u /*   the caller's thread ID, and the program's threads */
#define TH_WAIT         0x0417u /*   wait while a value in the program's memory is unchanged; how (TWH_) */
#define TH_WAKE         0x0418u /*   wake the program's threads waiting on an address; how many */
#define FNT_INFO        0x0500u /* (OODOS 2.9) the font manager's state, into a struct fnt_info */
#define FNT_OPEN        0x0501u /*   open a font by family and size, or path, by a struct fnt_open */
#define FNT_CLOSE       0x0502u /*   close a font (it stays on the card, unused, until its room is wanted) */
#define FNT_HELD        0x0503u /*   the nth font on the card, into a struct fnt_held */
#define FNT_CONSOLE     0x0504u /*   the console's font, told and set */
#define FNT_FORGET      0x0505u /*   drop a family's unused copies, so the next open reads its file */
#define FNT_CACHE       0x0506u /*   the cache's budget in KB, told and set */
#define DBG_WRITE       0x0600u /* (OODOS 2.14) a debug line, or lines, at a level; DBG_SENT, DBG_FILTERED, DBG_DROPPED */
#define DBG_LEVEL       0x0601u /*   the level filter: 0 off, else the highest level sent */
#define DBG_CONFIG      0x0602u /*   where the lines go, the level and the file, told and set, by a struct dbg_config */
/* The device groups (S12, D10): each device opened, owned by its process, put back at its close or its end. */
#define VID_INFO        0x1000u /* the card and who holds the display, into a struct vid_info */
#define VID_OPEN        0x1001u /* take the display (exclusive: E_BUSY if it is held); (interface 4) A the screen mode */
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
#define VID_FLOAD       0x100Du /* (S12e, interface 2) a surface's bytes from an open file, from a struct vid_fload */
#define VID_MODE        0x100Eu /* (interface 4, 2.12) an entry of the card's list of screen modes, into a struct vid_mode */
#define VID_SCREEN      0x100Fu /* (interface 4) the screen mode changed while the display is held; A the one before */
#define VID_WRITE       0x1010u /* (interface 6, 2.14) a rectangle of a surface from the caller's memory, by DMA, from a
                                   struct vid_rect */
#define VID_READ        0x1011u /* (interface 6) a rectangle of a surface into the caller's memory, by DMA, from a struct
                                   vid_rect */
#define SND_INFO        0x1100u /* (S12c) the sound card, its firmware and store, who holds it, into a struct snd_info */
#define SND_OPEN        0x1101u /* take the sound card (exclusive: E_BUSY if it is held) */
#define SND_CLOSE       0x1102u /* give it back: every sound stopped, the mix as at boot, the caller's objects freed */
#define SND_LOAD        0x1103u /* one of the card's loads, its data from memory, from a struct snd_load; A the object */
#define SND_FREE        0x1104u /* free an object (stopped first if it plays) */
#define SND_CMD         0x1105u /* one of the card's commands, from a struct snd_cmd */
#define SND_FLOAD       0x1106u /* (S12e, interface 2) one of the card's loads, its data from an open file, from a
                                   struct snd_load (its data the file's handle); A the object; (interface 4, 2.18)
                                   with SLF_NOWAIT, back once the load has begun, its end SEV_LOADED */
#define IN_OPEN         0x1200u /* (S12a) own the input device: the kinds of event, INO_ flags */
#define IN_CLOSE        0x1201u /* give it back */
#define IN_READ         0x1202u /* events into a buffer */
#define IN_FLUSH        0x1203u /* the events waiting thrown away */
#define IN_STATUS       0x1204u /* the device's state, into a struct in_status */
#define IN_ENABLE       0x1205u /* the kinds of event wanted */
#define IN_CONFIG       0x1206u /* the keyboard's repeat, layout and lights, the mouse's mode */
#define IN_WAIT         0x1207u /* (interface 4) until an event is queued or the milliseconds pass: the events waiting */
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
#define AP_INFO         0x1500u /* (OODOS 2.14) the OO-AP, its firmware, who holds it, into a struct ap_info */
#define AP_OPEN         0x1501u /* take the OO-AP (exclusive: E_BUSY if it is held), in a mode (APM_); its registers'
                                   address back */
#define AP_CLOSE        0x1502u /* give it back, reset and cleared */
#define AP_ALLOC        0x1503u /* (OODOS 2.18) vector memory, zeroed, into a struct ap_alloc; its handle back */
#define AP_FREE         0x1504u /* free a handle */
#define AP_WRITE        0x1505u /* bytes into a handle, by DMA (struct ap_xfer) */
#define AP_READ         0x1506u /* a handle's bytes out, by DMA (struct ap_xfer) */
#define AP_UCLOAD       0x1507u /* a microcode overlay from memory (struct ap_ucload) */
#define AP_UCFLOAD      0x1508u /* an overlay from an open file (struct ap_ucload) */
#define AP_JOB          0x1509u /* one job, waited for or polled (struct ap_job) */
#define AP_BATCH        0x150Au /* jobs in order, with a write before and a read after (struct ap_batch) */
#define AP_FLOAD        0x150Bu /* a handle's bytes from an open file, by DMA (struct ap_fload) */
#define AP_PROG         0x150Cu /* define or free a direct-mode program (struct ap_prog) */
#define AP_DIRECT       0x150Du /* the direct registers the caller's until ap_close; the registers' address back */

/* The groups and their interface versions, as OS_VERSION's table gives them. */
#define OS_GROUPS       0x16u   /* groups $00-$15: those with no functions yet have version 0 ($07-$0F); ($15 from
                                   OODOS 2.14: a block of 2.0's length, 56 bytes, ends at $14) */
#define OS_IFACE_SYS    7u      /* 2: OS_TIME_GET and OS_TIME_SET; 3: OS_STATUS, OS_NOTICE, OS_MONITOR (S8); 4: OS_REBOOT; 5: patch, 2.3.1;
                                   6: OS_CARDS, 2.10; 7: OS_STATUS's cpus, 2.14 */
#define OS_IFACE_CON    11u     /* 2: CON_EWRITE, and the streams, OODOS 2.3; 3: CON_FG, 2.4; 4: CON_CLEAR, CON_MODE, 2.8;
                                   5: CON_FORGET, 2.10; 6: CON_SIZE, CON_FONT, CON_CELLS, CON_SCREEN, CNM_SIZE, 2.12;
                                   7: CON_POINTER, 2.12; 8: CON_PTRSHAPE, 2.13; 9: COM1 a terminal of its own, the
                                   escape codes' answers, 2.13; 10: full-screen programs on COM1: CON_CELLS
                                   there, CON_SIZE's flags and its ask, 2.14; 11: sixel images on the
                                   main screen's terminals, CSF_SIXEL there, 2.14 */
#define OS_IFACE_MEM    2u      /* group $02's, memory (S12f; 2: MAF_SHARED, OODOS 2.3) */
#define OS_IFACE_FS     2u      /* group $03's, when OOFS.BIN is loaded (else 0); 2: CP/M volumes (S9) */
#define OS_IFACE_PROC   5u      /* group $04's, when OOFS.BIN is loaded (else 0); 2: PROC_START to PROC_OUTBUF, 2.3; 3: PRF_PARK, 2.4;
                                   4: PROC_PATH and the environment, PROC_ENVGET to PROC_ENVLIST, 2.14;
                                   5: threads, TH_START to TH_WAKE, 2.17 */
#define OS_IFACE_FNT    1u      /* group $05's, fonts (OODOS 2.9) */
#define OS_IFACE_DBG    1u      /* group $06's, debug (OODOS 2.14) */
#define OS_IFACE_VID    6u      /* group $10's, video (S12b; 2: S12e's VID_FLOAD; 3: an open font as VID_LAYER's tile and
                                   VOP_TEXT's font, OODOS 2.9; 4: screen modes, VID_OPEN's mode, VID_MODE, VID_SCREEN, 2.12;
                                   5: VSF_BANK, 2.14; 6: VID_WRITE and VID_READ, 2.14) */
#define OS_IFACE_SND    4u      /* group $11's, sound (S12c; 2: S12e's SND_FLOAD, SOP_MUSIC_THRESH;
                                   3: SND_OBJECTS 256, 2.13; 4: SND_FLOAD's SLF_NOWAIT and SEV_LOADED, 2.18) */
#define OS_IFACE_IN     4u      /* group $12's, input (S12a; 2: S12e's INK_SOUND, the sound card's events; 3: Caps Lock, 2.1;
                                   4: IN_WAIT, 2.7) */
#define OS_IFACE_TM     1u      /* group $13's, timing (S12a) */
#define OS_IFACE_SIO    1u      /* group $14's, serial (S12a) */
#define OS_IFACE_AP     2u      /* group $15's, the OO-AP (OODOS 2.14), with or without the card; 2: the jobs and the
                                   direct mode, AP_ALLOC to AP_DIRECT, 2.18 */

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
#define E_APERTURE      0x0019u /* no room in the video aperture: unmap a surface first (S12b) */
#define E_BADFONT       0x001Au /* (OODOS 2.9) not a font OODOS loads: a PSF2 header or size it refuses */
#define E_NOJOB         0x001Bu /* (OODOS 2.18) the OO-AP's: a poll with no job to poll (none sent, or taken) */

/* OS_VERSION's block. Set len to its size before the call; OODOS fills as much as fits and sets len to the bytes it
 * filled. A later OODOS may make the block longer at its end, never otherwise. */
#define OSVF_DEV        0x01u   /* flags: a development build (2.0-dev) */
struct os_version {
    uint16_t len;               /* in: the room (2 at least); out: the bytes filled */
    uint8_t major, minor;       /* OODOS's version: 2.0 */
    uint16_t build;             /* the build number */
    uint8_t flags, patch;       /* OSVF_ bits; (interface 5) its patch: 1 in 2.3.1, 0 in a release with none */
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
    uint16_t cpus;              /* (interface 7, OODOS 2.14) the CPUs OODOS brought up (1 today) */
};

/* OS_CARDS's block (interface 6, OODOS 2.10; os.inc's CDB_ and CDE_): an entry for each card, in module order. Set len
 * to the room and esize to the entry's size you read (os_cards does both); OODOS fills as many whole entries as fit,
 * each esize bytes or its own whole entry if that is shorter, and says how many in count and their size in esize. A
 * later OODOS may make the entry longer at its end: asked for this size, it still gives this size. */
#define OS_CARDS_MAX    15u     /* the cards there can be: modules 0-0xE */
#define CDF_DP          0x01u   /* os_card's flags: a protocol card: cls, proto, fw_build, mem, hwrev and features are
                                   its registers' */
#define CDF_FW          0x02u   /*   fw_major and fw_minor are its running firmware's version (else 0xFF) */
#define CDF_FWREG       0x04u   /*   a register card's version registers: the version and features[0] are theirs */
#define CDF_IDENT       0x08u   /*   the version is from the SD card's IDENTIFY sector (it has no registers for it) */
struct os_card {                /* OS_CARDS's entry */
    uint8_t module, id;         /* its module, 0-0xE; its ID byte: the type high, the board's revision low */
    uint8_t flags, cls;         /* CDF_ bits; a protocol card's class (DP_CLASS), else 0 */
    uint8_t board, proto;       /* the board's revision (the ID's low nibble); a protocol card's protocol version */
    uint8_t fw_major, fw_minor; /* the firmware's version, with CDF_FW */
    uint16_t fw_build;          /* a protocol card's firmware build, else 0 */
    uint16_t mem;               /* a protocol card's memory in 64 KB units, else 0 */
    uint8_t hwrev;              /* a protocol card's board revision as it reports it (DP_HWREV), else 0 */
    uint8_t reserved[3];        /* 0 */
    uint8_t features[8];        /* a protocol card's DP_FEATURES; a register card's IO_FWFEAT in [0]; else 0 */
    char name[32];              /* the ROM's name for the card, 0-padded */
};
struct os_cards {               /* OS_CARDS (interface 6): A how many cards there are */
    uint16_t len;               /* in: the room, 4 at least; out: the bytes filled */
    uint8_t count;              /* out: the entries filled */
    uint8_t esize;              /* in: the entry's size read (0: OODOS's whole entry); out: each entry's size */
    struct os_card e[OS_CARDS_MAX];
};

/* Group $01, the console: CON_MODE's bits (interface 4, OODOS 2.8). */
#define CNM_KEYS        0x0001u /* CON_MODE: the USB keyboard's editing keys as a terminal's sequences (ESC [ A ...) */
#define CNM_SIZE        0x0002u /*   (interface 6) a change of the terminal's size reported in its input, before its
                                       next key: ESC [ 8 ; rows ; cols t */
/* (interface 6, OODOS 2.12) The terminal's size (CON_SIZE) and the cell block (CON_CELLS); os.inc's CSB_ and CCB_. */
struct con_size {               /* CON_SIZE: len set first; OODOS fills as much as fits */
    uint16_t len;               /* in: the room, 2 at least; out: the bytes filled */
    uint16_t cols, rows;        /* the size, in cells */
    uint8_t cellw, cellh;       /* a cell, in pixels; 0 if the terminal has no screen */
    uint16_t font;              /* the font it draws in, of any cell; 0 none */
    uint16_t flags;             /* (interface 10, OODOS 2.14) in: CSF_ASK; out: the CSF_ that are the terminal's */
};
#define CSF_ASK         0x0001u /* in: (COM1) the far end asked its size, and what it draws, first (250 ms at most) */
#define CSF_REMOTE      0x0002u /* out: the far end draws: cells go out as escape codes, keys come as sequences */
#define CSF_UTF8        0x0004u /*   it shows UTF-8: code page 437's frames and shades go as their own characters */
#define CSF_SIXEL       0x0008u /*   it has sixel images (its answer to ESC [ c has 4) */
#define CSF_ANSWERED    0x0010u /*   it answered the last ask */
struct con_cells {              /* CON_CELLS */
    uint16_t len;               /* 16 */
    uint16_t col, row;          /* the rectangle's top left, from 0 */
    uint16_t w, h;              /* its width and height, in cells; what falls past the terminal's edges isn't written */
    const void *cells;          /* 2 bytes a cell: the character (code page 437), then the attribute */
    uint16_t pitch;             /* the bytes from a row's first cell to the next row's; 0: w * 2 */
};
/* (interface 7, OODOS 2.12) The mouse's pointer, drawn by the terminal (CON_POINTER); os.inc's CPB_ and CPS_. */
#define CPS_NONE        0u      /* hidden */
#define CPS_ARROW       1u      /* the arrow, its tip at the place */
#define CPS_BUSY        2u      /* the hourglass (busy), its middle at the place */
struct con_pointer {            /* CON_POINTER */
    uint16_t len;               /* 8 */
    uint16_t x, y;              /* its place in the screen's pixels */
    uint16_t shape;             /* CPS_ */
};
/* (interface 8, OODOS 2.13) The program's own arrow, on a video card that draws the pointer (CON_PTRSHAPE); os.inc's
 * PSB_. */
struct con_ptrshape {           /* CON_PTRSHAPE */
    uint16_t len;               /* 16 */
    uint16_t w, h;              /* the shape's size, 1-64 each way; w 0: the card's own arrow again */
    uint16_t format;            /* VFMT_I4, VFMT_I8 or VFMT_RGB444 */
    uint8_t hotx, hoty;         /* the hotspot: the pixel at the pointer's place */
    uint16_t pal;               /* VFMT_I4's palette slice, 0-15 */
    const void *pixels;         /* rows top first, each w x the format's bits rounded up to 16 bits */
};

/* Group $02, memory (S12f; hw/future/s12f-memory.md): blocks of whole pages of the CPU's RAM, each owned by the
 * caller's process ID and freed at its end if it hasn't freed it. Every block is below 0xF00000 (DMA reaches it) and
 * never in banks 0 and 1, OODOS's. Without MAF_CROSS a block is within one bank, as a C object must be (D2). */
#define MEM_PAGE        256u    /* the unit: a block is whole pages, on a page's start */
#define MEM_BANK        256u    /* a bank's pages: a block within one bank is this many at most */
#define MAF_CROSS       0x0001u /* mem_alloc's flags: the block may cross banks */
#define MAF_BANK        0x0002u /*   it starts on a bank's start */
#define MAF_INBANK      0x0004u /*   it is in the bank given (2 or more; not with MAF_CROSS) */
#define MAF_SHARED      0x0008u /*   (interface 2) it is shared with another process running beside the caller */
struct mem_block {              /* MEM_ALLOC's block (os.inc's MAB_): A and X the address */
    uint16_t len;               /* its length, sizeof */
    uint16_t flags;             /* MAF_ */
    uint16_t pages;             /* 1 or more (MEM_BANK at most without MAF_CROSS) */
    uint16_t bank;              /* with MAF_INBANK, the bank; else 0 */
};
struct mem_info {               /* MEM_INFO (os.inc's MIB_): len in, the room; out, the bytes filled */
    uint16_t len;
    uint16_t total;             /* the CPU's RAM, in pages (banks 0 and 1 among them) */
    uint16_t free;              /* the pages free, in runs of any length */
    uint16_t largest;           /* the longest free run: the most a MAF_CROSS block can have now */
    uint16_t largest1;          /* the longest within one bank: the most a block without it can have */
    uint16_t held;              /* the pages the caller holds: its segments and its blocks */
    uint16_t blocks;            /* its blocks (MEM_ALLOC's) */
    uint16_t bpages;            /*   and their pages */
    uint16_t pool;              /* bank 0's pages it holds: its direct page, stack and command line */
};

/* Group $03, files (S6): OOFS volumes, paths and handles (hw/future/s6-oofs.md). Every block below starts with its
 * length: set len to sizeof the struct (or less, for a shorter block OODOS reads or fills no more of) before the
 * call. The layouts are os.inc's FS block offsets, byte for byte: oocc packs structs, and each field is at an even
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
/* FS_SETINFO sets only the description's fields which names (FSW_); any other is ignored, whatever it holds, and the
 * call still returns 0. */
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
#define PROC_HOLD_MAX   50u     /* (interface 2) the milliseconds proc_hold grants at most (may rise) */
#define PW_EXIT         0x0000u /* proc_run's how: OS_EXIT or RTL, the code the program's */
#define PW_BREAK        0x0001u /* Break ended it (the code E_BREAK) */
#define PW_FAULT        0x0002u /* it ran BRK or COP (the code E_FAULT) */

struct proc_run {               /* PROC_RUN: A the exit code, X how it ended (PW_) */
    uint16_t len, flags;        /* flags: PROC_START's, PRF_; PROC_RUN's reserved, 0 */
    const char *path;           /* a .816 file, or a bundle folder (its COMMAND.816) */
    const char *args;           /* the command line, 0-ended, or 0 for none */
};
#define PRF_PARK        0x0001u /* (interface 3) PROC_START: it waits for the foreground before it takes the display or the keys */
struct proc_wait {              /* PROC_WAIT (interface 2): A the child's ID */
    uint16_t len, flags;        /* flags: PWF_ */
    uint16_t id;                /* in: the child's ID, 0 for any; out: the child collected */
    uint16_t code, how;         /* out: its exit code, how it ended (PW_) */
    uint16_t out;               /* out: why its redirected output wasn't all written (E_), 0 it was */
};
#define PWF_NOHANG      0x0001u /* proc_wait's flags: don't wait: E_BUSY if no such child has ended */
struct proc_entry {             /* PROC_LIST's entry */
    uint8_t id, parent, state, flags; /* state: PLS_; flags: PLF_ */
    char name[16];              /* 0-padded */
    uint32_t ticks;             /* the ticks it has run */
};
struct proc_list {              /* PROC_LIST (interface 2): A how many processes there are */
    uint16_t len;               /* in: the block's room, 4 at least; out: the bytes filled */
    uint16_t count;             /* out: the entries filled */
    struct proc_entry e[1];     /* as many as the room holds */
};
#define PLS_READY       1u      /* proc_entry's state: ready, waiting for the CPU */
#define PLS_RUNNING     2u      /*   on the CPU */
#define PLS_WAITING     3u      /*   waiting for something (a key, a time, a child) */
#define PLS_ENDED       4u      /*   ended, its exit code kept until its parent collects it */
#define PLF_FG          0x01u   /* proc_entry's flags: it has the console */
#define PLF_HOLD        0x02u   /*   it is in a hold (proc_hold) */
#define PLF_KERNEL      0x04u   /*   OODOS's own process */
#define PLF_ADOPT       0x08u   /*   it takes its descendants' orphans */
#define PLF_PARKED      0x10u   /*   (interface 3) it waits until it is the foreground (proc_fg) */
struct th_start {               /* TH_START (interface 5, OODOS 2.17): A the thread's ID */
    uint16_t len, flags;        /* flags: THF_ */
    uint32_t entry;             /* where it starts: the program's code, 24 bits */
    uint32_t arg;               /* its argument: A the low word, X the high at its entry */
    uint16_t stack;             /* its stack's bytes: 0 for 1,024; 256 to 16,384 */
    uint16_t dp;                /* its direct page's bytes: 0 for 256; 64 to 256 */
};
#define TH_MAX          8u      /* (OODOS 2.17) a program's threads at most, the main one and those ended not yet joined counted */
#define THF_DETACH      0x0001u /* th_start's flags: nobody joins it; it is freed after its end */
#define TJF_NOHANG      0x0001u /* th_join's flags: don't wait: E_BUSY if it still runs */
#define TJF_DETACH      0x0002u /*   don't wait or collect: mark it detached (collected now if it has ended) */
struct th_wait {                /* TH_WAIT (interface 5, OODOS 2.17): A how (TWH_) */
    uint16_t len, flags;        /* flags: TWF_ */
    uint32_t addr;              /* the address: the program's memory, or its own pages of bank 0 (a local), 24 bits */
    uint16_t value;             /* the value it waits while it stays */
    uint16_t ms;                /* the most milliseconds to wait; 0 for no limit */
};
#define TWF_BYTE        0x0001u /* th_wait's flags: compare the byte at the address, not the word */
#define TWH_WOKEN       0u      /* th_wait's how: a TH_WAKE on the address woke it */
#define TWH_CHANGED     1u      /*   the value differed when OODOS looked: it didn't sleep */
#define TWH_TIME        2u      /*   the milliseconds passed */
struct th_lock {                /* (OODOS 2.17) a lock in the program's memory, 0 to start (th_lock) */
    volatile uint8_t state;     /* bit 0 held, bit 1 a thread may wait */
    uint8_t spare;
};
struct proc_stdio {             /* PROC_STDIO (interface 2): each stream a file's handle, or PROC_CONSOLE */
    uint16_t len, flags;        /* flags: SIF_, the streams to set (0: only told) */
    uint16_t in, out, err;      /* in: those set; out: all three, as they were before the call */
};
#define SIF_IN          0x0001u /* proc_stdio's flags: set the input stream */
#define SIF_OUT         0x0002u /*   the output stream */
#define SIF_ERR         0x0004u /*   the errors stream */
#define PROC_OUTBUF_MIN 512u    /* proc_outbuf's sizes: 0 (no buffer), or these and between */
#define PROC_OUTBUF_MAX 16384u
#define PROC_CONSOLE    0xFFFFu /* a stream that is the console */
struct proc_cwd {               /* PROC_CWD: A the path's length; (interface 4) PROC_ENVLIST's too */
    uint16_t len, cap;          /* cap: buf's room, its 0 included */
    char *buf;
};
struct proc_path {              /* (interface 4) PROC_PATH: A the path's length */
    uint16_t len, cap;          /* cap: buf's room, its 0 included */
    char *buf;
    uint16_t id;                /* the process, 0 the caller */
};
struct proc_env {               /* (interface 4) PROC_ENVGET (A the value's length) and PROC_ENVSET */
    uint16_t len, cap;          /* cap: PROC_ENVGET's buf's room, its 0 included; 0 for PROC_ENVSET */
    const char *name;           /* the variable's name, 0-ended */
    char *buf;                  /* PROC_ENVGET's buffer; PROC_ENVSET's value, 0-ended, or 0 to remove it */
};
#define ENV_MAX         4096u   /* (interface 4) the whole environment's bytes, its names, '=', values and 0s (may rise) */
#define ENV_NAME_MAX    31u     /* a name's characters: letters, digits and '_', not starting with a digit, compared
                                   without case (may rise) */
#define ENV_VALUE_MAX   511u    /* a value's characters (may rise) */

/* Group $05, fonts (OODOS 2.9, the font manager). A font is a PSF2 file, SYSTEM:/System/Fonts/<family>/<W>x<H>.PSF,
 * its glyphs in code page 437's order, a cell 1-8 pixels wide and 1-16 high. FNT_OPEN loads it into the video card's
 * memory, or finds it there already; it stays there when closed, unused, until its room is wanted (the cache, its
 * budget FNT_CACHE's). A font is named by its number, the card's handle: VID_LAYER's tile and VOP_TEXT's font take it
 * while the caller has it open. A program's fonts are closed when it ends. The blocks are os.inc's, byte for byte. */
#define FNT_MAX         128u    /* fonts on the card at once (may rise) */
#define FNT_FIRST       0x0200u /* the first font number; they run to 0x027F */
#define FNT_BUILTIN     0x0200u /* the built-in console font, OO Term 8x16: always there */
#define FNT_NAME_MAX    55u     /* a family's or path's characters at most */
#define FNT_CACHE_DEF   512u    /* the cache's budget at boot, in KB (4 KB a font) */
#define FNT_CACHE_TOP   2048u   /* the most fnt_cache takes */
#define FNF_LOADED      0x0001u /* fnt_open's flags: read from its file (it wasn't on the card) */
#define FHF_BUILTIN     0x01u   /* fnt_held's flags: the built-in font */
#define FHF_CONSOLE     0x02u   /*   the console's */
#define FHF_PATH        0x04u   /*   opened by a path, not a family */
struct fnt_info {               /* FNT_INFO: len set first; OODOS fills as much as fits */
    uint16_t len, iface;        /* iface: OS_IFACE_FNT */
    uint16_t held, inuse;       /* fonts on the card; those open or the console's */
    uint16_t console;           /* the console's font */
    uint32_t budget;            /* the cache's budget, in bytes */
    uint32_t bytes;             /* card memory the fonts hold */
    uint16_t max;               /* FNT_MAX */
};
struct fnt_open {               /* FNT_OPEN */
    uint16_t len;               /* 14 */
    const char *name;           /* a family ("Gohufont"), or a path (a name holding : or /) */
    uint8_t width, height;      /* 1-8 and 1-16; 0: 8 and 16 for a family, the file's for a path */
    uint16_t font;              /* out: its number */
    uint8_t fwidth, fheight;    /* out: its cell */
    uint16_t flags;             /* out: FNF_ */
};
struct fnt_held {               /* FNT_HELD: len and index set first */
    uint16_t len, index;        /* index: from 0; E_NOTFOUND past the last */
    uint16_t font;              /* out: its number */
    uint8_t width, height;      /* out: its cell */
    uint8_t users, flags;       /* out: the programs that have it open; FHF_ */
    char name[32];              /* out: its family or path, cut to 31 characters */
};

/* Group $06, debug (OODOS 2.14, the debug channel). A program's lines, each with a level, sent where the shell's DEBUG
 * says (COM1, COM2, a file, or nowhere), whatever terminal the program has. A line is DBG_LINE characters at most (a
 * longer one cut, ~ at the cut). On COM1 and COM2 it is marked (ESC _ d ; L ; ID ; NAME ESC \: NAME the program's,
 * 8 characters at most, its extension left out), then its level's letter and colour; COM1 also gets the setting
 * (ESC _ s ; DEST ; L ESC \) at the start and each time it is set; in a file, its letter and a space, with no escape codes. A line with no room is dropped, never waited
 * for, and counted. The block is os.inc's, byte for byte. */
#define DBG_ERROR       1u      /* the levels: E, red */
#define DBG_WARN        2u      /*   W, yellow */
#define DBG_INFO        3u      /*   I, the terminal's own colour (the level sent with nothing set) */
#define DBG_DEBUG       4u      /*   D, cyan */
#define DBG_TRACE       5u      /*   T, dim */
#define DBG_LINE        160u    /* a line's characters at most */
#define DBG_SENT        0u      /* DBG_WRITE's: every line sent */
#define DBG_FILTERED    1u      /*   none: the level above the filter, or DEBUG OFF */
#define DBG_DROPPED     2u      /*   a line or more dropped for want of room */
#define DBG_OFF         0u      /* where the lines go: nowhere */
#define DBG_COM1        1u      /*   COM1, marked (the setting at the start: COM1, DBG_INFO) */
#define DBG_COM2        2u      /*   COM2, 115,200 baud 8-N-1, OODOS's meanwhile */
#define DBG_FILE        3u      /*   appended to a file */
#define DBG_ASK         0xFFFFu /*   only told */
#define DBG_PATH_MAX    255u    /* the file's path's characters at most */
struct dbg_config {             /* DBG_CONFIG */
    uint16_t len;               /* 16 */
    uint16_t dest;              /* in: DBG_ASK, or DBG_OFF to DBG_FILE; out: where the lines go */
    uint16_t level;             /* in: 1-5 (not read for DBG_OFF); out: the level filter */
    char *path;                 /* in, DBG_FILE: a full path (0: the one before); DBG_ASK: 0, or DBG_PATH_MAX + 1 bytes */
    uint16_t dropped;           /* out: lines dropped since the setting (held at 0xFFFF) */
    uint16_t why;               /* out: why the file stopped (its lines then go to COM1): 0, or the error */
    uint16_t res;               /* reserved, 0 */
};

/* The device groups (S12): a device is opened by a program, which owns it until it closes it or ends; then OODOS puts
 * it back as it was. Another open of an exclusive device is E_BUSY; a call on a device the caller hasn't opened is
 * E_NOTFOUND (no one has) or E_BUSY (another has); a card that isn't there, E_NODEV at the open. The blocks are
 * os.inc's, byte for byte. */

/* Group $10, video (S12b: the OO-2's video card; hw/future/s12b-video.md). The card's own terms throughout: the
 * surface formats, a layer's CONFIG byte, a sprite's 8-byte entry and the draw commands' arguments are the card's
 * (the Programmer's Guide, chapter 8). All but vid_info, vid_open, vid_openm and vid_mode need the display held by
 * the caller (E_NOTFOUND if no one holds it, E_BUSY if another does). */
#define VID_SURFACES    32u     /* surfaces at once, every program's together */
#define VID_SURF_FIRST  0x0100u /* the first surface number (the card's handle); they run to 0x011F */
#define VFMT_I1         1u      /* the surface formats: 1 bit a pixel, the leftmost in bit 7 */
#define VFMT_I4         2u      /*   4 bits, the left pixel high */
#define VFMT_I8         3u      /*   a byte, a palette index */
#define VFMT_RGB444     4u      /*   a word, 0x0RGB (bit 15 transparent) */
#define VSF_CLEAR       0x0001u /* vid_surface's flags: zeroed */
#define VSF_MAPPABLE    0x0002u /*   placed in the aperture's run from the start (vid_map moves one that isn't) */
#define VSF_BANK        0x0004u /*   (interface 5, OODOS 2.14) mapped at a 64 KB bank's start, so one of 64 KB or less
                                   is in one bank (implies VSF_MAPPABLE); none free: vid_map E_APERTURE; a card
                                   without BANK (firmware 1.0): vid_alloc E_UNSUPP */
#define VLT_TEXT80      0x00u   /* a layer's CONFIG, bits 2-0 its type: text 80 x 30 (map the cells, tile the font) */
#define VLT_TEXT40      0x01u   /*   text 40 x 30 */
#define VLT_TILE        0x02u   /*   tiles (map the map, tile the tiles) */
#define VLT_BITMAP256   0x03u   /*   an I8 surface, at least 256 x 240, shown doubled */
#define VLT_BITMAP512   0x04u   /*   an I4 surface, at least 512 x 480 */
#define VLT_MONO        0x05u   /*   an I1 surface, at least 640 x 480 */
#define VLT_BITMAP640   0x06u   /*   an I8 surface, at least 640 x 480 */
#define VLT_DIRECT640   0x07u   /*   an RGB444 surface, at least 640 x 480 */
#define VCF_TILE16      0x08u   /* CONFIG: 16 x 16 tiles (else 8 x 8) */
#define VCF_WIDE        0x08u   /*   (OODOS 2.14) bitmap 256: 320 across, doubled to 640, from an I8 surface at least
                                   320 x 240 (vid_info's VFE_WIDE256; ignored without it) */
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
#define VFE_WIDE256     0x40u   /* (OODOS 2.14) vid_info's vfeatures, the video class's byte: bitmap 256's VCF_WIDE */
#define VFE_BANK        0x80u   /*   VSF_BANK surfaces (both the card's firmware 1.1 on) */
#define VOP_FILL        0x40u   /* vid_draw's operations, the card's opcodes: FILL, */
#define VOP_COPY        0x41u   /*   COPY, */
#define VOP_BLIT        0x42u   /*   BLIT, */
#define VOP_LINE        0x43u   /*   DRAWLINE, */
#define VOP_TEXT        0x44u   /*   DRAWTEXT (its font 0: the console's), */
#define VOP_VSYNC       0x50u   /*   VSYNC: back at the start of the next vertical blank */
#define VSM_CURRENT     0xFFFFu /* (interface 4) vid_openm's, vid_mode's and vid_screen's mode: the one shown now */
#define VMF_HPOS        0x01u   /* vid_mode's flags, the card's: HSYNC positive */
#define VMF_VPOS        0x02u   /*   VSYNC positive */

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
/* VID_LAYER writes only what which names (VLW_); a field it doesn't name is ignored, whatever it holds (config, the
 * scrolls and palofs must still be in range), and the call still returns 0. */
struct vid_layer {              /* VID_LAYER */
    uint16_t len, layer;        /* layer: 0 or 1 */
    uint16_t which, flags;      /* VLW_, VLF_ */
    uint16_t config;            /* the card's CONFIG byte: VLT_ | VCF_ */
    uint16_t map, tile;         /* surfaces, or 0 for none */
    uint16_t hscroll, vscroll;  /* 0-1,023 */
    uint16_t palofs;            /* 0-255 */
};
/* VID_DISPLAY writes only what which names (VDW_); a field it doesn't name is ignored, whatever it holds (border must
 * still be in range), and the call still returns 0: sprimg set with which = VDW_SPRITES alone sets no image surface,
 * and the sprites show nothing. Name VDW_SPRIMG too. */
struct vid_display {            /* VID_DISPLAY */
    uint16_t len, which, flags; /* VDW_, VDF_ */
    uint16_t border;            /* a palette index */
    uint16_t sprimg;            /* a surface (an entry's image is its offset in 256-byte units), or 0 */
};
struct vid_draw {               /* VID_DRAW */
    uint16_t len, op, arglen;   /* op: VOP_; arglen: 0-252 */
    const void *args;           /* the card's arguments (not crossing a bank) */
};
struct vid_fload {              /* VID_FLOAD (S12e): a surface's bytes from an open file */
    uint16_t len, surf;         /* surf: a surface of the caller's */
    uint16_t file, flags;       /* file: a handle open for reading, from its position; flags: reserved, 0 */
    uint32_t offset;            /* where in the surface */
    uint32_t length;            /* in, how many (0: to the file's end); out, the bytes loaded */
};
struct vid_rect {               /* VID_WRITE, VID_READ (interface 6, 2.14): a rectangle of a surface and memory */
    uint16_t len, surf;         /* surf: a surface of the caller's */
    uint16_t flags;             /* reserved, 0 */
    uint16_t x, y;              /* the rectangle's top left (I1: x a multiple of 8; I4: of 2) */
    uint16_t width, height;     /* 1 or more each (I1: width a multiple of 8; I4: of 2) */
    void *buf;                  /* the caller's memory: the rows one after another, each width pixels in the format */
};
struct vid_mode {               /* VID_MODE (interface 4): len in, the room (8 at least); out, the bytes filled */
    uint16_t len, index;        /* index: in, an entry or VSM_CURRENT; out, the entry's */
    uint16_t count;             /* the entries in the card's list (1 at least) */
    uint16_t screen;            /* the mode shown now */
    uint16_t width, height;     /* then the card's entry, byte for byte: the pixels a line and the lines a frame shown */
    uint16_t refresh;           /* frames a second, in hundredths */
    uint16_t htotal, vtotal;    /* a line's pixels and a frame's lines, blanking included */
    uint32_t pclk;              /* the pixel clock, in kHz */
    uint8_t flags, sprwrap;     /* flags: VMF_; sprite positions wrap at 2 to the power sprwrap */
    uint8_t direct;             /* the most VLT_DIRECT640 layers shown at once */
    uint8_t sprites, sprdirect; /* the sprites drawn a line, and while a VLT_DIRECT640 layer is shown */
    uint8_t reserved1;
    uint16_t fetches;           /* about the scan-out's 16-byte fetches a line: a figure, not a promise */
    uint8_t reserved2[10];
};

/* Group $11, sound (S12c). The card's own terms: SND_CMD's and SND_LOAD's opcodes, arguments and results are the OO-2
   sound card's (the Programmer's Guide, chapter 9). */
#define SND_OBJECTS     256u    /* objects at once (the holder's loads and streams; 32 to 2.12, interface 2) */
#define SND_OBJ_FIRST   0x0100u /* the first object's handle; they run to $01FF */
#define SNF_CARD        0x01u   /* SNI_FLAGS: the sound card is up */
#define SNF_OPEN        0x02u   /* a program holds it (SNI_OWNER's) */
#define SOP_STOP        0x02u   /* SND_CMD's commands, the card's opcodes: every sound stops (the protocol's STOP) */
#define SOP_TUNE_LOAD   0x20u   /* SND_LOAD's: a .sid file, whole */
#define SOP_TUNE_PLAY   0x21u   /* tunes: a song of a tune, on the 6510 and the SIDs */
#define SOP_TUNE_STOP   0x22u
#define SOP_TUNE_PAUSE  0x23u
#define SOP_TUNE_RESUME 0x24u
#define SOP_TUNE_STATUS 0x25u   /* the tune's state: TSTATUS bytes (anyone) */
#define SOP_TUNE_INFO   0x26u   /* a tune's header: TINFO bytes */
#define SOP_SAMPLE_LOAD 0x30u   /* SND_LOAD's: a sample for the ES5503 */
#define SOP_EFFECT_DEF  0x31u   /* the sound bank: an effect defined */
#define SOP_EFFECT_LOAD 0x32u   /* SND_LOAD's: a table of effects */
#define SOP_PLAY        0x33u   /* an effect played on a voice: the voice */
#define SOP_VOICE_STOP  0x34u
#define SOP_BANK_FREE   0x35u
#define SOP_MUSIC_LOAD  0x40u   /* SND_LOAD's: a note block */
#define SOP_MUSIC_PLAY  0x41u   /* music */
#define SOP_MUSIC_STOP  0x42u
#define SOP_MUSIC_PAUSE 0x43u
#define SOP_MUSIC_RESUME 0x44u
#define SOP_MUSIC_STATUS 0x45u   /* music's state: MSTATUS bytes (anyone) */
#define SOP_MUSIC_THRESH 0x46u   /* (interface 2) SEV_MUSIC_COUNT when the notes waiting fall below +0 (0 off) */
#define SOP_STREAM_OPEN 0x50u   /* streams: one opened, OODOS's handle (A) */
#define SOP_STREAM_DATA 0x51u   /* SND_LOAD's: a chunk into a stream */
#define SOP_STREAM_END  0x52u
#define SOP_STREAM_NEXT 0x53u
#define SOP_STREAM_PAUSE 0x54u
#define SOP_STREAM_RESUME 0x55u
#define SOP_STREAM_FLUSH 0x56u
#define SOP_STREAM_STATUS 0x57u   /* a stream's state: SSTATUS bytes */
#define SOP_STREAM_CLOSE 0x58u
#define SOP_BEEP        0x60u   /* the tone generator */
#define SOP_VOLUME      0x70u   /* the mix: the master volumes, */
#define SOP_MIX         0x71u   /* a source's level, */
#define SOP_EQ          0x72u   /* the EQ */
#define SOP_EQ_ALL      0x73u
#define SOP_EQ_ON       0x74u
#define SOP_VIS         0x75u   /* the vis page: VIS bytes (anyone) */
#define SOP_SIDREGS     0x76u   /* both SIDs' registers: SIDREGS bytes (anyone) */
#define SOP_LEVELS      0x77u   /* eight bands and the VU pair: LEVELS bytes (anyone) */
#define SOP_MOD_LOAD    0x80u   /* SND_LOAD's: a .mod file, whole */
#define SOP_MOD_PLAY    0x81u   /* MOD playback */
#define SOP_MOD_STOP    0x82u
#define SOP_MOD_PAUSE   0x83u
#define SOP_MOD_RESUME  0x84u
#define SOP_MOD_STATUS  0x85u   /* the MOD's state: MODSTATUS bytes (anyone) */
#define SOP_MOD_INFO    0x86u   /* a MOD's header: MODINFO bytes */
#define SOP_INFO        0xA0u   /* the card's own report: INFO bytes (anyone) */
#define STF_PAL         0x01u   /* TUNE_PLAY's flags: the PAL clock, */
#define STF_NTSC        0x02u   /* the NTSC clock (neither: the file's) */
#define SMF_LOOP        0x01u   /* MOD_PLAY's flags: on from the restart position at the song's end, */
#define SMF_NTSC        0x02u   /* the Amiga's NTSC clock (else PAL), */
#define SMF_SMOOTH      0x04u   /* interpolated (else held, as the Amiga's) */
#define SSRC_TUNES      0u      /* MIX's sources: tunes, music, effects, streams, the beep, MOD */
#define SSRC_MUSIC      1u
#define SSRC_EFFECTS    2u
#define SSRC_STREAMS    3u
#define SSRC_BEEP       4u
#define SSRC_MOD        5u
#define SNR_TSTATUS     18u     /* the reply records' bytes (1.x's SN_ records, the OO-2's form): TUNE_STATUS, */
#define SNR_TINFO       104u    /* TUNE_INFO, */
#define SNR_MSTATUS     24u     /* MUSIC_STATUS, */
#define SNR_SSTATUS     21u     /* STREAM_STATUS, */
#define SNR_MODSTATUS   16u     /* MOD_STATUS, */
#define SNR_MODINFO     28u     /* MOD_INFO, */
#define SNR_VIS         98u     /* VIS, */
#define SNR_SIDREGS     50u     /* SIDREGS, */
#define SNR_LEVELS      10u     /* LEVELS, */
#define SNR_INFO        16u     /* INFO */

struct snd_info {               /* SND_INFO: len in, the room; out, the bytes filled */
    uint16_t len, flags;        /* flags: SNF_ */
    uint16_t owner;             /* the process ID holding the card, 0 none */
    uint8_t id, fwslot;         /* the card's ID byte ($A3), its flash image running */
    uint8_t fw_major, fw_minor; /* its firmware */
    uint16_t fw_build;
    uint16_t memsize;           /* its store, in 64 KB units */
    uint8_t features, features2; /* revision 3's FEATURES and FEATURES2 */
    uint32_t free, store;       /* the store's bytes free, and in all */
    uint8_t cls[8];             /* the card's INFO, +0-7 */
};
#define SLF_NOWAIT      0x0001u /* (interface 4, 2.18) SND_FLOAD's flag, in data's bits 16-31 (os.inc's SNL_FLAGS): back
                                   once the load has begun, its end an IEK_SOUND event, SEV_LOADED */
struct snd_load {               /* SND_LOAD, SND_FLOAD: A the new object (0 for EFFECT_LOAD and STREAM_DATA) */
    uint16_t len, op, arglen;   /* op: SOP_ (a load); arglen: 0-252 */
    const void *args;           /* the card's arguments (not crossing a bank); its handle and length OODOS's */
    const void *data;           /* the bytes, below 0xF00000; SND_FLOAD: the file's handle, as an integer, and
                                   (interface 4) its flags, SLF_, in bits 16-31 */
    uint32_t length;            /* how many, 1 on; SND_FLOAD: 0 to the file's end, and out the bytes loaded */
    uint8_t result[8];          /* out: the load's results (XFERDONE's after its count) */
};
struct snd_cmd {                /* SND_CMD: A 0, or STREAM_OPEN's stream */
    uint16_t len, op, arglen;   /* op: SOP_; arglen: 0-252 */
    const void *args;           /* the card's arguments (not crossing a bank) */
    void *res;                  /* room for the reply's results, or 0 */
    uint16_t reslen;            /* in, res's room; out, the bytes written */
};

/* Group $12, input (S12a). */
#define INK_KEY         0x01u   /* the kinds: the keyboard's keys, down and up */
#define INK_MOUSE       0x02u   /* the mouse */
#define INK_GAME        0x04u   /* the game port's buttons, with the paddles */
#define INK_DEVICE      0x08u   /* a device plugged in or out */
#define INK_PAD         0x10u   /* the gamepads */
#define INK_SOUND       0x20u   /* (interface 2) the sound card's events, while the owner holds the card too */
#define INK_ALL         0x3Fu
#define INO_TAKE        0x0100u /* in_open: the USB keyboard's characters kept from the console while the owner runs */
#define IEK_KEY         1u      /* an event's kind */
#define IEK_MOUSE       2u
#define IEK_GAME        3u
#define IEK_DEVICE      4u
#define IEK_PAD         5u
#define IEK_SOUND       6u      /* (interface 2) one of the sound card's events: a struct in_sound */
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
#define ICW_CAPS        0x0010u /* (interface 3) Caps Lock, caps: a USB card whose firmware has Caps Lock */
#define ICC_ON          0x01u   /* in_config's caps: Caps Lock is on */
#define ICC_NONE        0x80u   /*   (filled) the card neither reads nor sets it: its firmware has no Caps Lock */

struct in_event {               /* 16 bytes (os.inc's IE_) */
    uint8_t kind, flags;        /* IEK_, IEF_ */
    uint8_t unit, mods;         /* a gamepad's number; the modifiers held (USB HID's order) */
    uint32_t time;              /* milliseconds since the machine started */
    uint16_t code;              /* key: its HID usage; mouse, game, pad: buttons; device: DEVICES, PADS << 8 */
    int16_t x, y;               /* mouse: movement or position; game: paddles 0|1<<8, 2|3<<8; pad: buttons changed */
    int8_t z;                   /* mouse: the wheel */
    uint8_t ch;                 /* key: its character, with IEF_CHAR */
};
struct in_sound {               /* an IEK_SOUND event, 16 bytes (os.inc's IES_): the sound card's */
    uint8_t kind, flags;        /* IEK_SOUND, IEF_LOST */
    uint8_t event, status;      /* the card's event kind (SEV_), its status (0, or its error) */
    uint32_t time;              /* milliseconds since the machine started (TM_MS's), when the card had it */
    uint8_t data[8];            /* the card's payload, +0-7; past 8 bytes, its +6-9 as +6-7, held at 0xFFFF */
};
#define SEV_LOADED      0x10u   /* (interface 4, 2.18) OODOS's: an SLF_NOWAIT load ended: status 0 or OODOS's error (E_,
                                   the object then freed); +0-1 the object (STREAM_DATA's stream, 0 for EFFECT_LOAD),
                                   +2-5 the bytes loaded, +6-7 the load's first two results */
#define SEV_LOST        0x12u   /* the card dropped events to a full ring: data +0-1 how many */
#define SEV_TUNE_STARTED 0x20u  /* a tune's: +0-1 the tune, +2-3 the song */
#define SEV_TUNE_STALL  0x21u   /* +0-1 the tune, +2-5 ms since the last play call */
#define SEV_TUNE_JAM    0x22u   /* +0-1 the tune, +2-3 the 6510's address */
#define SEV_TUNE_ENDED  0x23u   /* +0-1 the tune, +2-5 ms played */
#define SEV_VOICE_DONE  0x30u   /* an effect's voice: +0 the voice, +1 the effect */
#define SEV_VOICE_STOLEN 0x31u  /* +0 the voice, +1 the effect, +2 the priority that took it */
#define SEV_MUSIC_MARK  0x40u   /* music: +0 the logical voice, +1 the marker, +2-3 the block */
#define SEV_MUSIC_COUNT 0x41u   /* +0-1 the notes waiting, +2 the threshold */
#define SEV_MUSIC_DONE  0x42u   /* +0-1 the last block, +2-5 ms played */
#define SEV_NEED        0x50u   /* a stream: +0-1 the stream, +2-5 the room in bytes, +6-7 ms buffered */
#define SEV_UNDERRUN    0x51u   /* +0-1 the stream, +2-5 the frame position, +6-7 the underruns so far */
#define SEV_UNDERRUN_END 0x52u  /* +0-1 the stream, +2-5 the frame position, +6-7 the frames missed */
#define SEV_TRACK       0x53u   /* +0-1 the stream playing now, +2-3 the one that ended */
#define SEV_STREAM_ENDED 0x54u  /* +0-1 the stream, +2-5 the frames played */
#define SEV_BEEP_DONE   0x60u   /* the tone generator's sound ended */
#define SEV_MOD_POSITION 0x80u  /* a MOD: +0-1 the MOD, +2 the position, +3 its pattern */
#define SEV_MOD_ENDED   0x81u   /* +0-1 the MOD, +2-5 ms played */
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
/* IN_CONFIG sets only what which names (ICW_); a field it doesn't name is not set, whatever it holds (though every
 * field must be in range), and every field comes back as it is now. */
struct in_config {              /* IN_CONFIG: which names what is set; every field comes back as it is now */
    uint16_t len, which;        /* ICW_ */
    uint8_t repeat, layout, leds, mouse;
    uint16_t maxx, maxy;
    uint8_t caps, reserved;     /* (interface 3) ICC_ON, or ICC_NONE; reserved 0. Interface 2 leaves both as they were */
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

/* Group $15, the OO-AP (OODOS 2.14): the OO-2's math card, held by one program at a time, which drives its scalar
 * registers itself while it holds it (the Programmer's Guide, chapter 7, "The OO-AP"). */
#define APM_ROUND       0x10u   /* ap_open's mode: nearest-even rounding (clear: MBF, GW-BASIC's arithmetic) */
#define APM_SINGLE      0x80u   /*   every result rounded to 24 bits. Basic: APM_SINGLE; C: APM_ROUND | APM_SINGLE */
#define APF_CARD        0x0001u /* ap_info's flags: an OO-AP whose firmware OODOS drives is fitted */
#define APF_HELD        0x0002u /*   a program holds it (owner) */
#define APF_MINE        0x0004u /*   the caller holds it */
struct ap_info {                /* AP_INFO: len in, the room; out, the bytes filled */
    uint16_t len, flags;        /* flags: APF_ */
    uint16_t owner;             /* the process ID holding the card, 0 none */
    uint8_t id, status;         /* module 5's ID byte ($51; $FF: no card); the card's STATUS now */
    uint8_t fw_major, fw_minor; /* its firmware: the host contract it implements (0 with no OO-AP) */
    uint16_t fw_build;
    uint8_t features[8];        /* DP_FEATURES: bytes 0-1 the protocol's, 2-7 the card's */
    void *regs;                 /* its registers (as ap_open gives them); 0 without APF_CARD */
    uint8_t host_major, host_minor; /* the host contract this OODOS drives, card or none */
};
/* (OODOS 2.18, interface 2) The jobs and the direct mode, for the holder alone. A handle is OODOS's name for a block
 * of the card's vector memory; the card's own terms (the JOB record, PROG_DEF's arguments, its statuses) are ooap's
 * contracts/host.md, at oodos2/ooap.pin's release. The Programmer's Guide, chapter 7, "The OO-AP's jobs". */
#define AP_HANDLES      255u    /* the handles the holder may have at once */
#define AP_BATCH_MAX    16u     /* ap_batch's records at most */
#define AP_JOBLEN       44u     /* a JOB record's bytes */
#define APU_EMPTY       0x0001u /* ap_ucload's flags: no file, the overlay bank emptied */
#define APJF_NOWAIT     0x0001u /* ap_job's and ap_batch's flags: back once the jobs are sent */
#define APJF_POLL       0x0002u /*   send nothing: the results of those sent with APJF_NOWAIT, if they are done */
#define APPF_FREE       0x0001u /* ap_prog's flags: free prog (0 all), not define */
struct ap_alloc {               /* AP_ALLOC: len 8 */
    uint16_t len;
    uint32_t bytes;             /* in, the bytes wanted; out, the bytes given */
    uint16_t flags;             /* reserved, 0 */
};
struct ap_xfer {                /* AP_WRITE, AP_READ, and ap_batch's in and out: len 16 (0 in ap_batch: none) */
    uint16_t len, handle;
    void *buf;                  /* the caller's memory */
    uint32_t offset, length;    /* in the handle, in bytes; how many, 1 on */
};
struct ap_ucload {              /* AP_UCLOAD, AP_UCFLOAD: len 16 */
    uint16_t len, flags;        /* flags: APU_EMPTY */
    const void *data;           /* the .MC file in memory; AP_UCFLOAD: a file handle, open for reading */
    uint32_t length;            /* in, its bytes (AP_UCFLOAD: 0 to the file's end); out, the bytes loaded */
    uint8_t status, reason;     /* out: the card's status, and its reason with E_DATA or E_UCNEED */
    uint16_t res;               /* reserved, 0 */
};
struct ap_job {                 /* AP_JOB: len 60 */
    uint16_t len, flags;        /* flags: APJF_ */
    uint16_t status, done, first, index; /* out: the REPLY's status, elements done, first exception ($FFFF none) */
    uint16_t res[2];            /* reserved, 0 */
    uint8_t rec[AP_JOBLEN];     /* the JOB record */
};
struct ap_batch {               /* AP_BATCH: len 52 */
    uint16_t len, flags;
    uint16_t status, done, first, index; /* out, as ap_job's; index the record they are from */
    uint16_t n, res;            /* the records, 1-AP_BATCH_MAX; reserved, 0 */
    const void *recs;           /* n records of AP_JOBLEN bytes */
    struct ap_xfer in, out;     /* written before the jobs, read after them (len 0: none) */
};
struct ap_fload {               /* AP_FLOAD: len 16 */
    uint16_t len, handle, file, flags; /* file: a file handle, open for reading; flags reserved, 0 */
    uint32_t offset, length;    /* in the handle; in, the bytes (0: to the file's end), out, the bytes loaded */
};
struct ap_prog {                /* AP_PROG: len 14 */
    uint16_t len, flags;        /* flags: APPF_FREE */
    uint16_t prog;              /* APPF_FREE's program, 1-31, 0 for all */
    const void *rec;            /* a definition: PROG_DEF's arguments */
    uint16_t reclen, status;    /* their bytes, 4-252; out, the card's status */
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
unsigned os_cards(struct os_cards *b, unsigned *n); /* (interface 6) b->len and b->esize set for you; n: the cards */

/* Group 1, the console. */
void con_putc(int c);                           /* c's low 8 bits */
int con_getc(void);                             /* waits; the character, 0-255 */
int con_status(void);                           /* 1 if a key is waiting, else 0 */
unsigned con_puts(const char *s);               /* the characters written */
unsigned con_fg(void);                          /* (interface 3) waits until the caller has the console */
unsigned con_eputs(const char *s);              /* (interface 2) to the errors stream; the characters written */
unsigned con_clear(void);                       /* (interface 4) 0, or E_NOFUNC before OODOS 2.8 */
unsigned con_mode(unsigned mode, unsigned *was); /* (interface 4) mode CNM_ bits, 0xFFFF only to ask; 0 or the error */
unsigned con_forget(void);                      /* (interface 5) 0, or E_NOFUNC before OODOS 2.10 */
unsigned con_size(struct con_size *b);          /* (interface 6) b->len set for you, (2.14) b->flags 0; 0, or E_NOFUNC
                                                   before 2.12 */
unsigned con_ask(struct con_size *b);           /* (interface 10) con_size with CSF_ASK: on COM1, the far end asked first */
unsigned con_font(unsigned font, unsigned *was); /* (interface 6) font 0xFFFF only to ask; 0 or the error */
unsigned con_cells(const struct con_cells *b);  /* (interface 6) 0 or the error */
unsigned con_screen(unsigned mode, unsigned *was); /* (interface 6) mode VSM_CURRENT only to ask; 0 or the error */
unsigned con_pointer(unsigned x, unsigned y, unsigned shape); /* (interface 7) 0 or the error */
unsigned con_ptrshape(struct con_ptrshape *b);  /* (interface 8) b->len set for you; 0 or the error */

/* Group 2, memory (S12f). Each returns 0 or the error (E_). */
unsigned mem_alloc(unsigned pages, unsigned flags, unsigned bank, void **addr); /* bank: with MAF_INBANK, else 0 */
unsigned mem_free(void *addr);                  /* a block mem_alloc gave */
unsigned mem_info(struct mem_info *b);          /* b->len set to the room (sizeof *b) first */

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
unsigned proc_start(const char *path, const char *args, unsigned *id);           /* (interface 2) not waiting */
unsigned proc_startb(struct proc_run *b, unsigned *id); /* the same by its block: b->flags, path and args set first */
unsigned proc_wait(unsigned id, unsigned flags, unsigned *got, unsigned *code, unsigned *how); /* id 0: any child */
unsigned proc_waitb(struct proc_wait *b);               /* the same by its block: b->flags and b->id set first */
unsigned proc_kill(unsigned id);
unsigned proc_list(struct proc_list *b, unsigned *n);   /* b->len set first; n: the processes there are */
unsigned proc_yield(void);
unsigned proc_fg(unsigned id, unsigned *had);
unsigned proc_hold(unsigned ms, unsigned *granted);     /* ms 0: end a hold */
unsigned proc_adopt(unsigned on, unsigned *was);
unsigned proc_killtree(unsigned id, unsigned *n);       /* id 0: the caller's descendants */
unsigned proc_stdio(struct proc_stdio *b);              /* b->flags the streams to set (SIF_), b->len set for you */
unsigned proc_outbuf(unsigned size, unsigned *was);     /* 0xFFFF: only told */
unsigned proc_path(unsigned id, char *buf, unsigned cap, unsigned *len);   /* (interface 4) id 0: the caller */
unsigned proc_envget(const char *name, char *buf, unsigned cap, unsigned *len);
unsigned proc_envset(const char *name, const char *value);     /* value 0: the variable removed */
unsigned proc_envlist(char *buf, unsigned cap, unsigned *len); /* each NAME=VALUE 0-ended, then a 0 */
/* (interface 5, OODOS 2.17) Threads: each shares the program's memory, files and state, with its own stack and
 * direct page. fn gets arg and returns its exit code; a fault, Break, kill or os_exit in any thread ends the
 * whole program. */
unsigned th_start(unsigned (*fn)(void *), void *arg, unsigned stack, unsigned *id); /* stack 0: 1 KB; id may be 0 */
unsigned th_startb(struct th_start *b, unsigned *id);  /* the same by its block: flags, entry, arg and sizes set first */
void th_exit(unsigned code);                            /* never back from a thread; from the main one it returns */
unsigned th_join(unsigned id, unsigned flags, unsigned *code); /* id 0 (the main thread's): until no other lives */
unsigned th_self(unsigned *id, unsigned *count);        /* the caller's ID; the program's threads, the main one counted */
unsigned th_wait(volatile void *addr, unsigned value, unsigned flags, unsigned ms, unsigned *how); /* TH_WAIT */
unsigned th_wake(volatile void *addr, unsigned count, unsigned *n);                /* 0 for all; n those woken */
void th_lock(struct th_lock *l);                 /* (thlock.s) no call unless it must sleep */
unsigned th_trylock(struct th_lock *l);          /*   1 if taken, else 0 */
unsigned th_timedlock(struct th_lock *l, unsigned ms); /* 1 if taken, 0 if ms passed first */
void th_unlock(struct th_lock *l);               /*   no call unless a thread waits */
unsigned th_claim(volatile unsigned char *flag); /*   1 for the one caller that set it */
unsigned th_count_down(volatile unsigned char *n); /* 1 for the one caller that brought it to 0 */

/* Group $05, fonts (OODOS 2.9). Each returns 0 or the error (E_); a result goes where its comment says. */
unsigned fnt_info(struct fnt_info *b);          /* b->len set first */
unsigned fnt_open(const char *name, unsigned w, unsigned h, unsigned *font); /* w, h 0: 8 and 16 (a path: its own) */
unsigned fnt_openb(struct fnt_open *b);         /* the same by its block: b->name, width and height set first */
unsigned fnt_close(unsigned font);
unsigned fnt_held(struct fnt_held *b);          /* b->len and b->index set first */
unsigned fnt_console(unsigned font, unsigned *was); /* font 0xFFFF: only told */
unsigned fnt_forget(const char *name);          /* E_BUSY: a copy is in use (it stays) */
unsigned fnt_cache(unsigned kb, unsigned *was); /* kb 0xFFFF: only told */

/* Group $06, debug (OODOS 2.14). dbg_printf formats only if the level passes the filter (dbg_level first), into a
 * line of DBG_LINE characters at most. dbg_write returns DBG_WRITE's: DBG_SENT, DBG_FILTERED (also for a bad level,
 * or an OODOS before 2.14) or DBG_DROPPED. */
unsigned dbg_write(unsigned level, const char *s);
unsigned dbg_level(void);                       /* 0: off (or an OODOS before 2.14) */
void dbg_printf(unsigned level, const char *fmt, ...);
unsigned dbg_config(struct dbg_config *b);      /* b->len set for you; dest DBG_ASK to be told */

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
unsigned vid_fload(unsigned surf, unsigned file, unsigned long offset, unsigned long length,
                   unsigned long *loaded);      /* (S12e) length 0: to the file's end; *loaded or 0 */
unsigned vid_openm(unsigned mode);              /* (interface 4) vid_open in a screen mode: an index, or VSM_CURRENT */
unsigned vid_mode(unsigned index, struct vid_mode *b); /* (interface 4) b->len and b->index set for you */
unsigned vid_screen(unsigned mode, unsigned *was); /* (interface 4) VSM_CURRENT: only told */
unsigned vid_write(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h,
                   const void *buf);            /* (interface 6, 2.14) the rectangle from buf, its rows one after another */
unsigned vid_read(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h,
                  void *buf);                   /* (interface 6) the rectangle into buf, the same */

/* Group $11, sound (S12c). Each returns 0 or the error (E_); a result goes where its comment says. */
unsigned snd_info(struct snd_info *b);          /* b->len set first */
unsigned snd_open(void);
unsigned snd_close(void);
unsigned snd_load(unsigned op, const void *args, unsigned arglen, const void *data, unsigned long length,
                  unsigned *obj, void *result);  /* result: 8 bytes, or 0 */
unsigned snd_free(unsigned obj);
unsigned snd_cmd(unsigned op, const void *args, unsigned arglen, void *res,
                 unsigned *reslen);             /* *reslen: res's room in, the bytes written out */
unsigned snd_fload(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length,
                   unsigned *obj, void *result, unsigned long *loaded); /* (S12e) length 0: to the file's end */
unsigned snd_fstart(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length,
                    unsigned *obj, unsigned long *bytes); /* (interface 4, 2.18) SND_FLOAD with SLF_NOWAIT: back once
                                                             the load has begun, *obj as snd_fload's, *bytes those it
                                                             will load; its end SEV_LOADED */
unsigned snd_stream_open(const void *args, unsigned arglen,
                         unsigned *stream);     /* (2.18) SOP_STREAM_OPEN: *stream the new stream */

/* Group $12, input. Each returns 0 or the error (E_). */
unsigned in_open(unsigned kinds, unsigned flags);       /* kinds INK_, flags INO_ */
unsigned in_close(void);
unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done);
unsigned in_flush(unsigned *thrown);
unsigned in_status(struct in_status *s);        /* s->len set to sizeof first */
unsigned in_enable(unsigned kinds, unsigned *now);
unsigned in_config(struct in_config *c);        /* c->which and the fields it names set first */
unsigned in_wait(unsigned ms, unsigned *waiting); /* (interface 4) the events waiting, 0 if the time passed */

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

/* Group $15, the OO-AP (OODOS 2.14). Each returns 0 or the error (E_). */
unsigned ap_info(struct ap_info *b);            /* b->len set first */
unsigned ap_open(unsigned mode, volatile unsigned char **regs); /* mode APM_; *regs the card's registers, or 0 */
unsigned ap_close(void);
unsigned ap_alloc(struct ap_alloc *b, unsigned *handle); /* (2.18) b->len, b->bytes set first */
unsigned ap_free(unsigned handle);
unsigned ap_write(struct ap_xfer *b);
unsigned ap_read(struct ap_xfer *b);
unsigned ap_ucload(struct ap_ucload *b);
unsigned ap_ucfload(struct ap_ucload *b);
unsigned ap_job(struct ap_job *b, unsigned *running); /* *running: 1 if polled and still running, else 0 */
unsigned ap_batch(struct ap_batch *b, unsigned *running);
unsigned ap_fload(struct ap_fload *b);
unsigned ap_prog(struct ap_prog *b);
unsigned ap_direct(volatile unsigned char **regs); /* *regs the card's registers, or 0 */

#endif
