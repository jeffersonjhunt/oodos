/**
 * @file test_oo2_gwdev.cpp
 * @brief GW-BASIC on OODOS 2.x, stage GW5 (hw/future/gwbasic2.md, sections 3 and 5): its devices. SOUND, PLAY, BEEP
 * and ON PLAY on the sound group; STICK and STRIG on the input group's game port; COM2: and ON COM on the serial group;
 * ON TIMER and ON KEY by the trap poll; LPT1:'s refusal; CALL and USR's 65816 code in the workspace's bank.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is GW2's (gwcard.img), the rig GW3's (test_oo2_gwscreen.cpp): GWBASIC typed at the shell's prompt on COM1,
 * then everything on the USB keyboard, the text read back from the video card's cells. The sound card is read by the
 * test API (SoundFw: the music sequencer's state, its tone, the tap of one source's samples), the game port set on the
 * USB card (set_paddle, set_game_buttons), COM2's far end the serial card's UartChannel (on_transmit, send_paced, its
 * CTS and DSR). The cases are T3's (the plan's section 6): 1.x's emulator suites for sound, COM and the traps (6502's
 * emulator/test/host/test_gwbasic_sound.cpp and test_gwbasic_com.cpp), each re-expressed against the 2.x rig, what it
 * checks and why kept; left out, the timed ones (cycles are measurements, never guards) and those whose code is 1.x's
 * own above the OEM layer, unchanged (PLAY's language, SOUND's ranges, TIMER, DATE$ and TIME$). 2.x's own: the card
 * held from the first sound (the owner's answer 10), COM1: refused and COM2: on the serial group (answer 8), the
 * printer refused (answer 9), CALL and USR by JSL in the workspace's bank (answer 15), and no sound card.
 *
 * The DS3231 is set before each boot to 2026-12-07 12:00:00, the milliseconds into that second from the seed
 * (OODOS_SEED, printed: set it to repeat a run), so the trap poll's and the timer's phases repeat with it.
 */

#include "kernel_rig.h"

#include "dp_sound.h"
#include "dp_video.h"
#include "serial_card.h"
#include "usb_card.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace oodos_rig;
using ooe::emu::DpVideo;
using ooe::emu::SerialCard;
using ooe::emu::SoundFw;
using ooe::emu::UartChannel;
using ooe::emu::UsbCard;

namespace
{
    const std::string GWCARD = OODOS_GWCARD;
    const std::string SCRATCH = OODOS_SCRATCH;
    constexpr uint8_t SOUND_MODULE = 0xA;
    constexpr uint8_t SHIFT = 0xE1, CTRL = 0xE0;
    constexpr uint8_t K_F1 = 0x3A, K_F9 = 0x42, K_UP = 0x52, K_CAPS = 0x39;
    const RtcTime CLOCK{2026, 12, 7, 12, 0, 0, 2}; // (a Monday)

    /// The seed (OODOS_SEED's, else a fresh one, printed) and the milliseconds into CLOCK's second it gives.
    unsigned rtc_ms_of_seed()
    {
        static const unsigned seed = [] {
            unsigned s = std::random_device{}();
            if (const char *e = std::getenv("OODOS_SEED"))
                s = static_cast<unsigned>(std::strtoul(e, nullptr, 0));
            std::printf("  seed %u (OODOS_SEED to repeat it)\n", s);
            return s;
        }();
        return seed % 1000;
    }

    /// A character's key on a US keyboard: its usage and whether it needs Shift; 0 none (test_oo2_gwscreen's).
    std::pair<uint8_t, bool> usage(char ch)
    {
        static const std::string pairs = "1!2@3#4$5%6^7&8*9(0)\r\r\x1b\x1b\b\b\t\t  -_=+[{]}\\|~~;:'\"`~,<.>/?";
        if (ch >= 'a' && ch <= 'z')
            return {static_cast<uint8_t>(0x04 + ch - 'a'), false};
        if (ch >= 'A' && ch <= 'Z')
            return {static_cast<uint8_t>(0x04 + ch - 'A'), false};
        for (size_t i = 0; i < pairs.size(); ++i)
            if (pairs[i] == ch && i / 2 != 0x32 - 0x1E)
                return {static_cast<uint8_t>(0x1E + i / 2), (i & 1) != 0};
        return {0, false};
    }

