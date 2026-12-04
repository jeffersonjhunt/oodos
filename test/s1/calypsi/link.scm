;;; link.scm: Calypsi's linker rules for stage S1's trial image, the same layout as ../vbcc/link.cmd: the image at
;;; $010000 (its fixed head first) in banks 1-3, the zeroed data in banks 4-5 (cleared by the harness), a near
;;; bank (6) for whatever the library puts there, and the direct page at $3F00.
(define memories
  '((memory Image (address (#x10000 . #x3ffff))
            (section (s1head #x10000) farcode code cfar chuge switch far huge data cdata ifar data_init_table))
    (memory Zeroed (address (#x40000 . #x5ffff))
            (section zfar zhuge zdata heap))
    (memory NearBank (address (#x60000 . #x6ffff))
            (section near cnear znear))
    (memory DirectPage (address (#x3f00 . #x3fff))
            (section (registers ztiny)))
    (memory Stack (address (#x4000 . #x7fff))
            (section stack))
    (block stack (size #x4000))
    (base-address _DirectPageStart DirectPage 0)
    (base-address _NearBaseAddress NearBank 0)
    ))
