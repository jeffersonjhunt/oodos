/* prog.cmd: vlink's script for an S4 program in C (stage S4, hw/future/s4-oscall.md). One bank, $02: crt0.s's OO2P
 * header and start first (its entry is $020010), then the code, the constants and the data, as the file holds them;
 * the BSS after them, not in the file, zeroed by crt0.s from bss_lo to bss_hi (offsets in the bank). The direct page's
 * pseudo-registers are linked at 0: vbcc reaches them through D, which the kernel sets to the program's own page. */
MEMORY
{
    zero : org = 0,       len = 0x100
    img  : org = 0x20000, len = 0x10000
}

SECTIONS
{
    head : { *(OSHEAD) } >img
    text : { *(*text*) } >img
    rodata : { *(*rodata*) } >img
    data : { *(*data*) } >img
    bss_start = .;
    bss (NOLOAD) : { *(*bss*) } >img
    bss_end = .;
    bss_lo = bss_start - 0x20000;
    bss_hi = bss_end - 0x20000;
    zpage (NOLOAD) : { *(zpage) *(zp1) *(zp2) } >zero
}
