#!/bin/sh
# make_images.sh: stage S9's CP/M images (hw/future/s9-cpm.md, "The tests"), made by cpmtools. It runs in
# oodos-cpmtools:dev (tools/toolchain/build.sh cpmtools OUT make_images.sh oodos.sparse oodos-ram.sparse), in /work
# with cpmtools's diskdefs and oodos/diskdefs's together in ./diskdefs; it leaves the images in out/.
#
# mkfs.cpm writes only the directory's tracks, so each image is padded to its format's whole size, which is how
# OODOS finds the format (cpmread.s did the same for 1.x). The files' bytes are progs/fstest.c's pattern (byte p of a
# file of seed s is (7p + 13s + p / 256) mod 256), so FSTEST's check reads them; HELLO.TXT is dated by cpmcp -p from
# its mtime. No clock is stamped but the creation (or access) stamps, mkfs.cpm's and cpmcp's own: the tests read
# only what they set.
#
#   C8M.IMG    oodos-8m, stamped (-t), labelled EIGHTM. User 0: HELLO.TXT (12 bytes, R/O, f1', updated 2024-05-06
#              07:08), EMPTY.DAT (0), P127.BIN (127, seed 1, SYS), P128.BIN (128, seed 2, ARC), P129.BIN (129, seed 3,
#              f1' and f3'), BIG.BIN (300,000, seed 4: ten entries). User 3: U3.TXT (text), SMALL.BIN (300, seed 7).
#   C32M.IMG   oodos-32m, stamped: 0:A.BIN (70,000, seed 8), 15:Z.TXT (text)
#   CRAM.IMG   oodos-ram, stamped: 0:R.BIN (5,000, seed 9)
#   APPLE.DSK  apple-do (CP/M 2.2: no stamps): 0:README.TXT (text), 0:P.BIN (20,000, seed 10), 2:S.BIN (300, seed 11)
#   BLANKA.DSK apple-do, empty: the full directory's (64 entries)
#   APPLEX.DSK APPLE.DSK and 1.5 KB more (283 sectors): no format by its size, so /F: names it
#   BLANKR.IMG oodos-ram, stamped, empty: the full disk's
#
# And 1.x's test cards (test/sd/, oodos/tools/make_card.sh), their CP/M images taken out with mtools:
#   A1X.IMG, B1X.IMG     /OODOS/A.IMG and /OODOS/B.IMG of oodos.sparse (oodos-8m, label mode 0x31)
#   CPM1X.DSK, ODD1X.DSK /DISKS/CPM.DSK (apple-do) and /DISKS/ODD.DSK (281 sectors: no format by its size)
#   RAM1X.IMG            oodos-ram.sparse's directory (a RAM drive's), padded to the format's 128 KB
set -eu

