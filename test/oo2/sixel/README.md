# test_oo2_sixel's files

These are data files for test_oo2_sixel.cpp (OODOS 2.14, oodos issue 96). They go on progcard.img's root as
`BLOCKS.SIX` and `OVER.TXT`, and the shell's `TYPE` writes them to a terminal.

## blocks.six

A sixel image 64 x 48 pixels, made by a standard sixel tool, libsixel's `img2sixel` 1.10.5. It is four blocks of
32 x 24: red at the top left, green at the top right, blue at the bottom left and yellow at the bottom right. Its
colours are 97% (img2sixel's rounding of 255), which OODOS takes to 15 of 4 bits, so they are `$0F00`, `$00F0`,
`$000F` and `$0FF0`. The source image was a binary PPM written by this Python, then encoded with
`img2sixel blocks.ppm > blocks.six`:

```python
w, h = 64, 48
colours = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)]
with open('blocks.ppm', 'wb') as f:
    f.write(b'P6\n%d %d\n255\n' % (w, h))
    for y in range(h):
        for x in range(w):
            f.write(bytes(colours[(x >= 32) + 2 * (y >= 24)]))
```

## over.txt

Text with escape codes, for the case where text erases an image. It is `ESC [ 2 ; 1 H ABCD` (four characters on the
image's first row, over its red block), `ESC [ 3 ; 5 H ESC [ K` (its second row erased from the fifth column, through
its green block), then `ESC [ 6 ; 1 H`, below the image.
