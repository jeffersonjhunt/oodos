/**
 * @file test_oo2_play.cpp
 * @brief OODOS 2.17's PLAY (oodos issue 269): a sound file played on the sound card from the shell, on terminal 0: a
 * WAV's stream and every frame of it, an MP3 played out, a SID tune's chosen song and Esc, the card given back however
 * PLAY ends, and the files PLAY refuses without taking the card.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * playcard.img carries in SYSTEM.OOF's root the files play/mkplay.py makes at the build (it says what each is); the
 * build keeps TONE.PCM beside them, TONE.WAV's data chunk alone, which the test reads. What the card plays is read
 * from the test API: a stream's frames as it plays them, at its own rate before any resampling (SoundFw's stream tap),
 * the streams' source at the card's 48 kHz (its tap), the tune's state and its 6510's RAM. What a line is answered
 * with is the terminal's output stream up to the prompt after it. Every wait is on the card's state, the kernel's or
 * the screen's, never on the clock.
 */

#include "kernel_rig.h"

#include "dp_sound.h"
#include "os.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PLAYCARD = OODOS_PLAYCARD, PLAY_DIR = OODOS_PLAY_DIR;
    constexpr uint8_t SOUND_MODULE = 0xA;
    constexpr uint8_t PAUSE = 0x48;             // the USB keyboard's Pause/Break
    constexpr uint32_t DP_IEN = 0x0A3;          // the protocol's IEN: its EVT bit on while a program listens
    constexpr unsigned TONE_RATE = 22050, TONE_FRAMES = 20000; // mkplay.py's TONE.WAV
    constexpr unsigned MP3_FRAMES = 60, MP3_SAMPLES = 1152;    // mkplay.py's SILENT.MP3: MPEG-1 Layer III frames
    constexpr uint16_t SID_SONG_AT = 0x1080;    // mkplay.py's TUNE.SID: init stores A (the song less 1) here,
    constexpr uint16_t SID_CALLS_AT = 0x1081;   //   and play counts its calls here
    using Fw = ooe::emu::SoundFw;

    /// The kit booted from playcard.img, the main screen's shell at its prompt.
    struct Screen : Boot
    {
        Screen() : Boot(card_media(PLAYCARD))
        {
            REQUIRE(prompt(*this));
            main_screen = true;
            REQUIRE(screen_ready(*this));
        }
        ooe::emu::DpSound &card() const
        {
            auto *s = dynamic_cast<ooe::emu::DpSound *>(rig.dp_card(SOUND_MODULE));
            REQUIRE(s != nullptr);
            return *s;
        }
        Fw &fw() const { return card().firmware(); }
        /// The tune's 6510's RAM at `a`.
        uint8_t c64(uint16_t a) const { return card().engine().chips().ram()[a]; }
        /// The process holding the card (sound.s's sn_owner), 0 none.
        unsigned holder() const
        {
            const auto at = rig.label_long("sn_owner");
            REQUIRE(at.has_value());
            return rig.peek_physical(*at);
        }
        /// A stream the card has open, playing: its slot, or -1.
        int playing_stream() const
        {
            for (unsigned s = 0; s < 2; ++s)
                if (fw().stream_state(s) == Fw::S_PLAYING)
                    return static_cast<int>(s);
            return -1;
        }
        /// `line` typed, and the prompt after it: what the terminal was sent from the line on.
        std::string play(const std::string &line)
        {
            usb_command(*this, line);
            const std::string o = screen_prompt(*this, 120000);
            REQUIRE(!o.empty());
            return o;
        }
        /// No one holds the card, and it is as the kernel's start left it: no objects, nothing sounding, no one
        /// listening for its events, the volumes at unity.
        bool given_back() const
        {
            bool ok = true;
            const auto check = [&](bool c, const char *what) {
                if (!c)
                    std::printf("  the card not given back: %s\n", what);
                ok = ok && c;
            };
            check(holder() == 0, "a process holds it");
            check(card().handles() == 0, "it has objects");
            check(!fw().sounding(), "it sounds");
            check(card().peek(DP_IEN) == 0, "its events asked for");
            check(fw().volume_left() == 255 && fw().volume_right() == 255, "its volumes");
            return ok;
        }
    };

    /// The terminal's output `o` has `text`.
    bool says(const std::string &o, const std::string &text)
    {
        if (o.find(text) != std::string::npos)
            return true;
        std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return false;
    }

    /// The terminal's output `o` has a line that ends with `text`: the status line's last form, rewritten in place
    /// after a CR (and blanked past its end, where it was longer before), then ended.
    bool ends(const std::string &o, const std::string &text)
    {
        for (size_t at = o.find(text); at != std::string::npos; at = o.find(text, at + 1))
        {
            size_t e = at + text.size();
            while (e < o.size() && o[e] == ' ')
                ++e;
            if (o.compare(e, 2, "\r\n") == 0)
                return true;
        }
        std::printf("  no line ending \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return false;
    }

    /// TONE.PCM: TONE.WAV's frames, signed 16-bit, left then right.
    std::vector<int16_t> tone_pcm()
    {
        const std::vector<uint8_t> b = read_file(PLAY_DIR + "/TONE.PCM");
        REQUIRE(b.size() == size_t{TONE_FRAMES} * 4);
        std::vector<int16_t> v(b.size() / 2);
        for (size_t i = 0; i < v.size(); ++i)
            v[i] = static_cast<int16_t>(b[2 * i] | b[2 * i + 1] << 8);
        return v;
    }
} // namespace

