/* play.c: PLAY, a command program, new in OODOS 2.17 (oodos issue 269; the User's Guide's chapter 3, sh-play): a sound
 * file played on the sound card, from the shell.
 *
 *   PLAY [-s song] path
 *
 * The file's kind is known by its contents, not its name: PSID or RSID first, a SID tune; RIFF and WAVE, a WAV; an
 * ID3 tag or an MPEG audio frame's header first, an MP3; a four-channel MOD's tag at 1080 (M.K., M!K!, FLT4, 4CHN), a
 * MOD. Anything else is said, with an error code, and the card is never taken. Everything is the card's own to play
 * (the Programmer's Guide, chapter 9): a tune by SOP_TUNE_LOAD and TUNE_PLAY on its 6510 and SIDs (-s picks the song,
 * else the file's start song), a MOD by SOP_MOD_LOAD and MOD_PLAY, and a WAV's PCM (8 or 16 bits, 1 or 2 channels,
 * 8,000 to 48,000 Hz) or an MP3 by a stream, fed from the file a chunk at each of the card's NEED events by
 * SND_FLOAD's SOP_STREAM_DATA. A WAV the card can't play (24 or 32 bits, compressed) is refused, saying why.
 *
 * The keys, read without waiting, and only by the foreground (CON_STATUS says no key to a job): Space pauses and
 * resumes, Esc (or ^C) stops. Break is the kernel's, which ends PLAY and puts the card back. The card's events come
 * by IN_OPEN's INK_SOUND alone, and only for a PLAY that starts in the foreground: the input device is one program's
 * at a time, so a PLAY started with & leaves it to the programs that need it (EDIT, HELP, a game) and plays on with no
 * keys. Without the events (a job, or COM1's terminal, which has no input device) PLAY looks at the card's status
 * instead, a few times a second, and feeds a stream while it holds under three seconds, or until its ring is full.
 * With the input a file, no keys are read.
 *
 * One status line, rewritten in place, its time from the card's own count (a stream's frames played, a tune's or a
 * MOD's milliseconds), never a clock; "paused" in place of the time while paused, and at the end "ended" (the file
 * played out) or "stopped" (Esc) in place of the keys, the line then ended. With the output sent to a file, or in the
 * background, the line is written once at the start and once at the end. However PLAY ends, every object is freed and
 * the card given back (SND_CLOSE, or the kernel's at Break). Errors are said as the shell's are, "PLAY: PATH: why",
 * and PLAY ends with an error code: E_UNSUPP for a file it doesn't play, else the call's error. */
#include <string.h>
#include "files.h"

#define CHUNK           16384u  /* a stream's chunk: what PLAY sends at each NEED */
#define RING            262144ul /* the ring the card is asked for: 16 chunks */
#define POLL_MS         3000ul  /* no events: a stream fed while it holds less than this, or until its ring is full */
#define WAIT_MS         100u    /* the most a pass waits for the card's events (the keys looked at between) */
#define POLL_SLEEP      50u     /* COM1: a pass's sleep */
#define E_SHORT         0xFFFFu /* (get's: the file ends too soon) */

enum kind { K_NONE, K_SID, K_WAV, K_MP3, K_MOD };

static unsigned fh;                     /* the file */
static const char *path;
static unsigned char hd[1084];          /* the file's start: its kind, and its header */
static unsigned hgot;                   /* the bytes of it read */
static enum kind kind;

/* What is played: the card's object, and a stream's data in the file. */
static unsigned obj;                    /* the tune, the MOD or the stream; 0 none */
static unsigned long data_at, data_left; /* a stream's data: where it starts, and the bytes still to send */
static int end_sent;                    /* STREAM_END sent */
static unsigned codec, fmt;             /* a stream's: 0 PCM, 1 MP3; bit 0 stereo, bit 1 16 bits */
static unsigned long rate;              /* its rate (0: not known yet) */
static unsigned song, songs;            /* a tune's song, and how many it has */
static char title[33], author[33];

/* The run. */
static int events;                      /* the card's events come (IN_OPEN done) */
static int paused, esc, done, seen_play;
static unsigned err;                    /* an error that ended it */
static const char *card_why;            /* the card's reason, said at the end */
static unsigned long secs;              /* the time played, in seconds */
static unsigned long shown = 0xFFFFFFFFul; /* the seconds on the line, so it's rewritten as they change */
static int fg, live, to_file, keyed;    /* the foreground; the line rewritten in place; the output a file; keys read
                                           (not with the input a file) */
