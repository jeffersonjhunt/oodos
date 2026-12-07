# GW-BASIC's math and program tests

The port's arithmetic (`res/math1.s`, `res/math2.s`, `res/mathfar.s` and block P1's `p1/*.s`) checked bit for bit
against `mbf.py`, a Python model of the 1983 source's MATH1.ASM and MATH2.ASM (hw/oodos.md, "The plan, phase 7":
testing). From the size spike's tests (`oodos/spike/gwbasic/`), for the port.

| File | What |
|---|---|
| `mbf.py` | the model: written from the 8086's algorithms, each step as it does it (derived: Microsoft's notice) |
| `basic.py` | the spike's tokeniser and reference reader for test programs (derived, likewise) |
| `flat.cfg`, `harness.s` | the flat test image: every module with `-D FLAT` (a far call is a JSR) at $0300, the harness first |
| `run6502.cpp` | runs the image on the emulator's W65C02S core, answering the BDOS's console calls |
| `check.py` | writes the vectors, runs them, compares; the tables; the model against exact arithmetic and against PC-BASIC |
| `oracle/` | `math.bas`, PC-BASIC's `math.out` for it, and `math.differ`: where the two differ, and why |
| `programs.py` | runs `programs/*.bas` on the flat image and compares each with PC-BASIC's output |
| `ooap_data.py`, `test_ooap.py` | ooap's contract (d): GW-BASIC's answers to ooap's vectors, by `run6502 --ooap-operands` (below), and the mode's hand-checked cases |
| `programs/` | the variables, arrays and strings: `NAME.bas`, PC-BASIC's `NAME.out`, and `NAME.differ` where the 1983 source and PC-BASIC differ |

    make -C oodos/gwbasic test BUILD=...                # the image, run6502, check.py
    make -C oodos/gwbasic test BUILD=... CHECK=--timing # the cycles instead
    python3 -I check.py --runner R --image I --seed 7 --count 1500   # more vectors
    python3 -I check.py --runner R --image I --programs             # the spike's programs too, against basic.py
    python3 -I check.py --write-programs DIR                        # the spike's programs as text, for the oracle
    python3 -I programs.py --runner R --image I [NAME...]           # programs/, against PC-BASIC

    make -C oodos/gwbasic ooap-data OOAP=<ooap at a tag> OUT=<folder> EMU=...   # ooap's contract (d) data
    make -C oodos/gwbasic test-ooap EMU=...                                     # the mode's own cases

ctest's `test_gwbasic_math` builds `run6502` and the image and runs `check.py` (about 5 s). The harness's vector
layout and operations are at the top of `harness.s`.

`oracle/math.out` is PC-BASIC's output for `oracle/math.bas`, made by `oodos/gwbasic/tools/oracle.sh` (PC-BASIC
2.0.7, its wheel by sha256, in a throwaway `python:3.12-slim` container by digest:
`emulator/test/host/gwbasic/README.md` has the details). `check.py --write-oracle` writes the program again; run the
oracle again only when it changes, and look at the difference. PC-BASIC agrees with the model on the arithmetic,
the conversions, number input and output and RND's generator; on the transcendental functions it computes its own
results and is often a unit off in the last digit, so `math.differ` lists those, each with why, and the check
fails on any difference it doesn't list.

## The programs

ctest's `test_gwbasic_programs` runs `programs.py`: each `programs/NAME.bas`, tokenised by `basic.py`, runs
in the harness (`harness.s` sets the workspace up as RUN would: the variables past the program, the
string space down from `$CBEE`, or smaller where a program says `REM @memsize N`) through NEWSTT and
PRINT (P1's, step I2's). What it prints must be `NAME.out`, made by
`tools/oracle.sh` from the same file. GW-BASIC's own error printer (step I1) prints an error as PC-BASIC
does ("Type mismatch in 20", on a line of its own); then READY's "Ok", which PC-BASIC's `-n` run doesn't
print, is dropped, and so are the `$FF` marks PC-BASIC writes after a message (the OO-1's console doesn't
show them). Where the 1983 source and PC-BASIC disagree, the port keeps the source's behaviour and
`NAME.differ` says why and what it prints:

- a 41-character name and `DEFINT C-A` are Syntax errors in the source; PC-BASIC takes them;
- the source has 10 string temporaries (NUMTMP), and the 11th is String formula too complex; PC-BASIC
  has no limit.