    /// The kit's machine file with its sound card left out, in the build's folder (test_oo2_sound's).
    std::string machine_without_sound()
    {
        namespace fs = std::filesystem;
        const fs::path out = fs::path(SCRATCH) / "gwdev-nosound.machine";
        std::ifstream in(fs::path(KIT) / "oo-2.machine");
        std::ofstream o(out);
        unsigned dropped = 0;
        for (std::string line; std::getline(in, line);)
        {
            if (line.rfind("dpsound", 0) == 0)
            {
                ++dropped;
                continue;
            }
            o << line << '\n';
        }
        REQUIRE(dropped == 1);
        return out.string();
    }

    /// The kit booted from gwcard.img to the shell's prompt, the clock set from the seed; `sound` false: no sound card.
    struct Dev : Boot
    {
        explicit Dev(bool sound = true) : Boot(card_media(GWCARD))
        {
            if (!sound)
            {
                namespace fs = std::filesystem;
                if (!rig.load(machine_without_sound(), (fs::path(KIT) / "bios.rom").string(),
                              (fs::path(KIT) / "bios.rom.lbl").string()) ||
                    !rig.insert_sd(card_media(GWCARD)) || !rig.add_labels(LABELS))
                {
                    std::printf("  %s\n", rig.error().c_str());
                    REQUIRE(false);
                }
            }
            set_clock(rig, CLOCK, rtc_ms_of_seed());
            REQUIRE(prompt(*this));
        }