static unsigned cols = 80;
static unsigned prev_len;               /* the line's length as last written */
static char ln[160];
static unsigned char st[SNR_TINFO];     /* a status or info reply */
static struct in_sound ev[8];
static struct con_size z;
static struct {                         /* PROC_LIST's block: room for every process */
    uint16_t len, count;
    struct proc_entry e[64];
} pl;

static unsigned u16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static unsigned long u32(const unsigned char *p)
{
    return u16(p) | (unsigned long)u16(p + 2) << 16;
}

static void put16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static void put32(unsigned char *p, unsigned long v)
{
    put16(p, (unsigned)v);
    put16(p + 2, (unsigned)(v >> 16));
}

/* n in decimal at the end of d (cap bytes, its 0 included). */
static void catu(char *d, unsigned long n, unsigned cap)
{
    char b[11];
    int i = 10;

    b[10] = 0;
    do {
        b[--i] = (char)('0' + (unsigned)(n % 10ul));
        n /= 10ul;
    } while (n);
    scat(d, b + i, cap);
}

static void why(const char *w)
{
    say_why(path, w);
}

/* n bytes at the file's position `at` into b: 0, or the error (E_SHORT if the file ends sooner). */
static unsigned get(unsigned long at, void *b, unsigned n)
{
    unsigned e, got;

    if ((e = fs_seek(fh, (long)at, FSS_SET, 0)) != 0 || (e = fs_read(fh, b, n, &got)) != 0)
        return e;
    return got == n ? 0 : E_SHORT;
}

/* ---- what the file is ---- */

/* An MP3 frame's header: 11 bits of sync; a version not reserved (01); Layer III (01); a bitrate neither free (0000)
 * nor bad (1111); a rate not reserved (11). */
static int is_mpeg(const unsigned char *h)
{
    return h[0] == 0xFF && (h[1] & 0xE0) == 0xE0 && (h[1] & 0x18) != 0x08 && (h[1] & 0x06) == 0x02 &&
           (h[2] & 0xF0) != 0xF0 && (h[2] & 0xF0) != 0 && (h[2] & 0x0C) != 0x0C;
}

