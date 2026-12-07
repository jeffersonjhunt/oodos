; GW-BASIC's devices under OODOS 2.x, their far RAM (stage GW5: hw/future/gwbasic2.md, section 3, "Sound", "STICK
; and STRIG", "COM1:, COM2:, LPT1:", "CALL, CALLS, USR"; section 5). The project's own.
;
; The 2.x OEM layer's RAM for the sound card, the game port, COM2 and ON TIMER (816/snd.s, 816/sio.s, P7's time.s
; and event.s under CPU816: bank B's), and for INKEY$'s yield (816/bdos.s: bank A's), out of the
; workspace as 816/scrram.s's is (816a.cfg's FARRAM), so FRE loses none of it; each reached by a long address.

.export SNH, SNON, HQ, HQN, SNLB, SNCB, SNARG, SNST, SNLIVE, ISB, TIMNXT, YLD, OSVB
.export SIOCB, SIORB, SIOSB, SIOB, SIOOPN, SIOPM, SIOMSL, SIOMSH, SIOPND, SIORCN, SIORDT, SIOWT0, SIOWT1, SIOWDN

.segment "FARRAM"
; the sound card (816/snd.s)
SNH:            .res    1              ; nonzero: GW-BASIC holds the card (SND_OPEN; OODOS closes it at the end)
SNON:           .res    1              ; nonzero: music begun this run (MU_INIT's), till MU_QUIT
HQ:             .res    2 * 32         ; the note blocks loaded, oldest first: their handles
HQN:            .res    1              ;   how many
SNLB:           .res    26             ; SND_LOAD's block (SNL_SIZE)
SNCB:           .res    16             ; SND_CMD's (SNC_SIZE)
SNARG:          .res    8              ;   the arguments, SND_LOAD's and SND_CMD's
SNST:           .res    24             ;   MUSIC_STATUS's reply (SNR_MSTATUS)
SNLIVE:         .res    1              ;   the blocks the card still has (RECLAIM's)
; the game port (P7's event.s)
ISB:            .res    20             ; IN_STATUS's block (ISB_SIZE)
; ON TIMER (P7's time.s)
TIMNXT:         .res    4              ; TM_MS's count at which the next second of ON TIMER's is counted
; INKEY$ (816/bdos.s)
YLD:            .res    1              ; nonzero: group $04 has PROC_YIELD (interface 2 or later)
OSVB:           .res    24             ; OS_VERSION's block: as far as group $04's version
; COM2 (816/sio.s)
SIOCB:            .res    12             ; SIO_CONFIG's block (SCB_SIZE)
SIORB:            .res    14             ; SIO_READ's and SIO_WRITE's (SRB_SIZE)
SIOSB:            .res    10             ; SIO_STATUS's (SSB_SIZE)
SIOB:           .res    1              ;   the byte read or written
SIOOPN:           .res    1              ; nonzero: COM2 taken (SIO_OPEN)
SIOPM:          .res    1              ; the watched lines (LBIT's)
SIOMSL:            .res    3              ;   each line's ms
SIOMSH:            .res    3
SIOPND:           .res    1              ; the errors kept for the next read (P_*)
SIORCN:           .res    1              ; the bytes to read before the next status
SIORDT:          .res    1              ; the bytes read, modulo 256 (DEVPOL's)
SIOWT0:            .res    3              ; WAITLN's start (MSNOW's ms, low 24 bits)
SIOWT1:            .res    2              ;   and the ms since
SIOWDN:          .res    1              ;   the lines down