Known, not tested against PC-BASIC (it would differ): `DIM X(20000)` is Subscript out of range in the
source (UMULT's 16-bit size overflows), Out of memory in PC-BASIC; `VAL("&H1F")` needs `OCTCNS`,
which is still a stand-in (Illegal function call).

`gc.bas` is the garbage collector under pressure: 1,000 passes in 1,500 bytes, thousands of strings
made and dropped, the kept ones checked at the end; breaking the collector (one descriptor not moved)
fails it.

## Typed lines

`run6502 --input FILE` answers function 10 with FILE's lines, one a call, echoed as function 10 echoes
(with the characters the buffer holds first, as OODOS's preload), and stops when they run out. With the
control byte 2 the harness starts GW-BASIC itself at READY (INITSA), its workspace at `$C001`: so a
transcript of lines typed at GW-BASIC's prompt can be tried in a second, without OODOS. (The real test of
typed lines is the emulator's `test_gwbasic_core`, against `emulator/test/host/gwbasic/`.)

    printf '\x02\0\0\0\0\0\0\0' > ctrl.vec
    run6502 flat.bin --load CBF0:ctrl.vec --input lines.txt

The project's own: `flat.cfg`, `harness.s`, `run6502.cpp`, `run816.cpp`, `check.py`, `programs.py`, this file,
`oracle/` and `programs/`.

## The 65816 build (T1)

OODOS 2.x's GW-BASIC is the same sources assembled with `-D CPU816` (hw/future/gwbasic2.md; stage GW1), and T1 is
these tests on it: `make test816 EMU=<ooe-6502>/components` builds the flat 65816 image (the Makefile's `F8`: the
sources with `-D FLAT` too, P4-P7 left out and `flatp4.s` to `flatp7.s` standing in, as above, but in the build's two
code banks, `flatp5.s` to `flatp7.s` in bank B, so the far calls go by the thunks) and `run816`, then runs
`check.py` and `programs.py` on them, unchanged: the same vectors, the same programs, the same `.out` and `.differ`.

| File | What |
|---|---|
| `run816.cpp` | `run6502.cpp`'s arguments on ooe-6502's 65816 core: bank A's link at `$02:0000`, bank B's at `$03:0000`, the workspace bank `$01` (the test data's addresses), OODOS 2.x's `OS_CALL` answered for the console group, as `816/bdos.s` (the BDOS shim) calls it |

The image is one file (`tools/gw816.py join`), its map and labels the two links' together. `run816 --trace N`
prints the last N instructions of a run that doesn't stop. A typed line is read a key at a time (`CON_IN`), the
characters the buffer holds first shown once the first key is typed, as `run6502`'s function 10 shows them.

## The spike's programs

`check.py --programs` runs the size spike's seven programs (a counted loop, precedence and types, outputs GW-BASIC
is known to print, and four of `basic.py`'s random expressions) on the flat image against `basic.py`'s reading of
them. `check.py --write-programs DIR` writes the same seven as BASIC text (`spk_*.bas`, the random ones seeded so
the files stay as committed), which test_gwbasic_core types into GW-BASIC and checks against PC-BASIC
(`emulator/test/host/gwbasic/`).

## GW-BASIC 3.22's oracle (T4)

`oracle322/` runs these programs, and ooap's vectors as programs, on real GW-BASIC 3.22 under DOSBox, by hand from
the owner's disk image (`make oracle322 GW322_IMAGE=...`; skipped without it): stage GW1b. Its README says how, and
its FINDINGS.md lists where 3.22 differs from the expected outputs, for the owner.

## ooap's contract (d)

ooap (the OO-AP's repository) holds its reference model to GW-BASIC's own answers in MBF mode with SINGLE: its
contract (d), `contracts/gwbasic.md`, and its plan's stage APD1. `run6502 flat.bin --ooap-operands IN.vec --out
OUT.gwb --commit HEX40 --build NAME` reads one of ooap's vectors files (its contract (c)) and writes the same
records, answered by the harness's math vectors: FADD, FSUB, FMUL and FDIV by `$FADDS` to `$FDIVS`, FINT and FTRUNC
by INT and FIX, FLD from MBF32 to MBF64 by CDBL (`$CDS`) and from MBF64 to MBF32 by CSNG (`$CSD`), FTOA by STR$
(`$FOUT`) and ATOF by VAL (CHRGTR and `$FINDB`, as p1/strfn.s's VAL, then `$FS`, as an assignment to a single). FLD's
records to other formats are left out; any other operation, mode or format is refused. ERRCODE is what GW-BASIC
printed or raised ("Overflow" OVF, "Division by zero" DZ, Illegal function call OPERR); an underflow is its silent
0. The comment at the top of `run6502.cpp` has the details.

`make ooap-data` runs it over every file contract (d) names, through `ooap_data.py`, which writes
`OUT/gwbasic/<set>/<operation>-<format>.gwb` with a README and SHA256SUMS, the oodos commit HEAD's (so
oodos/gwbasic must be clean), and then compares the records with the vectors' own expected results (ooap's model's):
a preview of what ooap finds when it commits them. `test_ooap.py` (in `make test`) checks the mode on cases worked
out from exact arithmetic.
