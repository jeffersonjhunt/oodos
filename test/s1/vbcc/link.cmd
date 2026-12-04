/* link.cmd: vlink's script for stage S1's trial image (vbcc). The image is loaded at $010000 by the harness and
 * called there; the code, constants and initialised data follow its fixed head in banks 1-3, each section kept
 * within a bank; the zeroed data is in banks 4-5, which the harness clears (a loader's job); the pseudo-registers
 * are linked at their real bank-0 address, $3F00, the D crt0.s sets: vbcc reaches them as direct-page operands, but
 * a call through a function pointer goes through a helper's JMP [r0], an absolute bank-0 indirect, so the address
 * the linker gives r0 must be where it really is. */
MEMORY
{
    zero : org = 0x3F00,  len = 0x100
    img  : org = 0x10000, len = 0x30000
    bss  : org = 0x40000, len = 0x20000
}

SECTIONS
{
    head : { *(S1HEAD) } >img
    text (BANKSIZE=65536) : { *(S1TEXT) *(SORT_BY_SIZE(*text*)) } >img
    rodata (BANKSIZE=65536) : { *(SORT_BY_SIZE(*rodata*)) } >img
    data (BANKSIZE=65536) : { *(SORT_BY_SIZE(*data*)) } >img
    image_end = .;
    bss (BANKSIZE=65536) (NOLOAD) : { *(SORT_BY_SIZE(*bss*)) } >bss
    bss_end = .;
    zpage (NOLOAD) : { *(zpage) *(zp1) *(zp2) } >zero
}
