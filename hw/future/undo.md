# Undo and redo in D-Flat's edit box #

A design for undo and redo of many steps in D-Flat's edit box on the OO-2, for EDIT and the BASIC IDE. **Built**
(the owner approved writing it, 2026-12-10, and decided it the same day: section 7; milestones 1 and 2 built together
on `feat/undo`, for OODOS 2.7: [section 8](#8-as-built)). Each section gives its
recommendation first; the questions are at the end.

Written 2026-12-10 against oodos `main` at `63fd921` (OODOS 2.6: D-Flat in `oodos2/dflat`, EDIT 1.0 in
`oodos2/edit`), oobasic `main` at `4077efd` (the IDE in `ide/basic.c`, milestone 4) and oocc at the test pin
`a06ad0a` (code segments `CODE5` to `CODE14`). The figures were measured on a scratch prototype, not committed
([below](#how-the-figures-were-measured)).

**The short version.**

- **Every change can be undone and redone**, step by step, back to when the document was opened: typing, Backspace
  and Del, Enter, paste, cut, delete and clear, Replace, Paragraph, and the IDE's sort, Renumber and auto numbers.
  Typing is grouped **by word**. The cursor and the marked block come back as they were.
- **Keys:** Ctrl+Z and Ctrl+Y, and Alt+Backspace and Shift+Alt+Backspace, in both programs. No clash.
- **How:** a log of changes in the edit box, in D-Flat (MIT), one per document: each record says where the text
  changed and holds only the bytes the change took out. A new file, `undo.c`, in a code segment of its own
  (`CODE5`), so no full bank grows by more than a few hundred bytes. EDIT's GPL code changes by a menu item and two
  lines.
- **Limits:** 64 KB of log and 1,000 steps per document; at the limit, the oldest steps go.
- **Cost:** about 825 machine cycles (0.08 ms) more for a key typed inside a word, about 1,400 (0.14 ms) on average
  over ordinary text, against about 20 ms the edit box spends on a key today. Up to 64 KB more of the heap per
  document, and about 9 KB more code.

## Today ##

- D-Flat 20's edit box keeps one buffer, `DeletedText`, in each window. `DeleteTextCmd` and `ClearCmd` fill it
  (`SaveDeletedText`) whenever a marked block is deleted: by Del, Cut, Clear, or typing over a block. `UndoCmd` pastes
  it at the **cursor**, wherever that is now, and frees it. So there is one level, of block deletions only, put back
  in the wrong place if the cursor has moved. After Clear (which leaves a block's line ends), Undo puts the whole
  block back, its line ends too, so the lines are doubled.
- Typing, Backspace and Del on a character, Enter, paste, Replace and Paragraph aren't undone at all, nor are the
  IDE's sort, Renumber and auto numbers.
- **EDIT** binds Undo to Ctrl+Z (`menus.c`; Alt+Backspace only under `HOOKKEYB`, which is off) and enables it when
  `DeletedText` isn't empty (`PrepEditMenu`). Its help says Ctrl+Z, "alias Alt-BackSpace", but Alt+Backspace does
  nothing in EDIT today: the edit box passes Alt keys on, and no menu item has it.
- **The IDE** binds Undo to Alt+Backspace, always enabled (its Edit menu has no prepare function), and its help says
  "Edit, Undo (Alt+Backspace)".

## 1. What a user gets ##

**Undo** takes back the last step; pressed again, the one before, and so on back to the document as it was opened
(or to the limit). **Redo** makes again what Undo took back, in order. A new change after an Undo ends the redo: the
steps undone can't be redone after that.

**What is a step:**

| Change | Steps |
|---|---|
| Typing | **one a word** (below) |
| Backspace, Del | one for a run of them at one place; a marked block deleted, one |
| Enter | ends the word it follows, in the same step |
| Paste | one |
| Cut, Edit's Delete, Clear | one |
| Typing over a marked block | the block's deletion and the word typed, one |
| Replace, one at a time | one a replacement |
| Replace, "replace every match" | **one for the lot** |
| Paragraph | one |
| Tab (spaces or EDIT's tab) | one, with the word it ends |
| IDE: the sort on Save and Run | one, if it moved anything |
| IDE: Renumber | one |
| IDE: Enter with Auto numbers | one: the line end and the new number together |

**Typing is grouped by word: recommended.** A step is a word and the blanks after it; the next step starts with the
first key that isn't a blank after a blank, or the first key of a new line (Enter ends the step it is typed in).
Moving the cursor (a cursor key, a click) or changing what kind of thing is being done (typing, then Backspace) ends
a step too.

| Grouping | For | Against |
|---|---|---|
| **By word** | Undo takes back about what a slip costs; a sentence is a few presses; it doesn't depend on time, so tests can check it exactly | more steps for the same typing, so the limit is reached sooner (about 1,000 words, below) |
| By line | fewer steps; the 1,000 last longer | a long line is lost at once; Undo after a typo takes the whole line |
| By a pause (say 1 s) | follows how people type | depends on time, so a test's result depends on how fast it types; on the machine a key already takes about 20 ms, so pauses are uneven; it needs the clock read at each key |

**The cursor and the block.** Undo puts the cursor, and the marked block if there was one, where they were before
the step, and scrolls only if that place is off the screen. Redo puts the cursor at the end of what it made again,
with no block.

**At the limit** (64 KB of log or 1,000 steps a document, [section 3](#the-limits)), the oldest steps are dropped,
silently, a hundred or so at a time ([section 4](#cost-per-key)). The user sees only that Undo stops sooner. A
single change can always be undone, even one as large as the whole text (65,000 bytes, D-Flat's most). The one
exception: a step made of several changes that together outgrow the log (selecting all of a 65,000-byte text and
typing over it) can't be undone; the history is cleared and the edit box beeps.

**Save keeps the history.** After Save (or Save As) the user can still undo past it. The changed mark (EDIT's `*`,
and the question on New, Open and Exit) follows the text: undone back to the state last saved, the text counts as
unchanged; one more Undo or Redo and it is changed again. Opening a file, New, and anything that sets the whole text
(`SETTEXT`, `CLEARTEXT`) start a new, empty history.

**Per document.** Each edit box has its own history: in EDIT each window's, and Undo in one window never touches
another. A window's history goes when it closes. The clipboard stays shared, as it is. The one-line boxes in
dialogs (Find's text, file names) don't record: recommended, as they are short, and Esc already takes a dialog back.
EDIT's viewer mode (`-R`) records nothing, so Undo and Redo are dim.

## 2. Keys and menus ##

**Recommended: all four keys in both programs, handled by the edit box itself,** so DFEDIT and any later D-Flat
program get them too:

| Key | Does |
|---|---|
| Ctrl+Z | Undo |
| Ctrl+Y | Redo |
| Alt+Backspace | Undo (D-Flat's own key for it) |
| Shift+Alt+Backspace | Redo |

**Clashes: none.** Checked in the code at the commits above:
- **EDIT:** Ctrl+Z is already Undo. Ctrl+Y does nothing today: none of EDIT's menus has it, `edit.c` handles no
  Ctrl+letter key itself, and our D-Flat's edit box drops control characters it doesn't know (`KeyTyped`). The
  question of Ctrl+Y as a delete-line key (a WordStar habit) doesn't arise: neither our D-Flat nor our EDIT has any
  WordStar keys. Alt+Backspace does nothing in EDIT today (above), so it is free.
- **The IDE:** Ctrl+Z and Ctrl+Y do nothing today; its own keys are Ctrl+N, O, S, F, G, X, C and V (`basic.c`:
  the menus, and `ProgramProc` for Cut, Copy and Paste). Alt+Backspace is its Undo already.
- **D-Flat and the port:** no window class uses Ctrl+Y or Ctrl+Z. The port gives Ctrl+letter as 1-26 (Ctrl+Y 25,
  Ctrl+Z 26), as D-Flat expects.
- **Shift+Alt+Backspace** has no code of its own today: the PC's BIOS gave none, so the port gives Alt+Backspace's
  whether Shift is held or not (and in the IDE today it is Undo). The port gives a new code, `SHIFT_ALT_BS`, in
  `keys.h`, from a value no key gives now (the port's table, `oo2input.c`, is checked against it), and `keys.c` a
  label for it.
- **The Mac app and the web page** are expected to pass Control and Option through as the machine's Ctrl and Alt;
  that wasn't checked here. The app's UI test ([section 5](#5-tests)) is where it is confirmed, Option+Delete
  especially, since macOS gives it a meaning of its own in text fields.

**Why the edit box takes the keys** rather than the menus: a menu item has one accelerator, and four keys are wanted;
the edit box sees a key before the menu bar does, so it can take both pairs; and DFEDIT, which has no Edit menu, gets
them with nothing added. The edit box does nothing with them when it is one line or read-only, so they go on as
before there.

**The menus.** Edit gets "Redo" below "Undo" in both programs. **Recommended: both menus show Ctrl+Z and Ctrl+Y**,
the keys most people know (D-Flat shows any Ctrl+letter key by itself); the help's key pages list Alt+Backspace and
Shift+Alt+Backspace beside them. The IDE's menu shows Alt+Backspace for Undo today: it would change. If the owner
would rather the IDE keep D-Flat's keys in its menu (it shows Shift+Del, Ctrl+Ins and Shift+Ins too), it would show
Alt+BS and Shift+Alt+BS instead; the keys work either way.

**Enabled or dim:** Undo is enabled when the document has a step to undo, Redo when it has one to redo, and both are
dim in viewer mode. EDIT's `PrepEditMenu` already sets Undo by `DeletedText`; it would ask `CanUndo` and `CanRedo`
instead. The IDE's Edit menu has no prepare function (every item is always enabled); it gets one for these two items.
D-Flat calls a menu's prepare function before it looks for an accelerator, so a dim item's key beeps from the menu
bar, and the edit box beeps too when there is nothing to undo or redo.

**Found while checking the keys, not changed here:** the port gives Ctrl+Del the same code as Alt+R, and Ctrl+Down
the same as Alt+W. D-Flat's codes are the BIOS's scan codes with the top bit set, and the BIOS's codes for those Ctrl
keys are the same numbers. By reading the code (not tried), Ctrl+Down in EDIT would open the Window menu. It is the
port's, for the owner, separately.

## 3. Design ##

### A log of changes, not snapshots: recommended ###

| | **A log of changes** | Snapshots of the text |
|---|---|---|
| What is kept | for each change: where, how many bytes went in, and the bytes that came out | the whole text, at each step |
| Memory a step | a word typed: 21 bytes; a deletion: 21 bytes more than it deleted | up to 65,000 bytes (the whole text), so 1,000 steps of a long file would be tens of MB |
| Cost a key | a few hundred cycles to note it (measured, [section 4](#cost-per-key)) | a copy of the whole text at each step's start: 65,000 bytes at 7 cycles a byte is about 45 ms, more than a key takes now |
| Undo | puts the bytes back (one move of the text's tail) | swaps in a copy |
| Where it must hook | each place that changes the text (about a dozen) | each step's start only |

The snapshots would need far less code at the hooks, but they cost the memory and the time on exactly the documents
where Undo matters, the long ones. The log is recommended. For the few changes that rewrite most of the text (the
IDE's sort and Renumber, Replace All), the log takes one record of what differs, found by comparing the old text with
the new (below), so they don't need snapshots either.

### The log ###

Each document's log is one block of the heap, holding two stacks: **undo records growing up from its start, redo
records growing down from its end.** A record is:

| Bytes | What |
|---|---|
| 2 | where the change was, as an offset into the text (the text is at most 65,000 bytes) |
| 2 | how many bytes the change took out |
| 2 | how many bytes it put in |
| 1 | flags: the record starts a step; its bytes are backwards (a Backspace run) |
| 12 | only on a step's first record: the cursor's line and column, and the marked block's four ends, before the step |
| n | the bytes the change took out |
| 2 | the record's length, so the stack can be walked down from its top |

**Only the bytes taken out are kept.** The bytes a change put in are in the text, so undoing it takes them out of
the text into the redo record, and puts the kept bytes back; redo does the same the other way. So the log holds
each byte once, and typing costs no bytes, only its record's 9 (21 for a step's first). This is what keeps 1,000
steps of typing in about 21 KB.

**Runs grow one record.** A key typed next to the last, in the same step, adds 1 to that record's count; Del adds
its byte at the record's end; overtype both; Backspace adds its byte at the end too and marks the record backwards,
so no bytes move (the bytes are turned round when it is undone). A step can hold several records: Enter with an auto
number, a word wrapped to the next line, EDIT's tabs (D-Flat's `EDITOR` class keeps a tab as one character and fills
it out to the stop with others, which it adds and takes away as the line changes, each a small record).

**What a step is, in the code.** D-Flat's message loop counts each event it takes and each posted message it
dispatches (`UndoSerial`, `message.c`). Everything recorded while one event is handled is one step, however many
messages the edit box sends itself on the way (Backspace is a move and a Del; a Tab is several characters; the IDE's
auto number is Enter and several digits; Cut is a copy and a delete). A record in a later event continues the open
step only if it is the same kind (typing, overtype, Del, Backspace), at the place the run would go on, and, for
typing, not the start of a new word or line. Cursor keys and clicks end the open step (not the move inside
Backspace). This needs no change in the programs.

**The saved state** needs no change in the programs either. The log counts steps applied. EDIT, DFEDIT and the IDE
already clear `TextChanged` when they save, so when a change comes, or an Undo or Redo, and `TextChanged` is clear,
the log notes the count as the saved one first. After an Undo or Redo the edit box sets `TextChanged` to whether the
count differs from it. A saved state that the log has dropped, or that was in a redo branch a new change ended, can't
be reached again, so the text stays changed.

### Where it lives ###

**In D-Flat (`oodos2/dflat`, MIT): recommended.** EDIT and the IDE both use D-Flat's edit box, and nearly every
change to the text is made in D-Flat's own code (`editbox.c`, `clipbord.c`, `search.c`), so both get it with
almost nothing in their own code.

- **`undo.c`, new**: the log, recording, Undo, Redo, the step rules, the limits. In a code segment of its own,
  `CODE5` (below).
- **`dflat.h`**: the window's `DeletedText` and `DeletedLength` give way to one pointer to the log (it is made at
  the first change, so a window that never changes text costs only the pointer). The calls: `UndoChange` (a change
  about to be made), `UndoBreak` (end the open step), `UndoClear`, `CanUndo`, `CanRedo`, and `UndoSetText` (below).
- **`commands.h`**: `ID_REDO`, after the last command, so no other command's number moves.
- **`keys.h`, `keys.c`, `port/oo2input.c`**: `SHIFT_ALT_BS`, its label, and the port giving it.

**EDIT's code (GPL) changes as little as can be:**
- `menus.c`: a Redo item, Ctrl+Y;
- `edit.c`: `PrepEditMenu` asks `CanUndo` and `CanRedo` (two lines in place of one);
- `edit.txt`, its help: the Undo page and the key pages say what Undo and Redo do now. That page already gives the
  wrong keys (Undo "Ctrl+U", Copy "Ctrl+K"), and lists Ctrl+P, which our D-Flat doesn't have; those would be put
  right in the same change.

Nothing else in EDIT: it handles Cut, Paste, Find and Replace by calling D-Flat's functions (`CopyToClipboard`,
`PasteFromClipboard`, `ReplaceText`), which record themselves, and Undo and Redo reach the edit box through EDIT's
procedure's default.

**The IDE (oobasic, MIT)** changes:
- `basic.c`'s menu: Redo, and the keys shown (section 2); a prepare function for Undo and Redo;
- the sort and Renumber set the new text by `UndoSetText` rather than `SETTEXT` (which starts a new history);
- `help.txt`'s Undo page and key pages.

### How each path records itself ###

Each call is made just **before** the change, while the bytes it takes out are still in the text.

| Path | Where | Records |
|---|---|---|
| A key typed (insert) | `editbox.c` `KeyTyped`, before its `memmove`; and the line end it adds at the text's end | in: 1 |
| A key typed (overtype) | `KeyTyped`, before `*currchar = c` | out 1, in 1 |
| Del on a character | `DelKey`, before its `strcpy` | out 1 (Del), or Backspace's kind when `DoKeyStroke`'s `RUBOUT` is under way |
| A block deleted (Del, Cut, Edit Delete, typing over it) | `DeleteTextCmd`, where `SaveDeletedText` was | out: the block |
| Clear | `ClearCmd`, where `SaveDeletedText` was | out: the block; in: its line ends |
| Paragraph | `ParagraphCmd`, once, before it rewrites | out and in: the paragraph (its length doesn't change) |
| Paste | `clipbord.c` `PasteText` | in: the clipboard's bytes |
| Replace, one at a time | `search.c` `replacetext` | out: the match; in: the replacement |
| Replace All | `search.c` `SearchTextBox`, around its loop | one record of what differs (below) |
| The IDE's sort and Renumber | `UndoSetText`, from `basic.c` | one record of what differs |
| Auto numbers, word wrap, EDIT's tabs | through the paths above, inside one event | (one step) |
| Open, New, `SETTEXT`, `CLEARTEXT`, closing | `editbox.c`'s messages | the history cleared |
| Undo, Redo | `ID_UNDO`, `ID_REDO` in `CommandMsg`; the keys in `KeyboardMsg` | |

**What differs.** For a change to the whole text, the log compares the old text with the new from both ends and keeps
one record of the middle that differs: the old middle's bytes, and the new middle's length. A sort that moved one
line costs the lines between its old and new places; a Renumber, most of the program. Replace All copies the text
once before its loop (one heap object, freed after) and makes the record after it, the matches themselves not
recorded; so however many matches, it is one record no larger than the text.

### The limits ###

**Recommended: 64 KB of log and 1,000 steps per document, whichever comes first.**

- **64 KB** (65,529 bytes, the largest object oocc's heap gives): the text is at most 65,000 bytes (`MAXTEXTLEN`), so
  the log can always hold one change as large as the whole text (a select-all and Delete, a Renumber), which a smaller
  log couldn't. It is one heap object, as the text is. The log starts empty and is grown by doubling, from 1 KB.
- **1,000 steps**: by word, 1,000 steps is about 1,000 words, three or four pages of typing, in about 21 KB of log.
  It bounds a long typing session's log well below 64 KB, and the 64 KB is what bounds deletions. 100 steps (the
  brief's example) is about a paragraph of words, too few once typing is grouped by word; by line it would be about
  right.
- **Dropping:** when either limit is reached, the oldest steps go until there are at most 900 and a quarter of the
  64 KB is free. So the history keeps between 900 and 1,000 steps at the step limit, and the move that drops them
  (the rest of the log moved down) comes once in a hundred steps or 16 KB, not at every step.

## 4. Memory and cost ##

### Memory: the CPU's RAM ###

| What | Memory | Added or in use |
|---|---|---|
| A document's log, at the limit | heap (OODOS's pages, banks 3 on) | **added**: up to 65,529 bytes a document; 0 until its first change |
| A document's log, typing only | heap | **added**: about 21 bytes a word, so about 21 KB at 1,000 steps |
| The log's own state | heap | **added**: about 24 bytes a document with a log |
| The window's pointer to it | heap, in each window | **added** 4 bytes, and `DeletedText`'s 4 and `DeletedLength`'s 2 **freed**: 2 bytes less a window |
| D-Flat's one-level buffer | heap | **freed**: today up to the size of the last block deleted, held until Undo or close |
| Replace All's copy | heap | **added** while it runs: the text's size, then freed |
| `UndoSerial` and the step flags | the data segment | **added**: about 8 bytes |
| EDIT's Redo item, the label | the data segment | **added**: about 40 bytes (EDIT's is at 40.4 KB of 64 KB **in use today**) |

A program has about 15 MB of the CPU's RAM. At the limit, ten EDIT windows of large files would add 640 KB of logs,
beside their texts (up to 65,000 bytes each, **in use today**).

### Code: which bank ###

Measured from the prototype, compiled by oocc at the pin (`-O`, the large model), as `.o` segment sizes:

| What | Segment | Bytes **added** | Room there **today** (EDIT / IDE) |
|---|---|---|---|
| `undo.c`: the log, Undo, Redo, the rules | `CODE5`, new | 8,800 (the prototype; it could be trimmed) | a segment of its own |
| the hooks in `editbox.c` (and `SaveDeletedText` gone) | `CODE3` | 651 | 5.7 KB / 5.9 KB |
| `clipbord.c`, `search.c` | `CODE3` | 145 and 84, and about 100 for Replace All's copy | (as above) |
| `message.c`'s count | `CODE2` | 20 | 8.1 KB / about 8 KB |
| the port's key | `CODE` | about 30 | 31 KB / 15.9 KB |
| EDIT's `PrepEditMenu`; the IDE's prepare function | `CODE` | about 40; about 150 | (as above) |

**`undo.c` goes in `CODE5`: recommended.** D-Flat's banks are nearly full (`CODE3`, where the edit box is, has
5.7 KB free in EDIT), so 9 KB of new code can't go in any of them. oocc's oodos target has `CODE5` to `CODE14` since
the pin, each segment taking only its own pages in memory (9 KB of code is 36 pages) and its own bytes on the card. A
program then has seven segments of the sixteen a `.816` may have. `CODE3` keeps about 4.8 KB free in EDIT after the
hooks.

**If it didn't fit:** the program's own `CODE` would take it (EDIT has 31 KB free there, DFEDIT 41 KB, the IDE about
15.9 KB, which would leave the IDE about 7 KB for its own growth). That is the fallback, not the recommendation.

On the card, `COMMAND.816` grows by about 10 KB in each program (code and its relocations).

### Cost per key ###

Measured on the prototype ([below](#how-the-figures-were-measured)): CPU cycles **added** by recording, as oocc
compiles it, with the OO-2's 65C816 at 10.23 MHz and no wait states counted.

| Key | Cycles **added** | Time |
|---|---|---|
| a key typed inside a word (the run's record grows) | 825 | 0.08 ms |
| a word's first key (a step starts: a record and the cursor's place written) | about 3,570 | 0.35 ms |
| typing ordinary text, on average (2,000 keys of words and blanks, 417 steps) | 1,398 | 0.14 ms |
| Backspace in a run | 2,225 | 0.22 ms |

To that add some 50 cycles at the call (working out the offset) and an increment of the event count per message.
Backspace's figure is the prototype's general path; the short path typing has would bring it near typing's.

**Against today:** the edit box takes about 50 keys a second as the IDE's tests type (554 in 11.0 s of the machine's
time, oobasic's `docs/basic-ide.md`), about 20 ms a key. Recording adds 0.4% for a key inside a word, 0.7% on average
and under 2% at a word's start. EDIT's own per-key cost is under a separate investigation; recording is independent
of it and adds the same.

**Not per key, but now and then:**
- the log doubling: seven times in a document's life, the last copying 32 KB (about 22 ms);
- dropping old steps at the limit: once in about 100 steps or 16 KB, moving at most 48 KB (memmove is 7 cycles a
  byte: about 33 ms);
- Undo or Redo of a step: in the prototype about 60,000 cycles (6 ms) for a 2 KB text, most of it finding the text's
  length and moving its tail, which grow with the text; then the edit box's own rebuild of its line table and repaint,
  the same as after a paste;
- Replace All's copy: the text's size at 7 cycles a byte, at most about 45 ms, once a Replace All.

### How the figures were measured ###

A scratch prototype of `undo.c` (not committed): the log, recording with the step rules, Undo, Redo and
`UndoSetText`, and the hooks above in copies of `editbox.c`, `clipbord.c`, `search.c` and `message.c`. Compiled by
oocc at `a06ad0a` (`cl65 -t oodos -O`, `--code-name CODE5` and `CODE3`) for the sizes, against the same files
unchanged. For the cycles, a bench in C typed 2,000 keys of "the quick brown fox ..." into a window's text, calling
the recorder as `KeyTyped` would, then Backspace 2,000 times, each against the same loop calling an empty function;
linked flat with oocc's `oodos.lib` and run on ooe-6502's 65816 core (`components/cpu65816`) over flat memory,
counting cycles between marks. It also undid all 417 steps (the text empty again) and redid them (the text
byte for byte as typed). A measurement, reported, not pinned.

## 5. Tests ##

**Headless**, in the suites that already drive these programs:

- **A host test of the log** (`test/oo2/host`, compiled for the host, the record fields kept at 16 bits): seeded
  random runs of typing, overtype, Del, Backspace, pastes, block deletes and whole-text changes; after each, Undo to
  the start (the text equal to the start's at each step back), Redo to the end (equal at each step on), and a change
  after some Undos ends the redo. The limits: the 1,000th step and the 64 KB, the oldest dropped by the batch, a
  65,000-byte change still undone, and an oversized step clearing the history. The seed printed, so a failure can be
  run again.
- **`test_oo2_dflat`, DFEDIT** (no Edit menu, so the keys alone): "one two three" typed, Ctrl+Z twice leaves "one ",
  Ctrl+Y twice gives it back; Alt+Backspace and Shift+Alt+Backspace the same; the cursor's cell after each.
- **`test_oo2_dflat`, EDIT:**
  - Backspace and Del runs, each one step; Enter ending a step; typing over a marked block, one step, Undo bringing
    the block back marked;
  - Cut, Paste, Edit Delete, Clear and Paragraph, each one step, the text and the cursor (the status line's line
    and column) after Undo and Redo;
  - Replace with "replace every match": one Undo brings back every match;
  - the changed mark: a line typed, Ctrl+S, a word typed (`*`), Ctrl+Z (no `*`), Ctrl+Z (`*`), Ctrl+Y (no `*`); Alt+X
    then asks nothing; the file's bytes by `oofs`;
  - two windows: Undo in one leaves the other as it was;
  - the menu: Edit's Undo and Redo dim (their cells' colour) with nothing to undo or redo, enabled after; viewer
    mode (`-R`): both dim, Ctrl+Z changes nothing;
  - the limit: a 40 KB file opened, all of it cut (one step of 40 KB), pasted (one), cut again: the first cut is
    dropped to make room; Undo twice gives the text, then empty; a third Undo changes nothing.
- **oobasic's `ob_ide`:** a program typed out of order, saved (sorted), Ctrl+Z gives the order typed back, Ctrl+Y
  the sorted; Renumber, then Undo and Redo, the text equal to before and after; Enter with Auto numbers, one Undo
  taking back the line end and the number; Ctrl+Z and Alt+Backspace both undoing; the menu's Undo and Redo dim and
  enabled.

**In the Mac app (oocs `docs/releases.md`, step 6), on the release candidate:** in EDIT and in the IDE, through the
app's window with real keys and mouse: a line typed, Ctrl+Z and Ctrl+Y, then Option+Delete and Shift+Option+Delete
(Alt+Backspace and Shift+Alt+Backspace on the Mac's keyboard), after a mouse move and after a click; Edit, Undo and
Edit, Redo from the menu by the mouse. The screen checked after each, a screenshot of each step, and each Undo and
Redo key timed against the same limit as a key. This is where Control+Z, Control+Y and Option+Delete are shown to
reach the machine rather than macOS. Then the owner tries it (step 7).

## 6. Milestones ##

| # | Branch | What | Repo |
|---|---|---|---|
| 1 | `feat/undo` | D-Flat: `undo.c` in `CODE5`, the hooks, `ID_REDO`, the keys and the port's `SHIFT_ALT_BS`; the host test; DFEDIT's cases; `dflat.md` | oodos |
| 2 | `feat/edit-undo` | EDIT: the Redo item, `PrepEditMenu`, its help; EDIT's cases; `edit.md` and the user's guide's EDIT chapter | oodos |
| 3 | `feat/ide-undo` | the IDE: the menu and its prepare function, `UndoSetText` for the sort and Renumber, its help; `ob_ide`'s cases; `docs/basic-ide.md` | oobasic, after oodos's pin moves |
| 4 | the release | the Mac app's step for Undo and Redo, then the owner's try | oodos, ooe-6502 |

Milestones 1 and 2 could be one branch; two keep the GPL change on its own, which is easier to read.

## 7. Questions for the owner ##

**Decided (the owner, 2026-12-10):** yes to all ten, as recommended. With one addition on the Mac app's side: the
app maps the Mac's Command shortcuts (Cmd-Z, Cmd-Y and the like) to the machine's Control keys (Ctrl+Z, Ctrl+Y), and
the mapping is configurable in the app's settings. That is ooe-6502's work, not D-Flat's; D-Flat still takes Ctrl+Z
and Ctrl+Y as above. Built after the EDIT speed work merges, for OODOS 2.7.

1. **The design:** a log of changes in D-Flat (MIT), one per document, in a new `CODE5` segment, with EDIT's GPL
   code changed only by its menu item, `PrepEditMenu` and its help? *Recommended: yes.*
2. **Grouping typing:** by word (a word and its blanks; Enter, a cursor move or a click ends a step)? *Recommended:
   by word.* By line or by a pause are the alternatives (section 1).
3. **The limits:** 64 KB of log and 1,000 steps per document, the oldest dropped in batches? *Recommended: yes.*
4. **The keys:** Ctrl+Z, Ctrl+Y, Alt+Backspace and Shift+Alt+Backspace in both programs, taken by the edit box?
   *Recommended: yes.*
5. **The menus show** Ctrl+Z and Ctrl+Y in both, the IDE's Undo changing from Alt+Backspace? *Recommended: yes;* or
   the IDE keeps D-Flat's keys in its menu.
6. **Save keeps the history,** and the changed mark follows the text back to the saved state? *Recommended: yes.*
7. **One-line boxes in dialogs** don't record? *Recommended: yes.*
8. **D-Flat 20's one-level undo goes** (`DeletedText`, `DeletedLength`, `SaveDeletedText`): our D-Flat's own
   fields, in no frozen interface, read outside D-Flat only by EDIT's `PrepEditMenu`, which changes anyway?
   *Recommended: yes.*
9. **Which release:** milestones 1 and 2 in the next OODOS release after they pass, the IDE with its next pin of
   oodos? *Recommended: yes.*
10. **The Ctrl+Del and Ctrl+Down codes** (section 2), found on the way: a separate fix to the port? *Recommended:
    yes, separately, after a look on the machine.*

## 8. As built ##

Milestones 1 and 2 were built together, on `feat/undo`, as above, with these differences:

- **`ID_REDO` is `ID_INPUTTEXT + 64`,** not the number after the last command. EDIT (`ID_CLOSE`) and the IDE
  (`ID_RUN` and nine more) number their own commands from `ID_INPUTTEXT + 1`, so the next number would have been one
  of theirs; 64 leaves them room.
- **`undo.c` is about 11.8 KB in `CODE5`,** not the prototype's 8.8 KB: the saved-state rule, Replace All's hold, the
  limits' batches and the guards round a full log. `CODE5` has room; no full bank grows by more than about 1 KB
  (`CODE3`).
- **Replace All** uses two small functions, `UndoHold` and `UndoHeld`, around `search.c`'s loop: the copy of the text
  before, and one record of what differs after. `UndoSetText` remains for the IDE.
- **A step whose undo leaves no room for its redo** (a change of nearly 64 KB, with other steps in the log) is undone,
  and what there was to redo is let go, rather than the Undo refused.
- **The tests** are in `test_oo2_dflat`: the log's on the host (built from `undo.c` with a small header standing in
  for D-Flat's), and EDIT's on the machine. DFEDIT has no Undo menu, so EDIT's cases cover the library too.

For milestone 3 (the IDE, in oobasic, after its `OODOS_PIN` moves to an oodos with this): the Edit menu's Redo item
and its prepare function's `CanUndo`/`CanRedo`; the menu showing Ctrl+Z, not Alt+Backspace; `UndoSetText` in place of
`SETTEXT` for the sort and Renumber; its help. Its own commands, `ID_INPUTTEXT + 1` to `+ 10`, are clear of `ID_REDO`.