        // --- the screen (test_oo2_gwscreen's) ----------------------------------------------------------------------
        const DpVideo &card() { return *rig.session().dp_video(); }
        unsigned reg16(uint8_t at) { return card().peek(at) | card().peek(static_cast<uint8_t>(at + 1)) << 8; }
        uint16_t map_handle() { return static_cast<uint16_t>(reg16(DpVideo::LAYER0 + DpVideo::MAP)); }
        unsigned columns() { return (card().peek(DpVideo::LAYER0 + DpVideo::CONFIG) & 7) == DpVideo::TEXT40 ? 40 : 80; }
        std::string line(unsigned row)
        {
            const unsigned cols = columns();
            const std::vector<uint8_t> m = card().handle_read(map_handle(), 0, size_t{cols} * 2 * 30);
            std::string s;
            for (unsigned c = 0; c < cols && m.size() >= (row + 1) * cols * 2; ++c)
            {
                const char ch = static_cast<char>(m[(row * cols + c) * 2]);
                s += static_cast<unsigned char>(ch) == 0xFF ? ' ' : ch;
            }
            while (!s.empty() && s.back() == ' ')
                s.pop_back();
            return s;
        }
        std::string screen(unsigned rows = 25)
        {
            std::string s;
            for (unsigned i = 0; i < rows; ++i)
                s += line(i) + "|";
            return s;
        }
        /// Run until some row holds `text`: that row's text 200 ms on, or "" (the screen printed).
        std::string until_row(const std::string &text, unsigned limit_ms = 4000)
        {
            for (unsigned t = 0; t <= limit_ms; t += 10)
            {
                for (unsigned i = 0; i < 30; ++i)
                {
                    if (line(i).find(text) != std::string::npos)
                    {
                        rig.run_for(ms(200)); // (the rest of its line printed: it was seen as it began)
                        return line(i);
                    }
                }
                rig.run_for(ms(10));
            }
            std::printf("  never saw '%s' on the screen: %s\n", text.c_str(), screen().c_str());
            std::printf("  pc %02X:%04X\n", rig.regs816().pbr, rig.regs816().pc);
            return "";
        }
        void press(uint8_t use, uint8_t mod = 0, unsigned hold_ms = 20)
        {
            if (mod)
            {
                REQUIRE(rig.usb_key(mod, true));
                rig.run_for(ms(10));
            }
            REQUIRE(rig.usb_key(use, true));
            rig.run_for(ms(hold_ms));
            rig.usb_key(use, false);
            rig.run_for(ms(20));
            if (mod)
            {
                rig.usb_key(mod, false);
                rig.run_for(ms(10));
            }
        }
        void keys(const std::string &text)
        {
            for (const char ch : text)
            {
                const auto [u, shift] = usage(ch);
                if (!u)
                    std::printf("  no key for '%c'\n", ch);
                REQUIRE(u != 0);
                press(u, shift ? SHIFT : 0);
            }
        }
        void enter(const std::string &text, unsigned settle_ms = 300)
        {
            keys(text + "\r");
            rig.run_for(ms(settle_ms));
        }
        /// GWBASIC at the shell's prompt: true at its first Ok on its own screen.
        bool start()
        {
            command(*this, "GWBASIC");
            const bool ok = !until_row("Ok", 60000).empty();
            rig.run_for(ms(100));
            enter("KEY OFF", 100);
            return ok;
        }
        /// A program typed (after NEW), the screen cleared and RUN: until a row holds `marker` (which the program
        /// makes, so the typed lines, cleared first, never match it), that row's text after the marker, or "".
        std::string run(const std::vector<std::string> &lines, const std::string &marker, unsigned limit_ms = 8000)
        {
            enter("NEW", 150);
            for (const std::string &l : lines)
                enter(l, 60);
            enter("CLS", 150);
            enter("RUN", 0);
            const std::string row = until_row(marker, limit_ms);
            const size_t at = row.find(marker);
            const std::string got = at == std::string::npos ? "" : row.substr(at + marker.size());
            std::printf("  %s'%s'\n", marker.c_str(), got.c_str());
            return got;
        }
        /// A direct statement's reply: the screen cleared first, then `text` and Enter, until a row holds `want`.
        bool said(const std::string &text, const std::string &want, unsigned limit_ms = 3000)
        {
            enter("CLS", 150);
            enter(text, 0);
            return !until_row(want, limit_ms).empty();
        }

        // --- the sound card ----------------------------------------------------------------------------------------
        SoundFw &fw()
        {
            auto *s = dynamic_cast<ooe::emu::DpSound *>(rig.dp_card(SOUND_MODULE));
            REQUIRE(s != nullptr);
            return s->firmware();
        }
        /// `source`'s samples for `span` ms: the left channel's rising zero crossings a second (its pitch), and its
        /// loudest sample in `peak`.
        double pitch(uint8_t source, unsigned span, unsigned *peak = nullptr)
        {
            fw().set_tap(true, source);
            rig.run_for(ms(span));
            const std::vector<int16_t> t = fw().take_tap();
            fw().set_tap(false);
            unsigned rises = 0, loud = 0;
            for (size_t i = 2; i < t.size(); i += 2)
            {
                if (t[i - 2] < 0 && t[i] >= 0)
                    ++rises;
                loud = std::max<unsigned>(loud, static_cast<unsigned>(std::abs(t[i])));
            }
            if (peak)
                *peak = loud;
            return t.size() < 4 ? 0.0 : rises * 48000.0 / static_cast<double>(t.size() / 2);
        }

        // --- the game port and COM2 --------------------------------------------------------------------------------
        UsbCard &usb()
        {
            REQUIRE(rig.session().usb() != nullptr);
            return *rig.session().usb();
        }
        UartChannel &com2()
        {
            auto *s = dynamic_cast<SerialCard *>(rig.session().device("serial"));
            REQUIRE(s != nullptr);
            return s->com(1);
        }
    };
} // namespace

