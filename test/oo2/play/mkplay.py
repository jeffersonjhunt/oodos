#!/usr/bin/env python3
# mkplay.py: test_oo2_play's sound files (OODOS 2.17, oodos issue 269), made at the build, the same bytes every run,
# every one synthesised here: no third-party audio.
#
#   python3 -I mkplay.py OUT
#
# Writes into OUT the files playcard.img carries in SYSTEM.OOF's root, for PLAY to play:
#
#   TONE.WAV   16-bit PCM, stereo, 22,050 Hz, TONE_FRAMES frames: a triangle tone on the left (period 50 frames,
#              441 Hz) and another on the right (period 74), so a chunk lost or played twice changes the frames the
#              card plays. Its header walks chunks as a reader must: a 18-byte "fmt " (cbSize 0), a "LIST" before
#              "data" and a "junk" chunk after it, which isn't sound and mustn't be played.
#   TONE.PCM   (not on the card) TONE.WAV's data chunk alone: the frames the card should play, for the test.
#   DEEP.WAV   24-bit PCM, mono, 8,000 Hz: a format the card can't play.
#   BAD.WAV    a damaged WAV: after its "fmt ", a chunk whose size (0xFFFFFFF8) runs past the file's end, which, added
#              to where it starts, would wrap back to it: a reader that steps over it without the check loops for ever.
#   SILENT.MP3 an ID3v2 tag, then MP3_FRAMES frames of MPEG-1 Layer III, 320 kbit/s, 32,000 Hz, stereo, each with
#              valid headers and zero side information and main data: silence, 1,152 frames of sound each.
#   TUNE.SID   a PSID (version 2) of three songs, start song 1, whose 6510 player is our own few bytes at $1000:
#              init stores the song (A, 0 for song 1) at $1080; play counts its calls at $1081.
#   SHORT.MOD  a ProTracker MOD (31 samples, M.K.): one position, one pattern, a square wave struck at row 0 and a
#              pattern break at row 3, so the song ends after 4 rows (480 ms at speed 6).
#   NOTE.TXT   text: not a sound file.
import os
import struct
import sys

TONE_RATE = 22050
TONE_FRAMES = 20000
MP3_FRAMES = 60
SID_INIT = 0x1000
SID_PLAY = 0x1004
SID_SONG_AT = 0x1080


def tri(i, period, amp):
    """A triangle wave's sample i: integers, so the bytes are the same everywhere."""
    p = i % period
    half = period // 2
    v = p if p < half else period - p
    return (v * 2 * amp) // half - amp


def chunk(tag, body):
    pad = b'\0' if len(body) & 1 else b''
    return tag + struct.pack('<I', len(body)) + body + pad


def wav(channels, rate, bits, data, fmt_extra=b'', before=b'', after=b''):
    align = channels * bits // 8
    fmt = struct.pack('<HHIIHH', 1, channels, rate, rate * align, align, bits) + fmt_extra
    body = b'WAVE' + chunk(b'fmt ', fmt) + before + chunk(b'data', data) + after
    return b'RIFF' + struct.pack('<I', len(body)) + body


def tone():
    pcm = bytearray()
    for i in range(TONE_FRAMES):
        pcm += struct.pack('<hh', tri(i, 50, 12000), tri(i, 74, 9000))
    return bytes(pcm)


def deep():
    pcm = bytearray()
    for i in range(800):
        v = tri(i, 40, 3000000)
        pcm += struct.pack('<i', v)[:3]
    return wav(1, 8000, 24, bytes(pcm))


def bad():
    fmt = struct.pack('<HHIIHH', 1, 1, 8000, 16000, 2, 16)
    body = b'WAVE' + chunk(b'fmt ', fmt) + b'junk' + struct.pack('<I', 0xFFFFFFF8) + bytes(16)
    return b'RIFF' + struct.pack('<I', len(body)) + body


def mp3():
    # ID3v2.3: its size (syncsafe) counts what follows its 10 bytes; here padding alone.
    tag_body = bytes(22)
    tag = b'ID3' + bytes([3, 0, 0]) + bytes([0, 0, 0, len(tag_body)]) + tag_body
    # MPEG-1 (11), Layer III (01), no CRC (1): FF FB; bitrate 320 (1110), 32,000 Hz (10), no padding: E8; stereo,
    # no mode extension, no copyright, not original, no emphasis: 00. 144 x 320,000 / 32,000 = 1,440 bytes a frame;
    # after the header, 32 bytes of side information (stereo), all 0: main_data_begin 0, every granule empty.
    frame = bytes([0xFF, 0xFB, 0xE8, 0x00]) + bytes(1440 - 4)
    return tag + frame * MP3_FRAMES


def psid():
    def text(s):
        return s.encode('ascii').ljust(32, b'\0')

    h = bytearray()
    h += b'PSID'
    h += struct.pack('>HHHHHHHI', 2, 0x7C, 0, SID_INIT, SID_PLAY, 3, 1, 0)
    h += text('Three') + text('OODOS') + text('2026 One Off Endeavors')
    h += struct.pack('>HBBH', 0x0014, 0, 0, 0)      # flags: PAL, the 6581; no start page; no second SID
    assert len(h) == 0x7C
    code = bytes([0x8D, SID_SONG_AT & 0xFF, SID_SONG_AT >> 8, 0x60,                 # init: STA $1080; RTS
                  0xEE, (SID_SONG_AT + 1) & 0xFF, (SID_SONG_AT + 1) >> 8, 0x60])    # play: INC $1081; RTS
    code = code.ljust(SID_SONG_AT + 2 - SID_INIT, b'\0')
    return bytes(h) + struct.pack('<H', SID_INIT) + code


def mod():
    words = 16
    m = bytearray(1084 + 1024 + words * 2)
    m[0:5] = b'SHORT'
    s = 20                                          # sample 1's header
    m[s:s + 6] = b'square'
    m[s + 22:s + 24] = struct.pack('>H', words)
    m[s + 25] = 64                                  # its volume
    m[s + 28:s + 30] = struct.pack('>H', words)     # looped whole
    m[950] = 1                                      # one position, restart 0, pattern 0
    m[1080:1084] = b'M.K.'
    row = 1084
    for c in range(2):                              # row 0: C-2 of sample 1 on channels 1 and 2
        m[row + c * 4:row + c * 4 + 4] = bytes([0x01, 0xAC, 0x10, 0x00])
    r3 = row + 3 * 16                               # row 3, channel 1: D00, the pattern break
    m[r3:r3 + 4] = bytes([0x00, 0x00, 0x0D, 0x00])
    for i in range(words * 2):
        m[1084 + 1024 + i] = 0x40 if i < words else 0xC0
    return bytes(m)


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    pcm = tone()
    files = {
        'TONE.WAV': wav(2, TONE_RATE, 16, pcm, fmt_extra=b'\0\0',
                        before=chunk(b'LIST', b'INFOISFT' + struct.pack('<I', 6) + b'mkplay'),
                        after=chunk(b'junk', bytes(range(1, 101)))),
        'TONE.PCM': pcm,
        'DEEP.WAV': deep(),
        'BAD.WAV': bad(),
        'SILENT.MP3': mp3(),
        'TUNE.SID': psid(),
        'SHORT.MOD': mod(),
        'NOTE.TXT': b'This is a note, not a sound.\r\n',
    }
    for name, data in files.items():
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)


if __name__ == '__main__':
    main()