static const unsigned mp3_rates[3] = { 44100u, 48000u, 32000u };
static const unsigned mp3_kbps[2][15] = {      /* Layer III's: MPEG-1's, then MPEG-2's and 2.5's, by the index */
    { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 },
    { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
};

/* An MP3 header's rate, in Hz. */
static unsigned long mp3_rate(const unsigned char *h)
{
    unsigned v = (h[1] >> 3) & 3u;      /* 3 MPEG-1, 2 MPEG-2, 0 MPEG-2.5 */

    return (unsigned long)mp3_rates[(h[2] >> 2) & 3u] >> (v == 3 ? 0 : v == 2 ? 1 : 2);
}

/* An MP3 frame's length in bytes, from its header. */
static unsigned long mp3_len(const unsigned char *h)
{
    int one = ((h[1] >> 3) & 3u) == 3;
    unsigned long kbps = mp3_kbps[!one][h[2] >> 4];

    return (one ? 144000ul : 72000ul) * kbps / mp3_rate(h) + ((h[2] >> 1) & 1u);
}

static int is_mod_tag(const unsigned char *t)
{
    return !memcmp(t, "M.K.", 4) || !memcmp(t, "M!K!", 4) || !memcmp(t, "FLT4", 4) || !memcmp(t, "4CHN", 4);
}

static enum kind kind_of(void)
{
    if (hgot >= 4 && (!memcmp(hd, "PSID", 4) || !memcmp(hd, "RSID", 4)))
        return K_SID;
    if (hgot >= 12 && !memcmp(hd, "RIFF", 4) && !memcmp(hd + 8, "WAVE", 4))
        return K_WAV;
    if (hgot >= 10 && !memcmp(hd, "ID3", 3) && hd[3] <= 4 && !((hd[6] | hd[7] | hd[8] | hd[9]) & 0x80))
        return K_MP3;           /* (an ID3v2 tag: its frame header after it checked by mp3_head) */
    if (hgot >= 4 && is_mpeg(hd))
        return K_MP3;
    if (hgot >= 1084 && is_mod_tag(hd + 1080))
        return K_MOD;
    return K_NONE;
}

/* A WAV's chunks walked: its fmt read and checked, its data found. 0, or 1 (said). */
static int wav_head(void)
{
    unsigned long at = 12, size, end;
    unsigned char c[16];
    unsigned tag = 0, bits = 0, chans = 0, e;
    int have_fmt = 0;
    char w[48];

    if ((e = fs_seek(fh, 0, FSS_END, &end)) != 0) {
        say_err(me, path, e);
        return 1;
    }
    for (;;) {
        if (at > end || end - at < 8u || get(at, c, 8)) {
            why("a damaged WAV (no data chunk)");
            return 1;
        }
        size = u32(c + 4);
        if (!memcmp(c, "fmt ", 4)) {
            if (size < 16 || get(at + 8u, c, 16)) {
                why("a damaged WAV (its format)");
                return 1;
            }
            tag = u16(c);
            chans = u16(c + 2);
            rate = u32(c + 4);
            bits = u16(c + 14);
            if (tag == 0xFFFEu && size >= 26 && !get(at + 32u, c, 2))   /* WAVE_FORMAT_EXTENSIBLE: its subformat */
                tag = u16(c);
            have_fmt = 1;
        } else if (!memcmp(c, "data", 4)) {
            if (!have_fmt) {
                why("a damaged WAV (its data before its format)");
                return 1;
            }
            data_at = at + 8u;
            data_left = size;
            if (data_left > end - data_at)      /* (a header that says more than the file has: what there is) */
                data_left = end - data_at;
            break;
        }
        if (size > end - at - 8u) {     /* (a chunk past the file's end: never stepped over, so `at` can't wrap) */
            why("a damaged WAV (a chunk runs past its end)");
            return 1;
        }
        at += 8u + size + (size & 1u);
    }
    w[0] = 0;
    if (tag != 1)
        scpy(w, "compressed", sizeof w);
    else if (bits != 8 && bits != 16) {
        catu(w, bits, sizeof w);
        scat(w, "-bit", sizeof w);
    } else if (chans < 1 || chans > 2) {
        catu(w, chans, sizeof w);
        scat(w, " channels", sizeof w);
    } else if (rate < 8000ul || rate > 48000ul) {
        catu(w, rate, sizeof w);
        scat(w, " Hz", sizeof w);
    }
    if (w[0]) {
        oerr(1);
        out(me);
        out(": ");
        out(path);
        out(": WAV format the sound card can't play (");
        out(w);
        out(")");
        outnl();
        oerr(0);
        return 1;
    }
    codec = 0;
    fmt = (chans == 2 ? 1u : 0u) | (bits == 16 ? 2u : 0u);
    data_left -= data_left % ((unsigned long)chans * (bits / 8u));     /* whole frames */
    return 0;
}

/* An MP3's first frame, after its ID3v2 tag if it has one: its rate and channels. It must be an MP3 frame's header,
 * and, unless the file ends with that frame, the next frame's must follow it, of the same version and rate: else 1,
 * not an MP3 (a text file that starts FF FE, say), and the card isn't taken. The whole file is sent: the card skips a
 * tag itself. */
static int mp3_head(void)
{
    unsigned long at = 0, end, next;
    unsigned char h[4], n[4];

    codec = 1;
    if (fs_seek(fh, 0, FSS_END, &end))
        return 1;
    if (!memcmp(hd, "ID3", 3))
        at = 10ul + ((unsigned long)hd[6] << 21 | (unsigned long)hd[7] << 14 | (unsigned)hd[8] << 7 | hd[9]) +
             (hd[5] & 0x10 ? 10u : 0u);
    if (at > end || end - at < 4 || get(at, h, 4) || !is_mpeg(h))
        return 1;
    next = at + mp3_len(h);
    if (next <= end && end - next >= 4 &&
        (get(next, n, 4) || !is_mpeg(n) || (n[1] & 0xFE) != (h[1] & 0xFE) || (n[2] & 0x0C) != (h[2] & 0x0C)))
        return 1;
    rate = mp3_rate(h);
    fmt = 2u | ((h[3] & 0xC0) != 0xC0 ? 1u : 0u);
    data_at = 0;
    data_left = end;
    return 0;
}

/* ---- the status line ---- */

/* 1 if PLAY has the console. */
static int foreground(void)
{
    unsigned id, parent, n, i;

    if (proc_self(&id, &parent))
        return 1;
    pl.len = sizeof pl;
    if (proc_list((struct proc_list *)&pl, &n))
        return 1;
    for (i = 0; i < pl.count; i++)
        if (pl.e[i].id == id)
            return (pl.e[i].flags & PLF_FG) != 0;
    return 1;
}

/* What is playing, for the line: "MP3, 44100 Hz stereo", "\"Title\" by Author" and ", song 2 of 3". `keep` 0, the
 * part that is cut short if the line is too long for the terminal (a tune's title and author, the rest's all); 1,
 * the part kept whole (a tune's song). */
static void what(char *d, unsigned cap, int keep)
{
    if (kind == K_SID && keep) {
        scat(d, ", song ", cap);
        catu(d, song, cap);
        scat(d, " of ", cap);
        catu(d, songs, cap);
    } else if (keep)
        ;
    else if (kind == K_SID) {
        if (title[0]) {
            scat(d, "\"", cap);
            scat(d, title, cap);
            scat(d, "\"", cap);
        } else
            scat(d, "SID tune", cap);
        if (author[0]) {
            scat(d, " by ", cap);
            scat(d, author, cap);
        }
    } else if (kind == K_MOD) {
        scat(d, "MOD", cap);
        if (title[0]) {
            scat(d, " \"", cap);
            scat(d, title, cap);
            scat(d, "\"", cap);
        }
    } else {
        scat(d, kind == K_WAV ? "WAV" : "MP3", cap);
        if (rate) {
            scat(d, ", ", cap);
            catu(d, rate, cap);
            scat(d, fmt & 1u ? " Hz stereo" : " Hz mono", cap);
        }
    }
}

/* The line written: in place (live: from the line's start, what was longer before blanked), or (not live) only at
 * the start and the end; `final`, the end, the line then ended. It is kept to the terminal's width less a column,
 * so it never wraps: what is playing is cut short first. */
static void line_out(int final)
{
    char tail[48], k[24];
    unsigned n, room, i;

    if (!live && !final && prev_len)
        return;
    scpy(tail, "", sizeof tail);
    what(tail, sizeof tail, 1);
    scat(tail, "   ", sizeof tail);
    if (paused && !final)
        scat(tail, "paused", sizeof tail);
    else {
        catu(tail, secs / 60ul, sizeof tail);
        scat(tail, secs % 60ul < 10ul ? ":0" : ":", sizeof tail);
        catu(tail, secs % 60ul, sizeof tail);
    }
    k[0] = 0;
    if (final)
        scpy(k, esc ? "stopped" : err ? "" : "ended", sizeof k);
    else if (fg)
        scpy(k, "Space pause, Esc stop", sizeof k);
    if (k[0]) {
        scat(tail, "   ", sizeof tail);
        scat(tail, k, sizeof tail);
    }
    scpy(ln, "PLAY: ", sizeof ln);
    scat(ln, leaf(path), sizeof ln);
    scat(ln, ", ", sizeof ln);
    what(ln, sizeof ln, 0);
    room = cols > 1u ? cols - 1u : 79u;
    if (room > sizeof ln - 1u)
        room = sizeof ln - 1u;
    n = slen(tail);
    if (slen(ln) + n > room) {          /* (what is playing cut short, marked "...", then the rest if it must) */
        ln[n + 3u < room ? room - n - 3u : 0] = 0;
        scat(ln, "...", room + 1u);
    }
    scat(ln, tail, room + 1u);
    n = slen(ln);
    if (live)
        outc('\r');
    out(ln);
    if (live)
        for (i = n; i < prev_len; i++)
            outc(' ');
    prev_len = n;
    if (final || !live)
        outnl();
    else
        oflush();
}

/* n bytes of a header's text field into d (n + 1 bytes), ended at its first 0, a control byte ($00-$1F, $7F) shown
 * as '?' so the line's escape codes and its width aren't upset by it. */
static void field(char *d, const unsigned char *f, unsigned n)
{
    unsigned i;

    for (i = 0; i < n && f[i]; i++)
        d[i] = f[i] < 0x20 || f[i] == 0x7F ? '?' : (char)f[i];
    d[i] = 0;
}

/* ---- the card ---- */

static unsigned cmd(unsigned op, unsigned char *a, unsigned alen, unsigned char *res, unsigned rlen)
{
    unsigned n = rlen;

    return snd_cmd(op, a, alen, res, res ? &n : 0);
}

/* A command on the object: its handle the arguments' first two bytes. */
static unsigned cmd_obj(unsigned op, unsigned char *res, unsigned rlen)
{
    unsigned char a[2];

    put16(a, obj);
    return cmd(op, a, 2, res, rlen);
}

/* A stream's next chunk from the file: 0, or the error (E_NOMEM: no room in its ring yet). STREAM_END after the
 * last. */
static unsigned feed(void)
{
    unsigned char a[2];
    unsigned long n, got;
    unsigned e, h;

    if (!data_left) {
        if (!end_sent) {
            end_sent = 1;
            return cmd_obj(SOP_STREAM_END, 0, 0);
        }
        return 0;
    }
    n = data_left < CHUNK ? data_left : CHUNK;
    put16(a, obj);
    if ((e = snd_fload(SOP_STREAM_DATA, a, 2, fh, n, &h, 0, &got)) != 0)
        return e;
    data_left -= got;
    if (!data_left) {
        end_sent = 1;
        return cmd_obj(SOP_STREAM_END, 0, 0);
    }
    return 0;
}

/* The stream opened, its data's start the file's position. 0, or the error. */
static unsigned stream_open(void)
{
    unsigned char a[15];
    struct snd_cmd b;
    struct os_regs r;
    unsigned long p = (unsigned long)&b;
    unsigned e;

    memset(a, 0, sizeof a);
    a[2] = (unsigned char)codec;
    put16(a + 3, (unsigned)rate);
    a[5] = (unsigned char)fmt;
    put32(a + 6, RING);
    put16(a + 10, CHUNK);               /* (+12, the size's top byte, 0) */
    b.len = sizeof b;
    b.op = SOP_STREAM_OPEN;
    b.arglen = sizeof a;
    b.args = a;
    b.res = 0;
    b.reslen = 0;
    if ((e = os_call(SND_CMD, (unsigned)p, (unsigned)(p >> 16), &r)) != 0)
        return e;
    obj = r.a;
    return fs_seek(fh, (long)data_at, FSS_SET, 0);
}

/* The tune loaded, its header's strings read, the song chosen (want 0: its start song) and played. */
static unsigned tune_start(unsigned want)
{
    unsigned char a[10], r[8];
    unsigned e;

    if ((e = fs_seek(fh, 0, FSS_SET, 0)) != 0 ||
        (e = snd_fload(SOP_TUNE_LOAD, a, 0, fh, 0, &obj, r, 0)) != 0) {
        if (e == E_BADARG) {
            why("a damaged SID tune (the sound card can't read it)");
            return 0xFFFEu;             /* (said) */
        }
        return e;
    }
    songs = u16(r);
    song = u16(r + 2);
    if (!song || song > songs)          /* (a start song the header doesn't have: the first, as players take it) */
        song = 1;
    if (want)
        song = want;
    if (want > songs || want > 255u) {  /* (TUNE_PLAY's song is a byte) */
        oerr(1);
        out(me);
        out(": ");
        out(path);
        out(": no song ");
        outu(want);
        out(" (it has 1 to ");
        outu(songs > 255u ? 255u : songs);
        out(songs > 255u ? ", as PLAY counts them)" : ")");
        outnl();
        oerr(0);
        return 0xFFFEu;                 /* (said) */
    }
    if (!cmd_obj(SOP_TUNE_INFO, st, SNR_TINFO)) {
        field(title, st + 8, 32);
        field(author, st + 40, 32);
    }
    memset(a, 0, sizeof a);
    put16(a, obj);
    a[2] = (unsigned char)song;
    return cmd(SOP_TUNE_PLAY, a, sizeof a, 0, 0);
}

static unsigned mod_start(void)
{
    unsigned char a[11];
    unsigned e;

    if ((e = fs_seek(fh, 0, FSS_SET, 0)) != 0 ||
        (e = snd_fload(SOP_MOD_LOAD, a, 0, fh, 0, &obj, 0, 0)) != 0) {
        if (e == E_BADARG) {
            why("a damaged MOD (the sound card can't read it)");
            return 0xFFFEu;             /* (said) */
        }
        return e;
    }
    if (!cmd_obj(SOP_MOD_INFO, st, SNR_MODINFO)) {
        field(title, st + 8, 20);
    }
    memset(a, 0, sizeof a);
    put16(a, obj);
    return cmd(SOP_MOD_PLAY, a, sizeof a, 0, 0);
}

/* The card's events read: a NEED fed, an end noted. */
static void read_events(void)
{
    unsigned got, i;
    unsigned e;

    for (;;) {
        if (in_read((struct in_event *)ev, 8, 0, &got) || !got)
            return;
        for (i = 0; i < got; i++) {
            if (ev[i].kind != IEK_SOUND)
                continue;
            if ((ev[i].flags & IEF_LOST) && (kind == K_WAV || kind == K_MP3) && !paused) {
                if ((e = feed()) != 0 && e != E_NOMEM) /* (a NEED may have been lost: one chunk sent re-arms it) */
                    err = e;
            }
            switch (ev[i].event) {
            case SEV_NEED:
            case SEV_UNDERRUN:
                if (u16(ev[i].data) == obj && (e = feed()) != 0 && e != E_NOMEM)
                    err = e;
                break;
            case SEV_LOST:
                if ((kind == K_WAV || kind == K_MP3) && (e = feed()) != 0 && e != E_NOMEM)
                    err = e;
                break;
            case SEV_STREAM_ENDED:
            case SEV_MOD_ENDED:
            case SEV_TUNE_ENDED:
                if (u16(ev[i].data) == obj)
                    done = 1;
                break;
            case SEV_TUNE_JAM:
                card_why = "the tune stopped (its 6510 met a JAM)";
                done = 1;
                break;
            }
        }
    }
}

/* The card's status read: the time, and an end the events didn't say (or, on COM1, with no events). */
static void read_status(void)
{
    unsigned e;

    if (kind == K_SID) {
        if (cmd(SOP_TUNE_STATUS, 0, 0, st, SNR_TSTATUS))
            return;
        secs = u32(st + 6) / 1000ul;
        if (st[0] == 5) {
            card_why = "the tune stopped (its 6510 met a JAM)";
            done = 1;
        } else if (st[0] == 6 || (st[0] == 0 && seen_play))
            done = 1;
        else if (st[0])
            seen_play = 1;
    } else if (kind == K_MOD) {
        if (cmd(SOP_MOD_STATUS, 0, 0, st, SNR_MODSTATUS))
            return;
        secs = u32(st + 10) / 1000ul;
        if (st[0] == 3 || (st[0] == 0 && seen_play))
            done = 1;
        else if (st[0])
            seen_play = 1;
    } else {
        if (cmd_obj(SOP_STREAM_STATUS, st, SNR_SSTATUS))
            return;
        if (u16(st + 2))
            rate = u16(st + 2);
        if (rate)
            secs = u32(st + 13) / rate;
        if (st[0] >= 0x80) {
            card_why = codec ? "the sound card can't decode it (no MP3 frames it plays)" :
                               "the sound card can't play it";
            done = 1;
        } else if (st[0] == 5)
            done = 1;
        else if (!events && !paused) {  /* (COM1: fed while it holds under POLL_MS) */
            while (!err && !end_sent && u32(st + 9) < POLL_MS) {
                if ((e = feed()) != 0) {
                    if (e != E_NOMEM)
                        err = e;
                    break;
                }
                if (cmd_obj(SOP_STREAM_STATUS, st, SNR_SSTATUS))
                    break;
            }
        }
    }
}

static void pause_resume(void)
{
    unsigned op;

    if (kind == K_SID)
        op = paused ? SOP_TUNE_RESUME : SOP_TUNE_PAUSE;
    else if (kind == K_MOD)
        op = paused ? SOP_MOD_RESUME : SOP_MOD_PAUSE;
    else
        op = paused ? SOP_STREAM_RESUME : SOP_STREAM_PAUSE;
    if (kind == K_SID || kind == K_MOD ? !cmd(op, 0, 0, 0, 0) : !cmd_obj(op, 0, 0))
        paused = !paused;
    shown = 0xFFFFFFFFul;
}

static void keys(void)
{
    int c;

    while (con_status()) {
        c = con_getc();
        if (c == ' ')
            pause_resume();
        else if (c == 27 || c == 3) {
            esc = 1;
            done = 1;
        }
    }
}

/* Played to its end, an error, or Esc. */
static void run(void)
{
    unsigned w;

    while (!done && !err) {
        if (events)
            read_events();
        if (done || err)
            break;
        read_status();
        if (done || err)
            break;
        if (keyed)
            keys();
        if (done)
            break;
        if (secs != shown) {
            shown = secs;
            fg = foreground();
            live = fg && !to_file;
            line_out(0);
        }
        if (events)
            in_wait(WAIT_MS, &w);
        else
            tm_sleep(POLL_SLEEP);
    }
    if (!esc && !err)
        read_status();                  /* (the time at the end) */
}

/* A number, 1 to 65,535: it, or 0. */
static unsigned number(const char *s)
{
    unsigned long n = 0;

    if (!*s)
        return 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || (n = n * 10u + (unsigned)(*s - '0')) > 65535ul)
            return 0;
    }
    return (unsigned)n;
}