// N1 and N10 (1.x's sound_plays_its_tone_on_the_tone_generator, sound_x_0_stops_and_does_nothing_when_silent; the
// manual's p. 323): SOUND 440 and SOUND 880 sound the card's music tone at their pitch (the music source's samples,
// within 0.5%); SOUND x,0 stops it at once. Guards the note block not reaching the card by the sound group (SND_LOAD's
// MUSIC_LOAD, then MUSIC_PLAY), its frequency entry wrong, and a stuck note.
TEST(sound_plays_its_tone_on_the_card_and_sound_x_0_stops_it)
{
    Dev m;
    REQUIRE(m.start());
    for (const unsigned hz : {440u, 880u})
    {
        m.enter("SOUND " + std::to_string(hz) + ",91", 300); // (5 s)
        CHECK(m.fw().music_state() == SoundFw::M_PLAYING);
        CHECK(m.fw().music_tone_on());
        const double got = m.pitch(SoundFw::SRC_MUSIC, 200);
        std::printf("  SOUND %u: the music source at %.1f Hz\n", hz, got);
        CHECK(std::fabs(got - hz) < hz * 0.005);
        m.enter("SOUND 37,0", 100);
        CHECK(!m.fw().music_tone_on());
        CHECK(m.fw().music_state() == SoundFw::M_STOPPED);
    }
}

// N11 (1.x's beep_and_ctrl_g_sound_the_bell; the owner's answer 3): BEEP, and ^G printed on the screen, sound the
// card's tone generator (SOP_BEEP, 800 Hz), not the music. Guards the bell silent on the screen (GW3 left it out).
TEST(beep_and_ctrl_g_sound_the_bell)
{
    Dev m;
    REQUIRE(m.start());
    for (const std::string how : {"BEEP", "PRINT CHR$(7);"})
    {
        m.keys(how + "\r");
        unsigned peak = 0;
        const double hz = m.pitch(SoundFw::SRC_BEEP, 150, &peak);
        std::printf("  %s: the beep source's loudest %u, at %.1f Hz\n", how.c_str(), peak, hz);
        CHECK(peak > 1000);
        CHECK(std::fabs(hz - 800) < 8);
        CHECK(m.fw().music_state() == SoundFw::M_STOPPED);
        m.rig.run_for(ms(300));
    }
}

// N15 (1.x's play_mb_runs_in_the_background_and_play_n_counts; the manual's p. 253): PLAY in MB returns at once, and
// PLAY(0) counts the notes left, one fewer as each ends, down to 0; a PLAY "MB" right after SOUND x,0 counts its
// own four. Guards PLAY(n) from MUSIC_STATUS (voice 0's notes waiting, and the one sounding) and MB's blocks queued
// behind each other.
TEST(play_mb_runs_in_the_background_and_play_n_counts)
{
    Dev m;
    REQUIRE(m.start());
    const std::string got =
        m.run({"10 PLAY \"MB T120 L8 CDEFG\":M=-1:C$=\"\"", "20 N=PLAY(0):IF N<>M THEN C$=C$+STR$(N):M=N",
               "30 IF N>0 THEN 20", "40 PLAY \"MF C\":PRINT \"P\"+\"=\";C$;PLAY(0)"},
              "P=", 6000);
    CHECK(got == " 5 4 3 2 1 0 0");
    CHECK(m.said("SOUND 37,0:PLAY \"MB L1 CDEF\":PRINT \"Q\"+\"=\";PLAY(0)", "Q= 4"));
    m.enter("SOUND 37,0", 100);
}

