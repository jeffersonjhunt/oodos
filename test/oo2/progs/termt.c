/* termt.c: (OODOS 2.11, oodos issue 91) TERMT.816, test_oo2_call's: the console's escape codes, group 1, each written
 * by CON_WRITE to a place of its own on the screen, for the test to read the cells back (characters and colours) and
 * hold them to what a VT220 or xterm shows. Positions in the comments count from 0, as the test's do: (row, column).
 *
 * Last, "termt: done", then the colours set, the cursor hidden and a sequence left unfinished as the program ends:
 * the console resets them, so the shell's prompt after it is plain and shows its cursor.
 *
 * (OODOS 2.12, oodos issue 94) TERMT 2: group 2's, on a screen cleared first (they move whole rows): characters put
 * in, taken out and erased; the scrolling region with ESC D, ESC M and rows put in and taken out, inside it and not;
 * the second screen. Last, "termt: done", then a region and the second screen left set as the program ends: the
 * console resets them too.
 *
 * (OODOS 2.13, oodos issue 140) TERMT 3: CON_PTRSHAPE. The pointer shown as the arrow, then the program's own arrow
 * loaded (an I8 4 x 4, its hotspot (1, 2)): "termt: shape E", E the error (0). A key, then the card's arrow back
 * (width 0): "termt: arrow E". A key, and the program ends.
 *
 * (OODOS 2.13, oodos issue 95) TERMT 4: group 3's, the answers, on a screen cleared first: the cursor put at row 4,
 * column 8 (from 1) and ESC [ 6 n asked, then from row 10 ESC [ 5 n, ESC [ c and ESC [ 18 t; each answer read from
 * the keys to its last byte and said on a line of its own, ESC as "^[": "termt: 6n ^[[4;8R" and the rest. Last,
 * "termt: done", then "no end" with no line's end: the shell's prompt starts on the next row. */
#include "os.h"

static void p(const char *s)
{
    con_puts(s);
}

/* Group 2 (TERMT 2). Rows and columns from 0 in the comments. */
static void group2(void)
{
    p("\x1b[H\x1b[2J");
    /* Row 0, "abcdefgh": 2 blanks put in at 2, the character at 7 taken out (f), the one at 1 erased (b): "a   cdegh". */
    p("abcdefgh\x1b[1;3H\x1b[2@\x1b[1;8H\x1b[P\x1b[1;2H\x1b[X");
    /* Rows 2-7, "r2" to "r7"; the region rows 3-5. */
    p("\x1b[3;1Hr2\x1b[4;1Hr3\x1b[5;1Hr4\x1b[6;1Hr5\x1b[7;1Hr6\x1b[8;1Hr7\x1b[4;6r");
    /* ESC D at its foot: up (r4 r5 -); ESC M at its top: down (- r4 r5); a row taken out at 4 (- r5 -); one put in at
     * 3 (- - r5), then "i" at its start; a row put in at 7, below the region: nothing. Rows 2, 6 and 7 never move. */
    p("\x1b[6;1H\x1b" "D\x1b[4;1H\x1bM\x1b[5;1H\x1b[M\x1b[4;1H\x1b[Li\x1b[8;1H\x1b[L\x1b[r");
    /* The second screen: "first" on row 9, then on the second "second"; back, the cursor after "first": "first!". */
    p("\x1b[10;1Hfirst\x1b[?1049h\x1b[10;1Hsecond\x1b[?1049l!");
    p("\x1b[25;1Htermt: done\r\n");
    p("\x1b" "7\x1b[3;9r\x1b" "8\x1b[?1049h"); /* (the region's cursor home undone: the prompt after "done") */
}

static void num(unsigned n)
{
    char b[8], *d = b + 7;

    *d = 0;
    do
        *--d = (char)('0' + n % 10);
    while (n /= 10);
    p(d);
}

/* An answer (TERMT 4): `ask` written, the keys read to `last`, said after `name` from row 10 on. */
static void answer(const char *name, const char *ask, int last)
{
    char got[24];
    unsigned n = 0;
    int c;

    p(ask);
    do {
        c = con_getc();
        if (n < sizeof got - 1)
            got[n++] = (char)c;
    } while (c != last);
    got[n] = 0;
    if (name[0] == '6')
        p("\x1b[10;1H");
    p("termt: ");
    p(name);
    p(" ");
    for (n = 0; got[n]; n++)
        if (got[n] == 0x1B)
            p("^[");
        else
            con_putc(got[n]);
    p("\r\n");
}

/* CON_PTRSHAPE (TERMT 3). */
static void shape(void)
{
    static const uint8_t px[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    struct con_ptrshape b;

    con_pointer(100, 100, CPS_ARROW);
    b.w = 4;
    b.h = 4;
    b.format = VFMT_I8;
    b.hotx = 1;
    b.hoty = 2;
    b.pal = 0;
    b.pixels = px;
    p("termt: shape ");
    num(con_ptrshape(&b));
    p("\r\n");
    con_getc();
    b.w = 0;
    p("termt: arrow ");
    num(con_ptrshape(&b));
    p("\r\n");
    con_getc();
}

int main(void)
{
    unsigned i;
    const char *a = proc_args();

    while (*a == ' ')
        a++;
    if (*a == '2') {
        group2();
        return 0;
    }
    if (*a == '3') {
        shape();
        return 0;
    }
    if (*a == '4') {
        p("\x1b[H\x1b[2J\x1b[4;8H");
        answer("6n", "\x1b[6n", 'R');
        answer("5n", "\x1b[5n", 'n');
        answer("c", "\x1b[c", 'c');
        answer("18t", "\x1b[18t", 't');
        p("termt: done\r\nno end");
        return 0;
    }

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
