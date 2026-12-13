# The shell's commands as programs, CLS and the history keys #

A design for OODOS 2.8's shell: a command to clear the screen, a history of 10 lines that the up and down arrows reach
on the OO-2's own screen and keyboard, and most of the built-in commands moved out of the shell into programs in
`SYSTEM:/System/Commands`, with new ones beside them (TREE, MOVE, ZIP, UNZIP) and wildcards and folders for DIR, COPY
and DELETE. The owner asked for it on 2026-12-11. **Decided** (the owner, 2026-12-11: every recommendation of
[section 12](#12-questions-for-the-owner), and line editing added to milestone 1, below); for OODOS 2.8. Each section gives its recommendation first.

Written 2026-12-11 against oodos `main` at `e657cf5` (the shell in `oodos2/shell`, the kernel in `oodos2/kernel`, the
shell version 7, the console group's interface 3), oocc at the test pin `6a497e2` and ooe-6502 at `4c32199bf` (the
gate's build, the kit `oo2/0.11`). The times and sizes marked as measured were measured headless on the emulator and
by builds in a scratch place, not committed ([section 6](#how-the-figures-were-measured)); what is an estimate says
so. Memory is given as **added** (bytes a change puts in) and **in use** (the whole pages the loader gives a running
program for it).

**The short version.**

- **CLS** clears the screen, **CLEAR** is a second name for it, and **Ctrl+L** at the prompt clears it and shows the
  line again. Built in. The kernel's screen has no way to clear itself for a program today, so the console group
  gains one call, `CON_CLEAR`.
- **The up arrow does nothing on the screen because the USB card sends the Apple's arrow codes,** not a terminal's:
  up is `$0B`, which the shell drops; down is `$0A`, a line feed, which the shell takes as **Return and runs the
  line**; right is `$15`, which is ^U and **erases the line**; left is `$08`, Backspace. Measured on the emulator.
  The fix: a process asks the kernel (`CON_MODE`) to have the USB keyboard's editing keys sent as a terminal's
  sequences (`ESC [ A` for up), which the shell already reads from COM1. Nothing changes for a program that doesn't
  ask. **History keeps 10 lines:** 512 bytes added.
- **The rule:** a command stays built in only if it changes or reports the shell's own state, or must work when no
  program can be loaded: **BUFFER, CD, CLS (CLEAR), ECHO, EXIT, FG, JOBS, MONITOR, REBOOT, STATUS and VER.**
  Everything else becomes a program with the same name, forms and output: DATE, TIME, MOUNT, MKDIR, COPY, DELETE,
  DIR, HELP, TYPE, INFO, SETTYPE, KILL, and the new TREE, MOVE (RENAME a second name for it), ZIP and UNZIP.
- **The cost, measured:** a built-in ECHO takes 11 ms from Return to the next prompt, the built-in DIR 42 ms; DIR as a
  program 172 ms, a one-line program 150 ms. About 39 ms of that is the search and 4.8 ms each KB of the program.
  Most of every small program today is `os.lib`, linked whole (7,166 bytes); built one function to an object, a
  DIR program would take about 140 ms (estimate).
- **The shell shrinks** from 229 pages in use (58,624 bytes) to 169 (43,264), measured on a scratch build with the
  commands taken out and the history at 10: 60 pages less in every shell running.
- **ZIP and UNZIP** write and read ordinary ZIP files a Mac or a PC opens, deflated, with OOFS's type, creator and
  flags in an extra field of their own. **Recommended: our own deflate and inflate, MIT,** written from the format's
  meaning, with the hot loops in assembly: smaller and faster on the 65816 than zlib, and nothing third-party to
  carry. A measured C bench: CRC-32 at 127 cycles a byte, the compressor at 1,487, a bit-at-a-time decoder at 975;
  estimated with assembly, about 15-25 KB a second to compress and 40-60 KB a second to expand.
- **Nothing breaks a caller that the freeze covers:** every command keeps its name, forms and output; the shell's
  version and the console group's interface go up; nothing is deprecated. Four things a user could notice are in
  [section 7](#7-the-freeze).
- **Four milestones,** each ending with a candidate card the owner tries in the Mac app: (1) CLS, history and the
  arrows; (2) DIR, COPY, DELETE, MOVE/RENAME, MKDIR; (3) TREE, HELP and the rest; (4) ZIP and UNZIP.

## Today ##

- **The shell** (`oodos2/shell`: `shell.c`, `cmds.c`, `tab.c`) has 23 built-ins (BUFFER, CD, COPY, DATE, DELETE, DIR,
  ECHO, EXIT, FG, HELP, INFO, JOBS, KILL, MKDIR, MONITOR, MOUNT, REBOOT, RENAME, SETTYPE, STATUS, TIME, TYPE, VER). Any
  other name runs a program, looked for in the current folder and then `SYSTEM:/System/Commands`, as `NAME`,
  `NAME.816` or `NAME.APP`. A built-in always wins over a program of the same name.
- **The line editor** keeps the last 8 lines (`HIST 8u`, 8 x 256 bytes) and steps through them with ^P and ^N, or with
  a terminal's `ESC [ A` and `ESC [ B` (or `ESC O A`, `ESC O B`). The User's Guide's "Typing a line" says "the up
  arrow on a terminal".
- **The keys** (`kernel/kbd.s`): COM1's bytes and the USB card's `KEY` register go into one queue that `CON_IN` reads,
  "not translated" (the Programmer's Guide). `KEY` is the card's cooked character, which follows the Apple keyboard's
  conventions (oo-2's `hw/design.md`, the USB card's registers): **up `$0B`, down `$0A`, right `$15`, left `$08`**;
  Backspace is `$08` too, and keys like Home and End make no character at all. The card's raw events (HID usages)
  are read only while a program owns the input device (`input.s`, group `$12`); D-Flat (EDIT, Basic) does that, with
  `INO_TAKE`, which is why the arrows work there and not at the prompt.
- **The screen** (`kernel/console.s`, `scr_putc`) moves its cursor for CR, LF and Backspace and shows nothing for any
  other control character. It has no clear, and no escape sequences: a terminal's `ESC [ 2 J` would show as `[2J`.
- **A program** is built by oocc (`cl65 -t oodos`, the large model) and linked with `os.lib`, whose wrappers are one
  object (`os.o`, 7,166 bytes of code): every program carries every one of them.

## 1. CLS, CLEAR and Ctrl+L ##

**Recommended: CLS clears the screen; CLEAR is the same command; Ctrl+L at the prompt clears the screen and shows the
prompt and the line typed so far at the top. Built in.**

- **The command:** `CLS` (the name DOS and OODOS users know; `CLEAR` is Unix's and accepted as well, a second line in
  the built-ins' table). No arguments; a word after it is refused as other built-ins refuse one ("CLS: takes no
  argument"). With its output redirected to a file, it writes nothing there (a file can't be cleared).
- **Ctrl+L** is `$0C` from both the USB keyboard (Ctrl with L) and a terminal; the line editor clears and redraws,
  keeping the line and the history place. Terminals' shells do the same.
- **How the screen is cleared: a new console call, `$0106 CON_CLEAR`** (the console group's interface 4). It clears
  the screen's text (the kernel's `scr_clear`, which `video.s` already uses at boot: every row blank, the scroll at
  0, the cursor home) and sends COM1 `ESC [ H ESC [ 2 J`, which a terminal on COM1 takes as "home, clear". With the caller's output a file it does nothing; while a program holds the display (`VID_OPEN`) the
  screen's text isn't shown, so only COM1 is cleared, as only COM1 gets the console's text then. It goes as a line
  does, under the console lock, so it can't land inside another process's line. **Added:** about 80 bytes in the
  kernel (estimate); in the shell about 120 bytes for the command and the key (estimate).
- **Not chosen: giving form feed (`$0C`) a meaning on the screen.** It would need no new call, but `CON_OUT` of `$0C`
  shows nothing today, and a program that writes one (a printer's page break sent to the console, say) would then
  clear the screen; the freeze lets a value be given a meaning only where it was reserved, and this one wasn't. Nor
  the shell writing ANSI codes itself: the screen would show them as text.

## 2. History and the arrows ##

### Why the up arrow does nothing ###

Measured on the emulator (a scratch test, not committed: `usb_key` presses at the prompt, COM1's output read back),
with `ECHO tw` typed on the USB keyboard and then:

| Key (USB) | The card sends | What the shell does | Seen on COM1 |
|---|---|---|---|
| up arrow | `$0B` | drops it (a control character it doesn't know) | nothing |
| down arrow | `$0A` (line feed) | **takes it as Return: the line runs** | `TW`, then a new prompt |
| left arrow | `$08` | Backspace: takes back a character | `\b \b` |
| right arrow | `$15` (^U) | **takes back the whole line** | `\b \b` for each character |
| ^P (COM1) | `$10` | the line before | the line recalled |
| `ESC [ A` (COM1) | | the line before | the line recalled |

So it isn't the Mac app: the app passes each key to the emulated card as its HID usage (`Keyboard.swift`), the card
cooks it as the real one does, and the same happens on the hardware. The down and right arrows are worse than doing
nothing, since a user reaching for history can run or lose a half-typed line.

The shell can't tell these apart by itself: `$0A` is also how a file or a terminal ends a line (a script pasted on
COM1, `SHELL < FILE`), `$08` is also Backspace, `$15` also ^U, and both sources share one queue. Only the kernel,
reading the card, can know which key was pressed.

### The fix ###

**Recommended: a process can ask for the USB keyboard's editing keys as a terminal sends them; the shell asks.**

- **A new console call, `$0107 CON_MODE`** (interface 4, with `CON_CLEAR`): A the mode's bits to set, or `$FFFF` to
  ask; back, the mode as it was. Bit 0, `CNM_KEYS`: while the caller is the foreground, the USB keyboard's editing
  keys come to its `CON_IN` as a terminal's sequences: up `ESC [ A`, down `ESC [ B`, right `ESC [ C`, left `ESC [ D`,
  Home `ESC [ H`, End `ESC [ F`, Insert `ESC [ 2 ~`, Delete `ESC [ 3 ~`, Page Up `ESC [ 5 ~`, Page Down `ESC [ 6 ~`
  (the VT220's and xterm's, which a terminal on COM1 already sends). Other bits reserved, 0. The mode is the
  process's own, 0 when it starts, not passed to its children: every program that doesn't ask gets the card's
  characters as today, so `CON_IN`'s "not translated" stays true for it.
- **How the kernel knows the key:** with no program owning the input device, `kbd.s` reads only `KEY` today. It would
  also read the card's event FIFO for the key's press, as `input.s`'s `in_service` already does for an owner (its
  `in_held`: the usage that made the character, which also covers the card's repeat, so holding the up arrow steps
  back line by line). When the foreground has `CNM_KEYS` and the key is one of those ten (and Ctrl, Alt and Shift
  aren't held: those are left as they are, for later), the sequence goes into the queue instead of the character,
  all of it or, if the queue lacks room, none (counted as a lost key). Home, End and the others, which make no
  character, are found by their press alone. **Added:** about 250 bytes of kernel code and a byte of the process
  record (estimate); no new interrupt, since the key interrupt already comes for each press and release.
- **The shell** calls `CON_MODE` with `CNM_KEYS` when it starts (a kernel older than 2.8 says `E_NOFUNC`, and the
  shell goes on as today). Its line editor reads a whole escape sequence (`ESC`, `[` or `O`, any digits and `;`, then
  a final character from `@` to `~`), acts on up and down, and drops any other whole, so `ESC [ 3 ~` doesn't leave a
  `~` on the line. ^P, ^N and the terminal's arrows work as before; `$0A` and `$0D` stay Return, and `$08` and `$7F`
  Backspace, from every source.
- **Esc alone:** today an Escape key waits for the next key and swallows it. The shell would wait 50 ms for a
  sequence to follow (a terminal's comes within a few milliseconds even at 1,200 baud; the kernel's at once) and,
  if none does, take Esc as "take back the line", as DOS's prompt does. A new line key, so the shell's version rises
  (it does in this milestone anyway).
- **Left and right** (moving in the line) are in-line editing, which the freeze's list of deferred work has as
  blocked by OOUI's text fields; with `CNM_KEYS` the keys at least come apart from Backspace and ^U, and the shell
  drops them, so the right arrow no longer erases the line.
- **Not chosen:** the shell opening the input device at the prompt to read the usages itself. It would hold the
  device whenever the prompt is up, so a job started with `&` that wants the device would get `E_BUSY`, and the shell
  would have to give it up and take it again around every command. Nor translating for every program: OOBASIC or
  another program reading the card's arrows from `CON_IN` would break.

### Ten lines ###

**Recommended: `HIST 10u`.** **Added: 512 bytes** of the shell's data (two more lines of 256); measured on the
scratch build (the BSS of `shell.o`, `$2266` to `$2466`). **In use:** 2 pages more in today's shell (its data segment
from 23,608 to 24,120 bytes, 93 to 95 pages); in the shell of [section 6](#the-shells-size), it is counted in its 68
pages. A packed ring that keeps more short lines in less room was weighed and not chosen: with long lines it would keep
fewer than 10, and the owner asked for 10.

The User's Guide's "Typing a line" changes "the last 8 typed" to 10 and drops "on a terminal" from the up arrow.

## 3. Which commands stay built in ##

**Recommended: a command stays built in if it changes or reports the shell's own state, or must work when no program
can be loaded. Every other is a program in `SYSTEM:/System/Commands`, with the same name, forms and output.**

| Command | Where | Why |
|---|---|---|
| BUFFER | built in | sets how the shell's redirections buffer (the system's size, `PROC_OUTBUF`); a few hundred bytes (estimate), and it belongs with the redirections it tunes. Strictly it is the system's state, not the shell's, so it could move (question 5) |
| CD | built in | the shell's current folder: a program's `FS_CHDIR` changes only its own |
| CLS, CLEAR | built in | instant, and Ctrl+L at the prompt is the same code |
| ECHO | built in | Startup and scripts use it; 11 ms built in against about 140 as a program (measured, estimated) |
| EXIT | built in | ends the shell |
| FG | built in | the shell's jobs: it waits for one and says its end |
| JOBS | built in | as a program it would list itself among the processes, which changes its output |
| MONITOR, REBOOT | built in | a few bytes each, and they must work with `SYSTEM:` gone |
| STATUS | built in | ^T prints the same at the prompt, so its code stays anyway |
| VER | built in | it reports the running shell's version, which only the shell knows for certain (a card changed since the boot may hold another) |
| DATE, TIME | program | the clock is the system's |
| MOUNT | program | the volumes are the system's (but see "without `SYSTEM:`" below) |
| MKDIR, COPY, DELETE, DIR, TYPE, INFO, SETTYPE | program | files only |
| HELP | program | reads each command's help file (section 4) |
| KILL | program | `PROC_KILL` works on any process, not only the caller's children; the shell says a killed job's end before the next prompt, as it does now. KILL refuses its parent's ID (the shell), as the built-in does today with `E_BADARG` ("an argument is out of range"), so its output for that case is the same |
| RENAME | program | a second name for MOVE |
| TREE, MOVE, ZIP, UNZIP | program | new |

**Without `SYSTEM:`** (a card changed and no `SYSTEM.OOF` on the new one): the built-ins still work, the programs
don't, and the shell says "DIR: no such command or program" until the system card is back (the shell mounts
`SYSTEM.OOF` again by itself at the next prompt, as it does now). Today MOUNT and DIR work then. DOS was the same with
its external commands. **Recommended: accept it,** and have the shell add "(SYSTEM: isn't mounted)" to that message
when it isn't (question 4).

## 4. The programs ##

### How they are built ###

- **Source:** `oodos2/cmds/`, one `.c` a command, and `cmd.c`/`cmd.h` with what the shell and every command share,
  taken out of `shell.c` as it is: the output buffer (`out`, `outu`, `outpad`, `outnl`), the error words
  (`err_word`, `say_err`, `say_bad`), the strings (`word`, `same`, `scpy`), FAT dates. The shell links `cmd.c` too,
  so the messages stay word for word what they are. Built by `oodos2/Makefile` with oocc (`oocc.sh prog816`), put on
  the card by `mksyscard.py`'s `--command`, as OOBASIC is.
- **`os.lib` one function to an object** (`oodos2/lib`: `os.c` split, or compiled once a function by a define, as
  oocc's own library is): every program then links only the wrappers it calls. Measured: `os.o` is 7,166 bytes of
  the 10,121 bytes of code in a DIR program. Not an interface: the freeze covers `os.h` as a source API, not how the
  library is built. It shrinks the shell too, and every program anyone builds.
- **A 1 KB stack** in each command's header (`-stack 1024`, as the shell has since 2.6), not oocc's 4 KB: bank 0's
  pool is shared by every program in a chain. Its deepest use is painted and read back in the tests, as the shell's
  was.
- **Two names, one program:** RENAME is MOVE's file again under the other name, and TIME is DATE's; a program finds
  the name it was started by in `PROC_LIST`'s entry for its own ID (`PROC_SELF`), and speaks as that command. About
  5-8 KB of the card each (estimate), and no shell code.
- **Exit codes:** a command that has said its error ends with code 0, so the shell adds no "NAME: exit code n" line
  and the output stays the built-in's. Codes can be given meanings when scripts can test them.
- **Arguments:** a program gets the rest of the line raw, so it splits its own words with the shared `word()`: double
  quotes hold a name with spaces, as now.

### Wildcards ###

**Recommended, for every command that takes a path:** `*` stands for any run of characters (none too) and `?` for one
character, in the last name of a path only (`WORK:/Notes/*.TXT`, not `WORK:/*/A.TXT`); letters match in either case,
as OOFS's names do. `*.*` means every name, as on DOS, not only the names with a dot. Because OOFS allows `*` and `?`
in a name, a word is a pattern only if no entry has exactly that name, and a word in double quotes is never one. A
pattern that matches nothing says "not found", as a missing name does now.

### DIR ###

`DIR [path or pattern] [-W] [-O:order] [-D] [-S] [-P]`

- **With no switch, the output is today's:** the entries in the volume's order (OOFS keeps a folder's entries in name
  order in its catalog, so they come sorted; a CP/M volume's in its directory's order), then the summary line. With a
  pattern, only the entries that match, and the summary counts them.
- `-W`: names only, in columns across the 80-column screen, folders ending in `/`, as Tab lists its matches.
- `-O:N`, `-O:S`, `-O:D`, `-O:T`: sorted by name, size (largest first), date modified (newest first) or type. The
  entries are kept in memory from `MEM_ALLOC` (about 48 bytes each, so 1,000 entries take 48 KB); past what it can
  have, DIR says so and lists them unsorted.
- `-D`: a column of the date modified.
- `-S`: the folders inside too, each listing under its path, the totals at the end.
- `-P`: stops after each screenful (29 lines) until a key; ^C ends it.

### COPY ###

`COPY from to`

- **Today's form and output stay** for one file: "n bytes copied to PATH".
- **A pattern** copies every match into `to`, which must be a folder; each file's line as now, then "n files, n
  bytes copied".
- **A folder** is copied whole, everything in it, as a Mac's Finder copies one: `COPY WORK:/Notes SYSTEM:/Backup`
  makes `Backup/Notes` if `Backup` is a folder, else makes `Backup` as the copy. A bundle is copied as a folder and
  keeps its bundle flag. A folder can't be copied into itself.
- **What goes with a file:** today its type and creator. Recommended: also its flags, dates, Finder information and
  attribute stream, as `oofs cp` does within a volume, so a copy is the file. To a CP/M volume these are dropped
  without a word (it can't keep them).
- An existing file of the same name is replaced, as now.

### DELETE ###

`DELETE path or pattern [-Y]`

- **One file or an empty folder:** as today, no question.
- **A pattern that matches more than one entry, or a folder with anything in it** (today refused with "the folder
  isn't empty"): DELETE says what it will delete and asks: "Delete 12 files and 3 folders in WORK:/Old? (Y/N)". `Y`
  deletes, anything else doesn't. `-Y` doesn't ask, for scripts and Startup; with its input redirected from a file,
  DELETE without `-Y` refuses rather than take the file as its answer.
- A locked entry is left and said; the rest go.

### MOVE and RENAME ###

`MOVE from to`, `RENAME from to`

- **Within a volume:** `FS_RENAME`, a file or a whole folder, as RENAME does now, and as quiet.
- **Across volumes:** copied as COPY copies (with everything that goes with it), each copy checked closed without
  error, then the source deleted; if a copy fails the source stays and the part copied is deleted. Says "n bytes
  moved to PATH". Today RENAME can't (`FS_RENAME` works within a volume).
- **Patterns** move every match into a folder.
- **RENAME** is the same program by its other name, with RENAME's words in its messages: nothing that works now
  changes, and what failed across volumes now works.

### TREE ###

`TREE [path] [-F]`: the folders below `path` (the current folder by default) as a tree, drawn in ASCII so a terminal
on COM1 shows it as the screen does; `-F` lists each folder's files too, with their sizes.

```
SYSTEM:/
+-- Demos/
\-- System/
    \-- Commands/
        +-- BASIC.APP/
        \-- EDIT.APP/
```

### HELP ###

**Recommended: each command's help is a text file beside it, `NAME.HELP`, found as the program is (the current
folder, then `SYSTEM:/System/Commands`).** A new command brings its help by putting the two files side by side; a
bundle's goes beside the bundle (`EDIT.HELP` beside `EDIT.APP`, a short page that points to F1 inside it).

- `HELP` lists every command: the first line of each `NAME.HELP` in `SYSTEM:/System/Commands` (the built-ins' too,
  which ship as files like the rest), in name order, then today's three closing lines (programs, `&`, redirection).
- `HELP NAME` shows `NAME.HELP` whole; one with no file says "HELP: FROB: no help (no FROB.HELP)".
- **A `.HELP` file:** plain text, 78 columns at most, its first line `NAME  what it does: FORM`.
- **They are made from the User's Guide** (chapter 3's entries) when the card is built, by a small tool, so the book
  and the help never differ; the docs check holds every entry to a built-in or a program, and every program to an
  entry, as it holds the built-ins now.
- `.HELP`, not `.HLP` or `.TXT`: D-Flat's help files are `.HLP` (binary, inside the bundles), and `LICENSE.TXT` already
  sits in `/System/Commands`. Tab doesn't offer them: it offers only programs.

### The rest ###

DATE, TIME, MOUNT, MKDIR, TYPE, INFO, SETTYPE and KILL move as they are: the code is `cmds.c`'s, the forms and output
unchanged, TYPE and INFO taking patterns where a path is given (TYPE shows each match under its name). TYPE as a
program can be ended by Break without ending the shell (today Break while TYPE runs is Break to the shell, by
reading: not tried).

## 5. ZIP and UNZIP ##

### The commands ###

- `ZIP archive path... [-0]`: makes `archive` (`.ZIP` added if it has no dot) holding the paths, folders whole;
  `-0` stores without compressing. An existing archive is replaced, after a question as DELETE asks (`-Y` not to).
- `UNZIP archive [folder] [-L] [-Y]`: expands into `folder` (the current one by default); `-L` lists the entries
  (size, compressed size, date, name) and expands nothing; an existing file is replaced only after a question, or with
  `-Y`.

### The format ###

**Recommended: ordinary ZIP, as PKWARE's format note describes it, used from its meaning:** local headers, the central
directory and its end; each file deflated (method 8), or stored (method 0) if deflating didn't make it smaller (ZIP
writes it deflated, and if it came out larger truncates and stores it); its CRC-32 and sizes written by seeking back
(`FS_SEEK`), so no data descriptors are written, though UNZIP reads them (a Mac's Archive Utility writes them). No
ZIP64 (no OOFS file needs it), no encryption, one disk.

- **Dates:** ZIP's date and time are FAT's packed form, which is what OOFS keeps (`sh_fatdate` prints it): copied
  across both ways.
- **Names:** paths below the folder zipped, `/` between folders, folders as entries ending in `/`. OOFS names are
  Latin-1: a name with a character from `$80` up is written as UTF-8 with the format's flag for it (bit 11); UNZIP
  takes a UTF-8 name back to Latin-1, and a character Latin-1 hasn't becomes `_`. Without the flag a name is taken as
  the PC's old code page, its characters mapped to Latin-1 where they exist.
- **Safety:** UNZIP refuses an entry whose path starts with `/`, names a volume or goes up with `..`, and says so;
  everything else in the archive is still expanded.
- **OOFS's type, creator and flags, in an extra field of ours:** ID `$4F4F` ("OO"), checked at milestone 4 against the
  IDs the format's registry lists. Its bytes, little-endian: a version (1), the type (4 bytes), the creator (4), the
  flags (2, `FSF_`). A later version adds at the end; a reader takes what it knows and skips the rest by the field's
  length. A folder flagged as a bundle carries it, so `EDIT.APP` zipped and unzipped on an OO-2 is a bundle again; on
  a Mac or PC it is an ordinary folder named `EDIT.APP`. Other systems ignore fields they don't know, so the files
  open there as usual. The attribute stream isn't kept in version 1 (question 10).
- **From a Mac:** Archive Utility adds a `__MACOSX` folder of AppleDouble files holding the Mac's own type and
  creator. UNZIP skips that folder by default; reading the type and creator out of it is a later addition.
- **"Version made by":** MS-DOS (0), since the dates and attributes are FAT's: the locked flag is the read-only bit,
  hidden the hidden bit, a folder the directory bit.

### Deflate: a library, or our own ###

| | zlib 1.3 | a small zlib-licensed one (tinf, uzlib) | miniz | **our own** |
|---|---|---|---|---|
| Licence | zlib (permissive) | zlib | MIT | MIT, the repository's |
| Listed in THIRD-PARTY.md, its licence on the card | yes | yes | yes | no |
| Compresses with dynamic Huffman codes | yes | uzlib: fixed codes only | yes | yes |
| Code, both ways, on the 65816 (estimate) | 40-60 KB | 6-10 KB | 25-40 KB | 10-14 KB |
| Memory to compress | 24 KB at its smallest settings, 256 KB at its defaults | a few KB | about 300 KB at its defaults | about 50 KB (8 KB window) |
| Written for 16-bit `int` | yes (it ran on 16-bit DOS) | mostly | no (assumes 32-bit) | yes |
| The hot loops in assembly | only by changing its code | likewise | likewise | from the start |
| Proven | very | fairly | fairly | by our tests against zlib |

**Recommended: our own, MIT,** written from the DEFLATE format's published description (RFC 1951) and ZIP's format
note, in our own words and code:

- **inflate** (about 400 lines of C, estimate): stored, fixed and dynamic blocks; table-driven decoding; a 32 KB
  window (a file deflated elsewhere may reach back that far); the copy and the bit reader in assembly.
- **deflate** (about 700 lines, estimate): LZ77 with a hash of three bytes and chains limited to 8-32 steps, an 8 KB
  window (any inflater reads it), lazy matching, dynamic Huffman codes per block (the measured bench's fixed codes left
  12,288 bytes of text at 4,653; host zlib's dynamic ones at 3,196, a third smaller); the match search, the bit writer
  and CRC-32 in assembly.

Why: it is a fraction of zlib's size and memory, made for 16-bit `int` and the 65816's banks, its slow parts in
assembly where zlib would need its code changed to have them (and a changed zlib is ours to keep in step anyway), and
it needs no third-party entry, licence file or notice on the card. zlib's licence is fine, and it is the fallback if
the owner would rather have proven code than small code: it would go in `oodos2/third_party/zlib/` with its licence,
a row in THIRD-PARTY.md and a line in the card's `NOTICE.TXT`.

### Speed and memory ###

**Measured** (a scratch bench in C, not committed: 12,288 bytes of BASIC-like text, CRC-32 by a table, a greedy LZ77
with a 4 KB window and chains of 8 writing fixed Huffman codes, and a decoder reading a bit at a time; compiled by oocc
at the pin, `cl65 -O --data-model large`, run on run816, oocc's runner on ooe-6502's 65816 core, its cycles counted
against a run that only made the text; each figure includes one `printf` line; the CRC checked against the host's
zlib, the round trip byte for byte):

| Step | Cycles a byte | At 10.23 MHz |
|---|---|---|
| CRC-32, in C | 127 | 80 KB/s |
| compress (fixed codes), in C | 1,487 | 6.9 KB/s |
| expand, a bit at a time, in C | 975 | 10.5 KB/s |

The bench's code, all of it: 3,109 bytes compiled for OODOS (`cl65 -t oodos -O -c`).

**Estimated** for ours, with the hot loops in assembly and table decoding: CRC-32 about 30 cycles a byte (340 KB/s);
compress about 15-25 KB/s (dynamic codes cost a little more than fixed); expand about 40-60 KB/s. Then the card's own
reading and writing on top, not measured here. So a 100 KB text file zips in about 5-7 seconds and unzips in about 2-3.
**Memory, from `MEM_ALLOC`:** ZIP about 50 KB (window and look-ahead 16 KB, hash heads 8 KB, chains 16 KB, output and
code tables 7 KB); UNZIP about 40 KB (the 32 KB window, tables 3 KB, input 4 KB). Estimates.

**Sizes, estimated:** ZIP 18-22 KB and UNZIP 14-18 KB on the card.

## 6. Sizes and times ##

### The cost of a program against a built-in ###

**Measured:** the time from Return to the next prompt, on the emulator (section below), the second of four runs (the
first run of a program was 3-5 ms slower, the card's blocks not yet in the cache; the others within 0.5 ms):

| Line typed | What runs | Time |
|---|---|---|
| `ECHO hi` | built-in | 10.9 ms |
| `DIR` (the root of `SYSTEM:`) | built-in | 42.4 ms |
| `VER` | built-in | 81.6 ms |
| `MINI` | a program that writes one line (8,417-byte file) | 150.3 ms |
| `SYSTEM:/System/Commands/MINI.816` | the same by its path (no search) | 111.6 ms |
| `DIRP` | the built-in DIR's code as a program (13,010-byte file) | 172.3 ms |
| `SYSTEM:/System/Commands/DIRP.816` | the same by its path | 137.1 ms |
| `DIR /System/Commands` (20 programs, 932 characters out) | built-in | 520.3 ms |
| `DIRP /System/Commands` | program | 638.7 ms |

So, measured: **a program costs about 100-130 ms more than a built-in.** The search costs about 35-39 ms (the current
folder's `NAME`, `NAME.816` and `NAME.APP`, then `Commands/NAME`, each not found, before `Commands/NAME.816`), the
loading about 4.8 ms a KB of program (MINI against DIRP: 22 ms for 4.6 KB), and the start and end of a process the
rest (about 70 ms).

**Estimated:** with `os.lib` linked a function at a time a command is about 6 KB smaller, about 29 ms faster: DIR as a
program about 140 ms against today's 42. A Startup with three MOUNTs takes about 0.3-0.4 s longer to reach the prompt.
Where the 70 ms of a process's start and end go isn't measured; a profile of `PROC_RUN` in milestone 2 may find some
of it ([section 11](#11-found-on-the-way)).

### The shell's size ###

**Measured** (the shell built from `main` by `oocc.sh prog816` with its 1 KB stack, then again with the commands of
section 3 taken out, CLS added as a stub and the history at 10; pages are the segments' sizes rounded up to 256 bytes,
as the loader gives them):

| | Code (and start) | Library code | Constants, data and BSS | Pages in use | File |
|---|---|---|---|---|---|
| The shell today | 33,880 bytes, 133 pages | 667, 3 | 23,608, 93 | **229 (58,624 bytes)** | 47,726 |
| The shell with the commands out, history 10 | 24,901, 98 | 667, 3 | 17,271, 68 | **169 (43,264 bytes)** | 33,600 |

**60 pages (15,360 bytes) less in use** in every shell running (a shell started from a program, or a job's, is
another). `cmds.c` goes from 12,262 bytes of code to 3,283, and its BSS from 6,822 bytes to 1,796 (the 4 KB copy buffer
goes with COPY and TYPE). **Estimated** for the real 2.8 shell: `CON_MODE`, the escape reader, Esc's wait and CLS add
about 400 bytes of code, and `os.lib` linked a function at a time takes about 2 KB off: about 160 pages. Bank 0's pool
is unchanged (the 1 KB stack, the direct page, the command line's page).

### Each program's size ###

**Measured:** MINI, 8,417 bytes on the card, 32 pages in use (29 of code, 2 of library, 1 of data); DIRP (today's DIR
as a program, with the shell's output and error code), 13,010 bytes, 50 pages (12,800 bytes) in use: 946 bytes of
DIR, 1,966 of the shared helpers, 7,166 of `os.o`, the rest oocc's start and library. Each also takes bank 0's pool for
its stack (oocc's default 4 KB, 16 pages, until it is given 1 KB), its direct page and its command line, while it runs.

**Estimated, with `os.lib` linked a function at a time** (files on the card; in use, about the same in pages):

| Program | Size | Program | Size |
|---|---|---|---|
| DIR (patterns, sorting, -W, -S, -P) | 8 KB | TREE | 5 KB |
| COPY (patterns, folders, metadata) | 8 KB | HELP | 4.5 KB |
| DELETE (patterns, folders, asking) | 6 KB | DATE, TIME (one program, two files) | 5 KB each |
| MOVE, RENAME (one program, two files) | 8 KB each | MOUNT | 5.5 KB |
| MKDIR | 3.5 KB | TYPE, INFO, SETTYPE, KILL | 3.5-4.5 KB each |
| ZIP | 18-22 KB | UNZIP | 14-18 KB |

About 120-130 KB on the card in all, with the `.HELP` files about 20 KB more. 2.6's `SYSTEM.OOF` held about 0.5 MB of
its 2 MB (EDIT.APP 357 KB, OOBASIC 96 KB, the shell 48 KB), and 2.7 adds BASIC.APP; the room is checked at milestone 2.

### How the figures were measured ###

- **Times:** a scratch test (not committed) on the oo2 rig (`test/oo2`, `kernel_rig.h`), built with the gate's
  ooe-6502 build (`4c32199bf`, kit `oo2/0.11`) and a card made as `progcard.img` is, with two scratch programs added:
  MINI (`con_puts` of one line) and DIRP (`cmds.c`'s `c_dir` and `shell.c`'s output, strings and errors, with a
  `main`). Each line was typed on COM1 without its Return, the echo awaited, then Return typed and the machine run a
  tenth of a millisecond at a time until COM1 had sent the prompt's `SYSTEM:/> `; the time is the CPU's cycles
  between, at the kit's 10,227,272 Hz. It includes COM1's output at 19,200 baud, the same for a built-in and its
  program. The emulator's card isn't timed as a real SD card is (the freeze leaves timing out), so the absolute times
  are the emulator's; the differences are the CPU's work.
- **Sizes:** the shell and the two programs built by `tools/toolchain/oocc.sh prog816` at the oocc pin, their maps'
  segment lists read; the trimmed shell is `cmds.c` with the moved commands' code removed, nothing else changed but
  `HIST`.
- **The arrows:** the same rig, keys pressed by the test API's `usb_key`, COM1's output read after each.
- **Deflate:** section 5.

A measurement, reported, not pinned.

## 7. The freeze ##

Checked against [freeze-2.0.md](freeze-2.0.md) and the growth rules.

**What grows:**

- **The console group, interface 3 to 4:** `$0106 CON_CLEAR` and `$0107 CON_MODE` with `CNM_KEYS`, the next numbers
  of group `$01`, each with its entry in the Programmer's Guide and its wrapper in `os.h` (`con_clear`,
  `con_mode`). `CON_IN` is unchanged for every process that doesn't ask.
- **The shell, version 7 to 8 (milestone 1), then a step each later milestone:** CLS and CLEAR; Ctrl+L, Esc, and the
  USB keyboard's arrows among the line's keys; history from 8 to 10 lines (a limit that rises); DIR's, COPY's and
  DELETE's patterns, folders and switches; HELP NAME; TREE, MOVE, ZIP and UNZIP; RENAME across volumes. Every
  existing command keeps its name, forms and output.
- **The card:** more files in `/System/Commands` (the freeze names the folder, not its contents).

**What is deprecated:** nothing. RENAME stays, as a second name for MOVE.

**What could break a caller:** nothing the freeze covers. What a user could notice:

1. **A program in the current folder named like a moved command now runs instead of it** (`DIR.816` in your folder),
   since the search looks there first and a built-in no longer comes before it. That is how every program is found;
   the built-ins that stay still come first.
2. **The moved commands need `SYSTEM:`** (section 3).
3. **They can run in the background** with `&`, which a built-in refuses; and Break while one runs ends it, not the
   shell.
4. **Each takes memory while it runs:** 50 pages for DIR today, about 30 once `os.lib` is split; a program that is
   short of memory and runs a command by `PROC_RUN` could now fail where the built-in didn't.

The removal from the shell is invisible to a program: no program could call a built-in except through a shell's
command line, which works the same.

## 8. Tests ##

- **The shell's suite** (`test_oo2_shell`, and the others that type commands) runs unchanged against the programs: its
  cases of the moved commands are the check that their forms and output didn't change. A case it needs because a command is now a program is added, not loosened.
- **Milestone 1:** CLS and CLEAR (COM1 gets `ESC [ H ESC [ 2 J`; the screen's text memory blank, read back; with the
  output a file, nothing written); Ctrl+L (the prompt and line again); 11 lines typed, the up arrow on the USB
  keyboard steps back 10 and no further, the down arrow forward to an empty line, and the down arrow no longer runs a
  line; held up arrow (the card's repeat) steps; the right arrow no longer erases; `ESC [ 3 ~` leaves nothing; Esc
  alone takes back the line; LF on COM1 still runs a line; a child program (`KEYS.816`) still gets `$0B` for the up
  arrow, `CON_MODE` not passed on; a full queue drops a whole sequence.
- **Milestones 2-3:** each program's own cases (patterns, quoted names, an entry whose name holds `*`, folders copied
  whole with their metadata, a copy into itself refused, MOVE across volumes with the source gone and a failed one
  with the source kept, DELETE's question answered both ways and `-Y`, DIR's switches, TREE, HELP of every command and
  of a missing one, RENAME's messages as RENAME's, KILL of the shell refused); every command run without `SYSTEM:`;
  each program's deepest stack use painted and read back.
- **Milestone 4:** on the host, the deflate and inflate C against Python's zlib (its streams expanded, ours expanded
  by it, levels and window sizes, empty and incompressible input, a corpus); on the emulator, ZIP's archives read by
  Python's `zipfile` (names, dates, CRCs, the extra field), archives made by `zipfile` expanded by UNZIP, a Mac-style
  one with `__MACOSX` and data descriptors, the unsafe paths refused, a bundle round trip. Cycle counts reported, not
  pinned.
- **The docs check** holds the built-ins' table, the programs' list and chapter 3 together, and every `.HELP` file to
  its entry.
- **The Mac app:** each candidate is run in the real app before the owner has it, the arrows above all.
- **Cross-repo:** a change to the shell runs oobasic's suites at that commit too.

## 9. Milestones ##

Each ends with a candidate card the owner tries (oocs `docs/releases.md`, step 0: a card on the assets site's
candidates folder with what to try, run first in the real Mac app); the next starts after the owner has tried it, and
the merge is on the owner's word.

| # | Branch | What | Candidate: what to try |
|---|---|---|---|
| 1 | `feat/shell-keys` | `CON_CLEAR`, `CON_MODE` and the kernel's key tracking (`kbd.s`, `input.s`, `console.s`, `oscall.s`); CLS, CLEAR, Ctrl+L, Esc, the escape reader, history 10; the shell 8; the Programmer's Guide's two entries and `os.h`; the User's Guide's "Typing a line" and CLS's entry | in the Mac app: type a few commands, up and down arrows through them, Ctrl+L, CLS, Esc |
| 2 | `feat/cmds-files` | `oodos2/cmds/` and `cmd.c`; `os.lib` a function an object; DIR, COPY, DELETE, MOVE (RENAME), MKDIR as programs, with patterns, folders and DELETE's question; their entries; the card | copy a folder between volumes, delete with a pattern, move across volumes, DIR's switches; the time a command takes |
| 3 | `feat/cmds-rest` | TREE, HELP and the `.HELP` files (made from the book), DATE, TIME, MOUNT, TYPE, INFO, SETTYPE, KILL as programs; the built-ins' table down to its 11 names | HELP, HELP DIR, TREE; Startup's MOUNTs as before |
| 4 | `feat/zip` | deflate and inflate (C and assembly), ZIP and UNZIP, the extra field; their entries | zip a folder on the OO-2, open it on the Mac; unzip one the Mac made |

Milestone 1 is the first usable form of the arrows and CLS, so the owner sees it alone first (oocs `docs/releases.md`:
anything new is seen at its first usable milestone). Milestones 2 and 3 could be one branch; two keep the first
programs' candidate small, and let the owner judge the time a program takes before every command is moved. Milestone
4 depends only on milestone 2's `cmd.c` and `os.lib`.

## 10. Licence ##

- **The shell, the commands, the kernel's calls and the deflate code:** new code of ours, under the repository's MIT
  licence. Nothing third-party is added, so THIRD-PARTY.md and the card's `NOTICE.TXT` don't change (with zlib
  instead, section 5 says what they would gain).
- **Our own words.** DEFLATE and ZIP are used from what their published descriptions say they are (RFC 1951; PKWARE's
  format note), written here in our words and code; no text of those documents goes into the repository, the help or
  the books, and no code is taken from zlib, Info-ZIP or any other. The terminal sequences are the common VT220 and
  xterm ones, named, not copied from any manual. The `.HELP` files are made from our own User's Guide.
- **Test oracles:** Python's zlib and `zipfile` run on the host in the tests only; nothing of them is shipped.

## 11. Found on the way ##

Not changed by this note:

- **The down arrow on the USB keyboard runs a half-typed line, and the right arrow erases it** (measured, section 2).
  Milestone 1 mends both.
- **An Escape key at the prompt swallows the key after it** (by reading `read_line`: it waits for a `[` and drops
  whatever comes). Milestone 1's Esc mends it.
- **Every program carries all of `os.lib`** (7,166 bytes; measured). Milestone 2 mends it.
- **A process's start and end cost about 70 ms** on the emulator beyond loading its bytes (measured, section 6). Worth
  a profile in milestone 2: every program pays it, the shell's commands most often.

## 12. Questions for the owner ##

1. **CLS:** CLS with CLEAR as a second name and Ctrl+L at the prompt, built in, through a new `CON_CLEAR`?
   *Recommended: yes.*
2. **The arrows:** `CON_MODE` with `CNM_KEYS`, the kernel reading the card's key presses to send the editing keys as a
   terminal's sequences to a process that asks, the shell asking; Esc alone takes back the line? *Recommended: yes.*
3. **History:** 10 lines, 512 bytes added? *Recommended: yes.*
4. **The rule:** built in, BUFFER, CD, CLS (CLEAR), ECHO, EXIT, FG, JOBS, MONITOR, REBOOT, STATUS and VER; programs,
   every other, MOUNT and KILL among them, with the shell saying "(SYSTEM: isn't mounted)" when a command isn't found
   for that? *Recommended: yes.*
5. **BUFFER:** stays built in, beside the redirections it tunes, though it sets the system's size? *Recommended:
   yes; moving it would save a few hundred bytes.*
6. **How programs are built:** `oodos2/cmds/` with `cmd.c` shared with the shell, `os.lib` linked a function at a
   time, a 1 KB stack each, exit code 0 after a said error, two names by two files? *Recommended: yes.*
7. **Wildcards and the three commands:** `*` and `?` in the last name, `*.*` everything, a quoted word or an existing
   name literal; DIR's output unchanged without switches, with `-W`, `-O:`, `-D`, `-S`, `-P`; COPY copying folders
   whole and a file's metadata with it; DELETE asking before more than one entry or a folder with anything in it,
   `-Y` not to? *Recommended: yes.*
8. **MOVE and RENAME:** MOVE within and across volumes (copy, check, then delete), RENAME the same program by its
   other name? *Recommended: yes.*
9. **HELP:** `NAME.HELP` beside each command, made from the User's Guide when the card is built, HELP alone listing
   their first lines? *Recommended: yes.*
10. **ZIP's extra field:** type, creator and flags (bundles kept), version 1, the attribute stream left for a later
    version; `__MACOSX` skipped? *Recommended: yes.*
11. **Deflate:** our own, MIT, with the hot loops in assembly, tested against zlib on the host; zlib under its licence
    only if you would rather have proven code? *Recommended: our own.*
12. **Milestones:** the four of section 9, each with a candidate you try in the Mac app before the next starts?
    *Recommended: yes.*

### The owner's answers (2026-12-11) ###

The owner took every recommendation of questions 1-12, and added to **milestone 1** real line editing at the
prompt, with the keys `CON_MODE` already delivers:

| Key | At the prompt |
|---|---|
| Left, Right | move along the line; typing inserts at the cursor |
| Home, End | the line's start and end |
| Delete | the character under the cursor (Backspace the one before it, as now) |
| Insert | insert and overtype in turn |
| Ctrl+Left, Ctrl+Right | a word back and forward |
| Page Up, Page Down | the oldest and the newest line in the history |

Scrolling back through earlier output needs a console scrollback and is left for later. In the Mac app, Command plus
the arrows send Home, End, Page Up and Page Down, and Option plus Left and Right send Ctrl+Left and Ctrl+Right
(Settings > Keyboard; ooe-6502), so a Mac keyboard without those keys reaches all of them.


### Milestone 1, as built (`feat/shell-keys`) ###

- **The modifiers:** with Shift, Alt, Ctrl or GUI held, an editing key comes as xterm's modified form (`ESC [ 1 ; 5 D`
  for Ctrl+Left, `ESC [ 5 ; 5 ~` for Ctrl+Page Up), not as the card's character: left as it was, Shift with the down
  arrow would still have run the line. The shell reads Ctrl with Left and Right as a word and ignores the rest. Ctrl
  with Delete is the card's Reset and sends nothing.
- **The screen's cursor:** the kernel's console showed no cursor at all, so Left and Right would have moved an unseen
  place. The screen now shows the cursor's cell in the colours swapped (`console.s`'s `scr_show`); its text and what
  `CON_OUT` does are unchanged.
- **Moving on the line** uses only what every console has: Backspace a column back, a character printed a column on;
  after an insert or a delete the rest of the line is printed again, then Backspace back to the cursor. So it works
  on the screen and on any terminal on COM1 alike. A line longer than the screen is wide still can't be moved back
  across its wrap (Backspace doesn't go up a row, on the screen or a terminal), as before.
- **Page Down** gives the newest line of the history (not the empty line past it), Page Up the oldest; Insert's
  overtype lasts until Insert again or the line's end. The `KEYS` test program gained an `M` form that asks for the
  mode.

### Milestone 2, as built (`feat/shell-programs-2`) ###

- **The programs:** `oodos2/cmds/`: `cmd.c` (the shell's output, error words, strings and dates, moved from
  `shell.c` as they were; the shell links it too), `files.c` (what the file commands share: paths, volumes, patterns,
  `each()` over a pattern's matches, the question), `tree.c` (a file or folder copied with everything that goes with
  it) and `deltree.c` (deleted whole, and counted), then a `.c` a command. Each is built with the shell's 1 KB stack
  and put in `/System/Commands` by `mksyscard.py`, `RENAME.816` as `MOVE.816` again; every card the tests make carries
  them. MOVE knows its name from its own `PROC_LIST` entry (a name starting `RENAME` speaks as RENAME). No interface
  grew: everything is `os.h`'s calls as they are.
- **`os.lib` a function an object:** `oodos2/lib/split.awk` cuts `os.c` at each function into its own file, each
  with `os.c`'s helpers' prototypes (the helpers, made non-static and named `osl_`, are a piece of their own), so a
  program links only the wrappers it calls. `os.c` stays one file to read and change.
- **The shell 9.** Its built-ins lost DIR, COPY, DELETE, MKDIR and RENAME. HELP lists both tables in name order: the
  built-ins' and (new) `cmds.c`'s table of the commands that are programs, which the docs check reads as it reads the
  built-ins'. A program not found says "(SYSTEM: isn't mounted)" when it isn't.
- **What changed for a user,** beside what section 4 adds (patterns, folders, MOVE, DIR's switches, DELETE's
  question): `DELETE` of a folder with anything in it asks instead of saying "the folder isn't empty" (with input
  from a file and no `-Y`, it refuses with that and how `-Y` does it); `COPY` keeps a file's flags, dates, Finder
  information and attribute stream as well as its type and creator; `RENAME` moves to another volume and into a
  folder `to` names, where it said "an argument is out of range" or "the name is taken"; these commands run in the
  background with `&` (a built-in is refused), and Break ends one of them, not the shell; without `SYSTEM:` they
  aren't there. Everything else is the built-ins' output word for word: the shell's tests pass with three changed
  expectations (VER's 9, DELETE of a folder asking, HELP's DIR line with its switches) and the jobs test's
  background built-in is VER now, not DIR.
- **Sorting:** a record of 19 bytes and the name for each entry, in one `MEM_ALLOC` block of up to 64 KB, a heap sort
  over 2-byte offsets; past it, DIR says so and lists them in the folder's order.

**Measured** (the rig of section 6, the gate's ooe-6502 build `7fe583e4e`, kit `oo2/0.11`; Return to the prompt, the
median of four runs; main at `4bdd254` against this branch, each with its own card):

| Line typed | 2.8 beta's built-in | The program | More |
|---|---|---|---|
| `ECHO hi` (still built in) | 17.1 ms | 16.8 ms | |
| `DIR` (the root of `SYSTEM:`) | 44.7 ms | 203 ms | 159 ms |
| `SYSTEM:/System/Commands/DIR.816` (no search) | | 169 ms | 124 ms |
| `MKDIR T1` | 185 ms | 304 ms | 119 ms |
| `COPY F/A.TXT C1.TXT` (133 bytes) | 475 ms | 786 ms | 311 ms |
| `DELETE C1.TXT` | 165 ms | 350 ms | 185 ms |
| `RENAME T1 V1` | 38 ms (221 the first time) | 476 ms | 438 ms |

So a program costs **about 120-190 ms more than its built-in** for DIR, MKDIR and DELETE, more than section 6's
estimate of 100-130, and COPY and RENAME more again. A profile of
the OS calls (the time from each call to the next) says where: the search about 75 ms (five `FS_INFO`s, about 15 ms
each, for the current folder's `NAME`, `NAME.816` and `NAME.APP`, then `Commands/NAME` before `Commands/NAME.816`), the
loading and start 55-85 ms (`PROC_RUN`), and the program's own extra checks a few `FS_INFO`s more (is the word a
pattern, is `to` a folder, the volume's flags). RENAME pays most: the built-in's rename was 38 ms once the folder was
cached, the program's lookups first come to about 95 ms of `FS_INFO`. COPY's extra `FS_SETINFO` (flags, dates, Finder
information) and its attribute stream's `FS_ANEXT` cost about 100 ms of the 311. A cheaper search (the commands'
folder first for the names in `cmds.c`'s table) would take about 60 ms off each; it changes which program a name finds,
so it is the owner's to decide. (Decided, the owner, 2026-12-12: [Commands first](#commands-first-featcommands-first).)

**Sizes** (pages as the loader gives them: each segment group rounded up to 256 bytes):

| | File | Code | Library code | Constants, data and BSS | Pages in use |
|---|---|---|---|---|---|
| The shell, 2.8 beta | 50,489 | 35,974, 141 | 765, 3 | 24,275, 95 | 239 |
| The shell 9 | 42,680 | 29,108, 114 | 765, 3 | 23,818, 94 | **211** |
| DIR | 18,851 | 13,758, 54 | 667, 3 | 4,456, 18 | 75 |
| COPY | 16,139 | 11,665, 46 | 611, 3 | 10,139, 40 | 89 |
| DELETE | 13,390 | 9,360, 37 | 611, 3 | 5,239, 21 | 61 |
| MOVE (and RENAME) | 18,392 | 13,454, 53 | 611, 3 | 12,685, 50 | 106 |
| MKDIR | 4,725 | 2,744, 11 | 503, 2 | 1,264, 5 | 18 |

The shell is 28 pages (7 KB) smaller in use; TYPE, still built in, keeps the 4 KB buffer, so the BSS barely moves
until milestone 3. The programs are about twice section 6's estimates: the patterns, the walk and the metadata are
more code than estimated, and COPY and MOVE hold a 4 KB buffer. A program is in memory only while it runs. On the card
they take 89,889 bytes (RENAME.816 a second copy of MOVE's), with `SYSTEM.OOF` at about 1.1 MB of its 2 MB. **Bank 0's
pool:** a command program holds 1,536 bytes of it while it runs (its 1 KB stack, its direct page and its command
line's page; measured with a DELETE parked in the background waiting for its answer); at the prompt the pool's free
bytes are the same as 2.8 beta's (57,088). **The stacks:** the deepest each used, painted at its start and read after
it ended, 62 bytes (MKDIR) to 227 (MOVE of a folder four levels deep across volumes) of the 1,024.

A measurement, reported, not pinned.

### Commands first (`feat/commands-first`) ###

**The owner's decision (2026-12-12):** the shell looks for the names in `cmds.c`'s table of the commands that are
programs (DIR, COPY, DELETE, MOVE, RENAME, MKDIR) in `SYSTEM:/System/Commands` first, ahead of the search path, to
save the program search; if the file isn't there, the name is searched for as any other.

**As built:** `find()` in `shell.c`, for a name with no `:` or `/` that `cmds.c`'s `prog_cmd()` finds in the table
(in either case), tries `SYSTEM:/System/Commands/NAME.816` first: one `FS_INFO` in place of five. If it isn't a
program there, the search runs as before, from the current folder. So a `DIR.816` in the current folder no longer
takes the place of DIR (as it couldn't when DIR was a built-in, to 2.7), and still runs by its own name, `DIR.816`;
with the system's `DIR.816` gone, `DIR` finds the current folder's. A path is taken as it is, as before. The shell's
version stays 9: the search for these names is part of the shell 9, which no release has had. `test_oo2_shell`'s
`the_commands_that_are_programs_are_the_systems_first_whatever_the_current_folder_holds` checks both, with copies of
ASM.816 as `DIR.816` and `RENAME.816` in `APPS:/`. The User's Guide says it in chapter 2, "Programs", and chapter 3.

**Measured** (milestone 2's rig and lines, the gate's ooe-6502 build `7fe583e4e`, kit `oo2/0.11`; Return to the
prompt, the median of four runs; main at `3112ef8` against this branch, each with its own card):

| Line typed | Main (the search) | Commands first | Less |
|---|---|---|---|
| `ECHO hi` (built in) | 16.7 ms | 16.5 ms | |
| `DIR` (the root of `SYSTEM:`) | 214 ms | 178 ms | 36 ms |
| `SYSTEM:/System/Commands/DIR.816` (no search) | 180 ms | 180 ms | |
| `MKDIR T1` | 313 ms | 266 ms | 47 ms |
| `COPY F/A.TXT C1.TXT` | 772 ms | 733 ms | 39 ms |
| `DELETE C1.TXT` | 335 ms | 294 ms | 40 ms |
| `RENAME T1 V1` | 413 ms | 366 ms | 47 ms |

So **36-47 ms less** for each, not the 60 estimated: the four lookups that fail cost about 9-12 ms each, not 15. `DIR`
by name is now as quick as by its path. Main's times are a few ms above milestone 2's own (203 ms for `DIR` then),
which ran other lines first on its card; not looked into further.

A measurement, reported, not pinned.

### Milestone 3, as built (`feat/cmds-rest`) ###

- **The programs:** DATE (`date.c`; `TIME.816` the same file again, speaking as TIME by its name), MOUNT (`mount.c`),
  TYPE (`type.c`), INFO (`info.c`), SETTYPE (`settype.c`), KILL (`kill.c`) and the new TREE (`treecmd.c`: `tree.c` is
  COPY's walk), in `oodos2/cmds/`, each with the shell's 1 KB stack, on every card the tests and `make -C oodos2 card`
  make. Their code is `cmds.c`'s as it was, their forms and messages too. `self.c` says the name a program was
  started by (`started_as()`, from its `PROC_LIST` entry), for DATE/TIME and MOVE/RENAME, which used to have it
  inline. No interface grew.
- **The shell 10.** Its built-ins are the 11 of section 3 (12 names, with CLEAR): BUFFER, CD, CLEAR, CLS, ECHO, EXIT,
  FG, JOBS, MONITOR, REBOOT, STATUS, VER. `cmds.c`'s table of the commands that are programs, which the shell looks
  for in `SYSTEM:/System/Commands` first and the docs check holds to chapter 3, gained DATE, INFO, KILL, MOUNT,
  SETTYPE, TIME, TREE and TYPE. Its 4 KB buffer went with TYPE (CD's is a path's 256 bytes).
- **HELP** isn't this milestone's (help-system milestone 1 built it from the User's Guide): no `.HELP` files. Each
  moved command's entry still makes its page, and TREE's entry makes TREE's (`HELP TREE`, checked).
- **TYPE and INFO take a pattern** (files.h's): TYPE shows each matching file under its path, a line of its own, and
  passes over the folders it matches; INFO says each match in turn. **Break ends TYPE, not the shell** (checked: the
  shell says `TYPE: ended by Break` and goes on, where Break during the built-in TYPE was Break to the shell, which
  started it again).
- **TREE** as section 4 drew it; `-F` adds each folder's files among its folders, `NAME (n bytes)`. It reads one
  entry ahead in each folder to know the last (a first pass that counted them cost a third of its time, measured:
  570 ms against 394 for the test card's `SYSTEM:/`), keeping the entry read ahead a level in a pool of names, so its
  walk is tables, not recursion on the 1 KB stack. 24 levels below the path are drawn; a folder deeper is drawn,
  said (`too many levels down to draw here (TREE it alone)`) and not entered. A bundle is a folder to it.
- **KILL as a program** keeps the built-in's output: its parent (the shell that runs it) is refused with
  `an argument is out of range`, as the kernel refused the built-in for the shell's own ID, and its own ID, free when
  the line was typed, is `not found`, as it was (the jobs suite's `KILL 3` after its job had gone found this: KILL
  itself had become process 3).
- **What changed for a user:** these commands need `SYSTEM:` (the shell mounts it again by itself at the next
  prompt); they can run with `&`; Break ends one of them, not the shell; TYPE and INFO take patterns; TREE is new;
  each takes 100-120 ms longer (below); VER says the shell 10. Startup's MOUNTs run as before (the test card's
  Startup mounts `APPS:` with the program).
- **Tests:** the shell's suite passes with two expectations changed: VER's 10, and HELP PATTERNS's first line, which
  is the User's Guide's (it names INFO and TYPE now). New cases: TREE (drawn, `-F`, by default the current folder, a
  path, a file, a missing path, a bad switch, 26 levels), TYPE's and INFO's patterns, Break in TYPE, KILL of the shell,
  HELP TREE, and every moved command without `SYSTEM:`. The jobs, redirection, CP/M, Basic and D-Flat suites, which
  type MOUNT, TYPE, INFO and KILL, pass unchanged.

**Measured** (the rig of section 6, the gate's ooe-6502 build `7fe583e4e`, kit `oo2/0.11`, test card `syscard.img`;
Return to the prompt, the median of four runs; main at `6065e7c` against this branch, each with its own card):

| Line typed | Built in (main) | The program | More |
|---|---|---|---|
| `ECHO hi` (still built in) | 16.4 ms | 16.3 ms | |
| `DATE` | 20.8 ms | 136 ms | 116 ms |
| `TIME` | 18.7 ms | 130 ms | 111 ms |
| `SYSTEM:/System/Commands/DATE.816` (no search) | | 139 ms | |
| `MOUNT` (two volumes) | 72.2 ms | 172 ms | 99 ms |
| `TYPE T.TXT` (17 bytes) | 62.9 ms | 177 ms | 114 ms |
| `INFO T.TXT` | 97.6 ms | 199 ms | 102 ms |
| `SETTYPE T.TXT TEXT` | 48.0 ms | 163 ms | 115 ms |
| `KILL 99` (none) | 19.0 ms | 134 ms | 115 ms |
| `TREE` (the test card's `SYSTEM:/`, 4 folders) | | 394 ms | |
| `TREE -F` (the same, 21 files) | | 579 ms | |

So **about 100-115 ms more a command**, the cost commands-first left (the program's load and start; the search is
one `FS_INFO`). A Startup line `MOUNT` costs the same 100 ms more at the boot. On the card `make -C oodos2 card`
makes, `TREE` of `SYSTEM:/` took 700 ms and `TREE /System -F` (46 lines) 850 ms, most of it COM1's 19,200 baud.

**Sizes** (pages as the loader gives them: each segment group rounded up to 256 bytes):

| | File | Code | Library code | Constants, data and BSS | Pages in use |
|---|---|---|---|---|---|
| The shell 9 (main) | 40,539 | 28,782, 113 | 765, 3 | 22,207, 87 | 203 |
| The shell 10 | 31,828 | 22,796, 90 | 765, 3 | 17,134, 67 | **160** |
| DATE (and TIME) | 7,789 | 5,021, 20 | 564, 3 | 3,022, 12 | 35 |
| MOUNT | 7,732 | 4,761, 19 | 564, 3 | 1,671, 7 | 29 |
| TYPE | 10,644 | 7,615, 30 | 611, 3 | 7,656, 30 | 63 |
| INFO | 11,115 | 7,705, 31 | 611, 3 | 3,771, 15 | 49 |
| SETTYPE | 5,459 | 3,231, 13 | 564, 3 | 1,664, 7 | 23 |
| KILL | 5,751 | 3,621, 15 | 503, 2 | 2,845, 12 | 29 |
| TREE | 12,357 | 8,648, 34 | 611, 3 | 11,431, 45 | 82 |

**The shell is 43 pages (11 KB) smaller in use** than the shell 9, 79 pages (20 KB) smaller than 2.8 beta's before
milestone 2 (239); section 6 estimated 160-169. TREE's data is mostly its pool of names read ahead (6.4 KB, 25 levels of
256 bytes); TYPE's its 4 KB buffer; DATE's and KILL's the process list (64 entries). MOVE is 37 bytes larger, for
`self.c`'s name test. A program is in memory only while it runs. **On the card** the eight new files take 68,636 bytes
(TIME.816 a second copy of DATE's), the shell 8,711 fewer; `SYSTEM.OOF` (2 MB) has 593 KB free where main's has 671
(78 KB more in use, by its blocks). **The stacks** (painted before each command and read after, a scratch test): the
deepest each used was 73 bytes (SETTYPE) to 158 (TYPE of a pattern) of the 1,024; TREE 26 levels deep, 105.

**Left out:** nothing of the milestone but the `.HELP` files (help-system's books do that job). The VER line past
column 80 is 2.9's.

A measurement, reported, not pinned.

### Milestone 4, as built (`feat/zip`) ###

- **The programs:** ZIP (`zip.c`) and UNZIP (`unzip.c`) in `oodos2/cmds/`, each with the shell's 1 KB stack, on every
  card the tests and `make -C oodos2 card` make. Their forms are section 5's: `ZIP archive path... [-0] [-Y]` and
  `UNZIP archive [folder] [-L] [-Y]`. **The shell 11** has them in `cmds.c`'s table of programs; chapter 3 has their
  entries, which make `HELP ZIP` and `HELP UNZIP`. No interface grew.
- **DEFLATE, our own** (`zcodec.h`), as section 5 recommends, written from what RFC 1951 and PKWARE's format note say
  the formats are: `inflate.c` (stored, fixed and dynamic blocks; a 9-bit table for the codes, longer ones a bit at a
  time; a 64 KB window, one bank, so a 32 KB reach back from anywhere in it), `deflate.c` (a 64 KB ring of input, a
  12-bit hash of three bytes, chains reaching back 8 KB, 32 candidates or 8 once a match of 8 is held, a match of 64
  ending the search, lazy matching; each block of up to 4,096 symbols written stored, with the fixed codes or with
  its own, whichever is smallest, its own lengths limited to 15 bits). 8,192 symbols a block made text under 0.5%
  smaller and didn't fit the data bank. `ztables.c` holds the format's length and distance tables.
- **The hot loops in assembly:** `zcrc.s` (CRC-32, a table split into its words, made at assembly time, as
  `fs/crc.s`), `zinf.s` (a block's codes: the bit reader, the table decode, the copy by MVN in the window's bank) and
  `zdef.s` (the match search, which tests two bytes at the best length first; the hash chains; the bit writer and a
  block's symbols put out). `zcore.c` is the same in C, which the host's tests build. `oodos2/lib`'s Makefile and
  `oocc.sh prog816` take a `.s` among a program's sources.
- **The extra field `$4F4F`, checked:** the format note's lists of extra-field IDs (PKWARE's own, its section 4.5.2,
  and the third parties', 4.6.1; APPNOTE 6.3.11 of 2026-11-06) don't use `$4F4F`; the nearest is `$4F4C` (Xceed's
  original location field). The ID isn't registered with PKWARE; the note invites registrations, which is the
  owner's to decide. Its bytes are section 5's: a version (1), the type, the creator and the flags.
- **Names, found on the way:** macOS's `ditto` (checked on macdev) writes UTF-8 names without the format's flag for
  them, and decomposed (an `e` with the accent after it). UNZIP reads a name without the flag as UTF-8 when it is
  UTF-8 and the archive's system isn't MS-DOS, else as code page 437, as section 5 has it; a flagged name, or one with
  Info-ZIP's Unicode path field whose CRC matches, is UTF-8. Accents after a letter are composed to Latin-1.
- **What a user would notice:** ZIP and UNZIP are new; VER says the shell 11; `HELP ZIP` and `HELP UNZIP`. A folder
  zipped on the OO-2 opens on a Mac, and one made on a Mac expands here without its `__MACOSX`. A bundle zipped and
  unzipped on the OO-2 is a bundle again. ZIP is slow on text (6 KB a second, below); `-0` stores at 33.
- **In the Mac app** (ooe-6502 `c736636`, Release, on macdev, typed on the OO-2's own keyboard by XCUITest; a card
  from this branch with an OOFS image on its FAT side mounted as `X:`): `SYSTEM:/Demos` and the bundle `EDIT.APP`
  zipped (16 files, 443,324 bytes into 172,074, in about 87 s of the app's time); the card the app wrote back, its
  archive read by macOS: `unzip -t` found no errors and `ditto -x -k` expanded it, `EDIT.APP`'s four files byte for
  byte the card's. An archive `ditto -c -k --sequesterRsrc --keepParent` made of a Mac folder (data descriptors, a
  `__MACOSX` folder, a decomposed name without the flag) unzipped on the OO-2: `Café.txt`, `noise.bin` and
  `notes/readme.txt` as the Mac had them, no `__MACOSX`; and `EDIT.APP` unzipped from the OO-2's archive a bundle
  again. The screen draws the name's `é` (Latin-1's `$E9`) as code page 437's glyph for that byte, a theta (TREE's
  and TYPE's screenshots): the console's font, not UNZIP's; the name on the volume is right (read back by `oofs`).
- **Tests:** `test_oo2_zip`. On the host, `zip_host.py` builds the codec with `zcore.c` (`zhost`) and runs it against
  Python's zlib both ways: 17 inputs (empty, a byte, runs, 200 KB of zeros, incompressible, text, matches reaching
  back 32 KB and exactly 32 KB, the ring's turn, SHELL.816), zlib's streams at ten levels, windows and strategies,
  damaged and cut streams refused. On the emulator, `zipcard.img` with `ZIPS.IMG` (`progs/mkzips.py`): a folder with a
  bundle, a locked and hidden file, an empty file, noise and `Café Menu.txt` zipped, the archive read by `zipfile`
  (`zip_check.py`: bytes, CRCs, dates, the UTF-8 flag, made by MS-DOS, the attributes and `$4F4F`) and unzipped back
  the same (bytes, type, creator, flags and dates, by `oofs`), the bundle then run; Python's archives (folders, a
  stored entry, a flagged name and one in code page 437; data descriptors; a Mac's, with `__MACOSX`, a decomposed
  name and an unflagged UTF-8 one; 200 KB at level 9 with matches 32 KB back) unzipped to what the host says they
  hold; `EVIL.ZIP`'s `/`, `SYSTEM:`, `../` and `a/../../` refused with the rest expanded; a damaged entry said; `-L`;
  `-0`; both questions and `-Y`; the 100 KB text, timed.

**Measured** (the gate's ooe-6502 build `7fe583e4e`, kit `oo2/0.11`, `zipcard.img`; Return to the prompt, the
machine's own time; a 100,000-byte text made of the User's Guide, on an OOFS volume of 1 KB blocks):

| | Time | Speed |
|---|---|---|
| `ZIP` the text (an archive of 35,370 bytes) | 16.1 s | 6.1 KB/s |
| `ZIP -0` (stored) | 3.0 s | 33 KB/s |
| `UNZIP` it | 4.3 s | 23 KB/s |
| `UNZIP` 270 KB of Python's (level 9) | 10.0 s | 27 KB/s |

ZIP's time, by where the CPU was (sampled every 997 cycles): the match search 37% (most of it passing over
candidates), the chains 10%, the parse in C 10%, the rest of the C (blocks, codes, counting) 10%, the bit writer and
the symbols put out 7%, CRC-32 3%, the kernel and the card 23%. The same ZIP with `zcore.c` in place of the assembly took 30.5 s: the assembly
halves it. A chain of 8 (`GOOD` 4) took 13.6 s and made the text 5% larger; 16, 1.5% larger. Section 5's 15-25 KB a
second was an estimate for a parse in assembly too; this one is in C. UNZIP's: the kernel and the card 39%, CRC-32
14%, `zinf.s` 31%, `inflate.c` 11%.

**Compression** against zlib at level 6 (raw DEFLATE, 32 KB window; ours, 8 KB):

| File | Bytes | Ours | zlib -6 | Ours / zlib |
|---|---|---|---|---|
| the 100 KB text | 100,000 | 35,228 | 32,118 | 110% |
| SHELL.816 | 31,850 | 14,212 | 14,430 | 98.5% |
| `shell-programs.md` | 62,072 | 25,668 | 23,152 | 111% |
| `03-commands.md` | 36,117 | 12,314 | 11,543 | 107% |
| `deflate.c` | 14,613 | 4,796 | 4,716 | 102% |

**Memory in use** while each runs (STATUS's free memory a second into a job, against before): **ZIP 159 KB** (its
program 314 pages, 78 KB, most of it the data bank's chains, symbols and buffers; the 64 KB ring, a bank; the central
directory's first 16 KB block); **UNZIP 100 KB** (141 pages, 35 KB; the 64 KB window). Section 5's estimates, 50 and
40 KB, counted the codec's buffers only.

**Sizes** (pages as the loader gives them):

| | File | Code | Library code | Constants, data and BSS | Pages in use |
|---|---|---|---|---|---|
| ZIP | 33,080 | 23,782, 93 | 715, 3 | 55,664, 218 | 314 |
| UNZIP | 30,723 | 20,904, 82 | 929, 4 | 13,836, 55 | 141 |

Of the code, the codec: `deflate.c` 7,420 and `zdef.s` 842; `inflate.c` 3,470 and `zinf.s` 1,047; `zcrc.s` 137 (and
its 1 KB table); section 5 estimated 10-14 KB both ways. **On the card** the two files take 63,803 bytes; `SYSTEM.OOF`
(2 MB) has 503 KB free where main's (`fb7d0b9`) has 570.

**Left out:** reading a Mac's type and creator out of `__MACOSX` (section 5: later), the attribute stream (question
10), ZIP64, encryption and archives on many disks (UNZIP says so). ZIP's speed is as measured above; a faster parse
would be the parse loop in assembly too.

A measurement, reported, not pinned.
