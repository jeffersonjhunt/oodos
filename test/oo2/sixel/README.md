# test_oo2_sixel's files

These are data files for test_oo2_sixel.cpp (OODOS 2.14, oodos issue 96). They go on progcard.img's root as
`BLOCKS.SIX`, `OVER.TXT`, `REPS.SIX`, `HLS.SIX` and `HLSRGB.SIX`, and the shell's `TYPE` writes them to a terminal.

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

## reps.six

(oodos issue 195) A sixel image 700 x 36 pixels, written by the Python below (`python3 gen.py > reps.six`), for the
case that checks every pixel the decoder draws. P2 is 1, so the pixels no sixel sets are transparent. Its six colours
are defined at the start in percent (100 and 0, so `$0F00`, `$00F0`, `$000F`, `$0FF0`, `$0F0F` and `$00FF`). Each
band is written as an encoder writes one: a pass per colour, `$` between them, a run of the same sixel as a repeat
(`!n`) when it is 3 or more, empty sixels (`?`) where the colour has no pixel, often repeated, and a pass's empty
columns at its end left out. The pixels' colours come in runs across of 1 to 40 columns, a run's colour changing
every two lines and at each band, so a sixel has some of its bits set in several colours; in the last band, past
column 200, one run of 500 columns of the first colour goes on past the right edge of a 640-pixel screen. The test
works out each pixel by the same rule (`colour()`).

```python
import sys
W, H = 700, 36
RUNS = [1, 2, 3, 4, 7, 16, 40, 1, 1, 5, 24, 2, 9]
COLOURS = [(100, 0, 0), (0, 100, 0), (0, 0, 100), (100, 100, 0), (100, 0, 100), (0, 100, 100)]

def run_of(x):
    """The run that column x is in, the runs taken in turn from RUNS, round again."""
    i = 0
    while x >= RUNS[i % len(RUNS)]:
        x -= RUNS[i % len(RUNS)]
        i += 1
    return i

def colour(x, y):
    """0 transparent, else colour register 1-6."""
    if y >= 30 and x >= 200:
        return 1 if x < 700 else 0
    if x >= 200:
        return 0
    return (run_of(x) * 3 + y // 2 + y // 6) % 7

out = '\x1bP0;1;0q"1;1;%d;%d' % (W, H)
for i, (r, g, b) in enumerate(COLOURS):
    out += '#%d;2;%d;%d;%d' % (i + 1, r, g, b)
for band in range(H // 6):
    passes = []
    for c in range(1, 7):
        sixels = [sum(1 << l for l in range(6) if colour(x, band * 6 + l) == c) for x in range(W)]
        while sixels and sixels[-1] == 0:
            sixels.pop()
        if not sixels:
            continue
        s, x = '#%d' % c, 0
        while x < len(sixels):
            n = 1
            while x + n < len(sixels) and sixels[x + n] == sixels[x]:
                n += 1
            ch = chr(63 + sixels[x])
            s += ch * n if n < 3 else '!%d%s' % (n, ch)
            x += n
        passes.append(s)
    out += '$'.join(passes) + ('-' if band < H // 6 - 1 else '')
out += '\x1b\\'
sys.stdout.write(out)
```

## hls.six and hlsrgb.six

(oodos issue 181) Two sixel images 192 x 12 pixels, written by the Python below (`python3 gen.py hls > hls.six`,
`python3 gen.py rgb > hlsrgb.six`), for the case that checks colour registers given in HLS. Each is twelve blocks of
16 x 12 side by side, a register each, P2 1. `hls.six` defines its registers in HLS (`#n;1;H;L;S`, the sixel
standard's hue: 0 blue, 120 red, 240 green), `hlsrgb.six` the same colours in RGB percent (`#n;2;R;G;B`). Each
register's HLS and RGB are the same colour exactly (red, green, blue, white, black, a grey, magenta-red, yellow,
cyan, a dark and a light colour of part saturation, and a hue of 360, taken round again as blue), so the two images
draw the same pixels.

```python
import sys
# (H, L, S) in the sixel standard's HLS (hue 0 blue, 120 red, 240 green), and the same colour in RGB percent
REGS = [((120, 50, 100), (100, 0, 0)), ((240, 50, 100), (0, 100, 0)), ((0, 50, 100), (0, 0, 100)),
        ((0, 100, 0), (100, 100, 100)), ((0, 0, 0), (0, 0, 0)), ((200, 40, 0), (40, 40, 40)),
        ((90, 50, 100), (100, 0, 50)), ((180, 50, 100), (100, 100, 0)), ((300, 50, 100), (0, 100, 100)),
        ((120, 25, 60), (40, 10, 10)), ((240, 75, 60), (60, 90, 60)), ((360, 50, 100), (0, 0, 100))]
hls = sys.argv[1] == 'hls'
out = '\x1bP0;1;0q"1;1;%d;12' % (16 * len(REGS))
for i, (h, r) in enumerate(REGS):
    out += '#%d;%d;%d;%d;%d' % ((i + 1, 1) + h if hls else (i + 1, 2) + r)
band = ''.join('#%d!16~' % (i + 1) for i in range(len(REGS)))
out += band + '-' + band + '\x1b\\'
sys.stdout.write(out)
```
