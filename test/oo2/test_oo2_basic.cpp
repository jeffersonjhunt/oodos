/**
 * @file test_oo2_basic.cpp
 * @brief OOBASIC on OODOS 2.x, quickly: started from the shell's prompt, a program typed and run, saved and loaded, and
 * SYSTEM back to the shell. Then BASIC, its IDE (BASIC.APP, Basic 2.0): started, a program typed and run by F5 in
 * OOBASIC and the IDE back with it. The rest of their tests are oobasic's own, on this rig (BASIC NAME opening a
 * program among them).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * With the kit's video card OOBASIC takes the display and the USB keyboard, as it does for a user, so it is typed at on
 * the USB keyboard and read from the screen. So does the IDE, which also says what it does on COM1 ("basic: ...").
 *
 * OODOS_BASIC_FRAMES=<a folder> writes the IDE's frames there as PPM files, for a person to look at; nothing checks
 * them.
 */

#include <cctype>
#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using namespace oodos_rig;

namespace
{
    struct Basic : Boot
    {
        /// (2.13, oodos#95) With `screen`, at the main screen's shell, whose terminal OOBASIC's screen and the IDE's
        /// are: typed on the USB keyboard, its prompt read from the screen; COM1's lines (the IDE's ESC _ lines among
        /// them) still in `out`.
        explicit Basic(bool screen = true) : Boot(card_media(OODOS_BASICCARD))
        {
            REQUIRE(prompt(*this));
            if (!screen)
                return;
            main_screen = true;
            REQUIRE(screen_ready(*this));
        }

        /// (oodos#207) The machine quiet (settle: the program waiting for keys), then the screen's text holds `text`:
        /// OOBASIC and the IDE draw their screens in its cells, not through the terminal's stream, so what they show
        /// is looked at once they are done, not sampled while they run.
        bool shows(const std::string &text, unsigned limit_ms = 10000)
        {
            REQUIRE(settle(*this, limit_ms));
            if (rig.screen_text().find(text) != std::string::npos)
                return true;
            std::printf("  no \"%s\" on the screen:\n%s\n", text.c_str(), rig.screen_text().c_str());
            return false;
        }
        /// The screen cleared, then `line` typed: until `text` is sent to the screen.
        bool enter(const std::string &line, const std::string &text)
        {
            REQUIRE(rig.type_usb("CLS\r"));
            REQUIRE(shows("Ok"));
            REQUIRE(rig.type_usb(line + "\r"));
            return shows(text);
        }

        /// Row y of the screen holds `text` (without case: OOBASIC's Caps Lock is on), once the machine is quiet
        /// (oodos#207: settle, the IDE waiting for keys, not the screen polled): the IDE's cells, its layout.
        bool row_has(unsigned y, const std::string &text, unsigned limit_ms = 10000)
        {
            REQUIRE(settle(*this, limit_ms));
            if (upper(row(y)).find(upper(text)) != std::string::npos)
                return true;
            std::printf("  row %u doesn't hold \"%s\":\n%s\n", y, text.c_str(), rig.screen_text().c_str());
            return false;
        }
        std::string row(unsigned y)
        {
            const std::string t = rig.screen_text();
            size_t at = 0;
            for (unsigned k = 0; k < y && at != std::string::npos; ++k)
                at = t.find('\n', at) == std::string::npos ? std::string::npos : t.find('\n', at) + 1;
            return at == std::string::npos ? "" : t.substr(at, t.find('\n', at) - at);
        }
        static std::string upper(std::string s)
        {
            for (char &c : s)
                if (c >= 'a' && c <= 'z')
                    c = static_cast<char>(c - 32);
            return s;
        }
        /// A key on the USB keyboard, pressed and let go.
        /// (oodos#207) No time after it: the card reports each change at its own pace, and what the key does is
        /// waited for by what it does (an output, or settle).
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
        }
        /// Text typed on the USB keyboard: it comes out exactly as written, whatever Caps Lock is (ooe-6502#66).
        void type(const std::string &text) { REQUIRE(rig.type_usb(text)); }
        /// COM1's text so far forgotten, so until() looks only at what comes next.
        void forget()
        {
            rig.take_output();
            out.clear();
            seen = 0;
        }
        /// The next frame, as NAME.ppm in OODOS_BASIC_FRAMES's folder if it names one.
        void frame(const char *name)
        {
            const char *dir = std::getenv("OODOS_BASIC_FRAMES");
            if (!dir || !*dir)
                return;
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 2)
                rig.run_for(ms(5));
            const uint32_t *p = rig.session().video_frame();
            if (!p)
                return;
            std::ofstream o(std::string(dir) + "/" + name + ".ppm", std::ios::binary);
            o << "P6\n640 480\n255\n";
            for (unsigned i = 0; i < 640 * 480; ++i)
            {
                const char rgb[3] = {static_cast<char>(p[i] & 0xFF), static_cast<char>((p[i] >> 8) & 0xFF),
                                     static_cast<char>((p[i] >> 16) & 0xFF)};
                o.write(rgb, 3);
            }
        }
    };
} // namespace

