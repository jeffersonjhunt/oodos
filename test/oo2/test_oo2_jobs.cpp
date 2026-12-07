/**
 * @file test_oo2_jobs.cpp
 * @brief OODOS 2.x's P4 on the emulator (hw/future/sched.md): the shell's jobs. A program with `&` at the line's end
 * runs beside the shell; JOBS lists the processes, KILL ends one, FG gives a job the console and waits for it, and
 * before each prompt the shell says the jobs that have ended.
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
    constexpr unsigned PR_STATE = 3;
    constexpr uint8_t PS_FREE = 0, PS_SLEEP = 4, PS_ZOMBIE = 5;

    /// `text` as typed on the USB keyboard to come out as written: Caps Lock is on from power-up, so each letter's
    /// case is swapped.
    std::string keys(std::string text)
    {
        for (char &c : text)
            if (c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 32);
            else if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + 32);
        return text;
    }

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
        Jobs() : Boot(card_media(PROGCARD)) { REQUIRE(prompt(*this)); }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            REQUIRE(a.has_value());
            return *a;
        }
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }

        /// `line` typed on the USB keyboard, then COM1 until the prompt comes again: what was said between; the
        /// screen then, in `screen`.
        std::string usb(const std::string &line, unsigned limit_ms = 15000)
        {
            rig.take_output();
            out.clear();
            seen = 0;
            REQUIRE(rig.type_usb(keys(line + "\r")));
            return wait(limit_ms);
        }
        std::string wait(unsigned limit_ms = 15000)
        {
            const bool got = until("\r\n" + PROMPT, limit_ms);
            screen = rig.screen_text();
            REQUIRE(got);
            return out;
        }
        /// A line of the screen holds `text`.
        bool on_screen(const std::string &text) const
        {
            const bool got = screen.find(text) != std::string::npos;
            if (!got)
                std::printf("  no \"%s\" on the screen:\n%s\n", text.c_str(), screen.c_str());
            return got;
        }
        /// Every ID but the kernel's and the shell's holds no page, and its record is free.
        bool none_held() const
        {
            bool ok = true;
            const uint32_t runs = label("m_runs"), own = label("b0_own");
            for (uint8_t id = 3; id <= K_PROCS; ++id)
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
    o = m.usb("DIR &");
    CHECK(has(o, "DIR: a built-in command runs in the shell, not in the background\r\n"));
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
    m.rig.run_for(ms(100));
    CHECK(m.state(3) == PS_SLEEP);
    o = m.usb("JOBS");
    CHECK(has(o, "  3       2  waiting  LETTER.816\r\n"));
    CHECK(o.find("letter F") == std::string::npos);
    // FG with no n: the last job. It has the console now; the key typed is its.
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.type_usb(keys("FG\r")));
    REQUIRE(m.until("FG\r\n"));
    m.rig.run_for(ms(100));
    REQUIRE(m.rig.type_usb(keys("q")));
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

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
