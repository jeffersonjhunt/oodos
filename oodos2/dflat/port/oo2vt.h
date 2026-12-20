/* oo2vt.h: (OODOS 2.14, oodos issue 159) a remote terminal's keys and mouse, as the bytes it sends: oo2vt.c.
 *
 * Copyright (c) 2026 Jefferson J. Hunt (MIT).
 */
#ifndef OO2VT_H
#define OO2VT_H

#include "os.h"

/* A lone Esc: nothing more came in this many milliseconds of TM_MS. The shell's too (oodos2/shell/shell.c). */
#define VT_ESC_MS    50u

struct vt {
    unsigned char b[24];        /* a sequence begun (its ESC first), not yet whole */
    unsigned n;                 /* its bytes */
    unsigned long esc_at;       /* when its ESC came (TM_MS) */
    unsigned buttons;           /* the mouse's buttons, as its reports left them: 1 left, 2 right, 4 middle */
};

void vt_init(struct vt *v);
/* Byte c, come at `now`: the events it completes (a key, or the mouse at a cell: x and y from 0) into e[0] and e[1],
   and how many (0-2). */
int vt_byte(struct vt *v, int c, struct in_event *e, unsigned long now);
/* At `now`, a lone Esc (or a sequence cut short, dropped) once VT_ESC_MS have passed: as vt_byte. */
int vt_time(struct vt *v, struct in_event *e, unsigned long now);
/* The milliseconds until vt_time has something to give, or ~0 for nothing pending. */
unsigned long vt_wait(const struct vt *v, unsigned long now);

#endif