// Review C6 (1.x's thirty_two_mb_statements_queue_and_on_play_past_8_fires): 32 one-note PLAY "MB" statements all
// queue, a block each, PLAY(0) reaches 32, and ON PLAY(10) fires as the count falls past 10; then 40 in one run. Guards
// the handles: 32 objects OODOS lends at once, each block's freed once the card is done with it (816/snd.s's RECLAIM).
TEST(thirty_two_mb_statements_queue_and_on_play_past_8_fires)
{
    Dev m;
    REQUIRE(m.start());
    const std::string got = m.run({"10 ON PLAY(10) GOSUB 100:PLAY ON", "20 FOR I=1 TO 32:PLAY \"MB T120 L4 C\":NEXT",
                                   "30 M=PLAY(0)", "40 IF PLAY(0)>0 THEN 40", "50 PRINT \"R\"+\"=\";M;N:END",
                                   "100 N=N+1:RETURN"},
                                  "R=", 20000);
    CHECK(got == " 32  1");
    // 40 more in one run, short ones: the 33rd on each takes a handle the card is done with (else E_FULL, and FLUSH
    // waits for room that never comes)
    const std::string again = m.run({"10 FOR I=1 TO 40:PLAY \"MB T255 L64 C\":NEXT", "20 PRINT \"S\"+\"=\";I"},
                                    "S=", 10000);
    CHECK(again == " 41");
}

// N17 (1.x's on_play_fires_when_the_buffer_falls_to_n_minus_1; the manual's pp. 211-212): ON PLAY(2) with PLAY ON,
// MB and 4 notes, one GOSUB as the count falls from 2 to 1; PLAY OFF none; ON PLAY(1), the tune's end, in MB only.
// Guards ON PLAY from the sound card's events through the input queue (INK_SOUND, MUSIC_THRESH's MUSIC_COUNT and
// MUSIC_DONE).
TEST(on_play_fires_when_the_buffer_falls_to_n_minus_1)
{
    Dev m;
    REQUIRE(m.start());
    for (const char *how : {"PLAY ON", "PLAY ON:PLAY OFF"})
    {
        const std::string got =
            m.run({std::string("10 ON PLAY(2) GOSUB 100:") + how, "20 PLAY \"MB T255 L16 CDEF\"",
                   "30 IF PLAY(0)>0 THEN 30", "40 PLAY ON:PRINT \"N\"+\"=\";N;P:END", "100 N=N+1:P=PLAY(0):RETURN"},
                  "N=", 4000);
        CHECK(got == (std::string(how) == "PLAY ON" ? " 1  1" : " 0  0"));
    }
    for (const char *mode : {"MB", "MF"})
    {
        const std::string got = m.run({std::string("10 ON PLAY(1) GOSUB 100:PLAY ON:PLAY \"") + mode +
                                           " T255 L16 CDEF\"",
                                       "20 IF PLAY(0)>0 THEN 20", "25 T!=TIMER", "26 IF TIMER-T!<.5 THEN 26",
                                       "30 PRINT \"Q\"+\"=\";N;Q:END", "100 N=N+1:Q=PLAY(0):RETURN"},
                                      "Q=", 5000);
        CHECK(got == (std::string(mode) == "MB" ? " 1  0" : " 0  0"));
    }
    CHECK(m.said("ON PLAY(33) GOSUB 10", "Illegal function call"));
}

// N13 (1.x's run_and_system_free_the_music; the owner's answer 10): music in MB plays on after its statement, and RUN
// stops it; SYSTEM ends GW-BASIC with it stopped and the card given back (the shell's prompt; a BEEP from another run
// is heard). Guards the card's music left playing, or the card kept, after GW-BASIC.
TEST(run_and_system_stop_the_music_and_give_the_card_back)
{
    Dev m;
    REQUIRE(m.start());
    m.enter("PLAY \"MB L1 CDEFG\"", 300);
    CHECK(m.fw().music_state() == SoundFw::M_PLAYING);
    m.enter("RUN", 300);
    CHECK(m.fw().music_state() == SoundFw::M_STOPPED);
    m.enter("PLAY \"MB L1 CDEFG\"", 300);
    CHECK(m.fw().music_state() == SoundFw::M_PLAYING);
    m.keys("SYSTEM\r");
    REQUIRE(prompt(m, 10000));
    m.rig.run_for(ms(100));
    CHECK(m.fw().music_state() == SoundFw::M_STOPPED);
    // GW-BASIC again: the card is free for it (SND_OPEN not refused), so BEEP sounds the card's tone
    REQUIRE(m.start());
    m.keys("BEEP\r");
    unsigned peak = 0;
    m.pitch(SoundFw::SRC_BEEP, 150, &peak);
    CHECK(peak > 1000);
}