// Guards OOBASIC not starting, its keys or its text lost, a file it writes not read back, and the shell left without the
// keyboard or the screen.
TEST(oobasic_runs_a_program_saves_and_loads_it_and_system_returns_to_the_shell)
{
    Basic m;
    command(m, "OOBASIC");
    REQUIRE(m.shows("Bytes free", 60000));
    REQUIRE(m.shows("Ok"));
    REQUIRE(m.rig.type_usb("10 FOR I=1 TO 3:T=T+I*7:NEXT\r20 PRINT \"TOTAL\";T\r"));
    REQUIRE(m.shows("20 PRINT"));
    CHECK(m.enter("RUN", "TOTAL 42"));
    CHECK(m.enter("SAVE \"/TRY\":PRINT 11*11", " 121"));
    CHECK(m.enter("NEW", "NEW\nOk"));
    CHECK(m.enter("LOAD \"/TRY\"", "TRY\"\nOk"));
    CHECK(m.enter("LIST", "20 PRINT \"TOTAL\";T"));
    CHECK(m.enter("RUN", "TOTAL 42"));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.type_usb("SYSTEM\r"));
    REQUIRE(prompt(m));
    // the shell reads the USB keyboard again, and the file is there
    screen_mark(m);
    REQUIRE(m.rig.type_usb("DIR\r"));
    CHECK(screen_until(m, "TRY.BAS")); // (the shell's DIR: its output as sent)
    // a program named on the command line runs
    command(m, "OOBASIC /TRY.BAS");
    CHECK(m.shows("TOTAL 42", 60000));
}

// Guards OOBASIC started with & taking the screen, the keys or the CPU before FG, not coming up right after it, and the
// shell not getting them back.
TEST(oobasic_started_in_the_background_parks_until_fg_then_works_normally)
{
    Basic m;
    constexpr unsigned PR_WAITQ = 58, PR_TICKS = 68, WQ_FG = 2;
    const auto parked = [&m] {
        for (unsigned t = 0; t < 10000; t += 10)
        {
            if (m.word(record(m, 3) + PR_WAITQ) == WQ_FG)
                return true;
            m.rig.run_for(ms(10));
        }
        return false;
    };
    // To the prompt, so that the next command's is told from this one's.
    const auto line = [&m](const std::string &text) {
        m.rig.take_output();
        m.out.clear();
        m.seen = 0;
        usb_command(m, text);
        const std::string o = screen_prompt(m, 15000);
        REQUIRE(!o.empty());
        return o;
    };
    line("oobasic &");
    REQUIRE(parked());
    // ((oodos#222) The machine quiet (OOBASIC asleep on WQ_FG, nothing on the run queue: settle), then a round of the
    // scheduler's ticks (kernel_rig.h's SCHED_ROUND, by the kernel's count, k_ticks), over which a program on the run
    // queue would have run: in place of 1 s.)
    REQUIRE(settle(m));
    const unsigned ticks = m.word(record(m, 3) + PR_TICKS);
    const auto k_ticks = m.rig.label_long("k_ticks");
    REQUIRE(k_ticks.has_value());
    const unsigned t0 = m.word(*k_ticks);
    REQUIRE(run_until(m, [&] { return static_cast<uint16_t>(m.word(*k_ticks) - t0) >= SCHED_ROUND; }, 5000));
    CHECK(m.word(record(m, 3) + PR_TICKS) == ticks);
    const std::string jobs = line("jobs"); // typed and read at the shell's screen: nothing of OOBASIC's on it
    {
        // ((2.13) the name as typed: on the USB keyboard, in its own case)
        std::string s = jobs;
        for (char &c : s)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        CHECK(s.find("OOBASIC.816 (UNTIL FG)") != std::string::npos);
    }
    CHECK(m.rig.screen_text().find("Bytes free") == std::string::npos);
    REQUIRE(m.rig.type_usb("FG\r"));
    REQUIRE(m.shows("Bytes free"));
    REQUIRE(m.shows("Ok"));
    CHECK(m.rig.screen_text().find("(until FG)") == std::string::npos); // its own screen
    CHECK(m.enter("PRINT 6*7", "42"));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.type_usb("SYSTEM\r"));
    REQUIRE(prompt(m));
    CHECK(m.shows("(until FG)"));                       // the shell's screen as it was,
    CHECK(line("echo back").find("\r\nback\r\n") != std::string::npos); // and the keys its own
    line("oobasic &");
    REQUIRE(parked());
    line("kill 3");
    CHECK(screen_until(m, "ended by Break")); // (the shell's word: its output as sent)
}

