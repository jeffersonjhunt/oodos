/**
 * @file test_oo2_jobs.cpp
 * @brief OODOS 2.x's P4 on the emulator (hw/future/sched.md): the shell's jobs. A program with `&` at the line's end
 * runs beside the shell; JOBS lists the processes, KILL ends one, FG gives a job the console and waits for it, and
 * before each prompt the shell says the jobs that have ended. A job that needs the keyboard or the display parks until FG.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img, as test_oo2_sched's: the shell (ID 2) and, in SYSTEM:/System/Commands, SPIN.816 (BRA * for
 * ever, no call) and LETTER.816 (progs/letter.c: a letter printed N times; with k it first reads a key). A job the
 * shell starts is ID 3, the lowest free. Each line is typed on the USB keyboard and what the shell said is read from
 * the screen (and COM1, which carries the same).
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8, K_PROCS = 64;
    constexpr unsigned PR_STATE = 3, PR_WAITQ = 58;
    constexpr uint8_t WQ_FG = 2;
    constexpr uint8_t PS_FREE = 0, PS_SLEEP = 4, PS_ZOMBIE = 5;

    // Text typed on the USB keyboard (type_usb()) comes out exactly as written, whatever the card's Caps Lock is
    // (ooe-6502#66).

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// The kit booted from progcard.img to the shell's prompt.
    struct Jobs : Boot
    {
        /// (2.13, oodos#95) The jobs the main screen's shell's: typed on its USB keyboard, what it says read from the
        /// screen (COM1's shell has jobs of its own).
        Jobs() : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            REQUIRE(a.has_value());
            return *a;
        }
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }

        /// Process `id` is parked: asleep until it is the foreground, within `limit_ms`.
        bool parked(unsigned id, unsigned limit_ms = 5000)
        {
            const uint32_t r = record(*this, id);
            for (unsigned t = 0; t <= limit_ms; t += 5)
            {
                if (state(id) == PS_SLEEP && word(r + PR_WAITQ) == WQ_FG)
                    return true;
                rig.run_for(ms(5));
            }
            std::printf("  ID %u isn't parked: state %u, waiting on %04X\n", id, state(id), word(r + PR_WAITQ));
            return false;
        }
        /// `line` typed on the USB keyboard (its own Return in it, if any), then the screen until `text`, which a
        /// program brought forward says.
        bool usb_until(const std::string &line, const std::string &text, unsigned limit_ms = 15000)
        {
            std::string l = line;
            const bool enter = !l.empty() && l.back() == '\r';
            if (enter)
            {
                l.pop_back();
                usb_command(*this, l);
            }
            else
            {
                REQUIRE(rig.type_usb(l));
            }
            return until(text, limit_ms);
        }

        /// `line` typed on the USB keyboard, then the screen until the prompt comes again: what was said from the
        /// line on; the screen then, in `screen`.
        std::string usb(const std::string &line, unsigned limit_ms = 15000)
        {
            usb_command(*this, line);
            return wait(limit_ms);
        }
        std::string wait(unsigned limit_ms = 15000)
        {
            const std::string o = screen_prompt(*this, limit_ms);
            // ((oodos#207) the keys read and terminal 0's console call done, its cells drawn, while a job may run on)
            REQUIRE(run_until(*this, [&] { return console_free(*this); }, limit_ms));
            screen = rig.screen_text();
            REQUIRE(!o.empty());
            return o;
        }
        /// A line of the screen holds `text`.
        bool on_screen(const std::string &text) const
        {
            const bool got = screen.find(text) != std::string::npos;
            if (!got)
                std::printf("  no \"%s\" on the screen:\n%s\n", text.c_str(), screen.c_str());
            return got;
        }
        /// Every ID but the kernel's and the shells' holds no page, and its record is free ((2.13, oodos#95) the
        /// shells' 2, the main screen's, and K_PROCS, COM1's).
        bool none_held() const
        {
            bool ok = true;
            const uint32_t runs = label("m_runs"), own = label("b0_own");
            for (uint8_t id = 3; id < K_PROCS; ++id)
            {
                unsigned n = 0;
                for (unsigned i = 0, k = word(label("m_n")); i < k; ++i)
                    if (rig.peek_physical(runs + i * RUN_SIZE + 4) == id)
                        n += word(runs + i * RUN_SIZE + 2);
                for (unsigned p = 0; p < B0_PAGES; ++p)
                    n += rig.peek_physical(own + p) == id;
                if (n || state(id) != PS_FREE)
                {
                    std::printf("  ID %u: %u pages, state %u\n", id, n, state(id));
                    ok = false;
                }
            }
            return ok;
        }
        std::string screen;
    };
} // namespace

TEST(a_job_runs_beside_the_shell_jobs_lists_it_and_kill_ends_it_said_at_the_next_prompt)
{
    Jobs m;
    std::string o = m.usb("SPIN &");
    CHECK(has(o, "[3] SPIN\r\n"));
    // SPIN never makes a call and never gives up the CPU: the shell answers only because the tick takes it.
    o = m.usb("DIR");
    CHECK(has(o, "System/\r\n"));
    CHECK(has(o, " folder"));
    CHECK(m.on_screen("System/"));
    o = m.usb("JOBS");
    CHECK(has(o, " ID  PARENT  STATE    NAME\r\n"));
    CHECK(has(o, "  1       -  waiting  OODOS (OODOS's own)\r\n"));
    CHECK(has(o, "  2       1  running  SHELL.816 (the foreground)\r\n"));
    CHECK(has(o, "  3       2  ready    SPIN.816\r\n"));
    CHECK(m.on_screen("SPIN.816"));
    o = m.usb("KILL 3");
    CHECK(has(o, "[3] SPIN: ended by Break\r\n"));
    CHECK(m.on_screen("[3] SPIN: ended by Break"));
    o = m.usb("JOBS");
    CHECK(o.find("SPIN") == std::string::npos);
    // What KILL, FG and & refuse.
    o = m.usb("KILL 3");
    CHECK(has(o, "KILL: 3: not found\r\n"));
    o = m.usb("KILL 1");
    CHECK(has(o, "KILL: 1: an argument is out of range\r\n"));
    o = m.usb("KILL x");
    CHECK(has(o, "KILL: x? (a process ID, as JOBS lists it)\r\n"));
    o = m.usb("FG");
    CHECK(has(o, "FG: no job (a program started with &) to bring back\r\n"));
    o = m.usb("VER &"); // (a built-in; DIR is a program from the shell 9, and runs in the background with &)
    CHECK(has(o, "VER: a built-in command runs in the shell, not in the background\r\n"));
    CHECK(m.none_held());
}

TEST(a_job_reading_a_key_waits_in_the_background_until_fg_gives_it_the_typed_key)
{
    Jobs m;
    std::string o = m.usb("LETTER F 1 k &");
    CHECK(has(o, "[3] LETTER\r\n"));
    // In the background its CON_IN waits for the console: what is typed now is the shell's.
    o = m.usb("ECHO typed");
    CHECK(has(o, "typed\r\n"));
    REQUIRE(m.parked(3)); // ((oodos#207) its CON_IN come to its wait for the console)
    CHECK(m.state(3) == PS_SLEEP);
    o = m.usb("JOBS");
    CHECK(has(o, "  3       2  waiting  LETTER.816 (until FG)\r\n"));
    CHECK(o.find("letter F") == std::string::npos);
    // FG with no n: the last job. It has the console now; the key typed is its.
    REQUIRE(m.usb_until("FG\r", "FG\r\n"));
    REQUIRE(settle(m)); // ((oodos#207) the job brought forward, waiting for its key)
    REQUIRE(m.rig.type_usb("q"));
    o = m.wait();
    CHECK(has(o, "letter F: key q\r\n"));
    CHECK(has(o, "letter F: done\r\n"));
    CHECK(m.on_screen("letter F: key q"));
    CHECK(o.find("LETTER:") == std::string::npos); // waited for as the foreground: exit code 0 said by nothing
    CHECK(o.find("[3]") == std::string::npos);     // and collected by FG, not before the prompt
    o = m.usb("ECHO back");
    CHECK(has(o, "back\r\n")); // the console the shell's again
    CHECK(m.none_held());
}

TEST(a_job_that_ends_by_itself_is_said_done_before_the_next_prompt)
{
    Jobs m;
    std::string o = m.usb("LETTER G 3 &");
    CHECK(has(o, "[3] LETTER\r\n"));
    REQUIRE(m.said("letter G: done\r\n") || m.until("letter G: done\r\n")); // (it may end before the prompt)
    // (P5) Its last line said, its end (its files closed, the cache written: prog_end) may still be under way, asleep
    // on the SD card while the shell runs: it has ended once its record is a zombie (or collected already).
    for (unsigned t = 0; t < 2000 && m.state(3) != PS_ZOMBIE && m.state(3) != PS_FREE; ++t)
        m.rig.run_for(ms(1));
    REQUIRE((m.state(3) == PS_ZOMBIE || m.state(3) == PS_FREE));
    // Said before the next prompt: the one after the & line's if it ended before the shell gave that, else the next.
    const bool first = o.find("[3] LETTER: done\r\n") != std::string::npos;
    o = m.usb("");
    CHECK(first != (o.find("[3] LETTER: done\r\n") != std::string::npos));
    o = m.usb("");
    CHECK(o.find("[3]") == std::string::npos); // said once
    CHECK(m.none_held());
}

TEST(a_shell_started_with_an_ampersand_parks_without_a_prompt_and_fg_and_kill_reach_it)
{
    Jobs m;
    std::string o = m.usb("/System/SHELL.816 &");
    REQUIRE(m.parked(3));
    o = m.usb("JOBS");
    CHECK(has(o, "  3       2  waiting  SHELL.816 (until FG)\r\n"));
    CHECK(o.find(PROMPT) == o.rfind(PROMPT)); // one prompt, the first shell's
    o = m.usb("FG");                            // its prompt
    o = m.usb("JOBS");
    CHECK(has(o, "  3       2  running  SHELL.816 (the foreground)\r\n"));
    // EXIT: the first shell again.
    o = m.usb("EXIT");
    o = m.usb("JOBS");
    CHECK(has(o, "  2       1  running  SHELL.816 (the foreground)\r\n"));
    CHECK(o.find("  3  ") == std::string::npos);
    // And another, killed where it parks.
    m.usb("/System/SHELL.816 &");
    REQUIRE(m.parked(3));
    o = m.usb("KILL 3");
    CHECK(has(o, "ended by Break\r\n"));
    CHECK(m.none_held());
}

TEST(a_script_in_the_background_parks_at_the_program_that_reads_a_key_and_fg_reaches_that_program)
{
    Jobs m;
    m.usb("ECHO LETTER S 1 k > /S.TXT");
    m.usb("ECHO EXIT >> /S.TXT");
    // The second shell (3) waits in PROC_RUN for LETTER (4), which parks.
    m.usb("/System/SHELL.816 /S.TXT &");
    REQUIRE(m.parked(4));
    REQUIRE(m.usb_until("FG\r", "FG\r\n"));
    REQUIRE(settle(m)); // ((oodos#207) the job brought forward, waiting for its key)
    REQUIRE(m.rig.type_usb("z"));
    std::string o = m.wait();
    CHECK(has(o, "letter S: key z\r\n"));
    o = m.usb("ECHO back");
    CHECK(has(o, "back\r\n"));
    CHECK(m.none_held());
}

TEST(a_job_that_asks_for_the_keyboards_events_parks_and_one_that_asks_for_the_sound_cards_doesnt)
{
    Jobs m;
    // (DEVT writes a character at a time, so its first line may break into the prompt.)
    REQUIRE(m.usb_until("DEVT io 32 0;ic &\r", "[3] DEVT"));
    for (unsigned t = 0; t < 5000 && m.state(3) != PS_ZOMBIE && m.state(3) != PS_FREE; ++t)
        m.rig.run_for(ms(1));
    CHECK((m.state(3) == PS_ZOMBIE || m.state(3) == PS_FREE));
    m.usb("");
    m.usb("");
    REQUIRE(m.usb_until("DEVT io 1 256;ic &\r", "[3] DEVT"));
    REQUIRE(m.parked(3));
    // (The shell's prompt after "[3] DEVT" drawn before the next line is typed: DEVT may park first, oodos#169.)
    // ((oodos#207) the prompt sent after it.)
    REQUIRE(run_until(m, [&] {
        const size_t a = m.out.find("[3] DEVT");
        return a != std::string::npos && m.out.find(PROMPT, a) != std::string::npos;
    }, 5000));
    m.usb("");
    std::string o = m.usb("ECHO typed"); // the keys still the shell's alone
    CHECK(has(o, "typed\r\n"));
    o = m.usb("FG");
    CHECK(has(o, "ic:"));
    o = m.usb("ECHO back");
    CHECK(has(o, "back\r\n"));
    CHECK(m.none_held());
}

TEST(a_job_whose_input_is_a_file_or_that_only_looks_for_a_key_isnt_parked)
{
    Jobs m;
    m.usb("ECHO q > /Q.TXT");
    std::string o = m.usb("LETTER R 1 k < /Q.TXT &");
    REQUIRE(m.said("letter R: done\r\n") || m.until("letter R: done\r\n"));
    CHECK(has(m.out, "letter R: key q\r\n"));
    // ((oodos#207) its end, past its last line: its record a zombie, or collected.)
    REQUIRE(run_until(m, [&] { return m.state(3) == PS_ZOMBIE || m.state(3) == PS_FREE; }, 2000));
    m.usb("");
    m.usb("");
    // KEYS polls CON_STATUS for ever: it runs on, told there is no key.
    m.usb("KEYS &");
    REQUIRE(m.until("keys: ready\r\n")); // ((oodos#207) started, polling)
    o = m.usb("JOBS");
    CHECK(has(o, "  3       2  ready    KEYS.816\r\n"));
    m.usb("KILL 3");
    CHECK(m.none_held());
}

TEST(a_parked_job_outlives_the_shell_and_the_next_shell_brings_it_forward)
{
    Jobs m;
    m.usb("LETTER X 1 k &");
    REQUIRE(m.parked(3));
    m.usb("EXIT");
    std::string o = m.usb("JOBS");
    CHECK(has(o, "  3       1  waiting  LETTER.816 (until FG)\r\n"));
    REQUIRE(m.usb_until("FG 3\r", "FG 3\r\n"));
    REQUIRE(settle(m)); // ((oodos#207) the job brought forward, waiting for its key)
    REQUIRE(m.rig.type_usb("y"));
    o = m.wait();
    CHECK(has(o, "letter X: key y\r\n"));
    o = m.usb("ECHO back");
    CHECK(has(o, "back\r\n"));
    CHECK(m.none_held());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
