# Changelog

OODOS's releases, newest first. 2.x is for the OO-2, 1.x for the OO-1. Each release's full notes are on its tag's
release in Gitea; the cards are on the assets site.

## Unreleased

- **The emulator at kit oo2/0.18, and the tests' default kit** (oodos#314), for 2.19: `tools/toolchain/ooe-6502.pin`
  moves to ooe-6502 1d9bf6c8, its main with kit oo2/0.18 (the video card's firmware 1.2 with SCOLS, the video and
  sound cards' 32 MB, the sound card's firmware 1.1), and the tests boot oo2/0.18 by default (`OO2_KIT` in
  test/oo2/CMakeLists.txt). The cases that need oo2/0.14's machine (a video card of firmware 1.0, without
  `VSF_BANK`; a north bridge line with no `rev=`) boot it by `OO2_KIT_14`, as others boot 0.15, 0.16 and 0.17.
- **The boot knows the kit oo2/0.18 cards' new feature bits** (oodos#314): `cn_feat` names the video card's DP_FEATURES
  byte 3 `VIDEO_F3_SCOLS` (firmware 1.2) and the sound card's byte 3 `SOUND_FT2_LONG` (firmware 1.1), so the boot
  no longer says "features byte 3 ... need a later OODOS" for either card. Neither is driven yet; `oo2/` is refreshed
  from oo-2 c734174f for their names (and the north bridge's revision 7, BIOS 0.18's header; nothing deleted).

## 2.18 (2026-12-31, tag `oodos-2.18`, build 119)