// 2.x's (the plan's "Sound": no card, as 1.x): with no sound card, SOUND and PLAY are Illegal function call and BEEP
// rings OODOS's bell (no error). Guards GW-BASIC hanging or failing to start without the card.
TEST(with_no_sound_card_sound_and_play_are_illegal_function_call)
{
    Dev m(false);
    REQUIRE(m.start());
    CHECK(m.said("SOUND 440,9", "Illegal function call"));
    CHECK(m.said("PLAY \"C\"", "Illegal function call"));
    CHECK(m.said("BEEP:PRINT \"B\"+\"=\";1", "B= 1"));
}

// N36 and N37 (1.x's stick_reads_the_joysticks, strig_latches_a_press_and_on_strig_traps_it; the manual's pp. 331-333;
// the owner's answer 11): STICK(0) latches the game port's four paddles, STICK(0)-(3) A's X and Y, B's X and Y;
// STRIG(0) is A1 (the first button) pressed since the last read, cleared by the read; STRIG(1) A1 down now; ON
// STRIG(2) traps B1 (the third button). Guards the paddles and the buttons read from IN_STATUS and IEK_GAME's events.
TEST(stick_and_strig_read_the_game_port_and_on_strig_traps)
{
    Dev m;
    REQUIRE(m.start());
    const uint8_t pad[4] = {10, 200, 30, 255};
    for (unsigned i = 0; i < 4; ++i)
        m.usb().set_paddle(i, pad[i]);
    m.rig.run_for(ms(50));
    CHECK(m.said("PRINT \"S\"+\"=\";STICK(0);STICK(1);STICK(2);STICK(3)", "S= 10  200  30  255"));
    m.enter("NEW", 150);
    for (const char *l : {"10 ON STRIG(2) GOSUB 100:STRIG(2) ON", "20 A=STRIG(0):IF A=0 THEN 20",
                          "30 B=STRIG(0):C=STRIG(1):M=N",
                          "40 IF STRIG(1) THEN 40", "50 IF N=0 THEN 50", "60 PRINT \"T\"+\"=\";A;B;C;M;N:END",
                          "100 N=N+1:RETURN"})
        m.enter(l, 60);
    m.enter("CLS", 150);
    m.enter("RUN", 200);
    m.usb().set_game_buttons(1); // A1 down
    m.rig.run_for(ms(200));
    m.usb().set_game_buttons(0);
    m.rig.run_for(ms(200));
    m.usb().set_game_buttons(4); // B1
    m.rig.run_for(ms(100));
    m.usb().set_game_buttons(0);
    const std::string row = m.until_row("T=", 3000);
    CHECK(row == "T=-1  0 -1  0  1"); // (M 0: A1 latched STRIG(0) before B1 trapped STRIG(2))
}

