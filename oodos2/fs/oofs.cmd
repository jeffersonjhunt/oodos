/* oofs.cmd: vlink's script for vbcc's OOFS.BIN (stage S6, hw/future/s6-oofs.md; kept with Makefile.vbcc until DS5,
 * hw/future/d2-switch.md): liboofs and fs.c at OFS_BASE, $030000, the banks from 3 up, where the kernel loads it.
 * head-vbcc.s's header first; then the code, the constants and the data, each section kept within a bank (BANKSIZE:
 * vbcc's pointers and branches wrap within one, D2); then, on a page of its own, the BSS, which isn't in the file:
 * the kernel zeroes it at load (from the header's +12 to its +10). The pseudo-registers are linked at offset 0 of
 * the direct page the kernel gives the image (zero below): vbcc reaches them through D, and dpcall.py makes its calls
 * through a pointer do the same. */
MEMORY
{
    zero : org = 0,       len = 0x100
    img  : org = 0x30000, len = 0x50000
}

SECTIONS
{
    head : { *(OFSHEAD) } >img
    text (BANKSIZE=65536) : { *(SORT_BY_SIZE(*text*)) } >img
    rodata (BANKSIZE=65536) : { *(SORT_BY_SIZE(*rodata*)) } >img
    data (BANKSIZE=65536) : { *(SORT_BY_SIZE(*data*)) } >img
    image_end = .;
    . = ALIGN(256);
    bss_start = .;
    bss (BANKSIZE=65536) (NOLOAD) : { *(SORT_BY_SIZE(*bss*)) } >img
    bss_end = .;
    img_pages = (bss_end - 0x30000 + 255) / 256;
    bss_page = (bss_start - 0x30000) / 256;
    zpage (NOLOAD) : { *(zpage) *(zp1) *(zp2) } >zero
}
