; head.s: OOFS.BIN's head (ca65; hw/future/d2-switch.md, stages DS1-DS2): the header the kernel reads, the entry
; table it calls, the import table it patches, and the thunks by which the C, built by oocc's large model, reaches the
; kernel. The same header and the same thunks as vbcc's (head-vbcc.s, kept until DS5), in ca65's syntax, with two
; differences:
;
;   +6   the header's version is 4 (kernel.inc's OFH_VERSION), as vbcc's head now says too;
;   +14  the data bank (OFH_DBANK): oocc's large model reaches its static data by 16-bit addresses through DBR
;        (oocc's spec/abi-65816.md, 9.3), so the kernel's shim (kernel/fs.s's ofs_enter) sets DBR to this bank
;        before each entry. ld65 puts the data bank where the last code bank ends (oofs.cfg), so the link says it.
;
; No pseudo-registers are linked here: oocc's code reaches its 64 bytes at D (r0-r7) through D alone, and the kernel
; gives the image a pool page for D (ofs_dp).
;
; No crt0: the kernel is what enters OOFS.BIN. oocc has no sanctioned start for such an image yet (d2-switch.md,
; section 8, ask 1), so this head leans on oocc's library in three ways, each checked by the link:
;   - it exports __oocc_model_large, the mark each large-model object imports and only oocc's crt0 exports (spec 9.1);
;     a small-model object linked in would import __oocc_model_small instead, which nothing exports: ld65's error;
;   - it links oo2-large.lib (oocc's bare-machine library in the large model) for what the C calls of it, which is
;     string.h's memcpy, memmove, memset, memcmp, strcpy and strlen and the runtime's helpers (rt816: the multiplies,
;     divides and __callr0); the link takes only those modules, which import nothing but the model's mark: no crt0
;     variable, no system layer, no heap. They are taken to keep to the ABI at any D and any DBR (spec 9.7: memcpy's
;     MVN stub is built on the stack and safe in an interrupt), which oocc has stated but not yet promised for an
;     image with no crt0;
;   - the library's code is in its segment LIBCODE, which oofs.cfg places in the last bank: a library module in a
;     segment oofs.cfg doesn't name is ld65's error.
        .setcpu "65816"
        .export __oocc_model_large : absolute = 1
        .import _fs_init, _fs_call, _fs_end, _ld_call
        .import __RODATA_RUN__, __BSS_RUN__, __BSS_SIZE__
        .export imp_info, imp_read, imp_write, imp_barrier, imp_mount, imp_unmount, imp_alloc, imp_free
        .export imp_time, imp_own

OFS_BASE = $030000

        .segment "HEAD"
        .byte   "OOFS"                  ; +0
        .word   80                      ; +4: the header's length
        .word   4                       ; +6: its version (4: the data bank at +14)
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
        .res    8, 0                    ; +72: reserved

; The thunks: oocc's large model passes a pointer as vbcc does (A the low 16 bits, X the bank) and the far entries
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
