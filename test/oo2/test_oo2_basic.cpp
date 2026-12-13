/**
 * @file test_oo2_basic.cpp
 * @brief OOBASIC on OODOS 2.x, quickly: started from the shell's prompt, a program typed and run, saved and loaded, and
 * SYSTEM back to the shell. Then BASIC, its IDE (BASIC.APP, Basic 2.0): started, a program typed and run by F5 in
 * OOBASIC and the IDE back with it; and BASIC NAME opening a program. The rest of their tests are oobasic's own, on
 * this rig.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * With the kit's video card OOBASIC takes the display and the USB keyboard, as it does for a user, so it is typed at on
 * the USB keyboard and read from the screen. So does the IDE, which also says what it does on COM1 ("basic: ...").
 *
 * OODOS_BASIC_FRAMES=<a folder> writes the IDE's frames there as PPM files, for a person to look at; nothing checks
 * them.
 */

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
        Basic() : Boot(card_media(OODOS_BASICCARD)) { REQUIRE(prompt(*this)); }

        /// Run until the screen shows `text`.
        bool shows(const std::string &text, unsigned limit_ms = 10000)
        {
            for (unsigned t = 0; t <= limit_ms; t += 16)
            {
                if (rig.screen_text().find(text) != std::string::npos)
                    return true;
                rig.run_for(ms(16));
            }
            std::printf("  never saw \"%s\" on the screen:\n%s\n", text.c_str(), rig.screen_text().c_str());
            return false;
        }
        /// The screen cleared, then `line` typed: until `text` shows.
        bool enter(const std::string &line, const std::string &text)
        {
            REQUIRE(rig.type_usb("cls\r"));
            REQUIRE(shows("Ok"));
            REQUIRE(rig.type_usb(line + "\r"));
            return shows(text);
        }

        /// Row y of the screen, within `limit_ms`, holds `text` (without case: OOBASIC's Caps Lock is on).
        bool row_has(unsigned y, const std::string &text, unsigned limit_ms = 10000)
        {
            const std::string u = upper(text);
            for (unsigned t = 0; t <= limit_ms; t += 16)
            {
                if (upper(row(y)).find(u) != std::string::npos)
                    return true;
                rig.run_for(ms(16));
                out += rig.take_output();
            }
            std::printf("  row %u never held \"%s\":\n%s\n", y, text.c_str(), rig.screen_text().c_str());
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
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            rig.run_for(ms(30));
            REQUIRE(rig.usb_key(usage, false));
            rig.run_for(ms(30));
        }
        /// Text typed on the USB keyboard to come out as written: Caps Lock is on from power-up, so each letter's case
        /// is swapped.
        void type(std::string text)
        {
            for (char &c : text)
                if (c >= 'a' && c <= 'z')
                    c = static_cast<char>(c - 32);
                else if (c >= 'A' && c <= 'Z')
                    c = static_cast<char>(c + 32);
            REQUIRE(rig.type_usb(text));
            rig.run_for(ms(100));
        }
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
    REQUIRE(m.rig.type_usb("10 for i=1 to 3:t=t+i*7:next\r20 print \"total\";t\r"));
    REQUIRE(m.shows("20 PRINT"));
    CHECK(m.enter("run", "TOTAL 42"));
    CHECK(m.enter("save \"/try\":print 11*11", " 121"));
    CHECK(m.enter("new", "NEW\nOk"));
    CHECK(m.enter("load \"/try\"", "TRY\"\nOk"));
    CHECK(m.enter("list", "20 PRINT \"TOTAL\";T"));
    CHECK(m.enter("run", "TOTAL 42"));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.type_usb("system\r"));
    REQUIRE(prompt(m));
    // the shell reads the USB keyboard again, and the file is there
    REQUIRE(m.rig.type_usb("dir\r"));
    CHECK(m.until("TRY.BAS"));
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
        REQUIRE(m.rig.type_usb(text + "\r"));
        REQUIRE(m.until("\r\n" + PROMPT, 15000));
    };
    line("oobasic &");
    REQUIRE(parked());
    const unsigned ticks = m.word(record(m, 3) + PR_TICKS);
    m.rig.run_for(ms(1000));
    CHECK(m.word(record(m, 3) + PR_TICKS) == ticks);
    line("jobs"); // typed and read at the shell's screen: nothing of OOBASIC's on it
    CHECK(m.rig.screen_text().find("OOBASIC.816 (until FG)") != std::string::npos);
    CHECK(m.rig.screen_text().find("Bytes free") == std::string::npos);
    REQUIRE(m.rig.type_usb("fg\r"));
    REQUIRE(m.shows("Bytes free"));
    REQUIRE(m.shows("Ok"));
    CHECK(m.rig.screen_text().find("(until FG)") == std::string::npos); // its own screen
    CHECK(m.enter("print 6*7", "42"));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.type_usb("system\r"));
    REQUIRE(prompt(m));
    CHECK(m.shows("(until FG)")); // the shell's screen as it was,
    line("echo back");            // and the keys its own
    CHECK(m.said("back\r\n") || m.said("BACK\r\n"));
    line("oobasic &");
    REQUIRE(parked());
    line("kill 3");
    CHECK(m.said("ended by Break"));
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
        m.rig.run_for(ms(30));
        m.key(U_X);
        REQUIRE(m.rig.usb_key(U_LALT, false));
        m.rig.run_for(ms(30));
        if (changed)
        {
            REQUIRE(m.shows("The program has changed."));
            m.key(U_N);
        }
        CHECK(m.until("basic: done\r\n", 10000));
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
    m.rig.run_for(ms(200));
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

// BASIC NAME: the IDE opens the program named, a path on the card (the demo FIB.BAS), its lines in the edit box and
// its name on the box's title. Guards the command line not reaching the IDE, or a file on the card not read.
TEST(basic_name_opens_the_program_in_the_ide)
{
    Basic m;
    start_ide(m, " /Demos/FIB.BAS");
    CHECK(m.until("basic: opened ", 10000)); // (its whole path, the volume's name before it)
    CHECK(m.until("/Demos/FIB.BAS ("));
    CHECK(m.row_has(EDIT_Y - 1, "FIB.BAS"));
    CHECK(m.row_has(EDIT_Y, "10 INPUT \"Number of terms (2-255):\"; T"));
    CHECK(m.row_has(EDIT_Y + 1, "20 IF T<3 THEN"));
    m.frame("ide-opened");
    quit_ide(m);
}

// (OODOS 2.8, hw/future/help-system.md, milestone 1) HELP finds BASIC.APP's book, BASIC.HLP, beside the system's: a
// word in both lists the pages, the system's first, each by its book/word; book/word shows that one; a word only
// Basic's book has, its page. As text (-T: on the console HELP would take the whole screen). Guards a bundle's book not found, or a page of it not read as F1 reads it.
TEST(help_finds_basic_s_book_in_its_bundle_beside_the_system_s)
{
    Basic m;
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
