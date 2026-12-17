/* termt.c: (OODOS 2.11, oodos issue 91) TERMT.816, test_oo2_call's: the console's escape codes, group 1, each written
 * by CON_WRITE to a place of its own on the screen, for the test to read the cells back (characters and colours) and
 * hold them to what a VT220 or xterm shows. Positions in the comments count from 0, as the test's do: (row, column).
 *
 * Last, "termt: done", then the colours set, the cursor hidden and a sequence left unfinished as the program ends:
 * the console resets them, so the shell's prompt after it is plain and shows its cursor. */
#include "os.h"

static void p(const char *s)
{
    con_puts(s);
}

int main(void)
{
    unsigned i;

    /* Erase all: the cursor stays where it was, 'k' at (4, 39). */
    p("\x1b[5;40H\x1b[2Jk");
    /* Erase to the cursor, on a cyan background: rows 0 and (1, 0-2); 'X' at (1, 3) stays. */
    p("\x1b[2;1HXXXX\x1b[2;3H\x1b[46m\x1b[1J\x1b[m");
    /* The moves: A (2, 4), B (4, 5), C (4, 9), D (4, 8), E (3, 9), F (3, 19), G (6, 20). */
    p("\x1b[3;5HA\x1b[2BB\x1b[3CC\x1b[2DD\x1b[AE\x1b[20GF\x1b[7dG");
    /* Held at the edges: Z (0, 79), then 99 left from the last column: Y (0, 0), not on the next row. */
    p("\x1b[1;99HZ\x1b[99DY");
    /* The colours, row 9: red, bright, blue behind, swapped, reset, bright green on bright yellow, the defaults, 256
     * colours read past (yellow kept), direct colour read past (magenta behind kept), reset with no number. */
    p("\x1b[10;1H\x1b[31mR\x1b[1mr\x1b[44mb\x1b[7mv\x1b[0mn\x1b[92;103mx\x1b[39;49md\x1b[38;5;196;33mq"
      "\x1b[48;2;1;2;3;45mw\x1b[mz");
    /* Erase in the line, green or red behind: to its end from (11, 3), to (12, 4) from its start, all of row 13. */
    p("\x1b[12;1Habcdefghij\x1b[12;4H\x1b[42m\x1b[K\x1b[m");
    p("\x1b[13;1Hklmnopqrst\x1b[13;5H\x1b[42m\x1b[1K\x1b[m");
    p("\x1b[14;1Hwhole line\x1b[14;3H\x1b[41m\x1b[2K\x1b[m");
    /* Save and restore: S (15, 29) magenta, kept; t (7, 0) plain; back: U (15, 30) magenta. */
    p("\x1b[16;30H\x1b[35mS\x1b" "7\x1b[8;1H\x1b[mt\x1b" "8U\x1b[m");
    /* Erase to the screen's end, blue behind, from (16, 5). */
    p("\x1b[17;1Hkeep this\x1b[17;6H\x1b[44m\x1b[J\x1b[m");
    /* A full line, row 18, then CR LF: "next" on row 19, no blank row between. */
    p("\x1b[19;1H");
    for (i = 0; i < 80; ++i)
        con_putc('0' + i % 10);
    p("\r\nnext");
    /* Past the last column: "abcde" to (21, 79), "fgh" on at (22, 0). */
    p("\x1b[22;76Habcdefgh");
    p("\x1b[25;1Htermt: done\r\n");
    p("\x1b[44m\x1b[?25l\x1b[3");
    return 0;
}
