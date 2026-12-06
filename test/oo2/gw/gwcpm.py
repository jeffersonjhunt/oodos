"""GW2's CP/M volume (test_oo2_gwbasic.cpp): an OODOS 1.x RAM drive's image (oodos-ram, S9's BLANKR.IMG, made by
cpmtools) with two programs as GW-BASIC on the OO-1 saves them, put in its directory here:

    python3 -I gwcpm.py BLANKR.IMG GWBASIC_TEST_DIR OUT

  OO1.BAS   a tokenised SAVE: 255, then the program's bytes, TXTTAB to VARTAB, as oodos/gwbasic/test/basic.py's
            tokeniser makes them (the port's own check of 1.x's tokens: its line links at 1.x's addresses, BASE, which
            LOAD links again), then the ^Z 1.x's close writes, the last record filled with ^Zs (CP/M keeps records)
  OO1A.BAS  an ASCII SAVE (,A): the lines, each ended by CR LF, then ^Z, the record filled likewise

The image is oodos-ram's (oodos/diskdefs): 512-byte sectors, 2 KB blocks, 256 directory entries in blocks 0-3, 8-bit
block numbers. cpmtools's mkfs.cpm -t leaves the label in entry 0 and a date stamps entry in every fourth (3, 7, ...),
so the two files take entries 1 and 2 and blocks 4 and 5, user 0. The project's own.
"""
import sys

BLOCK, DIRBLOCKS, RECORD = 2048, 4, 128

OO1 = """10 A=6*7
20 PRINT "SAVED ON THE OO-1";A
30 IF A>40 THEN PRINT "BIG" ELSE PRINT "SMALL"
40 END
"""
OO1A = b'10 FOR I=1 TO 3:PRINT I;:NEXT\r\n20 PRINT "ASCII FROM THE OO-1"\r\n'


def padded(b):
    b += b"\x1a"
    return b + b"\x1a" * (-len(b) % RECORD)


def main():
    blank, testdir, out = sys.argv[1:4]
    sys.path.insert(0, testdir)
    import basic  # (oodos/gwbasic/test: the port's tokeniser, its mbf.py beside it)

    img = bytearray(open(blank, "rb").read())
    assert img[32] == 0xE5 and img[64] == 0xE5, "entries 1 and 2 aren't free"
    files = [("OO1", "BAS", padded(b"\xff" + basic.tokenise(OO1)[1:])), ("OO1A", "BAS", padded(OO1A))]
    for i, (name, ext, data) in enumerate(files):
        assert len(data) <= BLOCK
        blk = DIRBLOCKS + i
        img[blk * BLOCK:blk * BLOCK + len(data)] = data
        e = bytes([0]) + name.ljust(8).encode() + ext.encode() + bytes([0, 0, 0, len(data) // RECORD])
        e += bytes([blk]) + bytes(15)
        img[32 * (i + 1):32 * (i + 2)] = e
    open(out, "wb").write(img)


if __name__ == "__main__":
    main()
