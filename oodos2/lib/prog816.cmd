/* prog816.cmd: vlink's script for a .816 program in C (stage S7, hw/future/s7-loader.md), linked once a base by
 * tools/mk816.py: B_code2, B_code, B_rodata, B_data and B_bss are each segment's base (-D), in rising order, as vlink
 * wants its sections. The Makefile puts the far objects' code (FAR) where @FAR@ is: the second code segment, a bank
 * of its own. o816mark, crt816.s's one byte, comes first and outside the program: vlink's -multifile writes the first
 * section to the -o file itself and each other to -o's name, a dot and its own. The pseudo-registers are linked at
 * offset 0 of the direct page: vbcc reaches them through D, which the kernel sets to the program's own page. (S8:
 * the 0 is now given. S7's script left zpage after the BSS, so the registers' offsets were the BSS end's low byte: a
 * program whose BSS ended past $C0 or so, as the shell's did, had r0 at $FE and r0+2 assembled as $00.) */
SECTIONS
{
    mark 0xF0000 : { *(o816mark) }
    code2 B_code2 : { @FAR@ }
    code B_code : { *(*text*) }
    rodata B_rodata : { *(*rodata*) }
    data B_data : { *(*data*) }
    bss B_bss (NOLOAD) : { bss_start = .; *(*bss*) bss_end = .; }
    zpage 0 (NOLOAD) : { *(zpage) *(zp1) *(zp2) }
}
