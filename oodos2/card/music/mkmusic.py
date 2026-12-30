#!/usr/bin/env python3
# Copyright (c) 2026 Jefferson J. Hunt. Released under the MIT License (the repository's LICENSE).
"""mkmusic.py: the card's sample music (OODOS 2.18, oodos issue 291), SYSTEM:/Documents/Music, made at the build from
this one song, the same bytes every run: integers only (but for the SID's frequencies, each worked out in floating
point and rounded to an integer), every sound synthesised here, no third-party audio.

    python3 -I mkmusic.py OUT

Writes into OUT:

    SAMPLE.MOD  a ProTracker MOD (31 samples, M.K.), four channels: a pulse lead, a triangle bass, a drum and a hat,
                each sample made below; two patterns of 64 rows at speed 6 and 125 BPM (120 ms a row), about 15 s,
                played once
    SAMPLE.WAV  (not on the card) SAMPLE.MOD played by this script's own small player: 16-bit mono at 44,100 Hz, for
                lame to make SAMPLE.MP3 from (oodos2/Makefile)
    tune.inc    the same song for sample.s, the SID tune's player, as ca65 data: a row of three voices' notes, and
                the SID's frequencies for the notes it uses (sample.s says how it plays them)

The song is in C: C, Am, F and G, then C, Am, F and G, and C. Each file names its copyright and the MIT License in its
own fields: the MOD's title and sample names, the SID's header (sample.s), the MP3's ID3 tag (oodos2/Makefile).
"""
import os
import struct
import sys

NOTES = ['C-', 'C#', 'D-', 'D#', 'E-', 'F-', 'F#', 'G-', 'G#', 'A-', 'A#', 'B-']
# ProTracker's periods, finetune 0, C-1 to B-3
PERIODS = [856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
           428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
           214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]
ROWS = 64
SPEED = 6                       # ticks a row
RATE = 44100                    # SAMPLE.WAV's
TICK = RATE * 5 // (2 * 125)    # a tick at 125 BPM: 2.5 / 125 s, 882 samples
PAULA = 3546895                 # the Amiga's (PAL) clock / 2: a sample's rate is this / its period

# The song, a bar (16 rows) at a time: each bar's chord root (the bass's), and the lead's notes as (row, note).
# A note is NOTES's name and an octave, 1 to 3. '===' ends the note before it.
BARS = [
    ('C-1', [(0, 'E-3'), (4, 'D-3'), (6, 'C-3'), (8, 'D-3'), (12, 'E-3'), (14, 'E-3')]),
    ('A-1', [(0, 'E-3'), (4, 'D-3'), (8, 'C-3'), (12, 'A-2')]),
    ('F-1', [(0, 'C-3'), (4, 'D-3'), (8, 'F-3'), (12, 'E-3'), (14, 'D-3')]),
    ('G-1', [(0, 'D-3'), (4, 'B-2'), (8, 'G-2'), (12, 'B-2'), (14, 'D-3')]),
    ('C-1', [(0, 'G-3'), (4, 'E-3'), (6, 'C-3'), (8, 'E-3'), (12, 'G-3')]),
    ('A-1', [(0, 'A-3'), (4, 'G-3'), (8, 'E-3'), (12, 'C-3')]),
    ('F-1', [(0, 'F-3'), (4, 'A-3'), (8, 'G-3'), (12, 'F-3'), (14, 'D-3')]),
    ('C-1', [(0, 'E-3'), (4, 'D-3'), (8, 'C-3'), (14, '===')]),
]
LEAD, BASS, DRUM, HAT = 1, 2, 3, 4      # the samples' numbers, and the channels' (1 to 4)


def note(n):
    """A note's index into PERIODS (0 is C-1)."""
    return NOTES.index(n[:2]) + 12 * (int(n[2]) - 1)


def rows():
    """The song's rows: for each, four channels' (sample, note index or None, volume or None); None, nothing new."""
    out = []
    for b, (root, lead) in enumerate(BARS):
        last = b == len(BARS) - 1
        bar = [[None] * 4 for _ in range(16)]
        for r, n in lead:
            bar[r][0] = (0, None, 0) if n == '===' else (LEAD, note(n), None)
        r0 = note(root)
        for r in ((0,) if last else (0, 6, 8, 12)):
            bar[r][1] = (BASS, r0 + (12 if r in (6, 12) else 0), None)
        for r in ((0,) if last else (0, 8, 10)):
            bar[r][2] = (DRUM, note('C-2'), None)
        for r in (() if last else (2, 4, 6, 10, 12, 14)):
            bar[r][3] = (HAT, note('C-3'), 32 if r % 4 == 2 else None)
        if last:                        # the end: the bass and the drum's last note let ring, then taken down
            bar[12][1] = (0, None, 16)
        out += bar
    return out


def lfsr(n, seed=0xACE1):
    """n noise bytes, -128 to 127, from a 16-bit LFSR: the same everywhere."""
    s, out = seed, []
    for _ in range(n):
        bit = (s ^ (s >> 2) ^ (s >> 3) ^ (s >> 5)) & 1
        s = (s >> 1) | (bit << 15)
        out.append((s & 0xFF) - 128)
    return out


