/* uptime.c: how long OODOS has been up, as STATUS says it (OOShell 12, OODOS 2.9: hw/future/command-output.md, the
 * design for tidier output). Only arithmetic and cmd.h's output, so test_oo2_shell compiles it for the host too, with
 * an output of its own, and gives it the cases no run on the emulator reaches: the day's boundary, the plurals and the
 * milliseconds' wrap.
 *
 * OS_STATUS's milliseconds are 32 bits and wrap after 49 days, 17:02:47.296. Its ticks, 32 bits too, last 497 days
 * at 10 ms and stay within seconds of the milliseconds (they start a few seconds later), so the wraps are counted
 * from the ticks and added back: right for as long as the ticks last, with no change to the kernel. */
#include "../cmds/cmd.h"

#define WRAP_S          4294967UL       /* 2^32 ms: its whole seconds */
#define WRAP_MS         296u            /*   and the milliseconds over */
#define HALF_S          2147483UL       /* half a wrap, in seconds: the ticks are never that far behind */

/* The uptime said (cmd.h's out): "h:mm", or "N day(s), h:mm"; with secs, ":ss" after. ms and ticks are OS_STATUS's,
 * tick_ms the tick's period (TM_INFO's: a whole part of a second, 10 ms in OODOS 2.x). Mostly in 16 bits, which
 * oocc's code does in fewer bytes than 32: a value whose true value is under 60 or 1,440, taken from the low 16 bits
 * of 32-bit ones, is right. */
void sh_uptime(uint32_t ms, uint32_t ticks, unsigned tick_ms, int secs)
{
    uint32_t s = ms / 1000UL, t = ticks / (1000u / tick_ms), mins;
    unsigned frac = (unsigned)(ms % 1000UL), sec, days, h;

    while (t > s + HALF_S) {                /* each time the milliseconds have wrapped */
        s += WRAP_S;
        if ((frac += WRAP_MS) >= 1000u) {
            frac -= 1000u;
            s++;
        }
    }
    mins = s / 60UL;
    sec = (unsigned)s - (unsigned)mins * 60u;
    days = (unsigned)(mins / 1440UL);
    h = (unsigned)mins - days * 1440u;      /* the day's minutes */
    if (days) {
        outu(days);
        out(days == 1u ? " day, " : " days, ");
    }
    outu(h / 60u);
    outc(':');
    outu2(h % 60u);
    if (secs) {
        outc(':');
        outu2(sec);
    }
}
