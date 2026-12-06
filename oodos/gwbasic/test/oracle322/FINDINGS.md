# GW-BASIC 3.22 against the port's expected outputs: the list for the owner

Stage GW1b's first run (2026-12-06; [README.md](README.md) says how it runs). Nothing here has been changed in the
interpreter or in any expected output: each finding waits for the owner's ruling. Answer 18 decides which source
rules: the IBM 3.0 manual where it speaks, measured 3.22 where it is silent, each conflict brought to the owner.

## The run

- **3.22:** GW-BASIC 3.22 (its version line), under DOSBox 0.74-3 in a throwaway container with no network.
- **The image:** sha256 `4cf39e357c6e4e3aec22fc308071a9ad1236081c2b3b39fe558301ae59c84860`, the same before and
  after the run.
- **The corpus, 57 programs:**
  - the port's 44 test programs (`programs/`);
  - `oracle/math.bas`, 243 PRINTs;
  - ooap's vectors as 12 programs, 796 cases (`ooap/`; ooap `0bdf48d`).

  Every program reached GW-BASIC's prompt within the first 4 seconds.

| | Programs | Agree | Differ |
|---|---:|---:|---:|
| `programs/`, against `.out` | 36 | 36 | 0 |
| `programs/`, against `.differ` | 8 | 6 | 2 |
| `oracle/math`, PRINT by PRINT against the port's model | 1 (243 PRINTs) | 243 | 0 |
| `ooap/`, against the vectors | 12 (796 cases) | 796 | 0 |

**One finding, in two programs:** an error message's spelling, where the manual and 3.22 differ.

## The finding

### 1. Error 10's wording: the manual against 3.22 (`e_dd`, `e_dd2`)

- **Where:** program line 20 of each (a second DIM of the same array in `e_dd`; a DIM after the array was used in
  `e_dd2`), which is output line 2.
- **What 3.22 printed:** the Duplicate definition message with a capital D on its second word, the spelling the 1983
  source has and PC-BASIC's `.out` shows. 3.22 agrees with the `.out` exactly.
- **What's expected:** the `.differ`, the manual's spelling (Appendix A, A-8, lower case), which the port prints
  under the owner's G15 ruling (hw/oodos.md, U2: the 13 messages whose text Appendix A gives differently take the
  manual's).
- **Which source rules:** the manual, which speaks here (answer 18). Decision 3 (3.22 wins) is over the 1983
  source; on this point 3.22 and the source agree, and the manual differs from both.
- **Recommendation:** keep the manual's wording and the `.differ` as they are, and add to the `.differ`'s reason
  that 3.22 measures the source's spelling, so the record shows the conflict was seen and ruled. The other 12
  messages under G15 likely differ from 3.22 the same way, but the corpus doesn't reach them. One ruling should
  cover all 13.
- **Ruled (the owner, 2026-12-06):** as recommended. All 13 of G15's messages keep Appendix A's wording, wherever
  3.22 prints the 1983 source's; the `.differ`s say 3.22 was measured.

## What 3.22 confirms

These aren't findings. In each case the port already does what 3.22 does, and the run shows it:

- **Where the port follows the 1983 source over PC-BASIC, 3.22 agrees with the port:**
  - `e_def`: a backwards letter range is a Syntax error;
  - `e_name`: a name past 40 characters is a Syntax error;
  - `e_st` and `e_st2`: the eleventh string temporary gives String formula too complex.
- **`ovfsign` and `ovfsignd`:** 3.22 agrees with their `.differ`, which were measured on 3.22 earlier the same day.
  This run repeats those measurements.
- **`oracle/math`:**
  - **All 243 PRINTs:** 3.22 prints what the port's model (`mbf.py`, which the port matches bit for bit) prints.
  - **The 70 PRINTs `math.differ` lists**, where the model and PC-BASIC differ, are included. On every one, 3.22
    sides with the model: SQR's rounding, the transcendentals' Hart polynomials, LOG's cancellation, and RND's
    sequence.
- **`ooap/`:**
  - **The cases:** all 796 agree with ooap's vectors in MBF mode with SINGLE. That covers FADD, FSUB, FMUL and FDIV
    (ooap's `ref.gw`), and INT and FIX (exact), each over the `edge` and `basic` sets.
  - **The messages:** 3.22 printed the expected Overflow and Division by zero messages, and nothing for underflow.

## Seen, but not compared

- **After a Syntax error** (`e_def`, `e_name`, `e_def2`), 3.22 lists the line it stopped at, after the prompt, for
  editing. The comparison stops at the prompt, so this isn't checked. It is the screen editor's behaviour, so it
  belongs to GW3 (T3's editor cases), not to the flat image's tests.
- **With its input redirected,** 3.22 cuts an error message short (the message without "in" and the line number)
  and returns to DOS. The harness therefore leaves the keyboard as input and stops DOSBox at the prompt. This is
  how 3.22 behaves under DOS redirection, not a difference in BASIC.

## What couldn't be compared, and why

- **Timing, graphics and sound:** none of the 57 programs uses them (no INPUT, INKEY$, TIMER, RND seeded from the
  clock, SCREEN, drawing, SOUND, PLAY or files). So none was left out for that reason. The emulator corpus of about
  300 programs, which has those kinds, isn't in oodos yet; it comes with T2 at GW2, and isn't run here.
- **`gc.bas`'s memory pressure:** its `REM @memsize 1500` is a direction to the port's harness. To 3.22 it is a
  remark, so 3.22 ran it with all its memory, and the garbage collector wasn't pressed as it is in the port's test.
  The output agrees, but this run doesn't check the collector under pressure.
- **The ooap programs on the port:** they don't fit the flat test image's workspace (about 10 KB each, against the
  harness's 3 KB below its string space). This run compares them with ooap's vectors, not with the port. That leg
  comes at GW2, on T2's rig, or by APD1's mode.
- **ooap's contract (d)** (GW-BASIC's own data) is written as a draft, but its data don't exist yet (ooap's AP4).
  The cases used are what ooap has: its small set of vectors.
- **The DOS:** GWBASIC.EXE ran under DOSBox's own DOS, not the image's MS-DOS 3.30 booted. BASIC's results don't
  depend on the DOS. Redirecting the output does.
