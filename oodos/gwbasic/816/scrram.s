; GW-BASIC's own screen under OODOS 2.x, its far RAM (stage GW3: hw/future/gwbasic2.md, section 3, "The text
; screen" and "The keyboard"). The project's own.
;
; The 2.x OEM layer's own RAM for the screen and the keyboard (816/scr.s, bank B's), out of the workspace as
; 816/dos.s's is (816a.cfg's FARRAM: GWBASIC.816's third segment), so FRE loses none of it: the surfaces' numbers
; and their places in the aperture, and the blocks the video and input calls take, each reached by a long address.

.export FONTH, PGH, PGAL, PGAM, PGAB, VBLK, IRB, EVB, ICB, EVWAIT, DSV, DSDIR, DSO

PAGES           = 8                    ; SCREEN 0's pages: 8 at 40 columns, 4 at 80 (the owner's answer 6 of 7d1)

.segment "FARRAM"
FONTH:          .res    2              ; the font's surface (VFMT_I8, 256 x 16: 4,096 bytes)
PGH:            .res    2 * PAGES      ; each page's surface (80 x 30 cells, 4,800 bytes; 40 columns use 2,400)
PGAL:           .res    PAGES          ;   and its first byte in the aperture: low,
PGAM:           .res    PAGES          ;   middle
PGAB:           .res    PAGES          ;   and bank bytes
VBLK:           .res    20             ; VID_ALLOC's, VID_LAYER's and VID_DISPLAY's block
IRB:            .res    12             ; IN_READ's
EVB:            .res    16             ;   and the one event it reads
ICB:            .res    14             ; IN_CONFIG's
EVWAIT:         .res    1              ; nonzero: the next IN_READ waits for an event (816/scr.s's EVP816)
DSV:            .res    1              ; DEF SEG's byte (816/scr.s's DSB816),
DSDIR:          .res    1              ;   bit 7 a POKE,
DSO:            .res    3              ;   and the 20-bit address, then the offset in the page