pat() {     # pat NAME SIZE SEED
    python3 -I -c 'import sys
n, s = int(sys.argv[2]), int(sys.argv[3])
open(sys.argv[1], "wb").write(bytes((7 * p + 13 * s + p // 256) % 256 for p in range(n)))' "$1" "$2" "$3"
}
text() {    # text NAME WORDS
    printf '%s\r\n' "$2" > "$1"
}

mkdir -p out f
cp diskdefs f/
cd f

# C8M.IMG
mkfs.cpm -f oodos-8m -t -L EIGHTM ../out/C8M.IMG
truncate -s 8M ../out/C8M.IMG
printf 'hello world\n' > HELLO.TXT
touch -d '2024-05-06 07:08' HELLO.TXT
: > EMPTY.DAT
pat P127.BIN 127 1
pat P128.BIN 128 2
pat P129.BIN 129 3
pat BIG.BIN 300000 4
text U3.TXT 'A FILE IN USER 3.'
pat SMALL.BIN 300 7
cpmcp -f oodos-8m -p ../out/C8M.IMG HELLO.TXT 0:HELLO.TXT
cpmcp -f oodos-8m ../out/C8M.IMG EMPTY.DAT P127.BIN P128.BIN P129.BIN BIG.BIN 0:
cpmcp -f oodos-8m ../out/C8M.IMG U3.TXT SMALL.BIN 3:
cpmchattr -f oodos-8m ../out/C8M.IMG r1 0:HELLO.TXT
cpmchattr -f oodos-8m ../out/C8M.IMG s 0:P127.BIN
cpmchattr -f oodos-8m ../out/C8M.IMG a 0:P128.BIN
cpmchattr -f oodos-8m ../out/C8M.IMG 13 0:P129.BIN

# C32M.IMG
mkfs.cpm -f oodos-32m -t ../out/C32M.IMG
truncate -s 32M ../out/C32M.IMG
pat A.BIN 70000 8
text Z.TXT 'USER 15 OF A 32 MB DRIVE.'
cpmcp -f oodos-32m ../out/C32M.IMG A.BIN 0:A.BIN
cpmcp -f oodos-32m ../out/C32M.IMG Z.TXT 15:Z.TXT

# CRAM.IMG, BLANKR.IMG
mkfs.cpm -f oodos-ram -t ../out/CRAM.IMG
truncate -s 128K ../out/CRAM.IMG
pat R.BIN 5000 9
cpmcp -f oodos-ram ../out/CRAM.IMG R.BIN 0:R.BIN
mkfs.cpm -f oodos-ram -t ../out/BLANKR.IMG
truncate -s 128K ../out/BLANKR.IMG

# APPLE.DSK, BLANKA.DSK
mkfs.cpm -f apple-do ../out/APPLE.DSK
truncate -s 143360 ../out/APPLE.DSK
text README.TXT 'AN APPLE II CP/M DISK, MADE BY CPMTOOLS.'
pat P.BIN 20000 10
pat S.BIN 300 11
cpmcp -f apple-do ../out/APPLE.DSK README.TXT P.BIN 0:
cpmcp -f apple-do ../out/APPLE.DSK S.BIN 2:S.BIN
mkfs.cpm -f apple-do ../out/BLANKA.DSK
truncate -s 143360 ../out/BLANKA.DSK
cp ../out/APPLE.DSK ../out/APPLEX.DSK
truncate -s 144896 ../out/APPLEX.DSK

# 1.x's cards
python3 -I -c 'import sys
out = bytearray()
with open(sys.argv[1]) as f:
    assert f.readline().startswith("oo1-sparse 1")
    n = int(f.readline().split()[1])
    out = bytearray(512 * n)
    for line in f:
        lba, hexs = line.split()
        out[512 * int(lba):512 * int(lba) + 512] = bytes.fromhex(hexs)
open(sys.argv[2], "wb").write(out)
with open(sys.argv[3]) as f:
    f.readline()
    n = int(f.readline().split()[1])
    ram = bytearray(512 * 256)
    for line in f:
        lba, hexs = line.split()
        ram[512 * int(lba):512 * int(lba) + 512] = bytes.fromhex(hexs)
    assert n <= 256
open(sys.argv[4], "wb").write(ram)' ../in/oodos.sparse card.img ../in/oodos-ram.sparse ../out/RAM1X.IMG
mcopy -n -i card.img@@1048576 ::/OODOS/A.IMG ../out/A1X.IMG
mcopy -n -i card.img@@1048576 ::/OODOS/B.IMG ../out/B1X.IMG
mcopy -n -i card.img@@1048576 ::/DISKS/CPM.DSK ../out/CPM1X.DSK
mcopy -n -i card.img@@1048576 ::/DISKS/ODD.DSK ../out/ODD1X.DSK

# Each as cpmtools sees it, for the log; and fsck.cpm clean on each, 1.x's included.
cd ..
for i in C8M.IMG:oodos-8m C32M.IMG:oodos-32m CRAM.IMG:oodos-ram BLANKR.IMG:oodos-ram APPLE.DSK:apple-do \
         BLANKA.DSK:apple-do A1X.IMG:oodos-8m B1X.IMG:oodos-8m CPM1X.DSK:apple-do RAM1X.IMG:oodos-ram; do
    img=${i%%:*}
    fmt=${i#*:}
    echo "== $img ($fmt)"
    cpmls -f "$fmt" -l "out/$img"
    fsck.cpm -f "$fmt" -n "out/$img"
done
ls -l out
