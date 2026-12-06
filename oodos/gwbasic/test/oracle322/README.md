# GW-BASIC 3.22's oracle (T4)

Stage GW1b of [the 2.x port's plan](../../../../hw/future/gwbasic2.md#6-testing): the test corpus run on real
GW-BASIC 3.22 under DOSBox, each program's output compared with what the port is held to. The owner's answers 18
and 19: the IBM 3.0 manual rules where it speaks, measured 3.22 where it is silent, each conflict brought to the
owner; the run uses the owner's MS-DOS 3.30 / GW-BASIC 3.22 disk image, read-only, in a throwaway container with no
network, its sha256 checked, and nothing of the image goes into a repository. [FINDINGS.md](FINDINGS.md) is the
list for the owner from the first run.

    make -C oodos/gwbasic oracle322 GW322_IMAGE=<the image> [NAMES="e_tm1 gc"]   # BUILD/oracle322/report.txt

It is run by hand and is in no gate, since the image is the owner's alone. Without `GW322_IMAGE` it says so and
skips. `GW322_SHA256` (the Makefile gives the owner's image's) is checked before the run, and the image's sha256 is
taken again after it and must not have changed.

| File | What |
|---|---|
| `Dockerfile` | Debian (by digest) with DOSBox and mtools; `gwrun.sh` in it. Nothing of the image |
| `dosbox.conf` | no window, sound or serial ports; the CPU as fast as DOSBox goes |
| `run322.sh` | the runner: the container (`--network none`, removed after), the image in by `docker cp`, the programs in, each run, the outputs out, the sha256 before and after, then `compare.py` |
| `gwrun.sh` | one program in the container: `GWBASIC NAME.BAS >NAME.SCR` under DOSBox, stopped at the Ok prompt |
| `compare.py` | each output against the program's `.differ` (if any) or `.out`, as `programs.py` takes them; with a `.differ`, against the `.out` too |
| `ooapcases.py` | ooap's vectors as programs: writes `ooap/` |
| `ooap/` | the generated programs and their expected `.out` |

## How a program runs

GWBASIC.EXE is copied out of a copy of the image inside the container by mtools and run under DOSBox's own DOS (not
by booting MS-DOS 3.30: DOSBox's DOS lets the output be redirected to a file on a folder the container holds). Each
program goes in with CR LF line ends and its name in capitals, and runs as `GWBASIC NAME.BAS >NAME.SCR`. Only the
`.SCR` files come out, with GW-BASIC's version line (read from the executable).

- **The keyboard stays the input.** With its input redirected too, 3.22 cuts an error message short (no "in"
  and line number) and returns to DOS, so that can't be used to end a run.
- **So the run ends at the Ok prompt, stopped from outside.** DOSBox keeps the redirected file in a buffer until
  it closes it, so the output can't be watched as it grows. `gwrun.sh` gives DOSBox 4 seconds, stops it (which
  writes the file) and takes the run as done if the text holds the prompt (after a Syntax error 3.22 lists the
  line for editing after it); if not, it runs the program again with twice the time, up to `GW322_TIMEOUT` (128 s). Every program in the corpus ends within the first 4 seconds.
- **The comparison** drops the `$FF` marks after messages, as `programs.py` does for the port, and cuts the text at
  the first prompt; what follows it (a line listed for editing) is reported, not compared.

## The corpus

- **`../programs/*.bas` (44) and `../oracle/math.bas`**, the port's tests (T1), each with PC-BASIC's `.out` and,
  where the port follows the source or the manual instead, a `.differ`.
- **`ooap/` (12 programs, 796 cases):** ooap's small set of vectors (contract (c)) for MBF mode with SINGLE and
  MBF32 operands, FADD, FSUB, FMUL, FDIV, FINT and FTRUNC, sets `edge` and `basic`, from ooap `0bdf48d`. ooap's
  contract (d), GW-BASIC's own results, is written as a draft but has no data yet (its first set is ooap's AP4), so
  these vectors are what there is; their MBF arithmetic is ooap's `ref.gw`, GW-BASIC's steps adjusted to measured
  3.22. Each case prints MKS$'s bytes in hex ("0" for a zero exponent: values compared as values), with "Overflow"
  or "Division by zero" before it where the record has OVF or DZ; UNF prints nothing. `ooapcases.py` writes them
  again when ooap's vectors change.

The ooap programs don't run on the port's flat test image (T1): at about 10 KB they don't fit its workspace below
the harness's string space. They are for 3.22, and for T2's rig when GW2 runs whole programs.
