# The native file system #

The design record for OODOS 2.x's file system: directories, file metadata, application bundles, the layers
between a program and the media, how CP/M volumes are reached, and the Linux FUSE driver that the format is
developed in first. OODOS 1.x's CP/M 3 file system ([hw/oodos.md, "Disk format"](../oodos.md#disk-format)) is
kept unchanged on the OO-1.

Nothing here is built. Each section says what is **decided** (the owner's) and what is **proposed** (a draft for
the owner to decide). The open questions are at the end.

**Revised 2026-12-03:** the owner's decisions of 2026-11-29 (OODOS 2.x is the 65C816's alone; it has no FCB
interface; CP/M volumes are mounted one user area at a time, as mtools and cpmtools reach foreign disks on Linux),
the OO-2 kickoff's ([oo-2's hw/kickoff.md](https://github.com/jeffersonjhunt/oo-2/blob/main/hw/kickoff.md),
2026-12-02), and a new section, [the FUSE driver](#the-fuse-driver), with which development starts. Then the
owner's of 2026-12-03: the name OOFS, its own repository, and the format's sizes, character set and folding
([names](#names), [sizes](#block-and-node-sizes)); and that OOFS's library and FUSE driver deal with OOFS volumes
only, the CP/M driver and the sector cache being OODOS 2.x's ([where it lives](#where-it-lives)).

## Why ##

**Decided (the owner, 2026-11-21): a native file system with directories and file metadata,** for a future GUI. CP/M 3's
flat directory of 8.3 names, sixteen user areas and a few attribute bits can't tell a Finder what a file is, which
application opens it, or what icon to draw. The goal is to get the most out of the 8/16-bit CPUs while giving the
GUI what it needs.

What the GUI asks of a file system, and what it implies:

- **A folder opens fast.** Everything a window draws (name, type, creator, size, date, flags, icon position) is in
  the catalog record, so drawing a folder never opens its files.
- **Lists come sorted.** A catalog ordered by (parent, name) gives a folder's entries in order by walking it: the
  CPU never sorts.
- **Icons by type.** A desktop database maps type and creator to icons; a file carries its own icon only when it
  has a custom one.
- **References survive moves.** Every file has an ID that never changes, so aliases, recent documents and the
  desktop database still find a file after it is renamed or moved.
- **Windows notice change.** A change counter per folder and per volume lets the Finder see with one compare that
  a window is stale.

The precedents: GEOS's file header blocks (icon, type, class, author in a block the directory entry points to),
the classic Mac's catalog with Finder info and its desktop database, RISC OS's file types and application
directories, and GS/OS's ProDOS types with an optional second stream.

**Not chosen: metadata appended to the end of each file** (the owner's first idea, 2026-11-21, as tagged formats
keep it). CP/M has no exact byte length, so the file system would have to hide the trailer from BDOS, which makes it
a second fork stored back to back with the first; an append has to move it; and reading a folder's metadata means a
seek to the end of every file. A tail-tagged layout is kept for the one place it is right: the transfer format
([below](#oo-single-the-transfer-format)).

## The CPUs ##

**Decided (the owner, 2026-11-21): the GUI requires a 65C816.** It is not offered on a 6502 OO-1.

**Decided (the owner, 2026-11-21): the native file system's driver is the 65C816's alone.** A 6502 OO-1 reaches native volumes
only through a card that does the file system itself, the storage card's RP2350 today
([below](#file-system-drivers)).

**Decided (the owner, 2026-11-29): OODOS 2.x runs on the 65C816 only,** the OO-2's CPU (the kickoff's decision
1). OODOS 1.x stays the OO-1's, frozen at 1.0, with its CP/M 3 file system, FCBs, CCP and RSXs as they are. This
design is 2.x's; whether 1.x ever reads native volumes through the RP2350 is an [open question](#open-questions).

So the on-disk format owes the 6502 nothing: fields can be word-aligned for 16-bit loads, nodes can be larger than
a sector, and caches as large as memory allows. With 2.x's flat 24-bit memory there are no bank windows in the
driver: its buffers, cache and handles are 24-bit addresses, and block numbers are 32-bit from the start. GUI
applications are native 65C816 code. OODOS 1.x's programs don't run on the OO-2: they are ported, not run (the
owner, 2026-12-04; [below](#the-1x-box)).

## Layers ##

**Proposed.** Three layers, so that the RP2350 can serve files now and native raw access can replace it later
without a program noticing (the owner, 2026-11-21: "a unified API to OODOS is interesting").

```
 2.x programs ──► OODOS file API (volumes, paths, handles, metadata)
                       │
        ┌──────────────┼───────────────┬──────────────────┐
   native FS      CP/M FS         offload driver      network driver
   driver         driver          "the card does it"  (NFS, the kickoff's 18)
        │              │                │
        └─ sector cache ┘          RP2350 / another smart card
                │                  (the device protocol, the kickoff's 13a)
          block device
        (sectors by DMA)
```

The native driver's C library, OOFS's reference ([below](#one-implementation-in-c)), has a host-side frontend as
well: [the FUSE driver](#the-fuse-driver) mounts an OOFS volume on Linux over a file or a block device, with the
same file system code where OODOS has the BDOS. The CP/M driver and the sector cache are OODOS's, not the library's.

### Block devices ###

Read or write N sectors at a 32-bit LBA, by DMA. The storage card's unit 0 is one already
([docs, chapter 10](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/docs/oo1-technical-reference/10-storage.md)); native raw storage (SD, CF or IDE without a
translating controller) is the owner's later step and would be another block driver.

### The sector cache ###

**Proposed.** One cache between the block devices and every local driver, not one a driver. OODOS 1.x's BDOS has a
good one (32 buffers of 512 bytes, least recently used, a failed write kept marked so that a close never points at
a sector never written: `bdosdisk.s`'s GETBUF), but it is tangled with the CP/M directory hash and allocation
vectors. 2.x lifts its rules out into a cache of its own, sized by memory rather than by a 16 KB block, which the
native and CP/M drivers share. The cache is OODOS's: OOFS's library reads and writes through the block device
callbacks it is given, so on Linux it needs none ([rules for the C](#rules-for-the-c)).

### File system drivers ###

Every driver does the same operations: mount, unmount, open, close, read, write, seek, truncate, read a directory,
get and set a file's info, make a directory, rename (and move), delete, and read and write the attribute stream. A
driver that can't do one (a CP/M volume can't make a directory) says so with one error, not a crash.

- **Local drivers** run in OODOS over the sector cache: the native driver and the CP/M driver.
- **Offload drivers** hand each operation to a card whose firmware does the work, as a Commodore drive ran its DOS
  on its own 6502. The RP2350 is the first; the network card could be another. On the OO-2 an offload driver speaks
  the kickoff's one device protocol (13a), so it is the same driver shape as every other smart card's.
- **The network driver** mounts an NFS export (the kickoff's 18), the card running the network stack.

An offload driver exposes exactly the metadata a local one does, not a lesser set: the card speaks the native
format, it doesn't translate it to FAT.

### The OODOS file API ###

**Decided (the owner, 2026-11-29): OODOS 2.x has no FCB interface.** Its file API is path and handle based, with
calls for volumes, metadata and directories, and it is the only one 2.x programs have: the shell, the loader,
OOUI's file dialog and GW-BASIC's disk I/O all use it. Function numbers are 2.x's own, set by its interface policy
(oodos's phase E1, as the kickoff leaves it; its decisions are set out in [oodos2.md](oodos2.md), D1).

Why the FCBs go: no third-party CP/M program ever ran on OODOS (they are 8080 code), so the only FCB callers were
OODOS's own, and each is better on paths. GW-BASIC gains most: Microsoft's source has CHDIR, MKDIR and RMDIR and
used handles on MS-DOS, which 1.x routes through an OEM hook (DIRHK) because CP/M has no directories.

### The 1.x box ###

**Decided (the owner, 2026-12-04): no 1.x box.** The OO-2 doesn't run OO-1 software. This reverses the kickoff's
decision 12 (2026-12-02), which had OODOS 2.x run 1.x's `.COM` programs in emulation mode, and with it the box this
section proposed (1.x's BDOS, FCBs included, as a layer over 2.x's file API, seeing only CP/M mounts named by one
letter; it is in this file's history). The owner's reason: "there really isnt any software for the oo-1 besides the
ooamp. all the tooling gw-basic, etc... and ooamp can be ported to be native on the oo-2 without all the baggage."

So the 2026-11-29 decision (no FCBs in 2.x) no longer needs reconciling with anything: 2.x has no FCB interface
anywhere. **The CP/M driver stays, for data exchange:** 1.x's disk images and card partitions are mounted as volumes
and their files read and written, as cpmtools reaches them on Linux; their programs aren't run. What replaces 1.x's
programs on the OO-2 is set out in [oodos2.md, D4](oodos2.md#d4-the-1x-box).

### One implementation in C ###

**Proposed.** The native file system is written once in portable C, and that code is the format's reference. It runs in
the Linux FUSE driver and the host tools first ([below](#the-fuse-driver)), in the emulator (C++, WASM), in the
RP2350's firmware (where it is the 6502's offload driver, if 1.x gets one), and in OODOS 2.x itself, compiled for
the 65C816, now that 2.x is the 65C816's alone and C is a fair fit there. Hand-written 65C816 assembly replaces it
only where profiling says so, tested against the C volume for volume. A B-tree's bugs are far easier to find in C,
with a fuzzer, than in assembly.

**Decided (the owner, 2026-12-03): the CP/M driver is not in OOFS's library.** It is OODOS 2.x's, in oodos, written
to the same [rules for the C](#rules-for-the-c) and tested there against cpmtools and 1.x's test cards. On Linux,
cpmtools stays the tool for CP/M images (`make_card.sh` keeps it); OOFS's FUSE driver mounts OOFS volumes only.

## CP/M volumes ##

**Decided (the owner, 2026-11-21): CP/M volumes are read and written.** Nothing more is asked of them: the native
file system isn't shown to CP/M programs as a drive, so no 8.3 aliases and no ^Z padding are needed.

**Decided (the owner, 2026-11-29): a CP/M volume is mounted one user area at a time,** as mtools and cpmtools reach
foreign disks on Linux. A mount is an image (or a partition), its format, and one user; it shows that user area as
a volume with a flat folder of files, like any other. Drive letters and user numbers are not OODOS 2.x's ideas: the
system has volumes. So OOUI's file dialog loses its drive and user choices: its top level is the mounted volumes,
CP/M mounts among them, and a user area the owner wants to reach is mounted as a volume of its own.

**Decided (the owner, 2026-12-04): the syntax,** with a volume name for each mount (a single letter is a name too):

```
MOUNT WORK: /disks/work.cpm             ; user 0, the default
MOUNT WORK3: /disks/work.cpm /U:3       ; the same image's user 3, a second volume
MOUNT A: /disks/games.cpm               ; a one-letter name, like any other
MOUNT OLD: SD0:P2 /F:oodos-32m          ; a raw CP/M partition, its format named (after 2.0: below)
MOUNT WORK3: /D                         ; unmount
```

**Decided (the owner, 2026-12-04): image files only for 2.0.** A CP/M image is a file on the card's FAT volume,
served as a block unit; raw CP/M partitions (`SD0:P2`) wait for the partition map, after 2.0. (Built in S9,
[s9-cpm.md](s9-cpm.md); an image inside an OOFS volume is that stage's P3, proposed: not for 2.0.)

**Decided (the owner, 2026-12-04): the formats** are oodos's `diskdefs` (oodos-8m, oodos-32m, oodos-ram, cpmtools's
apple-do), the same file cpmtools reads. An image's format is found from its size, as 1.x's `cpmread.s` does, unless
`/F:` names it.

**Decided (the owner, 2026-12-04): one driver instance an image, not a mount.** Two mounts of one image (users 0
and 3 above) share its directory, its allocation vector and its buffers, or the two would allocate the same blocks.
The instance is made by the first mount and dropped by the last unmount; a directory scan for one mount skips the
other users' entries.

**Decided (the owner, 2026-12-04): what the CP/M driver keeps and drops,** next to 1.x's BDOS:

| CP/M 3 | In 2.x's CP/M driver |
|---|---|
| Directory, extents, allocation vector | kept: the format itself |
| User areas | one per mount; the user-0 SYS fallthrough of F_OPEN goes |
| Date stamps (SFCBs) | kept: they become the dates (creation, or access where the label says so, and update); the label's stamp mode is honoured on write |
| R/O, SYS, ARC (t1'-t3') | the locked, system and archive flags; written back |
| f1'-f4' | kept as they are, an opaque attribute (S9: the item `CPMF`, its bits 0-3) |
| Passwords, XFCBs | kept on disk, not checked; a protected file reads as a plain one (S9: an XFCB goes with its file when it is deleted or renamed, as CP/M 3 does) |
| Directory labels | read only: for the stamp mode and the volume's label; made and changed only by a CP/M tool (cpmtools's `mkfs.cpm`) |
| Exact length | CP/M 3's byte count of the last record (S1) when the file has one, else whole records |
| Types | from the extension, by the native table (liboofs's) |

Function 74 (O_MOUNT) and `DRIVES.TXT` are 1.x's form of this; 2.x's MOUNT takes paths and users (partitions after
2.0).

## The on-disk format ##

**Decided (the owner, 2026-12-03): the native file system is OOFS, the One Off FileSystem.** The name is the
format's and its tools' (`liboofs`, `oofs-fuse`, `mkfs.oofs`, `fsck.oofs`, `oofs`), and its repository's
([below](#where-it-lives)).

**Proposed: inspired by HFS, not compatible with it.** HFS's structure (a B-tree catalog, file IDs, thread
records, extents with an overflow tree) suits a GUI; its byte order, its 16-bit allocation block count and its
resource forks don't suit this machine.

| | HFS | The native format |
|---|---|---|
| Byte order | big-endian | little-endian, as the 65C816 is |
| Block numbers | 16-bit (65,535 allocation blocks a volume) | 32-bit |
| File sizes | 32-bit | 32-bit |
| Block size | 512 bytes and up, per volume | 4 KB by default, 1 KB on small volumes |
| Node size | 512 bytes | 4 KB |
| Catalog key | parent ID + name, compared through a table | parent ID + folded name, compared as bytes |
| Forks | data and resource | data, plus one optional attribute stream |
| Names | 31 bytes, Mac Roman | 255 characters, Latin-1 |

### The volume ###

A volume header at a fixed place: the format's version, the block size, the node size, the name encoding
([names](#names)), the volume's name, its change counter, the next file ID, and where the allocation bitmap, the
catalog and the extents tree are. A second copy at the volume's end, as HFS keeps its alternate header.

### Block and node sizes ###

**Decided (the owner, 2026-12-03):**

- **Blocks are 4 KB by default, 1 KB on volumes under about 64 MB;** `mkfs.oofs` chooses by size, as ext4 and FAT
  do, and can be told otherwise. The header allows any power of two from 512 bytes to 64 KB.
- **Nodes are 4 KB,** a block on a default volume, so a node is one block and one aligned SD page. The header
  allows 2 KB to 8 KB; 2 KB is the least that holds the largest records, and 8 KB is kept for very large volumes.
- **A volume starts on a 1 MB boundary,** so its blocks line up with the SD card's pages.

Why:

| Block size | 512 B | 1 KB | 4 KB | 8 KB |
|---|---|---|---|---|
| Largest volume (32-bit block numbers) | 2 TB | 4 TB | 16 TB | 32 TB |
| The bitmap of a 32 GB card | 8 MB | 4 MB | 1 MB | 512 KB |
| Slack (half a block a stream), 10,000 files | ~2.5 MB | ~5 MB | ~20 MB | ~40 MB |
| On an SD card | partial-page writes, which the card reads, changes and writes | | whole pages, aligned | whole pages |

At 512 bytes a 32 GB card's bitmap is over half the CPU's 15 MB; at 4 KB it can be cached whole, and the slack is
nothing on an SD card. OODOS 1.x's own CP/M formats made the same choice (oodos-8m 4 KB, oodos-32m 8 KB).

A node must hold several of the largest records to split cleanly. A catalog leaf record's largest is about 400
bytes (a 260-byte key, about 100 bytes of fixed fields with the Finder info, and a 32-byte case map:
[names](#names)); a typical one, with a 16-character name, about 140:

| Node size | 1 KB | 2 KB | 4 KB | 8 KB |
|---|---|---|---|---|
| Largest records a node | 2 | 5 | 10 | 20 |
| Typical records a leaf, 70% full | ~5 | ~10 | ~20 | ~40 |
| Leaf reads to list a 200-file folder | ~40 | ~20 | ~10 | ~5 |
| Depth at 100,000 files | 5 | 4 | 3 | 3 |
| An insert's shift of half a node (MVN, 7 cycles a byte, 10.23 MHz) | ~0.35 ms | ~0.7 ms | ~1.4 ms | ~2.8 ms |

HFS's 512-byte nodes worked for 31-character names; 255 rules them out.

### Names ###

**Decided (the owner, 2026-12-03):**

- **Names are Latin-1** (ISO 8859-1), a byte a character: Unicode's first 256 code points, so a name passes to and
  from Linux's and a Mac's UTF-8 with nothing lost. The header's name encoding byte is 0 for Latin-1, so a later
  version can add UTF-8 without a new format.
- **A name is up to 255 characters, and at most 255 bytes once encoded as UTF-8,** Linux's limit for a name: the
  same for a name in ASCII, a little shorter for one full of accents. Without the second rule, the FUSE driver
  couldn't show a long accented name.
- **Not in a name:** the control characters (0-31 and 127-159), `/` (the path's separator) and `:` (the volume's,
  as in `WORK:`).
- **Names are case-insensitive and case-preserving, folded to lower case.** Lower case, because that fold is one
  to one in Latin-1 (every capital has its small letter there; ß and ÿ have no capital, so folding up isn't).
- **The fold table also orders.** The key holds each character's place in a 256-entry order rather than its code,
  each code a place of its own (`a à á â ã ä å b c ç ...`), so a folder's records come out of the catalog in
  dictionary order with no sorting, and `École` comes before `Zebra`. It is the same 256-byte table either way.
  Numbers in names sort as characters (`file10` before `file2`); the GUI sorts for display if it wants otherwise.
- **The name is kept once, in the key,** with a **case map** in the record: a bit a character, set where it was a
  capital. The name as typed is the key put back through the table's inverse, with the case map. That saves up to
  220 bytes a record over keeping the name twice.

Why Latin-1 over the others:

| | ASCII | Latin-1 | The OO-1 font's set | UTF-8 |
|---|---|---|---|---|
| Languages | English | Western European | the font's | all |
| Folding | A-Z | a 256-byte table | a 256-byte table | thousands of mappings, and normalization |
| To and from Linux's UTF-8 | as is | lossless | a table, with gaps | as is |
| On the screen | as is | ~96 accented glyphs in the font | as is | most characters can't be drawn |
| Cost on the 65C816 | none | a table | a table | kilobytes of tables; multi-byte names everywhere |

UTF-8 alone would never need revisiting, but it needs normalization, or two names that look the same are two
files (é as one character or as e and an accent), and its tables and multi-byte handling cost the 65C816 most. The
font's own set ties the format to one font.

### The catalog ###

A B-tree of 4 KB nodes, keyed by the parent folder's ID and the file's name, folded and ordered by the table
([names](#names)), so every compare in a lookup is a plain byte compare with no table in the loop. The record keeps
the case map that gives the name back as typed. A folder's entries are a run of leaf records in name order.

Each file and folder has a 32-bit ID that never changes, and a thread record keyed by that ID that names its parent
and its name, so an ID leads to a path (HFS's catalog node IDs and threads).

### A catalog record ###

After its key (which varies with the name's length), fixed size and word-aligned, so that every field is at a
constant offset from the key's end and a 16-bit load reaches it. Two layers:

- **Core metadata, kept by the driver** whatever program writes the file: ID, parent ID, flags, type and creator,
  data length, attribute stream length, the creation, modification and access dates, the first extents, and, for a
  folder, its entry count and change counter, and the name's case map. A command-line tool that writes a file keeps these right, so the GUI
  is never misled.
- **Finder info, carried by the driver:** a fixed block (32 bytes, say) that only the GUI interprets: the icon's
  position in its window, a folder's view and window settings, a label or colour. The driver never reads it; it
  only keeps it with the file.

**Types** are four characters, as the Mac's are: a type and a creator, each a 32-bit compare. Files that come in
from CP/M or a PC get a type from their extension (`.COM`, `.TXT`, `.SID`, `.MOD`, ...) by a table.

**Dates** are FAT's packed form, 32 bits: year from 1980, month, day, hour, minute, two-second steps. Sorting is a
4-byte compare and showing one is shifts and masks, where seconds from an epoch would need a 32-bit division for
every line of a directory listing.

**Flags** include: bundle ([below](#bundles)), hidden, locked, has a custom icon, system.

### Extents ###

A file's first few extents (start block and length) are in its catalog record; a fragmented file's further
extents are in a second B-tree keyed by file ID, stream and position, as HFS has. The allocation bitmap has a bit a
block.

### The attribute stream ###

One optional stream per file, beside the data, in blocks of its own and pointed to by the catalog record. It holds
what doesn't fit a fixed record and most files don't have: a custom icon, a comment, a preview. Its contents are a
simple list of tagged items (tag, length, bytes). It is not a general resource fork: bundles take that role.

### Change counters ###

The volume and each folder have a counter that goes up whenever anything in them changes. The Finder keeps the
counter it last drew a window from and redraws when it differs.

### Crash safety ###

A node split writes several blocks; power lost half way through can leave the catalog damaged. **Proposed:** the
driver orders its writes so that a half-done split leaves the tree consistent, and a small intent log at a fixed
place records an operation before it starts, so a check at mount finishes or undoes it. How much of this to build
is an open question.

## Bundles ##

**Decided (the owner, 2026-11-21): applications are bundles,** directories that the system treats as one thing,
as RISC OS's application directories and the Mac's application bundles are. Bundles take the place of resource
forks.

**Proposed: the layout.**

```
OOAmp.app/                  a directory, its catalog record's bundle flag set
  INFO                      the manifest
  OOAMP.816                 the 65C816 executable
  ICONS                     its icons, in the video card's own format
  RES/                      strings, OOUI dialog layouts, sounds, help
```

- **Marked by a flag and a name.** The Finder tests the catalog's bundle flag, one bit an entry. The `.app` suffix
  makes a bundle plain in a command-line listing and on a PC.
- **Declarative, never code run on sight.** RISC OS ran an application's `!Boot` when the Filer first saw it; here
  the Finder reads a manifest, so a broken or hostile application runs nothing by being mounted.
- **Icons go straight to the card.** They are kept in the video card's format, so registering an application is a
  DMA copy into card memory.
- **One build.** OODOS 2.x is the 65C816's alone (2026-11-29), so a bundle holds one executable; the 6502 build
  this draft first allowed is dropped.
- **Run by name.** The shell runs `OOAMP` or `OOAMP.APP`: the loader reads INFO and starts its build. Bundles
  aren't the GUI's only.
- **Document bundles** use the same mechanism: a document made of many files, such as a One Off Stax level pack with
  its art and songs, an OO-Amp skin, or a project, shows as one icon.

### The manifest ###

**Decided (the owner, 2026-11-21): the manifest declares services, "open with" handlers among them,** not only
document types.

**Proposed: plain text,** one key and its value a line, as `DRIVES.TXT` is. It is read when an application is
registered, not when it runs, so its parsing costs nothing that matters, and it can be written by hand.

```
NAME      = OO-Amp
CREATOR   = OAMP
VERSION   = 1.2
REQUIRES  = 65816, OODOS 2.0

DOCTYPE   = SIDF  ext=SID  icon=2  role=viewer
DOCTYPE   = MODF  ext=MOD  icon=3  role=viewer
DOCTYPE   = PLST  ext=PLS  icon=4  role=editor   ; its own documents

OPENWITH  = MP3F  WAVF                           ; opens these too, not as their owner
PREVIEW   = SIDF  module=PREVIEW.816             ; draws a song's details for the Finder
TRANSLATE = MODF -> WAVF  module=RENDER.816      ; converts, when asked
COMMAND   = OOAMP                                ; the name the shell runs it by
```

- **DOCTYPE:** a type the application owns, with the extensions that map to it, its icon, and its role (editor or
  viewer).
- **OPENWITH:** types it opens but doesn't own. A document opens with its creator, else its type's owner, else one
  that lists it; more than one candidate gives an "Open with" menu. The owner can choose the default for a type in
  the desktop database.
- **PREVIEW:** a small 65C816 module the Finder loads into a bank of its own and calls by `JSL` to draw a thumbnail
  or a details panel. Previews are cached by file ID and modification date, never written into the user's files.
- **TRANSLATE:** a module that converts one type to another, on request (MOD to WAV, a CP/M text file to a native
  document), as the Mac's Easy Open did.
- **COMMAND:** the name the shell runs the bundle by.
- **Reserved: background helpers.** They depend on what OODOS's scheduler becomes on the 65C816; the key is kept so
  that manifests can add them later.

**Modules can't be protected.** The 65C816 has no MMU, so a preview module that runs wild can bring down the
Finder. Modules are kept small, with a fixed entry table and a time budget, and the Finder turns off a module that
fails until its application is installed again.

### The desktop database ###

A file in each volume's system folder, built from the manifests: types and creators to icons, applications and
their services, and the owner's defaults for "open with". The Finder registers a bundle when a volume is mounted,
when a bundle is copied in, and when it opens a folder with one not yet registered; "rebuild desktop" reads every
bundle again. Bundles are directories with IDs that never change, so a moved application stays registered. The
65C816's Finder keeps the whole database and the icon cache in memory (icons in card memory).

## OO-Single: the transfer format ##

**Proposed.** A native file leaves the machine (over serial, the network card, or onto a PC) as one file:
its data, then its catalog metadata and its attribute stream, then a fixed footer at the very end with a magic
number and the lengths, as a ZIP's end record is found. OODOS's copy and network tools pack and unpack it; a tool
that knows nothing of it still finds the data intact at the front. Bundles travel as an archive of OO-Single files.

## The FUSE driver ##

**Proposed: development starts here, on Linux, now.** The file system is built first as the portable C library
([above](#one-implementation-in-c)) with a FUSE frontend that mounts a volume as an ordinary Linux directory. None
of it waits for the 65C816 core, the OO-2's ROM or OODOS 2.x: the format, the B-trees and the crash-safety rules
are all proved on a PC, where a bug costs a rebuild and a debugger rather than a card. The
format and its tools are **OOFS**, the One Off FileSystem.

Why FUSE and not only a cpmtools-style command set: a mounted volume can be worked with by every Linux tool (`cp`,
`ls`, `find`, `diff`, `rsync`, `tar`, `git`, an editor) and by the standard file system test suites, so the library
is exercised by programs nobody wrote for it. The command set comes too, for machines without FUSE.

### What gets built ###

| Piece | What |
|---|---|
| `liboofs` | the C library: the OOFS driver over block device callbacks. No FUSE, no CP/M and no sector cache in it |
| `oofs-fuse` | mounts an OOFS volume through libfuse 3 |
| `mkfs.oofs`, `fsck.oofs` | makes a volume; checks one and, asked, repairs it |
| `oofs` | the command set, with no FUSE: `ls`, `cp`, `info`, `settype`, `pack`/`unpack` (OO-Single), `bundle` |

The block devices on Linux are an image file, a RAM device for tests, and a whole device (an SD card in a USB
reader), so a card made on Linux goes straight into the machine. Until the partition map is settled
([open](#open-questions)), a volume fills its image or device. On the first OO-2 the storage card can serve a
native volume's image file from its FAT card as a unit, as it serves CP/M images now, before raw access exists.

```
oofs-fuse work.oofs ~/mnt/work                            # an OOFS volume
```

### The libfuse 3 mapping ###

**The low-level interface,** which works by inode number rather than by path: a file's ID that never changes
([the catalog](#the-catalog)) is its inode number, so the FUSE driver keeps no table of its own, and the thread
records answer FUSE's lookups by ID. **Proposed:** the root folder's ID is 1, FUSE's root inode, and 0 means no
parent.

**One thread to begin with** (`-s`): the library is written for a single-threaded OS, and a lock around it comes
only if a workload needs it. The image is locked (`flock`) while mounted, so two mounts of one image can't corrupt
it.

| Linux sees | The volume has |
|---|---|
| `st_ino` | the file's ID |
| `st_mtime`, `st_atime` | the modification and access dates, at two-second steps (FAT's packed form). `rsync` wants `--modify-window=1` |
| the creation date | `user.oofs.crtime`, and the birth time where the libfuse in use can report one |
| owner, group, mode | none on the volume: the mount's `uid=`, `gid=` and `umask=`, as vfat has. The locked flag clears the write bits; `chmod a-w` sets it, `chmod u+w` clears it |
| type and creator | `user.oofs.type`, `user.oofs.creator` (four characters); set from the extension table on create when not given |
| flags | `user.oofs.flags` (`bundle,hidden,system,locked,customicon`) |
| Finder info | `user.oofs.finder` (its bytes, as they are) |
| the attribute stream | one attribute an item: `user.oofs.a.TAG` |
| the change counter | `user.oofs.change`, on folders and the root (read only) |

**What a volume refuses,** with the error a Linux program expects: hard links and symbolic links (`EPERM`; aliases
may come later as a file type), device files and FIFOs (`EPERM`), a name that the character set can't hold
(`EILSEQ`: outside Latin-1, or a control character or `:`), a name over 255 characters or 255 UTF-8 bytes
(`ENAMETOOLONG`), a name that differs only by case from one already there (`EEXIST`: names are case-preserving and
case-insensitive), and `RENAME_EXCHANGE` (`EINVAL`). A plain rename over an existing file replaces it as POSIX asks,
which is one of the operations the intent log must cover.

**On a Mac** the same driver should build against macFUSE or FUSE-T; whether each passes extended attributes
through as Linux does is to check, not assume. The `oofs` command set needs neither, and `make_card.sh`'s Docker
container can run `oofs-fuse` with `/dev/fuse` passed in.

### Rules for the C ###

So that the code that runs on Linux is the code that runs on the 65C816 and the RP2350:

- **C99 without floating point, variable-length arrays or recursion.** The B-tree walks keep their path in an array
  bounded by the tree's largest depth.
- **No `malloc` in the library.** The caller gives it a context with its buffers (the cache, the node buffers); the
  Linux frontends may allocate around it.
- **Bytes on disk are read and written by accessors** (`get16le`, `put32le`), never by laying a struct over a
  buffer, which a host's padding and alignment would break.
- **A small stack:** no large locals; node buffers live in the context.
- **The block device and the clock are callbacks:** read and write N sectors at an LBA, a write barrier, the time.
- **Errors are return codes,** one set for every driver, which the FUSE frontend turns into `errno` values and
  OODOS into its own.
- **Code size is watched,** per module, once a 65C816 C compiler is chosen: the library has to fit beside OODOS.

### How it is tested ###

- **`fsck.oofs` after every test.** It checks every invariant: the bitmap against the extents, the B-trees' order
  and links, every thread against its record, folder counts and change counters.
- **A model test:** random sequences of operations driven into the library and into a small in-memory model of
  what the volume should hold, compared after each one. The same sequences later run against OODOS 2.x's driver in
  the emulator, volume for volume.
- **Fuzzing** mount and `fsck` with damaged images (libFuzzer or AFL++): a bad volume is refused, never a crash.
- **Power cuts:** a block device that records every write, then mounts each prefix of the record (and, within a
  barrier, reorderings) and checks it. This answers the crash-safety question with evidence: how far ordered writes
  get alone, and what the intent log has to add.
- **Through FUSE:** pjdfstest (with the expected failures for links and ownership listed), fsx for read, write and
  truncate consistency, and real workloads: a `git clone`, unpacking a tarball, building cc65 on the volume.
- **Golden images** kept in the repository, one for each format version, read by every build.

### Stages ###

**Proposed,** in the units of the owner's SDLC. Each ends with its tests and a clean `fsck`. Until the format was
frozen as version 1, images were disposable: the volume header's version refuses a mismatch rather than reading it
wrongly. **The format is frozen as OOFS format version 1**, oofs's tag `format-1` (version 0's layout, the header's
`version` 1; the owner, 2026-12-05, for OODOS 2.0's freeze): OODOS 2.0 reads and writes version 1 and refuses version 0
with `E_BADFS`.

1. **F0, the format, version 0:** a byte-level spec of the volume header, the bitmap, nodes, records and extents,
   and the fold and order table. Its sizes and names are decided ([above](#block-and-node-sizes)); crash safety
   only needs room reserved for a log.
2. **F1, the library's base:** the block devices (file, RAM, as the frontends' callbacks), the volume header and its
   copy, the bitmap, `mkfs.oofs`, and `fsck.oofs` for those.
3. **F2, the catalog:** the B-tree (insert, delete, split, merge), threads, lookup by path and by ID. The model
   test and the fuzzer start here.
4. **F3, files:** extents in the record and the overflow tree; read, write, truncate, delete.
5. **F4, `oofs-fuse`, read and write:** lookup, getattr, readdir, create, open, read, write, mkdir, unlink, rmdir,
   rename, truncate, statfs, and the mount options; pjdfstest and fsx.
6. **F5, metadata:** types by extension, flags, Finder info, the attribute stream, change counters, the extended
   attributes.
7. **F6, crash safety:** the power-cut harness first, then ordered writes, and the intent log if the harness shows
   it is needed.
8. **F7, the rest of `oofs`:** OO-Single's pack and unpack, and bundle and manifest checks.

After F4 a volume can be used for real work on Linux; after F7 the whole of OOFS can be tried there before an OO-2
exists. The CP/M driver is OODOS 2.x's work, not a stage here.

### Where it lives ###

**Decided (the owner, 2026-12-03): OOFS has a repository of its own,** `oofs`: the library, the FUSE driver, the
tools, the tests and golden images, and the format's byte-level spec, for OOFS volumes only. Three others take the
library: oodos (OODOS 2.x's native driver, beside its own CP/M driver and sector cache), ooe-6502 (the emulator) and
the storage card's firmware. How they take it (a submodule, or a copy
pinned to a tag) is theirs to choose. This document stays oodos's design record; the byte-level spec is oofs's.

## Open Questions ##

- **Icon format.** Fixed-size icons (32 × 32, say) in the palette layers' colours, or in screen type 7's RGB444; one
  size or several.
- **Finder info's contents and size,** and whether icon positions live in it (fast to read, a catalog write for
  each move, held in the 65C816's cache and written back) or in a small file per folder.
- **Crash safety:** ordered writes alone, or ordered writes with the intent log.
- **The partition map** for raw media: native volumes, CP/M partitions, and perhaps a small FAT partition for a PC.
  **Waits until after 2.0** (the owner, 2026-12-04, with what `SYSTEM:` is: [oodos2.md, D6](oodos2.md#d6-the-shell-the-loader-and-the-users-view)):
  the SD card stays a FAT card that any PC formats, holding `BOOT.BIN`, `OOFS.BIN` and `SYSTEM.OOF`, an OOFS image
  the kernel mounts as `SYSTEM:`; further OOFS images on it are further volumes, mounted by Startup. Nothing a
  program sees changes when a map comes: volumes are named, and a partition would be one more place to mount from.
- **Running programs from a native volume:** the shell and the loader take paths, and the new executable format
  for native 65C816 programs that span banks.
- **OODOS 2.x's file functions:** their numbers and calling convention (oodos's phase E1), and the C ABI the
  library is compiled with for the 65C816 (which compiler; how it and OODOS share the direct page). Set out, with
  the executable format, in [oodos2.md](oodos2.md) (D1-D3), for the owner to decide.
- **The RP2350's command set** for an offload driver: on the OO-2, the kickoff's device protocol (13a); on the
  OO-1, only if the next question is answered yes.
- **Does OODOS 1.x ever read native volumes,** through the RP2350? Yes is mainly for moving disks between an OO-1
  and an OO-2; no keeps 1.x truly frozen, CP/M only.
- **The 1.x box** ([above](#the-1x-box)): **decided, no box** (the owner, 2026-12-04). It asked whether the box
  kept both the 2026-11-29 decision (no FCBs in 2.x) and the kickoff's decision 12 (1.x's `.COM` programs run on
  2.x); decision 12 is reversed, so there is nothing to reconcile.
- **Settled, for the record:** volume naming (named volumes; a single letter is a name too),
  by the 2026-11-29 decisions; the format's name, its repository, block and node sizes, the character set, folding
  and the longest name, on 2026-12-03.