The OO-AP's jobs and direct mode for programs, at OO-AP 0.7 (group `$15`'s interface 2), and a sound load that returns
at once, its end given as an event (the sound group's interface 4). The system card has `Applications` and
`Documents` folders, sample music for PLAY, and oocc 1.17.0's compiler, assembler and linker, so a C program can be
built on the OO-2 itself, with `-muldiv` for kit 0.17's multiply and divide unit.

- **OODOS is built with oocc 1.17.0** (oodos#284, the 2.18 scope; tag `oocc-1.17.0`, from e4be3e6e after oocc
  1.15.0): the build's compiler, and the card's `CC65`, `CA65` and `LD65` with their headers and libraries in
  `/System/Library`, are oocc 1.17.0's, which brings `-muldiv`, multiply and divide on the NorthBridge's unit
  (chipset revision 7, kit oo2/0.17). `/System/Library/lib` now holds `muldiv.lib` beside `oodos.lib`, so a program
  built on the card with `CC65 -muldiv` links with `LD65 -t oodos ... muldiv.lib oodos.lib`. OODOS's own programs are
  built without it, and run on every chipset as before; the kernel is byte for byte the same.
- **A sound load that returns at once, and STREAM_OPEN's handle in C** (oodos#285, oodos#284, oodos#309, for One
  Off Doom's music), for 2.18: the sound group's interface 4. `SND_FLOAD` with `SNL_FLAGS`'s `SLF_NOWAIT` (C:
  `snd_fstart`) returns once the card has taken the load, the object in A and the bytes it will load in
  `SNL_LENGTH`; OODOS moves the file to the card meanwhile and gives the load's end to the holder's input queue as a
  `SEV_LOADED` event (`$10`: status 0 or OODOS's error, the object, the bytes loaded, the results' first two bytes).
  While it moves, the program's other sound calls run, a frame's effects among them; those that would meet the load
  (another load, `SND_FREE` of its object, a command naming it, `SOP_PLAY` during a sample's load, `SND_CLOSE`, and
  `FS_CLOSE` of its file) wait for its end; a second such load is `E_BUSY`. The load keeps its own place in the
  file (the handle's position stays the program's), counts as one of the program's threads while it moves, and
  `SND_CLOSE` or the program's end stops it within a piece. `snd_stream_open` is `SOP_STREAM_OPEN` with the new stream's handle given back, which `snd_cmd` can't. Also
  (oodos#309) `snd_load_refuses_others_memory` tests the memory check's ends and a buffer on the caller's stack, a
  comment names sound.s among the bank-2 routines' callers, and fstest.c's number buffer fits a 64-bit `long`.
- **`SND_LOAD` from memory checked and held** (oodos#307, the review of pull request 306), for 2.18: its bytes must
  be the program's own memory, as `VID_WRITE`'s are (another program's, or OODOS's, is `E_BADARG`; any RAM below
  `$F00000` was taken before), and memory another thread frees while the load still moves it by DMA is freed when
  the load ends, as for groups `$10`'s and `$15`'s transfers. `MEM_INFO`'s `MIB_POOL` no longer counts a thread's
  stack held back so as the program's, agreeing with `MIB_HELD`; and `MEM_FREE`'s entry names every call that
  holds a block back.
- **A buffer freed under DMA is held back** (oodos#303, the review of pull request 302), for 2.18: memory another
  thread of the program frees (`MEM_FREE`, or a thread's stack at its end) while `AP_WRITE`, `AP_READ`,
  `AP_UCLOAD`, `VID_WRITE` or `VID_READ` still moves it by DMA is now freed when that call ends, not at once, so its
  pages can't go to another program while the transfer still writes them. `VID_READ` had the gap since 2.14. Group
  `$15`'s memory check also refuses a length of 16 MB or more, whose end could wrap past 32 bits and skip the check;
  a program's end checks the OO-AP's lock is dropped, as it does the other cards'; and `AP_JOB`'s entry says how long
  a batch's results are kept for a poll.
- **The OO-AP's jobs and direct mode** (oodos#272, the oocs wiki's OO-AP design pass, section 4), for 2.18: group
  `$15`'s interface 2, `AP_ALLOC` to `AP_DIRECT` (`$1503`-`$150D`), for the program holding the card. Vector memory
  by handles (`AP_ALLOC`, `AP_FREE`), moved by DMA on channel 4 (`AP_WRITE`, `AP_READ`) or straight from an open
  file (`AP_FLOAD`, as `VID_FLOAD`); microcode overlays from memory or a file, one inside the program's bundle too
  (`AP_UCLOAD`, `AP_UCFLOAD`); the card's jobs, one or a batch of up to 16 with a write before and a read after,
  waited for or polled (`AP_JOB`, `AP_BATCH`); direct-mode programs (`AP_PROG`); and the direct registers given to
  the holder until its close (`AP_DIRECT`). OODOS keeps the card's rings and protocol registers, and a program's
  threads take turns in the calls. `AP_CLOSE`, and the holder's end, now also stop what it left running and free its
  handles, programs and overlay, and clear the vector registers. The programmer's guide's chapter 7 has the
  measured cost of a small job each way on the emulator: 340 µs through the ring, 4 µs direct. A wait that runs out
  resets the card's rings (its memory, handles, programs and overlay kept), so nothing late counts as the next
  call's. A poll with nothing to poll is the new error 27, `E_NOJOB`. `AP_INFO` says host 0.4, and `AP_OPEN` takes
  a card at 0.4 or later (`oodos2/ooap.pin`'s host line). oocc's C wrappers beside `ooap.h` come later.
- **The OO-AP at 0.7** (oodos#300, oo-2#72), for 2.18: `oodos2/ooap.pin` names `ooap-0.7` and `oodos2/ooap/` is its
  headers; the emulator's pin moves to ooe-6502 33b4fa33, which has the 0.7 card; and `oo2/` is oo-2 dceffd1, whose
  `backplane.inc` has 0.7's job names (`OOAP_J_*` renumbered, the offsets, strides and `OOAP_JF_PACKED` gone,
  `OOAP_MEMSIZE` 16). The kernel uses none of the names that changed, and still takes a card at host 0.1 or later.
- **The system card's folders** (oodos#291, the owner's layout of 2026-12-30), for 2.18: the card's `SYSTEM:` now has
  `System`, `Applications` and `Documents` at its root, with `NOTICE.TXT`. **EDIT and Basic moved**: `EDIT.APP` and
  `BASIC.APP` are in `SYSTEM:/Applications`, not `SYSTEM:/System/Commands`, and the card's `PATH` is
  `.;SYSTEM:/System/Commands;SYSTEM:/Applications`, so `EDIT` and `BASIC` still run by name. **`/Demos` is now
  `/Documents/Demos`**, and `PICTURE.SIX` is in `/Documents/Pictures`: a BASIC program or a script that names
  `/Demos` needs the new path. OOBASIC's licence, `LICENSE.TXT` beside `OOBASIC.816`, is now `OOBASIC.TXT` in
  `BASIC.APP`, beside the bundle's own `LICENSE.TXT`; `OOBASIC.816` stays in `/System/Commands`. **New on the card:**
  oocc's compiler, assembler and linker, `CC65`, `CA65` and `LD65`, in `/System/Commands`, with their headers,
  libraries and link configs in `/System/Library`, where they look by default, so a C program can be built on the
  OO-2 itself in three steps (oocc's `doc/oodos.md`; oocc moves to its commit with oocc#276); and sample music for
  `PLAY` in `/Documents/Music`, our own, made for the card from its source in `oodos2/card/music/`: `SAMPLE.MOD`,
  `SAMPLE.SID` (the same song) and `SAMPLE.MP3` (the MOD played and encoded). `tools/mksyscard.py` makes
  `/Applications` on every card and takes `--app NAME=DIR` and `--folder TO=DIR`. Making the card at a desk now needs
  LAME (`lame`), for the MP3, and GNU make 4.3 or later.
- **Basic's help names `/Documents/Demos`** (oodos#295, oobasic#53; `OOBASIC_PIN` 24210c3), for 2.18: the demos' paths
  in the IDE's help follow their move.
- **BENCH checks that its two cores ran at once** (oodos#287, the follow-ups of pull request 286): each half of a 2-core
  row keeps when it started and ended, and a row whose halves didn't overlap says `not at once` in place of its score,
  isn't in the 2-core BENCH score, and gives exit code 1. Every other line is as it was. The second thread's copy of
  the int kernel has a marker of its own (`BnchInt2`), so BENCH's tests can alter either copy whatever the link order.
- **BENCH's two cores on threads** (oodos#264, step B1 of the oocs wiki's "OODOS threads and OOGS jobs"): with two
  CPUs, each kernel's 2-core row is run by a second thread of the one BENCH (`TH_START`, `TH_WAIT`, `TH_WAKE`,
  `TH_JOIN`), not by a second copy of BENCH sharing a page, so nothing of it can outlive its memory: Break ends both
  threads at once, and the program's memory is freed only after both have stopped. Its output is unchanged
  (`2 cores: two copies at once`, `Copy 1 ran on CPU 0, copy 2 on CPU 1`); BENCH's own `-W=` is gone.
  The kernels, their answers, reference times and switches are BENCH 1.0's still: the second thread runs the same
  kernels, compiled again with statics of their own (`cmds/benchk2.c`).

## 2.17 (2026-12-29, tag `oodos-2.17`, build 116)

Threads in one program: up to eight, the main one counted, sharing its memory, files and console and running on either
CPU, with locks and waits between them (`TH_START` to `TH_WAKE`, interface 5 of group $04), and C11's threads for C
programs, as OODOS is now built with oocc 1.15.0. PLAY plays SID, WAV, MP3 and MOD files from the shell.

- **PLAY, sound files from the shell** (oodos#269): the new command `PLAY path` plays a SID tune, a WAV, an MP3 or a
  MOD on the sound card, knowing the file by its contents, with one line that says what is playing and for how long,
  rewritten as it plays. Space pauses and plays on, Esc stops; `PLAY -s 2 TUNE.SID` plays a tune's second song.
  `PLAY path &` plays in the background. A file it can't play is said, with an error code, and the card is left
  alone: WAVs of 24 or 32 bits, or compressed, are among them. However it ends, the card is free again. A PLAY in the
  background leaves the keyboard and mouse to other programs, so EDIT or a game runs beside the music. On the main
  screen, the shell's "NAME: ended by Break" now starts a line of its own when a program left one unfinished.
  OOShell 24; the kernel is unchanged.
- **Threads in one program** (oodos#264, step T1 of the oocs wiki's "OODOS threads and OOGS jobs"): a program can run
  up to eight threads of its own, the main one counted, which share its memory, files, devices, folder, environment,
  streams and console, and run on either CPU. Four new calls in group $04, whose interface version is now 5:
  `TH_START` ($0413) starts one at a function with an argument and a stack of its own; `TH_EXIT` ($0414) ends the
  calling thread; `TH_JOIN` ($0415) waits for one to end and gives its exit code (0: until no other is left);
  `TH_SELF` ($0416) gives the caller's thread ID and the program's thread count. A thread started detached is freed by
  itself. The program still ends as a whole: `OS_EXIT` from any thread, a fault in any thread, Break or a kill ends
  every thread first, then frees the program's memory. Threads are not processes: `PROC_LIST`, `STATUS`, `PROC_KILL`
  and `PROC_FG` don't see them, though their IDs take places in the process table (the last is kept for COM1's
  shell), and a program's ticks include its threads'. A fault's line names its thread: `program 5 (thread 9) ended
  by ...`. The C wrappers are `th_start`, `th_startb`, `th_exit`, `th_join` and `th_self`. A process record is 114
  bytes (it was 94), so OOFS.BIN's header is version 6 (the kernel refuses another). Kernel build 113. Programs that
  start no thread pay a few cycles where the kernel reads the program's state.
- **Threads and the foreground, Break and CPU 1** (oodos#264, step T2): the console belongs to the program, never to
  one of its threads. A thread's `VID_OPEN`, or the console coming back at the end of its `PROC_RUN`, makes its program
  the foreground, so a thread that is joined later never leaves the console naming a freed place. While the program
  has the console, every one of its threads has it too, at once and after each change: a thread's `CON_OUT` doesn't
  park, and its `PROC_FG` and `PROC_HOLD` are the foreground's. Break ends the program whichever of its threads is
  running. A thread spinning with interrupts off on CPU 1 doesn't keep its program from ending: OODOS resets CPU 1 and
  starts it again, as it does for a program (it now watches whatever CPU 1 runs that is to end, not one record named
  when the end began). Kernel build 114.
- **Locks and waits between threads** (oodos#264, step T3): two new calls in group $04 (interface 5). `TH_WAIT`
  ($0417) sleeps while a byte or word in the program's memory is a given value, for at most so many milliseconds if
  asked; OODOS looks at the value again as it takes the sleep, so a wake that comes between a thread's own look and
  its call is never lost. `TH_WAKE` ($0418) wakes the program's threads asleep on an address, all or a number of them,
  the longest asleep first. The address may be anywhere in the program's memory, or a local on one of its threads'
  stacks. On them `os.lib` builds locks in the program's own code, by the card's locked instructions, so a free lock
  costs no call: `th_lock`, `th_trylock`, `th_timedlock` and `th_unlock` (`struct th_lock`, 2 bytes, 0 to start), and
  `th_claim` and `th_count_down` for work shared out in parts; the C wrappers `th_wait` and `th_wake`; and
  `dbg_printf` under a lock of its own, so threads may call it. The Programmer's Guide has threads in chapters 2 to 4.
  Kernel build 115.
- **OODOS is built with oocc 1.15.0** (oodos#264, step T4; tag `oocc-1.15.0`, from 6646b3ca6 after oocc 1.11.0):
  C programs get C11's threads (`<threads.h>`) and a library threads may share, and the C library of oocc 1.12 to
  1.15: `long long`, large `fread` and `fwrite` straight to the file system, stdio's error paths, and output to a full
  file reported. The kernel, TERM.BIN, OOFS.BIN and OOBASIC are byte-identical; os.lib's, D-Flat's, the shell's, the
  commands' and EDIT's own code is unchanged. Each program on the card is larger by oocc's library only: 104 bytes
  (the thread hooks, a program that starts no thread links no lock) for most commands and the shell, up to 4,649 for
  EDIT.APP and BASIC.APP.

## 2.16 (2026-12-27, tag `oodos-2.16`, build 111)

Two CPUs: the kernel ready for the dual-816 CPU card, programs running on both, and new and woken programs sent to the
less loaded one; BENCH, a benchmark of the whole machine; and paths and the environment: PATH alone saying where
programs are found, SET and the Environment file, paths up to 511 characters, and EDIT and Basic finding their own
bundles. Cards of 128 MB, and fixes to EDIT and to sixel pictures after a full-screen program. 2.15 was not released:
its work is here, in 2.16.

- **A sleep no longer holds up the other CPU** (oodos#265): in the last 10 ms of each TM_SLEEP the kernel waited with
  its lock held, so with two CPUs the other CPU's system calls waited until the sleep ended (a program pacing itself
  with 20 ms sleeps held the kernel about half the time). That last tick is now waited out without the lock. What
  TM_SLEEP does for its caller is unchanged: it still ends within about a millisecond of its time. On one CPU it
  behaves as before for its caller, though a tick in that last tick may now switch the sleeper out for another
  program, or end it there if it has been killed or Break pressed (it was ended at its next look). Kernel build 110.
- **BENCH, a benchmark of the whole machine** (oodos#261): the new command `BENCH` runs seven pieces of work (an
  interpreter, memory fills and copies, a sort, text, fixed point, floating point and a game's frame), times each by
  the machine's own clock, checks each one's answer, and scores each against one CPU of the OO-2 revision 5 as 100,
  with a BENCH score for them all. A wrong answer shows `WRONG` and there is no score. With the OO-AP fitted, the
  floating-point and frame work run again on the card. `BENCH -1`, `BENCH -AP` and `BENCH -K=int,fix` run part of it.
  With two CPUs it runs each kernel again in two copies at once, scores the two together and their scaling over one
  core, and says which CPU each copy ran on (both on one is said plainly); with one OO-AP, one copy uses it and the
  other runs in software. The whole run is about 50 seconds on one CPU, 2 minutes on two. OOShell 23; the kernel is
  unchanged.
- **A card's `SYSTEM.OOF` is 16 MB** (it was 2 MB): `tools/mksyscard.py --size` and the card's `SIZE` default to
  `16M`, room for Basic's IDE copied beside the system's with every command on the card (oodos#261).
- **Programs shared between the two CPUs** (oodos#260, the dual-816 CPU card's K2b): a program started, or one that
  wakes, goes to the CPU with fewer programs ready and running, not always to the shell's. Five busy programs now run
  three on one CPU and two on the other (they ran four and one). A CPU with nothing to run still takes work from the
  other, and every card's interrupt is still taken by CPU 0. On one CPU nothing changes. Kernel build 109.
- **Two CPUs running programs** (oodos#252, the dual-816 CPU card's K2): with the card's second CPU fitted (in the
  emulator, its CPU 1 switch on), OODOS starts it at boot and two programs run at the same time, one on each CPU. The
  boot says `2 CPUs`, its logo has two plates, and STATUS (and ^T) has a new line, `CPUs:`, the CPUs running (1 on
  one CPU). With no second CPU OODOS runs on one, as before. A CPU with nothing to run waits, and the other wakes it
  when a program is ready; a program on either CPU can be ended by Break or KILL. Every card's interrupt is still
  taken by CPU 0. A fault in a program on either CPU ends that program only; a fault in the kernel stops both CPUs
  and says it once; leaving to the ROM's monitor or rebooting holds the second CPU in reset first. LETTER.816, a test
  program, says the CPUs it ran on with `c`. `oo2/` refreshed from oo-2 for BIOS 0.16. Kernel build 108.
- **Cards of 128 MB** (oodos#254): the card `make -C oodos2 card` makes is at least 128 MB, 32,768 clusters of
  4 KB, still FAT16 (it was about 16 MB, 4,200 clusters, which a test that adds a volume to the card soon filled). A
  card whose files need more grows past it, up to FAT16's 65,524 clusters; past that `tools/mkcard.py` refuses, and
  says so. The card's sectors are in the boot sector's 32-bit field, and its clusters start on a 4 KB boundary. The
  empty clusters are zeros: the image is written sparse, and its `.img.gz` stays under 1 MB. Write it to an SD card
  of 128 MB or more. The kernel is unchanged.
- **The kernel ready for two CPUs** (oodos#251, the dual-816 CPU card's K1): nothing a user sees changes, and OODOS
  runs on one CPU as before, on the north bridge's revision 5 and on the dual-816 card's revision 6. Each CPU's own
  record (its running process, its switch and Break flags) is in a private page the card's bridge gives each CPU, so
  the kernel reads it at one address on either; the kernel lock and the interrupt-safe locks can be taken across two
  CPUs; each CPU has its own run queue, and an idle CPU takes work from the other's; CPU 1's record, interrupt stack and
  idle context can be made for it; on revision 6 the kernel's time comes from the bridge's own counter. Starting CPU 1
  is the next step (oodos#252). `oo2/` refreshed from oo-2 for revision 6's names. Kernel build 107.
- **Sixel pictures after a full-screen program** (oodos#246; also OODOS 2.14.1): after a program that holds the
  display (Basic running a graphics program, a game) or EDIT, the next picture on the main screen (VIEW, TYPE of a
  `.SIX`) showed as black lines and the text scrolled away. Now it shows. A picture on the screen before the program
  is dropped when the program gives the screen back, as CLS drops it. Kernel build 106.
- **A picture isn't kept across a full-screen program** (oodos#246): a picture on the main screen before a program that
  holds the display (VID_OPEN, then VID_CLOSE) or runs on the terminal's second screen (EDIT, HELP) is gone when the
  program gives the screen back, as after CLS; the text stays. On a card whose cursor and pointer are sprites, the
  pointer is back after a program that held the display (VID_CLOSE left the sprites off).
- **SET, and variables for every shell** (oodos#212): the shell's new built-in `SET` lists its variables (`SET`),
  says one (`SET NAME`), sets one (`SET NAME=VALUE`, the value the rest of the line as typed) or removes one
  (`SET NAME=`). Every program the shell runs gets a copy of them, and nothing a program sets reaches the shell. The
  variables every shell should have go in `SYSTEM:/System/Environment`, a new file on the card, `NAME=VALUE` a line
  with `;` comments as in Startup: every shell OODOS starts reads it before Startup, on the main screen's terminals,
  on COM1, and again each time a shell is started after `EXIT` or Break. A line that is wrong is said with its number,
  and the rest are read. The card's file has comments and `PATH` (below); a card without one starts, and says so. The shell doesn't
  put a variable's value into a line. The shell is OOShell 21; the kernel is unchanged.
- **PATH alone says where programs are found** (oodos#214, step 1): the shell looks for a program typed by name only
  in the folders the variable `PATH` names, in order, separated by `;`. The card's `SYSTEM:/System/Environment` now sets
  `PATH=.;SYSTEM:/System/Commands`, so names are found where they were. An entry may be relative (`.`, `BIN`, `../BIN`,
  `/BIN`, `TOOLS:BIN`), read from the current folder each time; an entry that is empty, missing, not mounted, a file or
  too long (with the name, past a path's 511 characters) is passed over quietly. The shell no longer looks for its own
  commands in `SYSTEM:/System/Commands` first: `PATH`'s order alone decides, so with the card's `PATH` a `DIR.816` in
  the current folder runs for `DIR`, and `SET PATH=SYSTEM:/System/Commands;.` puts the system's first. With `PATH` unset
  or empty only a path runs, and a name not found says `(PATH is empty)`; a card with no Environment file says so once
  as each shell starts. The new built-in `WHICH NAME` says what a name runs (a built-in, a change of volume, or the
  program's full path), and `WHICH` alone lists `PATH`'s entries and why one is passed over. Tab's command names and
  HELP's bundles' books follow `PATH` too. A system command typed by name takes about four more looks than before, with
  `.` first (an estimate: 35-40 ms). The shell is OOShell 22; the kernel is unchanged.
- **Paths up to 511 characters in the commands** (oodos#224): the shell and its commands that are programs take paths
  as long as OODOS does, 511 characters, where they stopped at 255. A folder whose path is longer than a line is
  reached a level at a time with `CD`, and the prompt says its whole path (before, the shell took such a folder for
  none and went back to `SYSTEM:/`); `DIR -S`, `TREE`, `COPY`, `MOVE`, `DELETE`, `ZIP` and `UNZIP` follow folders
  down to 511, and UNZIP reads every name ZIP writes, accented letters and all. A path a command would make
  longer is refused by name (`a name the rules refuse`), never cut short to name another file, and DELETE's count says
  a folder it can't count for that. `CD` won't go into a folder whose path would pass 511, and a current folder that
  has grown past it (a folder above renamed) is said in the prompt, not left for `SYSTEM:/`. `DEBUG FILE`'s whole path is 255 at most, the debug channel's own limit,
  and is refused past it. A line of `SYSTEM:/System/Environment` may be as long as a variable, 543 characters (a name
  of 31, `=` and a value of 511), its comment and spaces counted, so a long `PATH` can be set there; a line typed, and
  Startup's, stay at 255. The commands' data grows by 256 to 2,304 bytes each (UNZIP's by 2,561), the shell's by
  1,399 and its code by 236; the kernel is unchanged.
- **The kernel keeps a folder's whole path within 511 characters** (oodos#228): `FS_MKDIR` and `FS_CHDIR` refuse, with
  `E_BADNAME`, a folder whose whole path (`NAME:/a/b`) would be longer than 511 characters, OODOS's limit for a path,
  as a relative name from a deep current folder could make it; so does `FS_RENAME` for a folder whose own new path
  would be. Before, such a folder could be made and gone into, and then no path could name it. A folder renamed or
  moved isn't checked for the folders inside it, which may then pass 511 (as a volume mounted under a longer name
  can): `CD` refuses them, as before, now in the kernel too. At the prompt, `MKDIR` and `CD` say the folder's path would be longer
  than 511 characters. A change to what 2.0 froze, by the owner's decision
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md#deprecations)).
- **EDIT's Save As cancelled is quiet** (oodos#240): Esc or Cancel in Save As goes back to the document as it was, its
  name unchanged and nothing written, with no box; so does Save of an untitled document whose Save As is cancelled.
  Before, EDIT said `No name given - not saved.`, and that box took the next key.
- **A folder that isn't there is said** (oodos#238): a name whose folder can't be found, or is a file, was taken as a
  name in the current folder, so EDIT's Save As wrote `Nosuch/B.TXT` as `B.TXT` where it was, with no message. Now
  D-Flat's file dialogs say `That folder can't be found:` and the folder as typed, and stay open with the name in
  their field; `EDIT Nosuch/A.TXT` says it as EDIT starts and opens no window for it; and `BASIC Nosuch/A.BAS` says it
  in place of `That file can't be opened`. Nothing is written. A folder there whose path would pass 511 characters is
  said as such (`The path would be longer than 511 characters`). EDIT's data grows by 58 bytes (8,891 left in its
  bank), Basic's by 58 (1,553 left).
- **EDIT and Basic in deep folders** (oodos#229): D-Flat's paths are as long as OODOS's, 511 characters (its `MAXPATH`
  was 128), so EDIT and Basic work in any folder OODOS allows: their file dialogs go into it and list it, a file is
  opened and saved there by its name, and Basic runs a program in its folder. A file whose whole path would be longer
  than 511 characters is refused, `The path would be longer than 511 characters`, never cut short to name another, and
  a name typed in the dialog is no longer cut to 31 characters; one chosen from its list may be as long as a name can
  be (it stopped at 64). Before, in a folder deeper than 127 characters they lost the current folder. EDIT's data
  grows by 3,634 bytes (8,949 left in its bank); Basic keeps its path buffers on the heap while it uses them, and its
  data grows by 1,515 bytes (1,611 left). OODOS is built with oobasic at its current main (the pin, raised).
- **EDIT finds its own bundle wherever it is run from** (oodos#213): EDIT keeps its settings (`Edit.cfg`,
  `OPTIONS.TXT`) and its help in its bundle, and finds the bundle by its own path now, as OODOS 2.14's `PROC_PATH`
  gives it. Before, it guessed: the current folder's `EDIT.APP`, else the system's. So the system's EDIT run by its
  path from a folder holding another copy used that copy's settings, and a copy run by its path from elsewhere used
  the system's. A bundle may now sit at any depth: D-Flat's paths beside a program's file take a full path, not 64
  characters. EDIT's command line is split into words as other oocc programs' are (double quotes
  keep a word's spaces). OODOS is built with oocc at its current main (6646b3ca6, after oocc 1.11.0), which brings
  `argv[0]`, `getenv` and `setenv` to C programs; the programs on the card are a few bytes smaller (oocc 1.11's dead
  loads dropped). The kernel's build is 103.
- **Basic finds its own bundle too** (oobasic#35, step 5 of oodos#40): Basic keeps its options, its help and
  `RUN.BAS` in the `BASIC.APP` it was run from, and finds it by its own path now, as EDIT does, instead of guessing the
  current folder's, else the system's. OODOS is built with oobasic at its current main (792d3d91).

## 2.14 (2026-12-22, tag `oodos-2.14`, build 101)

A program's own path and an environment of its own; pictures on the terminals as sixel images, VIEW to show them and a
plate for each CPU at the boot; rectangles to and from the screen by DMA and surfaces in one bank, for DOOM and OOGS;
EDIT, HELP and Basic's editor on COM1's terminal, and Break there; a debug channel for programs; the OO-AP for
programs; and cards that repeat byte for byte.

- **A program can ask for its own path, and has an environment** (oodos#40, the kernel's part): `PROC_PATH` gives the
  file a program was loaded from as a full path, `SYSTEM:/System/Commands/DIR.816`, however it was run (a bare name the
  shell found, a relative path, a bundle, whose path is its `COMMAND.816`); it can ask for another process's too. Each
  program also has an environment, variables with a name and a value, which it gets as a copy of its caller's when it
  starts: `PROC_ENVGET` reads one, `PROC_ENVSET` sets or removes one of its own, and `PROC_ENVLIST` reads them all. A
  child's changes never reach its parent. Names are letters, digits and `_`, at most 31, compared without case; a
  value is at most 511 characters, and the whole at most 4,096 bytes (`ENV_MAX`). A program whose caller has none
  takes no memory for them. Nothing changes for an existing program. This is the kernel's part: the shell's `SET`
  (oodos#212) and oocc's `argv[0]` and `getenv` (oocc#158) come next. For programs, the processes group's interface 4
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)), with `struct proc_path`, `struct proc_env` and the C wrappers
  `proc_path`, `proc_envget`, `proc_envset` and `proc_envlist`. The kernel's build is 100.
- **VIEW shows a picture** (oodos#179): `VIEW path` draws a picture at the cursor on the terminal, as a sixel image. A
  sixel file (`.SIX`) goes to the terminal as it is; a BMP (uncompressed, at 1, 4, 8, 24 or 32 bits a pixel, its rows
  stored either way up) is converted on the OO-2 by oocc's sixel encoder, a picture of 24 or 32 bits given up to 256
  of its own colours. A BMP larger than the screen is scaled down to fit it, its shape kept. `VIEW PIC.BMP > PIC.SIX`
  writes the sixel image to a file instead, at the BMP's own size. VIEW knows a file's kind by its first bytes; PNG,
  JPEG and the rest are converted on another computer. On COM1, a terminal that doesn't draw sixel images is told so.
  OODOS is built with oocc at its current main (97c77d72e), which brings the encoder. The shell is OOShell 20 and the kernel's build is 99.
- **Sixel colours given in HLS show as colours** (oodos#181): a picture whose colour registers are given as hue,
  lightness and saturation (`#n;1;H;L;S`, as older DEC-era files write them) now shows in its colours, not in greys
  of their lightness. The hue follows the sixel standard's (0 blue, 120 red, 240 green). Pictures from `img2sixel` and
  ImageMagick, which give their colours in RGB, look as before. The kernel's build is 98.
- **Rectangles between a program's memory and the screen, by DMA** (oodos#198): `VID_WRITE` writes a rectangle of
  one of a program's surfaces from its own memory and `VID_READ` reads one into it, the bytes moved by DMA through the
  video card's data port (its RECT_WRITE and RECT_READ), not by the CPU. A 320×200 frame at a byte a pixel, drawn in a
  program's own buffer, goes to the card in one call in about 4 ms (on the emulator 3.7 ms, against about half a
  second for a C loop of stores through the aperture): DOOM's way of drawing, and OOGS's bulk path. The program waits
  until every byte has moved. A rectangle past the surface's edge, an empty one, or memory that isn't the program's
  own is refused before any byte moves. For programs, the video group's interface 6
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)), with `struct vid_rect` and the C wrappers `vid_write` and
  `vid_read`. The kernel's build is 97.
- **COM1's terminal is told which program has it** (oodos#189): when EDIT, HELP or Basic's editor takes COM1's
  terminal, OODOS sends the terminal the program's name as its title (an xterm title, `ESC ] 2 ; EDIT BEL`), and the
  shell's (`SHELL`) when the program ends. The Mac app's and the web page's COM1 Terminal show it in the status bar;
  another terminal in its window's title, or not at all. The name is the one the debug lines' markers give. The
  kernel's build is 96.
- **A plate for each CPU at the boot** (oodos#186): as the boot ends, the shell draws a row of OO-2 plates at the top
  left of the main screen, one for each CPU OODOS started (one today), and moves the boot's messages down below them.
  The boot's first line ends with the count, `, 1 CPU`. The plates are a picture: they scroll with the text, and `CLS`
  clears them. `LOGO OFF` in the Startup file gives the boot's messages alone, with no plates (`LOGO ON` puts them
  back). COM1's shell draws the same plates on the terminal there only if it says it draws sixel. The plate is
  `/System/LOGO.SIX` on the card: the livery's 48-pixel OO-2 plate, all rights reserved (TRADEMARKS.md). For
  programs, `OS_STATUS`'s block grows by `STB_CPUS`, the CPUs started: the system group's interface 7
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)). The shell is OOShell 19 and the kernel's build is 94.
- **Sixel pictures draw faster** (oodos#195): the decoder draws a whole repeat at once, each colour's bits in one run
  across its columns, and a repeat of empty sixels only moves on. `TYPE PICTURE.SIX` takes about a quarter less time,
  and a picture as wide as the screen about two fifths less. What is drawn is the same, pixel for pixel. The kernel's
  build is 93.
- **Surfaces in one bank, and DOOM's screen** (oodos#192): `VID_ALLOC`'s new flag `VSF_BANK` asks for a surface that
  is mapped at the start of a 64 KB bank of the video aperture, so one of 64 KB or less (DOOM's 320×200 frame) lies in
  one bank and a C program reaches it by plain pointer sums. With no bank's start free, `VID_MAP` gives `E_APERTURE`
  and never places it elsewhere; on a video card without the feature (firmware 1.0) `VID_ALLOC` gives `E_UNSUPP`. A
  bitmap 256 layer with `VCF_WIDE` shows 320 pixels across, doubled to the whole 640, where the card has it
  (`VIN_FEATURES`' `VFE_WIDE256`). The pitch is now promised: a row is exactly the width times the format's bits,
  rounded up to 16 bits, never padded. Both need the video card's firmware 1.1 (kit `oo2/0.15`), which the boot now
  knows, so it no longer says that card's features need a later OODOS. For programs, the video group's interface 5
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)). The OO-2's register map is refreshed from oo-2 `0a2973f`. The
  kernel's build is 92.
- **A sample picture on the card**: `PICTURE.SIX` in the card's top folder, the OO-2's plate as a 128×128 sixel image,
  so `TYPE PICTURE.SIX` shows a picture on a fresh card. The kernel's build is 91.
- **Debug lines name their program, and COM1 hears the setting** (oodos#182): each debug line's hidden marker on COM1
  and COM2 carries the program's name beside its process ID, `ESC _ d ; L ; pid ; name ESC \` (the name without its
  extension, 8 characters at most), and COM1 gets a hidden setting marker, `ESC _ s ; dest ; L ESC \`, as OODOS
  starts and each time `DEBUG` sets where the lines go or the level, so the emulator's Debug window can show each
  line's program and the setting in its footer. Nothing changes on a plain terminal. A fix to 2.14's debug channel
  with it: a debug line could land inside one of COM1's own lines, as a line went into COM1's ring a byte at a time;
  a line now goes in whole. Part of the debug group's interface 1 ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)).
  The kernel's build is 89.
- **No Caps Lock anywhere** (oodos#183): on the USB card's firmware 1.2 (kit `oo2/0.14`) the card keeps no Caps Lock,
  and neither does OODOS: letters come as typed, capitals with Shift, and Caps Lock is the keyboard's own key. The
  guides no longer say Caps Lock starts on, and `CARDS` shows the card's firmware 1.2 with no features. For programs
  nothing changes: on firmware 1.2 `IN_CONFIG`'s `ICW_CAPS` answers `E_NODEV` and `ICB_CAPS` reads back `ICC_NONE`,
  as on any card whose firmware has no Caps Lock. The tests boot kit `oo2/0.14`; those about firmware 1.1's Caps Lock
  boot it with that firmware.
- **Pictures on the terminals** (oodos#96): the main screen's terminals draw sixel images, as tools such as
  `img2sixel` make them (`TYPE PICTURE.SIX` shows one): at the cursor, scrolled with the text, cleared where text is
  written over them and by `CLS`, and kept on a terminal while another is shown. The card memory for them is taken at
  the first picture and given back when the screen is cleared. On COM1 a picture goes on to the terminal there only
  if its `ESC [ c` answer says it draws them; COM1 asks it once before the first if nothing has. For programs, the
  console group's interface 11 ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `ESC [ c`'s answer is
  `ESC [ ? 62 ; 4 ; 22 c` where the screen draws them, and `CON_SIZE`'s `CSF_SIXEL` is set on the main screen too;
  the Programmer's Guide has a new "Sixel images" passage. The kernel's build is 87.
- **A picture at the foot of the screen** (oodos#188): `TYPE PICTURE.SIX` with the prompt on the screen's last row
  scrolls the screen until the whole picture shows, the prompt below it. Before, the screen's terminal stopped there
  with no prompt, and on some builds any picture could halt the kernel with "OODOS: BRK at ...": the code that fits
  each band of the picture on the screen was assembled for the wrong register width.
- **Break on COM1** (oodos#174): a terminal on COM1 stops the program running there by sending a break (its "Send
  Break"; Command and period in the emulator's COM1 window, as for the main screen's Break), as Break stops the main screen's: "NAME:
  ended by Break", the keys typed ahead thrown away, and the prompt again; at the prompt, a new prompt. A stuck
  program on COM1 no longer needs KILL from another terminal. Break on COM1 never leaves for the ROM's monitor, and
  ^C there stays a key. A KILL of COM1's shell no longer has the kernel say "OODOS: Break" on both terminals.
- **A debug channel for programs** (oodos#169): a program sends lines for its developer, at a level (error, warning,
  info, debug, trace), and they arrive at once on COM1, marked and coloured by level, from any terminal, in the
  background, or while the program holds the display. The shell's new `DEBUG` (OOShell 18) sends them to COM1, COM2
  or a file, or nowhere, and sets the level: info and above at the start, `DEBUG TRACE` for every line, and a `DEBUG`
  line in `/System/Startup` for every start. Lines never slow a program: those that don't fit are dropped and
  counted, and a line says how many. A file that fills or fails says so, and the lines go on to COM1. For programs:
  group `$06`, `DBG_WRITE`, `DBG_LEVEL` and `DBG_CONFIG`, interface 1, and in `os.h` `dbg_write`, `dbg_level`,
  `dbg_printf` and `dbg_config` ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)); the Programmer's Guide has a new
  "Debugging a program" section. D-Flat's `dfp_say` now writes its lines to the debug channel, so they reach COM1 as
  info lines. A terminal that shows COM1 raw shows the marker before each line until the emulator's Debug pane reads
  it. The video chapter's two passages on where a display holder's output goes are corrected: it goes to its own
  terminal's screen, as it has since 2.13.
- **Cards that repeat** (oodos#104): every file on a card `make -C oodos2 card` makes (and the tests' cards) is dated
  one fixed time, `SOURCE_DATE_EPOCH` when it is set, else 2026-12-04 12:00:00 UTC, never the time it was written, so
  two builds from the same commit give the same card byte for byte and a release card's sha256 can be checked by
  building it again. oofs's pin moves to its main (`1941d66`, oofs#8), whose tools follow `SOURCE_DATE_EPOCH`.
- **OOFS.BIN's access dates** (oofs#8, with the pin): a file's access date is written as the later of the clock and
  its modification date, so on a machine whose clock is behind a file's date, reading it no longer writes the volume
  each time.
- **Full-screen programs on COM1** (oodos#159): EDIT, HELP's full screen and Basic's editor run on a terminal at
  COM1's other end, 80 x 24 or larger, drawn by that terminal: they ask its size as they start and on Ctrl+L, take its
  keys (Alt, the function keys) and its mouse, and leave its screen as it was however they end. Only the cells that
  changed are sent: at 80 x 24, about 3,000 bytes for a whole screen and under 100 for a key typed. A terminal that
  reads UTF-8 gets the frames' characters; another gets plain ASCII. `MODE` alone on COM1 says the terminal's size.
  For programs, the console group's interface 10 ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `CON_CELLS` works
  on COM1, and `CON_SIZE`'s block grows by `CSB_FLAGS`, whose `CSF_ASK` asks the terminal there (`con_ask` in C).
  D-Flat's programs must be rebuilt with this port to run there.
- **The OO-AP, the math card, for programs** (oodos#13; in 2.14): group `$15`, `AP_INFO`,
  `AP_OPEN` and `AP_CLOSE` (`ap_info`, `ap_open` and `ap_close` in C). One program holds the card at a time and drives
  its scalar registers itself, with no system call per operation; the open checks the card first and refuses one that
  fails, and the close, or the holder's end however it ends, clears every register so nothing passes to the next
  program. The boot knows the card and says nothing about it. `VER` lists `$15 OO-AP 1` (OOShell 17). The card's
  headers come from ooap at a pin (`oodos2/ooap.pin`, ooap-0.5), checked by `tools/check.sh`. The tests' kit moves to
  `oo2/0.13` and the test API to 0.14.0, which has the card's switch.

## 2.13 (2026-12-19, tag `oodos-2.13`, build 80)

Four terminals on the main screen with Ctrl+Alt+F1 to F4, and COM1 a terminal of its own; the video card's text cursor
and mouse pointer; the card starting in 800 x 600 with the VGA font; EDIT quicker and keeping every key; help read when
it is wanted; and 256 sound objects.

- **Four terminals on the main screen** (oodos#158, the plan's T4b): Ctrl+Alt+F1 to Ctrl+Alt+F4 on the USB keyboard
  show terminal 1 to 4, each with its own screen, scrollback, shell, programs and keys. Terminals 2 to 4 start with a
  new shell when first shown (Startup runs on terminal 1 alone); a program on a terminal not shown goes on running
  and its output waits on its own screen. `EXIT`, or ^D on an empty line (OOShell 16), closes terminal 2, 3 or 4 and
  the screen goes back to terminal 1; on terminal 1 and COM1 the shell starts again. `FONT` and `MODE` act on every
  main-screen terminal together. While a program holds the display the keys don't switch; Alt+F4 is still EDIT's and
  Basic's. For programs: the console group's interface 9 is extended, not raised
  ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `IN_OPEN` and `IN_CONFIG` on a terminal not shown wait until it
  is shown, and `VID_OPEN` on one shows it until the display is given back.
- **COM1 is a terminal of its own** (oodos#95, the plan's T4): the main screen with the USB keyboard is one terminal
  and COM1 another, each with its own shell, prompt, current folder, programs, jobs and keys, so two people can use
  the OO-2 at once. What a program prints goes to its own terminal; what OODOS itself says goes to both. COM1 no
  longer shows the screen's text, so the full-screen programs' drawing no longer jumbles it (oodos#132), and a key
  typed on one no longer reaches a program on the other; a program's `ESC _` strings still reach COM1. EDIT, HELP's full
  screen and Basic's editor need the main screen: on COM1 they say so and don't start (HELP writes its page as text).
  A program that takes the display has the keys too until it gives it back, and what is printed meanwhile is kept on
  the screen for when it does. The shell's prompt starts on a line of its own after a program whose last line had no
  line's end. For programs (the console group's interface 9, [docs/oodos2-freeze.md](docs/oodos2-freeze.md)): the
  console calls act on the caller's terminal; on COM1's, `VID_OPEN`, `IN_OPEN`, `CON_CELLS`, `CON_FONT`,
  `CON_SCREEN`, `CON_POINTER` and `CON_PTRSHAPE` give `E_UNSUPP` and `CON_SIZE` says 80 x 24; the screen answers
  `ESC [ 5 n`, `ESC [ 6 n`, `ESC [ c` and `ESC [ 18 t` among the keys.
- **The card starts in 800 x 600 with the VGA font** (oodos#151): the release card's `/System/Startup` sets the
  console with `MODE 1` and `FONT VGA`; delete or change those lines to keep 640 x 480 and OO Term. A card made with
  `make -C oodos2 card STARTUP=file` takes that file instead, as before.
- **256 sound objects at once** (oodos#150): a program holding the sound card may have 256 loads and streams at once,
  handles `$0100`-`$01FF`, where it had 32 (`E_FULL` past them, with the card's store nearly empty). The limit was
  OODOS's table, not the card's 8 MB store. For programs: `SND_OBJECTS` is 256, and the sound group's interface is 3.
- **The video card draws the text cursor** (oodos#125): on a card with its own cursor (oo-2's `VIDEO_F_CURSOR`, the
  OO-2's from its firmware 1.0), the terminal gives the card the cursor's cell, shape and blink, and the card draws it
  in the colours of the text under it swapped. The shell's cursor blinks now; EDIT's and Basic's editor's are a block
  in insert and an underline in overtype, as before, and the character under the block stays readable. A change of
  font or screen mode keeps it, at the new cell's size. `ESC [` *n* ` q` blinks for 0 and the odd numbers and is
  steady for the even ones; the bar (5, 6), which the card has no shape for, and every shape on a card without the
  feature, is the sprite as in 2.12.
- **The video card draws the mouse's pointer** (oodos#140): on a card with its own pointer (`VIDEO_F_POINTER`), the
  terminal's pointer (`CON_POINTER`) is the card's, in front of everything on the screen: the card's own arrow, black
  and white whatever the palette, and the hourglass, whose middle now reaches the screen's edges. On a card without
  it, the sprite as before.
- **The console group's interface 8** (oodos#140, [docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `CON_PTRSHAPE`
  ($010E), a program's own arrow for the card's pointer (1-64 pixels each way, I4, I8 or RGB444, with its hotspot), or
  the card's arrow back; the hourglass stays the terminal's, and the program's end gives the card's arrow back. Its C
  wrapper is `con_ptrshape`.
- **The video card's new feature bits are known** (oodos#125, oodos#140): the boot no longer says the card's firmware
  1.0 "features byte 2 $30 need a later OODOS". oo2/ refreshed from oo-2 for the cursor's and the pointer's registers.

- **EDIT keeps every key typed fast into a long file** (oodos#147): keys typed quickly at the top of a long file (a
  line at some 60 characters a second, in 600 lines of 40 KB) lost a few at the end, as OODOS's queue of input events
  (64) filled while EDIT worked on each key. D-Flat's port now empties that queue into its own, of 128 events, at every
  look for input, so OODOS's holds only what comes during one key's work.

- **EDIT and Basic's editor quicker** (oodos#146, oodos#144, oodos#142, oodos#143): a key typed near the top of a long file moves every later line's
  place in the text by a loop in D-Flat's port, some three times quicker than its C; a line's characters become cells
  in two thirds of the time (oodos#144); and a line of text is painted straight from the text, not from a copy of it
  made for each line (oodos#142), so a page of a long file is drawn in some two thirds of the time; a window's frame
  is drawn with what may hide it found once, not for each of its characters (oodos#143).
- **EDIT and Basic's editor start sooner: their help is read when it is first wanted** (oodos#148): D-Flat read a
  program's help file as it started, about half of Basic's editor's start. `LoadHelpFile` now keeps the file's name,
  and the file is read the first time help is shown (F1, the Help menu, a dialog's Help button), so that first help
  takes a little longer instead. If the file can't be read then, the help says so: "No help: EDIT.HLP can't be read."

## 2.12 (2026-12-18, tag `oodos-2.12`, build 72)

Screen modes and `MODE`, with 800 x 600; the screen's size following its font; EDIT, HELP and Basic's editor on the
terminal at its size; and more escape codes.

- **`MODE`, the console in another screen mode** (oodos#121): `MODE` lists the video card's screen modes, the
  console's marked; `MODE 1` or `MODE 800x600` puts the console in that mode at once, its size following the mode and
  the font: 800 x 600 in the built-in 8x16 gives 100 by 37. `MODE 0` brings back 640 x 480 and 80 by 30, a long line
  cut off at the edge. A line in `/System/Startup` sets it at every start. The shell is **OOShell 15**. For programs:
  `CON_SCREEN` ($010C), part of the console group's interface 6, and its C wrapper `con_screen`.
- **Screen modes for programs** (oodos#92): a program that takes the display can choose the video card's screen mode.
  It reads the card's own list of modes, opens the display in any of them, and changes between them while it holds
  the display. The OO-2's card lists 640 x 480, the default, and 800 x 600. When the program gives the display back,
  or ends, the console comes back in its own mode as it was. A program that doesn't ask for a mode gets 640 x 480 as
  before. The console stays at 640 x 480; its size comes from the card's list rather than from a fixed figure.
- **The video group's interface 4** (oodos#92, [docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `VID_OPEN`'s A, 0
  until now, is the screen mode (an index into the card's list, or `VSM_CURRENT`); `VID_MODE` ($100E) an entry of the
  list; `VID_SCREEN` ($100F) a change of mode while the display is held; the C wrappers `vid_openm`, `vid_mode` and
  `vid_screen`. oo2/ refreshed from oo-2 for the card's screen-mode registers.
- **The screen's size follows its font** (oodos#93): `FONT` takes a font of any size on the card, and a smaller font
  gives the screen more columns and rows: Gohufont 6x11 gives 106 by 43, Fixed 8x13 80 by 36, the built-in 8x16 80 by
  30 as before. The lines on the screen stay; a line longer than a narrower screen is cut off at its edge (the owner's
  choice, 2026-12-17). The shell's line editing and Tab's lists use the whole width. The lines kept to look back at keep
  their own widths. A change of size no longer loses the top row or leaves a blank or old row at the prompt (oodos#123).
- **The console group's interface 6** (oodos#93, [docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `CON_SIZE` ($0109)
  the terminal's size, cell and font; `CON_FONT` ($010A) the terminal's font of any cell, 4x4 to 8x16; `CON_CELLS`
  ($010B) a rectangle of cells written to the screen; `CON_MODE`'s `CNM_SIZE`, a size report (`ESC [ 8 ; rows ; cols
  t`) in the program's input when the size changes. `FNT_CONSOLE` still sets and gives only a font 8 wide, the built-in
  if the console's is narrower. A program that takes the display still gets an 80 x 30 text layer.
- **EDIT and HELP on the terminal** (oodos#94): they no longer take the display; they draw on the terminal's second
  screen, at the terminal's size (80 x 30 at least: 106 x 43 with Gohufont 6x11), and the lines at the prompt are
  there again as they were when they end. EDIT's Options, Display lists every installed font of every size, and the
  screen follows the one chosen; the windows are laid out again when the size changes, a maximized one filling the new
  screen. HELP fills a page's paragraphs to a wider screen's width, its tables and examples as they are. The text
  cursor blinks as before, a block in insert and an underline in overtype, now drawn by the terminal; so is the
  mouse's pointer. `DIR -W`'s columns, `DIR -P`'s and HELP's screenful, and the page that
  Shift+Page Up and Shift+Page Down step, are the screen's size.
- **A window moved or sized by the keyboard keeps up again** (oodos#126): every arrow counts, however fast it is typed,
  and a step of a large window takes about 25 ms, down from 68.
- **EDIT and Basic on a screen wider than 127 columns** (oodos#136): with `FONT Fixed 4x6` (160 by 80) EDIT ended by a
  fault opening any file, and Basic's IDE drew without its title or edit window. D-Flat's window edges now go to
  column 253, so a very wide window moved right stops before its right edge passes it: one 158 columns wide stops with
  its left edge at column 96.
- **Basic's editor on the terminal** (oodos#94, oobasic#18; `OOBASIC_PIN` dfef519): Basic's IDE draws on the
  terminal's second screen at its size, as EDIT does, and lays itself out again when a font changes the size.
  OOBASIC's own screen stays 40 or 80 columns.
- **The console group's interface 7** (oodos#94, [docs/oodos2-freeze.md](docs/oodos2-freeze.md)): `CON_POINTER`
  ($010D), the mouse's pointer drawn by the terminal; and more escape codes: the scrolling region (`ESC [ t ; b r`),
  `ESC D` and `ESC M`, `ESC [ n L` and `M`, `ESC [ n @`, `P` and `X`, the second screen (`ESC [ ? 1049 h` and `l`), and the cursor's shape (`ESC [ n SP q`).

## 2.11 (2026-12-17, tag `oodos-2.11`, build 69)

The screen acts as a terminal: printed tabs, escape codes and the last column; the screen's terminal in `TERM.BIN`;
and the shell's line edited across the rows.

- **Printed tabs line up on the screen** (oodos#89): a tab a program writes moves the cursor to the next multiple of 8,
  stopping at the last column, so `TYPE` of a tabbed file lines up; to 2.10 it showed nothing. COM1 is unchanged.
- **Escape codes on the screen** (oodos#91): the cursor's moves, erasing, the 16 colours, keeping and restoring the
  cursor, showing and hiding it, and the reset, in VT220's and xterm's forms; other sequences show nothing. The list is
  in the [Programmer's Guide](docs/oodos2-programmers-guide/03-function-reference.md#escape-codes).
- **The last column** (oodos#91): a character in the 80th column leaves the cursor there, so a line of exactly 80
  characters, then CR and LF, takes one row, not two.
- **Three changes to 2.0's freeze, the owner's** (2026-12-16, [docs/oodos2-freeze.md](docs/oodos2-freeze.md#deprecations)):
  the printed tab, escape codes and the last column, above. COM1 gets every byte as before.
- **`TERM.BIN`, the screen's terminal** (oodos#90): the console's drawing, scrolling and scrollback move to a fourth
  file on the card, loaded at boot into bank `$03`; `OOFS.BIN` moves up to `04:0000`. Nothing on the screen changes.
- **The shell's line over the row's end** (oodos#108): a line at the prompt longer than the row is edited right
  across it, Backspace, the cursor keys, the history, Esc and Tab included.

## 2.10 (2026-12-16, tag `oodos-2.10`, build 66)

Looking back at the console's last 1,000 lines, `CARDS`, Shift going on with the mark, keys typed as a dialog opens
kept, EDIT's soft-wrap mark shown, FONT's names and Licence column, and Basic's quiet exit.

- **Looking back** (oodos#28, oodos#74): the console keeps the last 1,000 lines that scrolled off, on the video card;
  Shift with Page Up, Page Down, Up or Down, or the mouse's wheel, looks back at them, a bar at the top saying how far,
  and Esc or any other key comes back. At the console only. `CLS` keeps the lines; `CLEAR` and ^L drop them. For
  programs: `CON_FORGET` (`$0108`), the console group's interface 5.
- **A change to 2.8's freeze, the owner's** (2026-12-15, [docs/oodos2-freeze.md](docs/oodos2-freeze.md#deprecations)):
  a console program with `CNM_KEYS` no longer gets Shift with Page Up, Page Down, Up or Down; the console keeps them.
- **`CARDS`** (oodos#32): the cards fitted, with each board's revision, firmware version and known features; `-v`
  adds IDs, builds and feature bits. The shell is **OOShell 14**. For programs: `OS_CARDS` (`$0008`), the system
  group's interface 6.
- **Shift with a cursor key goes on with the mark** (oodos#84) in EDIT, Basic and any D-Flat text box, from either
  end, Shift let go between presses or not; so after Find, it changes the found text's mark.
- **Keys typed as a dialog opens are kept** (oodos#47), in order, and a key typed while EDIT loads a file goes to what
  follows; both were lost.
- **Ctrl and Alt with Up and Down do nothing at the prompt** (oodos#27); Up, Down, ^P and ^N step through the history
  as before.
- **Soft wrap's marks show** (oodos#70): EDIT's `»` sits in the window's last column, inside the scroll bar, which
  hid it in 2.9; a row holds one character fewer.
- **A program waiting for a card is no longer passed over** (oodos#75): the kernel's waits are served in the order
  they came; what every call returns is unchanged.
- **FONT's family names** (oodos#64, oodos#66, oodos#71) are 1-31 characters everywhere, a longer one refused on two
  lines within 80 columns; the list's Licence column is never blank (the ABOUT.TXT line, `see` a licence file, or
  `none given`).
- **Basic ends quietly** (oobasic#15): no `basic: done` on leaving the IDE.

## 2.9 (2026-12-15, tag `oodos-2.9`, build 61)

The font manager, with FONT, FONTS and 19 fonts on the card; fonts in EDIT and Basic; EDIT's soft wrap; HELP on the
whole screen; VER, INFO and STATUS tidied, and the shell named OOShell.

- **The font manager** (oodos#4, #5, #6): the kernel keeps installed fonts on the video card, so a font used once
  costs nothing the next time, and gives their room up to a program that needs it. `FONT` lists, chooses (`FONT
  Gohufont 8x14`), preloads, installs (`-I`) and removes (`-R`) fonts; `FONTS` shows them all. The card holds 19 fonts
  in 7 families (OO Term, VGA, Spleen, Gohufont, Fixed, Cozette, Unifont), each with its licence. For programs: group
  `$05` (interface 1, the Programmer's Guide's chapter 10), error `E_BADFONT` (26), and the video group's interface 3,
  where a text layer and `VOP_TEXT` take an open font.
- **Fonts in EDIT and Basic:** Options, Display's **Font** list, saved in the bundle's `OPTIONS.TXT`. Every D-Flat
  program draws in the font manager's font: some 165 ms off its first screen, and 4 KB of card memory less.
- **Wrap in EDIT:** Options, Wrap: Off, Soft or Hard. Soft folds long lines on the screen only (the file keeps them
  whole), a `»` meant to mark each row that goes on (drawn in the scroll bar's column, which hid it: shown from 2.10,
  above), and Compare keeps soft-wrapped windows level; Hard is Word wrap renamed. Off is the default; a saved
  Word wrap reads as Hard.
- **HELP on the whole screen** (oodos#8): the index of every book, links, Back, Prev and Next, definitions, a find line
  and the mouse; its contents laid out as the index (oodos#45). `-T`, a file, a job or no video card keep the text.
  EDIT's and Basic's help boxes show a page a tenth to a sixth sooner and follow a link some five times sooner, and
  EDIT's Help menu gains **All help...** (oodos#9). EDIT's help for Copy says the text stays (oodos#36).
- **Tidier output** from `VER`, `INFO` and `STATUS`: a label and its value a line, within 80 columns; `VER` names the
  interface groups in two columns, and `STATUS -v` adds detail. The shell is **OOShell 12**. `VER`'s new layout is the
  owner's change to a frozen report (2026-12-12), recorded in [docs/oodos2-freeze.md](docs/oodos2-freeze.md).
- **EDIT answers a key as quickly whenever it comes:** the status bar's clock takes about 4 ms a second, not 12, so
  a key's cursor shows in some 14-17 ms, where it was up to 25.
- `tools/oo2font.py`, the font tool, reads BDF, PCF, OTB, PSF and raw fonts and writes PSF2 and a PNG preview.

## 2.8 (2026-12-13, tag `oodos-2.8`, build 56)

The shell's line editing and history; most commands as programs on the card, with patterns; TREE, MOVE, ZIP and
UNZIP; HELP as text, from the User's Guide; EDIT's Tile, Cascade and Compare; Basic 2.0; the OO Term console font.

## 2.7 (2026-12-11, tag `oodos-2.7`, build 49)

Basic 1.0 on the card; Undo and Redo in EDIT and Basic; Search's wrap-around; IN_WAIT and an idle CPU; MOUNT's and
OOBASIC's `/` switches removed.

## 2.6.1 (2026-12-10, tag `oodos-2.6.1`, build 47)

EDIT and D-Flat about four times faster a key; held keys that stop when let go.

## 2.6 (2026-12-10, tag `oodos-2.6`, build 46)

`-` switches for MOUNT and OOBASIC; faster file writes; room for 12 programs; D-Flat's fixes.

## 2.5.1 (2026-12-10, tag `oodos-2.5.1`, build 45)

Edit 1.0, with the mouse, the cursor and a busy pointer.

## 2.5 (2026-12-10, tag `oodos-2.5`, build 44)

EDIT, the text editor, on D-Flat.

## 2.4 (2026-12-09, tag `oodos-2.4`, build 43)

Jobs that wait for FG; OOBASIC's own (native) files.

## 2.3.1 (2026-12-08, tag `oodos-2.3.1`, build 41)

2.3 with programs that load faster.

## 2.3 (2026-12-08, tag `oodos-2.3`, build 39)

Programs side by side, redirection, and OOBASIC.

## 2.2 (2026-12-06, tag `oodos-2.2`, build 21)

Tab completion in the shell.

## 2.1 (2026-12-05, tag `oodos-2.1`, build 19)

Caps Lock by the USB card's firmware (1.1), and every card taken at its revision or later.

## 2.0 (2026-12-05, tag `oodos-2.0`, build 16)

The first OODOS for the OO-2, with its interfaces frozen ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)).

## 1.0.1 (2026-12-07, tag `oodos-1.0.1`)

OODOS 1.0 with GW-BASIC's two overflow fixes, and nothing else: only `GWBASIC.COM` and `GWBASIC.OVL` change.

## 1.0 (2026-12-01, tags `oodos-1.0` and `v1.0`)

OODOS for the OO-1, its interfaces frozen: OODOS 1.0, BIOS interface 1.0, OOLIB interface 24, UI_IFACE 3, on ROM
BIOS 0.26; the GW-BASIC demo card.