// The issue's 1: a 16-bit WAV plays to its end, the stream opened at its rate and format, every frame played. The
// frames the card played, at the stream's own rate, are TONE.WAV's data chunk exactly (not its LIST chunk before nor
// its junk chunk after); and the card's 48 kHz output carries them for TONE_FRAMES x 48,000 / 22,050 of its frames, so
// the stream ran at 22,050 Hz. Guards: the header misread (another rate, mono or 8 bits, the wrong chunk), or chunks
// lost or repeated.
TEST(play_wav_streams_its_samples)
{
    Screen m;
    m.fw().set_stream_tap(true);
    m.fw().set_tap(true, Fw::SRC_STREAMS);
    const std::string o = m.play("PLAY TONE.WAV");
    const std::vector<int16_t> got = m.fw().take_stream_tap(), out = m.fw().take_tap();
    m.fw().set_stream_tap(false);
    m.fw().set_tap(false);
    CHECK(ends(o, "\rPLAY: TONE.WAV, WAV, 22050 Hz stereo   0:00   ended"));
    const std::vector<int16_t> want = tone_pcm();
    if (got != want)
    {
        size_t i = 0;
        while (i < got.size() && i < want.size() && got[i] == want[i])
            ++i;
        std::printf("  %zu frames played, %zu in the file; the first differing at frame %zu\n", got.size() / 2,
                    want.size() / 2, i / 2);
    }
    CHECK(got == want);
    size_t first = out.size(), last = 0;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i])
        {
            first = std::min(first, i / 2);
            last = i / 2;
        }
    REQUIRE(first < out.size());
    const long span = static_cast<long>(last - first + 1);
    const long expect = static_cast<long>(uint64_t{TONE_FRAMES} * Fw::RATE / TONE_RATE);
    if (std::labs(span - expect) > 48)
        std::printf("  the stream sounded for %ld of the card's frames, not about %ld\n", span, expect);
    CHECK(std::labs(span - expect) <= 48); // within a millisecond of the card's
}

// The issue's 2: an MP3 of silent frames (MP3_FRAMES of them after an ID3 tag) plays every frame and ends. Guards: the
// feed stalling (PLAY never back at the prompt) or ending early (frames missing).
TEST(play_mp3_plays_to_its_end)
{
    Screen m;
    m.fw().set_stream_tap(true);
    const std::string o = m.play("PLAY SILENT.MP3");
    const size_t frames = m.fw().take_stream_tap().size() / 2;
    m.fw().set_stream_tap(false);
    CHECK(ends(o, "\rPLAY: SILENT.MP3, MP3, 32000 Hz stereo   0:02   ended"));
    if (frames != size_t{MP3_FRAMES} * MP3_SAMPLES)
        std::printf("  %zu frames played, not %u\n", frames, MP3_FRAMES * MP3_SAMPLES);
    CHECK(frames == size_t{MP3_FRAMES} * MP3_SAMPLES);
}

// The issue's 3: a three-song PSID of our own: -s 2 starts song 2 (its init given A = 1, which it keeps), the line says
// so with the tune's title and author, and Esc stops it. Guards: the song choice and the stop.
TEST(play_sid_starts_the_chosen_song)
{
    Screen m;
    usb_command(m, "PLAY -s 2 TUNE.SID");
    REQUIRE(run_until(m, [&] { return m.fw().tune_state() == Fw::T_PLAYING && m.c64(SID_CALLS_AT) != 0; }, 30000));
    CHECK(m.c64(SID_SONG_AT) == 1);
    REQUIRE(screen_until(m, "PLAY: TUNE.SID, \"Three\" by OODOS, song 2 of 3   "));
    REQUIRE(m.rig.type_usb("\x1b"));
    const std::string o = screen_prompt(m, 30000);
    REQUIRE(!o.empty());
    CHECK(says(o, "\rPLAY: TUNE.SID, \"Three\" by OODOS, song 2 of 3   "));
    CHECK(ends(o, "   stopped"));
    CHECK(!m.fw().tune_playing());
}