def samples():
    """The four samples, signed 8-bit, each with its name, volume and loop (start and length, in bytes; 0 none)."""
    lead = [72 if i < 16 else -72 for i in range(64)]                   # a 25% pulse: C-3 at 259 Hz
    bass = [(i * 8 - 128 if i < 32 else 383 - i * 8) for i in range(64)]  # a triangle: C-1 at 65 Hz
    bass = [max(-127, min(127, v)) for v in bass]
    noise = lfsr(1600)
    drum = []
    p, phase = 20, 0
    for i in range(1600):               # a drop in pitch under a little noise, dying away
        env = 1600 - i
        phase += 1
        if phase >= p:
            phase = 0
            p += 1
        tone = 100 if phase < p // 2 else -100
        drum.append((tone * 3 + noise[i]) * env // (4 * 1600))
    hat = [v * (300 - i) // 300 for i, v in enumerate(lfsr(300, 0x1D2B))]
    return [
        ('lead (c) 2026 J. Hunt', 40, lead, 0, 64),
        ('bass MIT License', 48, bass, 0, 64),
        ('drum OODOS sample', 64, drum, 0, 0),
        ('hat', 24, hat, 0, 0),
    ]


def mod(song, smp):
    m = bytearray(1084)
    m[0:20] = b'OODOS 2.18 sample'.ljust(20, b'\0')
    for i, (name, vol, data, ls, ll) in enumerate(smp):
        s = 20 + i * 30
        m[s:s + 22] = name.encode('ascii').ljust(22, b'\0')
        m[s + 22:s + 24] = struct.pack('>H', len(data) // 2)
        m[s + 25] = vol
        m[s + 26:s + 28] = struct.pack('>H', ls // 2)
        m[s + 28:s + 30] = struct.pack('>H', ll // 2 if ll else 1)
    npat = len(song) // ROWS
    m[950] = npat                       # the positions: each pattern once
    m[951] = 0
    m[952:952 + npat] = bytes(range(npat))
    m[1080:1084] = b'M.K.'
    for row in song:
        for c in row:
            smpn, n, vol = c if c else (0, None, None)
            period = PERIODS[n] if n is not None else 0
            eff, par = (0xC, vol) if vol is not None else (0, 0)
            m += bytes([(smpn & 0xF0) | (period >> 8), period & 0xFF, ((smpn & 0x0F) << 4) | eff, par])
    for _, _, data, _, _ in smp:
        m += bytes(v & 0xFF for v in data)
    return bytes(m)


def render(song, smp):
    """SAMPLE.MOD played: each tick of each row, the four channels stepped through their samples and summed."""
    ch = [dict(s=None, pos=0, step=0, vol=0) for _ in range(4)]
    out = bytearray()
    for row in song:
        for c, cell in zip(ch, row):
            if not cell:
                continue
            smpn, n, vol = cell
            if smpn:
                c['s'] = smp[smpn - 1]
                c['vol'] = c['s'][1]
            if n is not None and c['s']:
                c['pos'] = 0
                c['step'] = (PAULA << 16) // (PERIODS[n] * RATE)
            if vol is not None:
                c['vol'] = vol
        for _ in range(SPEED * TICK):
            mix = 0
            for c in ch:
                s = c['s']
                if s is None:
                    continue
                data, ls, ll = s[2], s[3], s[4]
                i = c['pos'] >> 16
                if i >= len(data):
                    if not ll:
                        c['s'] = None
                        continue
                    c['pos'] -= ll << 16
                    i = c['pos'] >> 16
                mix += data[i] * c['vol']
                c['pos'] += c['step']
            out += struct.pack('<h', max(-32768, min(32767, mix * 3 // 2)))
    body = b'WAVE' + b'fmt ' + struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + \
        b'data' + struct.pack('<I', len(out)) + bytes(out)
    return b'RIFF' + struct.pack('<I', len(body)) + body


def tune_inc(song):
    """The SID's song: a row a line, three voices (lead, bass, drum), each 0 (nothing new), 1 (the note let go) or 2 +
    an index into the frequency tables; then the tables, for the PAL SID's clock, 985,248 Hz, an octave up from the
    MOD's (C-1 as 65 Hz)."""
    used = sorted({c[1] for row in song for c in row[:3] if c and c[1] is not None})
    idx = {n: 2 + i for i, n in enumerate(used)}
    lines = ['; tune.inc: made by mkmusic.py from its song (oodos issue 291); not edited by hand', 'song:']
    for row in song:
        v = []
        for c in row[:3]:
            if not c:
                v.append(0)
            elif c[1] is None:
                v.append(1 if c[2] == 0 else 0)
            else:
                v.append(idx[c[1]])
        lines.append('        .byte %d, %d, %d' % tuple(v))
    lines.append('song_end:')
    # f = 65.406 Hz x 2^(n / 12) for C-1 at index 0; the SID's register is f x 2^24 / 985,248, rounded
    lo, hi = [], []
    for n in used:
        f1000 = 65406 * 2 ** (n / 12)                   # (the song's one float: rounded once, below)
        reg = round(f1000 * (1 << 24) / (985248 * 1000))
        lo.append(reg & 0xFF)
        hi.append(reg >> 8)
    lines.append('freq_lo: .byte ' + ', '.join(map(str, lo)))
    lines.append('freq_hi: .byte ' + ', '.join(map(str, hi)))
    return '\n'.join(lines) + '\n'


def main():
    if len(sys.argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    song, smp = rows(), samples()
    for name, data in (('SAMPLE.MOD', mod(song, smp)), ('SAMPLE.WAV', render(song, smp)),
                       ('tune.inc', tune_inc(song).encode('ascii'))):
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)
    return 0


if __name__ == '__main__':
    sys.exit(main())