// N38 (1.x's on_key_traps_the_function_and_cursor_keys; the manual's pp. 145-148): ON KEY(1) and ON KEY(11) trap F1
// and Cursor Up, a GOSUB each, neither typed; F9 untrapped types its text. And KEY 15 (1.x's key_15_to_20_trap_their
// own_keys): P with Caps Lock on traps; with Caps Lock off p types. Guards the traps by the trap poll (every 8th
// statement) on 2.x's keys.
TEST(on_key_traps_the_function_and_cursor_keys_and_key_15)
{
    Dev m;
    REQUIRE(m.start());
    m.enter("NEW", 150);
    for (const char *l : {"10 ON KEY(1) GOSUB 100:KEY(1) ON:ON KEY(11) GOSUB 200:KEY(11) ON",
                          "15 KEY 15,CHR$(&H40)+CHR$(25):ON KEY(15) GOSUB 300:KEY(15) ON",
                          "20 A$=INKEY$:IF A$<>\"\" THEN K$=K$+A$", "30 IF RIGHT$(K$,1)<>\"9\" THEN 20",
                          "40 PRINT \"K\"+\"=\";N;M;O;K$:END", "100 N=N+1:RETURN", "200 M=M+1:RETURN",
                          "300 O=O+1:RETURN"})
        m.enter(l, 60);
    m.enter("CLS", 150);
    m.enter("RUN", 300);
    m.press(K_F1);
    m.press(K_UP);
    m.press(K_F9);         // "KEY "
    m.press(0x13);         // P, Caps Lock on: trapped
    m.press(K_CAPS);       // Caps Lock off
    m.press(0x13);         // p: typed
    m.keys("9");
    const std::string row = m.until_row("K=", 3000);
    CHECK(row == "K= 1  1  1 KEY p9");
    m.press(K_CAPS);
}

// N25 and N26 (1.x's on_timer_fires_every_n_seconds; the manual's p. 217): ON TIMER(1) with TIMER ON, three GOSUBs in
// three seconds, by the trap poll's count of TM_MS's seconds (2.x has no tick hook); the seconds a wait in INPUT spans
// count too, caught up at the next poll. Guards ON TIMER never firing, or firing at the poll's rate.
TEST(on_timer_traps_every_n_seconds)
{
    Dev m;
    REQUIRE(m.start());
    const std::string got = m.run({"10 T!=TIMER:ON TIMER(1) GOSUB 100:TIMER ON", "20 IF N<3 THEN 20",
                                   "30 PRINT \"D\"+\"=\";N;INT(TIMER-T!+.5):END", "100 N=N+1:RETURN"},
                                  "D=", 8000);
    CHECK(got == " 3  3");
    const std::string got2 = m.run({"10 T!=TIMER:ON TIMER(2) GOSUB 100:TIMER ON", "20 FOR I=1 TO 2:NEXT",
                                    "30 IF TIMER-T!<4.5 THEN 30", "40 TIMER OFF:PRINT \"E\"+\"=\";N:END",
                                    "100 N=N+1:RETURN"},
                                   "E=", 9000);
    CHECK(got2 == " 2");
}

// N40-N44 (1.x's test_gwbasic_com.cpp: the line set, bytes both ways, ON COM; the owner's answer 8): OPEN "COM2:..."
// takes the serial group's port and sets its line (9,600 8-N-1: divisor 12, LCR 3); PRINT # sends; bytes from the
// far end trap ON COM(2) and are read by INPUT$ with LOC their count; COM1: is Device unavailable; 1800 baud, which
// OODOS doesn't offer, Bad file name; with CTS down, CS's wait ends in Device timeout. Guards COM2: on the serial
// group, its trap from SIO_STATUS's count at the poll, and the modem lines waited for.
TEST(com2_sends_receives_and_traps_and_com1_is_device_unavailable)
{
    Dev m;
    REQUIRE(m.start());
    std::string sent;
    m.com2().on_transmit([&sent](uint8_t b) { sent += static_cast<char>(b); });
    m.com2().set_cts(true);
    m.com2().set_dsr(true);
    m.enter("NEW", 150);
    for (const char *l : {"10 OPEN \"COM2:9600,N,8,1\" AS #1", "20 ON COM(2) GOSUB 100:COM(2) ON",
                          "30 PRINT #1,\"HELLO\";", "40 IF N=0 THEN 40", "45 T!=TIMER", "46 IF TIMER-T!<.3 THEN 46",
                          "50 L=LOC(1):A$=INPUT$(L,#1)", "60 PRINT \"C\"+\"=\";SGN(N);L;A$;LOC(1):CLOSE:END",
                          "100 N=N+1:RETURN"})
        m.enter(l, 60);
    m.enter("CLS", 150);
    m.enter("RUN", 0);
    for (unsigned t = 0; t < 3000 && sent.size() < 5; t += 10)
        m.rig.run_for(ms(10));
    CHECK(sent == "HELLO");
    CHECK(m.com2().divisor() == 12);
    CHECK(m.com2().lcr() == 0x03);
    m.com2().send_paced("AB");
    const std::string row = m.until_row("C=", 4000);
    CHECK(row == "C= 1  2 AB 0");
    CHECK(m.said("OPEN \"COM1:\" AS #1", "Device unavailable"));
    CHECK(m.said("OPEN \"COM2:1800\" AS #1", "Bad file name"));
    m.com2().set_cts(false);
    CHECK(m.said("OPEN \"COM2:9600,N,8,1,CS500\" AS #1", "Device timeout"));
    m.com2().set_cts(true);
    CHECK(m.said("OPEN \"COM2:2400,E,7,2\" AS #1:PRINT \"O\"+\"=\";LOF(1)", "O= 128"));
    std::printf("  2400,E,7,2: divisor %u, LCR %02X\n", m.com2().divisor(), m.com2().lcr());
    CHECK(m.com2().divisor() == 48);
    CHECK(m.com2().lcr() == 0x1E);
    m.enter("CLOSE", 100);
}

