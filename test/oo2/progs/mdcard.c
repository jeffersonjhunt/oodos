/* mdcard.c: (OODOS 2.18, oocc 1.17.0's -muldiv) test_oo2_shell's a_muldiv_program_built_on_the_card_runs_on_kit_0_17.
 * Put on a copy of the system card as /Documents/MD.C (CMakeLists.txt's muldivcard.img), and built there by the
 * card's own CC65 -muldiv, CA65 and LD65 with muldiv.lib before oodos.lib. MD A B Z: A and B, and Z (0), read at
 * run time, so the compiler folds nothing; each line one operation's result, signed and unsigned, 32 and 16 bits, and
 * a divide and a modulo by Z. The test works out each answer itself. */
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    long a, b, z;
    unsigned long ua, ub;
    int ia, ib;

    if (argc != 4)
        return 2;
    a = strtol(argv[1], NULL, 10);
    b = strtol(argv[2], NULL, 10);
    z = strtol(argv[3], NULL, 10);
    ua = (unsigned long)a;
    ub = (unsigned long)b;
    ia = (int)a;
    ib = (int)b;
#ifdef __OOCC_MULDIV__
    printf("md: muldiv\n");
#endif
    printf("md: mul %ld\n", a * b);
    printf("md: div %ld\n", a / b);
    printf("md: mod %ld\n", a % b);
    printf("md: umul %lu\n", ua * ub);
    printf("md: udiv %lu\n", ua / ub);
    printf("md: umod %lu\n", ua % ub);
    printf("md: imul %d\n", ia * ib);
    printf("md: idiv %d\n", ia / ib);
    printf("md: imod %d\n", ia % ib);
    printf("md: div0 %ld\n", a / z);
    printf("md: mod0 %ld\n", a % z);
    printf("md: udiv0 %lu\n", ua / (unsigned long)z);
    printf("md: umod0 %lu\n", ua % (unsigned long)z);
    return 0;
}
