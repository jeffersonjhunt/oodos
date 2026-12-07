; head-vbcc.s: OOFS.BIN's head for vbcc's build (stage S6; hw/future/s6-oofs.md; vasm, oldstyle, -816): the header the
; kernel reads, the entry table it calls, the import table it patches, and the thunks by which fs.c's C reaches the
; kernel. (DS2, hw/future/d2-switch.md) Kept with Makefile.vbcc and oofs.cmd while vbcc's build is kept, until DS5;
; the build that runs by default is oocc's, head.s.
;
; OOFS.BIN is liboofs and fs.c, linked by vlink at OFS_BASE ($030000, oofs.cmd), loaded there by the kernel from the
; card at boot (kernel/fs.s's ofs_load) and held as the kernel's own memory. Its first 64 bytes, kernel.inc's OFH_:
;
;   +0   "OOFS"
;   +4   the header's length (80)        +6  its version (OFH_VERSION: the kernel refuses another)
;   +8   the page it is linked at        +10 its pages, BSS included     +12 the BSS's first page, from +8's
;   +14  (4) the data bank: DBR while the C runs
;   +16  the entries: JMLs the kernel calls by JSL (fs_init, fs_call, fs_end; S7's ld_call, the loader)
;   +32  the imports: JMLs the kernel fills with its far entries' addresses (the block layer's, the page allocator's,
;        the clock's at +64, and S7's kf_own at +68)
;   +72  reserved, 0
; Version 3 (S7 merged with the clock): the clock's import (version 2 on the RTC's branch) and the loader's entry
; and kf_own (version 2 on S7's) together. Version 4 (DS1, hw/future/d2-switch.md): +14 the data bank, which the
; kernel's shim sets DBR to; this head says bank 3, as the shim always set, vbcc's code never reading DBR, so one
; kernel loads both this build and oocc's (head.s). The kernel loads version 4 only.
;
; The ABI at the boundary (the kernel's shim, kernel/fs.s's ofs_enter): an entry is called by JSL in native mode, A, X
; and Y 16 bits, decimal clear, D a pool page the kernel holds for this image (vbcc's pseudo-registers, linked at 0
; below, are reached through it), the data bank +14's ($03), S the kernel's own stack (8 KB). The C function's argument, a
; pointer to the kernel's struct fs_args (bank 1), is in A (low word) and X (high), vbcc's convention; its result
; (unsigned) comes back in A. An import is called the same way back: the thunks below put vbcc's pointer argument
; (A/X) into the far entries' form (A/Y), and the far entries keep D and the data bank.

        section "OFSHEAD","acrx"
        byte    "OOFS"                  ; +0
        word    80                      ; +4: the header's length
        word    4                       ; +6: its version (4: the data bank at +14)
        word    $0300                   ; +8: the page it is linked at (oofs.cmd)
        word    img_pages               ; +10: every page it takes, the BSS's too
        word    bss_page                ; +12: the BSS's first page, counted from +8's (the kernel zeroes from there)
        word    3                       ; +14: the data bank: 3, as before (vbcc's code never reads DBR)
        jml     >_fs_init               ; +16: the entries
        jml     >_fs_call               ; +20
        jml     >_fs_end                ; +24
        jml     >_ld_call               ; +28: (S7) the loader, ld.c
imp_info:       jml     >0              ; +32: bkf_info, the kernel fills each of these at load
imp_read:       jml     >0              ; +36: bkf_read
imp_write:      jml     >0              ; +40: bkf_write
imp_barrier:    jml     >0              ; +44: bkf_barrier
imp_mount:      jml     >0              ; +48: bkf_mount
imp_unmount:    jml     >0              ; +52: bkf_unmount
imp_alloc:      jml     >0              ; +56: kf_alloc: A pages, MF_NOCROSS, the kernel's; A the first page, 0 none
imp_free:       jml     >0              ; +60: kf_free: A the first page
imp_time:       jml     >0              ; +64: ktf_time: A/Y a TMB_ block; A 0 or K_E_NOTIME (no time)
imp_own:        jml     >0              ; +68: (S7) kf_own: A pages, Y the owner and (high byte) MF_ flags; A the first page, 0 none
        byte    0, 0, 0, 0, 0, 0, 0, 0  ; +72: reserved

        section "text","acrx"
        a16
        x16

; unsigned kb_xxx(struct kio_req *r): r in A/X, as A/Y for the far entry; A 0 or its K_E_ code.
        global  _kb_info,_kb_read,_kb_write,_kb_barrier,_kb_mount,_kb_unmount
_kb_info:
        txy
        jsl     >imp_info
        rtl
_kb_read:
        txy
        jsl     >imp_read
        rtl
_kb_write:
        txy
        jsl     >imp_write
        rtl
_kb_barrier:
        txy
        jsl     >imp_barrier
        rtl
_kb_mount:
        txy
        jsl     >imp_mount
        rtl
_kb_unmount:
        txy
        jsl     >imp_unmount
        rtl

; unsigned kt_time(struct os_time *t): t in A/X, as A/Y for the far entry; A 0 or its K_E_ code.
        global  _kt_time
_kt_time:
        txy
        jsl     >imp_time
        rtl

; void *kp_alloc(unsigned pages): A the pages; back a pointer in A/X (page $bbpp is $bbpp00), 0 for none.
        global  _kp_alloc
_kp_alloc:
        jsl     >imp_alloc
        tay                             ; the page
        xba
        and     #$00FF
        tax                             ; its bank
        tya
        xba
        and     #$FF00                  ; its address in the bank
        rtl

; void kp_free(void *p): p in A/X, its page (X's low byte the bank, A's high byte the page in it) to the kernel.
        global  _kp_free
_kp_free:
        xba
        and     #$00FF
        pha
        txa
        xba
        and     #$FF00
        ora     1,s
        sta     1,s
        pla
        jsl     >imp_free
        rtl

; uint32_t kp_own(unsigned pages, unsigned owner): pages in A, owner (and KP_ flags in its high byte) at 4,s; back
; the first page's address in A/X (page $bbpp is $bbpp00), 0 for none.
        global  _kp_own
_kp_own:
        tax                             ; the pages
        lda     4,s
        tay                             ; the owner and the flags
        txa
        jsl     >imp_own
        tay                             ; the page
        xba
        and     #$00FF
        tax                             ; its bank
        tya
        xba
        and     #$FF00                  ; its address in the bank
        rtl

; The pseudo-registers vbcc's code and its library use: in the direct page, from offset 0 (oofs.cmd).
        section "zpage","adrwz"
        global  r0,r1,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15
        global  r16,r17,r18,r19,r20,r21,r22,r23,r24,r25,r26,r27,r28,r29,r30,r31
        global  btmp0,btmp1,btmp2,btmp3
r0:     reserve 2
r1:     reserve 2
r2:     reserve 2
r3:     reserve 2
r4:     reserve 2
r5:     reserve 2
r6:     reserve 2
r7:     reserve 2
r8:     reserve 2
r9:     reserve 2
r10:    reserve 2
r11:    reserve 2
r12:    reserve 2
r13:    reserve 2
r14:    reserve 2
r15:    reserve 2
r16:    reserve 2
r17:    reserve 2
r18:    reserve 2
r19:    reserve 2
r20:    reserve 2
r21:    reserve 2
r22:    reserve 2
r23:    reserve 2
r24:    reserve 2
r25:    reserve 2
r26:    reserve 2
r27:    reserve 2
r28:    reserve 2
r29:    reserve 2
r30:    reserve 2
r31:    reserve 2
btmp0:  reserve 4
btmp1:  reserve 4
btmp2:  reserve 4
btmp3:  reserve 4