namespace
{
    // USB HID usages, and where the IDE's edit box starts: its first cell, inside the application's border, the menu
    // bar and its own border.
    constexpr uint8_t U_N = 0x11, U_X = 0x1B, U_F5 = 0x3E, U_LALT = 0xE2;
    constexpr unsigned EDIT_Y = 3, STATUS_Y = 29;

    /// BASIC typed at the prompt (with `args`), and the IDE's screen up, "Basic 2.0" its title.
    void start_ide(Basic &m, const std::string &args = "")
    {
        command(m, "BASIC" + args);
        REQUIRE(m.until("basic: at text=", 60000));
        REQUIRE(m.row_has(0, "Basic 2.0"));
    }
    /// Alt+X: the IDE ends (if the program has changed, No to saving it), and the shell's prompt is back.
    void quit_ide(Basic &m, bool changed = false)
    {
        m.forget();
        REQUIRE(m.rig.usb_key(U_LALT, true));
        m.key(U_X);
        REQUIRE(m.rig.usb_key(U_LALT, false));
        if (changed)
        {
            REQUIRE(m.shows("The program has changed."));
            m.key(U_N);
        }
        CHECK(prompt(m, 10000));
    }
} // namespace

// The IDE on the card: BASIC at the prompt, a program typed, F5 runs it in OOBASIC (the IDE gives up the screen,
// OOBASIC's shows the output and "Press any key to return to the IDE"), a key, and the IDE is back with the program
// as it was and "Ended" on its status bar; Alt+X back to the shell. Guards BASIC.APP missing from the card or not
// found by its name, the IDE not finding OOBASIC.816 beside it, or not getting its screen and keys back after a run.
TEST(basic_starts_the_ide_runs_a_program_with_f5_and_comes_back)
{
    Basic m;
    start_ide(m);
    m.frame("ide-empty");
    m.type("10 FOR I=1 TO 3: PRINT I*I;: NEXT\r");
    REQUIRE(m.row_has(EDIT_Y, "10 FOR I=1 TO 3"));
    m.type("20 PRINT \"FROM THE IDE\"");
    REQUIRE(m.row_has(EDIT_Y + 1, "20 PRINT \"FROM THE IDE\""));
    m.frame("ide-program");

    m.forget();
    m.key(U_F5);
    REQUIRE(m.until("basic: run\r\n", 10000));
    REQUIRE(m.shows("Press any key to return to the IDE", 30000));
    CHECK(m.shows(" 1  4  9"));
    CHECK(m.shows("FROM THE IDE"));
    m.frame("oobasic-run");

    m.key(U_X);
    REQUIRE(m.until("basic: ran ", 10000));
    REQUIRE(m.until("\r\n"));
    CHECK(m.said("basic: ran code 0 how 0 end 0 "));
    CHECK(m.row_has(0, "Basic 2.0"));
    CHECK(m.row_has(STATUS_Y, "Ended"));
    CHECK(m.row_has(EDIT_Y, "10 FOR I=1 TO 3: PRINT I*I;: NEXT"));
    CHECK(m.row_has(EDIT_Y + 1, "20 PRINT \"FROM THE IDE\""));
    m.frame("ide-back");
    quit_ide(m, true);
}

// (OODOS 2.8, hw/future/help-system.md, milestone 1) HELP finds BASIC.APP's book, BASIC.HLP, beside the system's: a
// word in both lists the pages, the system's first, each by its book/word; book/word shows that one; a word only
// Basic's book has, its page. As text (-T: on the console HELP would take the whole screen). Guards a bundle's book not found, or a page of it not read as F1 reads it.
TEST(help_finds_basic_s_book_in_its_bundle_beside_the_system_s)
{
    Basic m(false); // (as text on COM1's terminal)
    command(m, "HELP -T DELETE");
    CHECK(m.until("DELETE: several pages; HELP book/word for one:\r\n"));
    CHECK(m.until("  OODOS/DELETE  DELETE: delete a file, a folder or a pattern's matches\r\n"));
    CHECK(m.until("  BASIC/DELETE  DELETE statement\r\n"));
    REQUIRE(prompt(m));
    command(m, "HELP -T basic/delete");
    CHECK(m.until("\r\nDELETE statement\r\n\r\n Removes lines from the program.\r\n"));
    REQUIRE(prompt(m));
    command(m, "HELP PRINT > P.TXT");
    REQUIRE(prompt(m));
    command(m, "TYPE P.TXT");
    CHECK(m.until("PRINT statement\r\n\r\n"));
    REQUIRE(prompt(m));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