// 2.x's (the owner's answer 9): no printer under OODOS 2.x: LPRINT, LLIST and OPEN "LPT1:" are Device unavailable.
// Guards printer output dropped without a word.
TEST(lprint_llist_and_lpt1_are_device_unavailable)
{
    Dev m;
    REQUIRE(m.start());
    CHECK(m.said("LPRINT 1", "Device unavailable"));
    m.enter("10 REM", 60);
    CHECK(m.said("LLIST", "Device unavailable"));
    CHECK(m.said("OPEN \"LPT1:\" FOR OUTPUT AS #1", "Device unavailable"));
}

// N45 (1.x's call_and_usr cases, the owner's answer 15): 65816 code POKEd into the workspace (an integer array's
// bytes), DEF SEG 0: CALL P(I%) runs it by JSL with X/Y the list (I%'s address, which it writes 99 through), back by
// RTL; USR0(41) runs another with X the FAC's address (it adds one to the integer there). DEF SEG
// &H8000 (the screen's page) is Illegal function call for CALL. Guards the routine run in the wrong bank, by JSR, or
// with the list's address wrong.
TEST(call_and_usr_run_65816_code_in_the_workspace_by_jsl)
{
    Dev m;
    REQUIRE(m.start());
    // CALL's: $00-$03 kept on the stack (GW-BASIC's), then STX $00, STY $01 (the list), LDY #0, LDA ($00),Y, STA $02,
    // INY, LDA ($00),Y, STA $03 (I%'s address), LDA #99, STA ($02), LDA #0, LDY #1, STA ($02),Y, $00-$03 put back,
    // RTL. USR's, at +50: INC $00,X (X the FAC's low byte, 1.x's convention), RTL. Every simple variable is made
    // before VARPTR (a new one moves the arrays up).
    const std::string got = m.run(
        {"10 DEF SEG=0:I=0:B=0:I%=5:P=0:DIM C%(40):P=VARPTR(C%(0))", "20 FOR I=0 TO 52:READ B:POKE P+I,B:NEXT",
         "30 DEF USR0=P+50:CALL P(I%)", "40 PRINT \"U\"+\"=\";I%;USR0(41)",
         "50 DATA 165,0,72,165,1,72,165,2,72,165,3,72",
         "60 DATA 134,0,132,1,160,0,177,0,133,2,200,177,0,133,3,169,99,146,2,169,0,160,1,145,2",
         "70 DATA 104,133,3,104,133,2,104,133,1,104,133,0,107,246,0,107"},
        "U=", 5000);
    CHECK(got == " 99  42");
    CHECK(m.said("DEF SEG=&H8000:CALL P", "Illegal function call"));
    CHECK(m.said("DEF SEG=&H8000:PRINT USR0(1)", "Illegal function call"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
