/**
 * @file test_oo2_basic.cpp
 * @brief OOBASIC on OODOS 2.x, quickly: started from the shell's prompt, a program typed and run, saved and loaded, and
 * SYSTEM back to the shell. The rest of OOBASIC's tests are its own repository's, on this rig.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * With the kit's video card OOBASIC takes the display and the USB keyboard, as it does for a user, so it is typed at on
 * the USB keyboard and read from the screen.
 */

#include "kernel_rig.h"

#include <cstdio>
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

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