int main(void)
{
    char *a, *w;
    unsigned e, want = 0;
    int q;

    start("PLAY");
    a = line;
    path = "";
    for (;;) {
        w = wordq(&a, &q);
        if (!*w)
            break;
        if (is_switch(w, q)) {
            if (same(w, "-s")) {
                w = word(&a);
                if ((want = number(w)) != 0)
                    continue;
                say_bad("PLAY: -s ", *w ? w : "", "? (a song's number, from 1)");
                return E_BADARG;
            }
            say_bad("PLAY: ", w, "? (PLAY [-s song] path)");
            return E_BADARG;
        }
        if (*path) {
            say_bad("PLAY: ", w, "? (PLAY [-s song] path)");
            return E_BADARG;
        }
        path = w;
    }
    if (need(path))
        return E_BADARG;
    if ((e = fs_open(path, FSO_READ, &fh)) != 0) {
        say_err(me, path, e);
        return e;
    }
    if ((e = fs_read(fh, hd, sizeof hd, &hgot)) != 0) {
        say_err(me, path, e);
        fs_close(fh);
        return e;
    }
    kind = kind_of();
    e = 0;
    if (kind == K_NONE) {
        say_bad("PLAY: not a sound file PLAY knows: ", path, "");
        e = E_UNSUPP;
    } else if (want && kind != K_SID) {
        why("-s is a SID tune's song");
        e = E_BADARG;
    } else if (kind == K_WAV && wav_head())
        e = E_UNSUPP;
    else if (kind == K_MP3 && mp3_head()) {
        say_bad("PLAY: not a sound file PLAY knows: ", path, "");
        e = E_UNSUPP;
    }
    if (e) {
        fs_close(fh);
        return e;
    }

    /* The card taken, and its events asked for, by a PLAY in the foreground only: a job leaves the input device to
     * the programs that need it (and COM1's terminal has none). Without them, its status is looked at instead. */
    if ((e = snd_open()) != 0) {
        say_err(me, "the sound card", e);
        fs_close(fh);
        return e;
    }
    fg = foreground();
    events = fg && !in_open(INK_SOUND, 0);
    keyed = !in_file();
    memset(&z, 0, sizeof z);
    if (!con_size(&z) && z.cols)
        cols = z.cols;
    to_file = out_file();
    if (kind == K_SID)
        e = tune_start(want);
    else if (kind == K_MOD)
        e = mod_start();
    else
        e = stream_open();
    if (!e) {
        fg = foreground();
        live = fg && !to_file;
        line_out(0);
        shown = 0;
        run();
        e = err;
        line_out(1);
    }
    if (events)
        in_close();
    snd_close();                        /* (every object freed with it) */
    fs_close(fh);
    if (card_why) {
        why(card_why);
        if (!e)
            e = E_IO;
    } else if (e == 0xFFFEu)
        e = E_BADARG;
    else if (e)
        say_err(me, path, e);
    oflush();
    return (int)e;
}