// The issue's 4: after a normal end (the MOD played out), Esc (an MP3 while it plays) and Break (a tune), no program
// holds the card, and it is as the kernel left it. Guards: PLAY not ending at one of the three (at the file's end, or
// at Esc), and the card not free afterwards for every other program's sound. (The card is given back at any
// program's end by the kernel too, so this doesn't tell PLAY's own SND_CLOSE from the kernel's.)
TEST(play_gives_the_card_back)
{
    Screen m;
    std::printf("  a normal end\n");
    const std::string o = m.play("PLAY SHORT.MOD");
    CHECK(ends(o, "\rPLAY: SHORT.MOD, MOD \"SHORT\"   0:00   ended"));
    CHECK(m.given_back());

    std::printf("  Esc\n");
    usb_command(m, "PLAY SILENT.MP3");
    REQUIRE(run_until(m, [&] { return m.playing_stream() >= 0; }, 30000));
    REQUIRE(m.rig.type_usb("\x1b"));
    const std::string e = screen_prompt(m, 30000);
    REQUIRE(!e.empty());
    CHECK(ends(e, "   stopped"));
    CHECK(m.given_back());

    std::printf("  Break\n");
    usb_command(m, "PLAY TUNE.SID");
    REQUIRE(run_until(m, [&] { return m.fw().tune_state() == Fw::T_PLAYING && m.c64(SID_CALLS_AT) != 0; }, 30000));
    REQUIRE(screen_until(m, "song 1 of 3   "));
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    const std::string b = screen_prompt(m, 30000);
    REQUIRE(!b.empty());
    CHECK(says(b, "\r\nPLAY: ended by Break\r\n")); // (on a row of its own: the shell, R273-5)
    CHECK(m.given_back());
}

// The issue's 5: a file that isn't sound, a 24-bit WAV and a damaged one (a chunk whose size wraps back to it) each get their line and an error code (E_UNSUPP, 23, which
// the shell says), and SND_OPEN is never reached: the machine run an instruction at a time until the prompt comes
// back, stopping if the CPU reaches the kernel's snd_open. Guards: a file PLAY can't play taking the card anyway.
TEST(play_refuses_what_it_cannot_play)
{
    Screen m;
    const auto refused = [&](const std::string &line, const std::string &why) {
        usb_command(m, line);
        const std::string &o = m.scr;
        bool opened = false;
        for (unsigned t = 0; t < 60000 && !line_and_prompt(o, "> "); t += 16)
        {
            if (m.rig.break_at_long("snd_open", ms(16)))
            {
                opened = true;
                break;
            }
            m.take();
        }
        m.take();
        if (opened)
            std::printf("  %s: SND_OPEN reached\n", line.c_str());
        CHECK(!opened);
        REQUIRE(line_and_prompt(o, "> "));
        CHECK(says(o, why + "\r\n"));
        CHECK(says(o, "PLAY: exit code " + std::to_string(E_UNSUPP) + "\r\n"));
        CHECK(m.given_back());
    };
    refused("PLAY NOTE.TXT", "PLAY: not a sound file PLAY knows: NOTE.TXT");
    refused("PLAY DEEP.WAV", "PLAY: DEEP.WAV: WAV format the sound card can't play (24-bit)");
    refused("PLAY BAD.WAV", "PLAY: BAD.WAV: a damaged WAV (a chunk runs past its end)");
}

// (R273-1, review of pull request 273) While `PLAY SILENT.MP3 &` plays in the background, another program on the
// same terminal opens the input device (DEVT's IN_OPEN, with the keys and INO_TAKE, as EDIT, HELP and a game do) and
// closes it again; then the MP3 plays to its end. Guards: a PLAY in the background holding the input device for the
// card's events, so that every program that needs the keyboard is refused (E_BUSY) for as long as the music plays.
TEST(play_in_background_leaves_the_input_device)
{
    Screen m;
    usb_command(m, "PLAY SILENT.MP3 &");
    REQUIRE(run_until(m, [&] { return m.playing_stream() >= 0; }, 30000));
    const std::string o = m.play("DEVT io 1 256;ic");
    CHECK(says(o, "io: e=0\r\n"));
    CHECK(says(o, "ic: e=0\r\n"));
    REQUIRE(run_until(m, [&] { return m.scr.find("   ended") != std::string::npos; }, 60000));
    REQUIRE(run_until(m, [&] { return m.given_back(); }, 30000));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
