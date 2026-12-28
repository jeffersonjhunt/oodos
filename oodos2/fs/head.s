; head.s: OOFS.BIN's head (ca65; hw/future/d2-switch.md, stages DS1-DS2b): the header the kernel reads, the entry
; table it calls, the import table it patches, and the thunks by which the C, built by oocc's large model, reaches the
; kernel. Two of the header's fields:
;
;   +6   the header's version, 6 (kernel.inc's OFH_VERSION);
;   +14  the data bank (OFH_DBANK): oocc's large model reaches its static data by 16-bit addresses through DBR
;        (oocc's spec/abi-65816.md, 9.3), so the kernel's shim (kernel/fs.s's ofs_enter) sets DBR to this bank
;        before each entry. ld65 puts the data bank where the last code bank ends (oofs.cfg), so the link says it.
;
; No pseudo-registers are linked here: oocc's code reaches its 64 bytes at D (r0-r7) through D alone, and the kernel
; gives the image a pool page for D (ofs_dp).
;
; No crt0: the kernel is what enters OOFS.BIN (DS2b). The image links oocc's freestanding large-model library,
; lib/oocc-free-large.lib, made for an image with no crt0: oocc's doc/oodos.md ("The freestanding library, for
; an image with no crt0") and spec/abi-65816.md 9.7 ("The freestanding library"). The C takes from it string.h's
; memcpy, memmove, memset, memcmp, strcpy and strlen and the runtime helpers (rt816: the multiplies, divides and
; __callr0); the library also gives the large model's mark, __oocc_model_large (spec 9.1), so this head no longer
; exports it. oofs.cfg places the library's code, LIBCODE, beside the image's, as the doc asks of the config.
;
; What the doc asks of an entry, and who does it here (the kernel's ofs_load and ofs_enter, kernel/fs.s):
;   - RODATA and DATA in place, BSS zeroed: ofs_load reads the whole image to OFS_BASE, where it is linked, and
;     zeroes the BSS (from +12 to +10);
;   - D a direct page of at least 64 bytes: ofs_enter sets D to ofs_dp, a whole pool page of the kernel's;
;   - DBR the data bank: ofs_enter sets it from +14 below;
;   - the CPU as spec section 1 has it at every call: ofs_enter's REP #$38 (native, A, X and Y 16 bits, decimal
;     clear) before the JSL;
;   - the stack in bank 0, its memory executable (memcpy's, memmove's and memset's block-move stub is built on it and
;     run there): ofs_enter runs the C on the file stack, 2 KB in bank 0 (boot.s's k_fstk).
; Spec 9.7's guarantee is what the image relies on in return: every routine reaches its data only through its
; arguments, the stack and D, assumes neither DBR 0 nor any D, reads no crt0 variable or static data, and the mem*
; functions are safe in an interrupt that interrupted one of them.
        .setcpu "65816"
        .import _fs_init, _fs_call, _fs_end, _ld_call
        .import __RODATA_RUN__, __BSS_RUN__, __BSS_SIZE__
        .export imp_info, imp_read, imp_write, imp_barrier, imp_mount, imp_unmount, imp_alloc, imp_free
        .export imp_time, imp_own, imp_ofree

OFS_BASE = $040000                     ; (bank 4 from 2.11: TERM.BIN has bank 3, oodos issue 90)

        .segment "HEAD"
        .byte   "OOFS"                  ; +0
        .word   80                      ; +4: the header's length
        .word   6                       ; +6: its version (4: the data bank at +14; 5: kf_ofree at +72, the record's 94 bytes;
                                        ;   6: (2.17) the record's 114 bytes)
        .word   OFS_BASE >> 8           ; +8: the page it is linked at (oofs.cfg)
        .word   .loword((__BSS_RUN__ + __BSS_SIZE__ - OFS_BASE + 255) / 256) ; +10: every page it takes, the BSS's too
        .word   .loword((__BSS_RUN__ - OFS_BASE) / 256) ; +12: the BSS's first page, from +8's (oofs.cfg aligns it)
        .word   ^__RODATA_RUN__         ; +14: the data bank, DBR for the C (high byte 0)
        jml     f:_fs_init              ; +16: the entries
        jml     f:_fs_call              ; +20
        jml     f:_fs_end               ; +24
        jml     f:_ld_call              ; +28: the loader, ld.c
imp_info:       jml     f:0             ; +32: bkf_info, the kernel fills each of these at load
imp_read:       jml     f:0             ; +36: bkf_read
imp_write:      jml     f:0             ; +40: bkf_write
imp_barrier:    jml     f:0             ; +44: bkf_barrier
imp_mount:      jml     f:0             ; +48: bkf_mount
imp_unmount:    jml     f:0             ; +52: bkf_unmount
imp_alloc:      jml     f:0             ; +56: kf_alloc: A pages, MF_NOCROSS, the kernel's; A the first page, 0 none
imp_free:       jml     f:0             ; +60: kf_free: A the first page
imp_time:       jml     f:0             ; +64: ktf_time: A/Y a TMB_ block; A 0 or K_E_NOTIME (no time)
imp_own:        jml     f:0             ; +68: kf_own: A pages, Y the owner and (high byte) MF_ flags; A the first page, 0 none
imp_ofree:      jml     f:0             ; +72: (2.14, oodos issue 40) kf_ofree: A a run's first page, Y its owner; A 0 or K_E_
        .res    4, 0                    ; +76: reserved

; The thunks: oocc's large model passes a pointer in A (the low 16 bits) and X (the bank), and the far entries
; take it in A/Y; they keep P, D and DBR (the data bank), and change Y, which oocc's code allows.
        .a16
        .i16

; unsigned kb_xxx(struct kio_req *r): r in A/X, as A/Y for the far entry; A 0 or its K_E_ code.
        .export _kb_info, _kb_read, _kb_write, _kb_barrier, _kb_mount, _kb_unmount
_kb_info:
        txy
        jsl     imp_info
        rtl
_kb_read:
        txy
        jsl     imp_read
        rtl
_kb_write:
        txy
        jsl     imp_write
        rtl
_kb_barrier:
        txy
        jsl     imp_barrier
        rtl
_kb_mount:
        txy
        jsl     imp_mount
        rtl
_kb_unmount:
        txy
        jsl     imp_unmount
        rtl

; unsigned kt_time(struct os_time *t): t in A/X, as A/Y for the far entry; A 0 or its K_E_ code.
        .export _kt_time
_kt_time:
        txy
        jsl     imp_time
        rtl

; void *kp_alloc(unsigned pages): A the pages; back a pointer in A/X (page $bbpp is $bbpp00), 0 for none.
        .export _kp_alloc
_kp_alloc:
        jsl     imp_alloc
        tay                             ; the page
        xba
        and     #$00FF
        tax                             ; its bank
        tya
        xba
        and     #$FF00                  ; its address in the bank
        rtl

; void kp_free(void *p): p in A/X, its page (X's low byte the bank, A's high byte the page in it) to the kernel.
        .export _kp_free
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
        jsl     imp_free
        rtl

; unsigned kp_ofree(void *p, unsigned owner): (2.14, oodos issue 40) p in A/X, its page given up by owner (at 4,s), whose
; run it is (kf_ofree). A 0 or its K_E_ code.
        .export _kp_ofree
_kp_ofree:
        xba
        and     #$00FF
        pha
        txa
        xba
        and     #$FF00
        ora     1,s
        sta     1,s
        lda     6,s                     ; the owner (4,s before the push)
        tay
        pla
        jsl     imp_ofree
        rtl

; uint32_t kp_own(unsigned pages, unsigned owner): pages in A, owner (and KP_ flags in its high byte) at 4,s; back
; the first page's address in A/X (page $bbpp is $bbpp00), 0 for none.
        .export _kp_own
_kp_own:
        tax                             ; the pages
        lda     4,s
        tay                             ; the owner and the flags
        txa
        jsl     imp_own
        tay                             ; the page
        xba
        and     #$00FF
        tax                             ; its bank
        tya
        xba
        and     #$FF00                  ; its address in the bank
        rtl
