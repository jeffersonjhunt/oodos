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
#define CON_OUT         0x0100u /* a character to the console */
#define CON_IN          0x0101u /* wait for a key */
#define CON_STATUS      0x0102u /* is a key waiting? */
#define CON_WRITE       0x0103u /* a 0-ended string to the console */

/* The groups and their interface versions, as OS_VERSION's table gives them. */
#define OS_GROUPS       2u
#define OS_IFACE_SYS    1u
#define OS_IFACE_CON    1u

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

/* Group 1, the console. */
void con_putc(int c);                           /* c's low 8 bits */
int con_getc(void);                             /* waits; the character, 0-255 */
int con_status(void);                           /* 1 if a key is waiting, else 0 */
unsigned con_puts(const char *s);               /* the characters written */

#endif
