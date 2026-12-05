/**
 * @file test_oo2_call.cpp
 * @brief OODOS 2.x's S4 on the emulator (hw/future/s4-oscall.md): OS_CALL, group 0, the console group and a program
 * started by the kernel, with the kernel booted from the test card as S2's test boots it (kernel_rig.h).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The programs are put at $020000 by the test API's write_physical once the kernel idles, and started by ^R on COM1:
 * progs/ctest.c (vbcc -O0, through oodos2/include/os.h's wrappers) and progs/hello.s (ca65, through OS_CALL
 * itself), whose `mode` byte makes it spin or run BRK instead.
 *
 * The cases: the C program's output on COM1 and the screen (its versions, three numbers with no function and their
 * E_NOFUNC, a call through a pointer with its direct page where the kernel put it, a string of control characters,
 * the status with no key, two keys typed on COM1), its exit code, the caller's state kept in its record while it
 * waits in a call, and everything its ID held freed after; the assembly program's, which ends by RTL; Break ending a
 * program in its own code and in a call's wait; BRK ending one; and ^R with no program, or a header S4 doesn't run,
 * refused. No figure here is incidental: the exit codes, E_ codes, versions and block lengths are the interface's
 * (os.inc), the process ID and $020000 S4's design, the memory compared with itself before the run.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string HELLO = OODOS_HELLO_BIN, HELLO_LBL = OODOS_HELLO_LBL, CTEST = OODOS_CTEST_BIN;
    constexpr uint32_t BASE = 0x020000;
    // kernel.inc's and os.inc's layouts and numbers.
    constexpr unsigned PR_SIZE = 52, PR_ID = 2, PR_STATE = 3, PR_DP = 10, PR_SAVES = 12, PR_SAVED = 14,
                       PR_SAVEB = 16, PR_EXIT = 18, PR_STACK = 6, PR_STKSZ = 8;
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8;
    constexpr uint8_t PID = 2;
    constexpr unsigned E_BREAK = 7, E_FAULT = 8;

    uint32_t label(const Boot &m, const std::string &name)
    {
        const auto a = m.rig.label_long(name);
        if (!a)
            std::printf("  no label %s\n", name.c_str());
        REQUIRE(a.has_value());
        return *a;
    }

    /// What ID `owner` holds: the page allocator's pages and the bank 0 pool's.
    struct Held
    {
        unsigned pages = 0, pool = 0;
        bool run_at_bank2 = false;
    };
    Held held(const Boot &m, uint8_t owner)
    {
        Held h;
        const uint32_t runs = label(m, "m_runs"), own = label(m, "b0_own");
        for (unsigned i = 0, n = m.word(label(m, "m_n")); i < n; ++i)
        {
            const uint32_t r = runs + i * RUN_SIZE;
            if (m.rig.peek_physical(r + 4) != owner)
                continue;
            h.pages += m.word(r + 2);
            h.run_at_bank2 |= m.word(r) == 0x0200;
        }
        for (unsigned p = 0; p < B0_PAGES; ++p)
            h.pool += m.rig.peek_physical(own + p) == owner;
        return h;
    }

    /// ^T's memory line, as the kernel says it.
    std::string memory_line(Boot &m)
    {
        m.rig.take_output();
        m.rig.type("\x14");
        if (!m.rig.wait_for(" bytes free\r\n", ms(2000)))
            return "";
        const std::string o = m.rig.take_output();
        const size_t at = o.find("Memory: ");
        return at == std::string::npos ? "" : o.substr(at);
    }

    /// The kit booted to the kernel's idle loop, the program at $020000.
    struct Run : Boot
    {
        explicit Run(const std::string &bin)
        {
            REQUIRE(until(IDLE));
            const std::vector<uint8_t> img = read_file(bin);
            if (img.empty())
                std::printf("  no program at %s\n", bin.c_str());
            REQUIRE(!img.empty());
            rig.write_physical(BASE, img);
        }
        uint32_t rec() const { return label(*this, "k_procs") + PR_SIZE; }
        /// ^R, then COM1 until `text`.
        bool start(const std::string &text)
        {
            out.clear();
            rig.take_output();
            rig.type("\x12");
            return until(text);
        }
    };
} // namespace

// ---- a program in C --------------------------------------------------------------------------------------------

TEST(a_c_program_runs_through_the_call_and_the_console_and_its_memory_is_freed_when_it_ends)
{
    Run m(CTEST);
    const std::string before = memory_line(m);
    REQUIRE(!before.empty());
    REQUIRE(m.start("type two keys: "));

    // What it said so far: the versions (OODOS's, the ROM's and the record's, from the banner's), the block's
    // length, a 4-byte block filled to 4, three numbers with no function, the call through a pointer.
    const std::string want[] = {
        "Hello from C\r\n",
        "OODOS 2.0-dev build 8, ROM 0.8, boot record 1\r\n",
        "groups: 0=3 1=1 2=0 3=0 4=0\r\n", // (group 0's 3, S8's status, notices and monitor; S6, S7: groups 3 and
                                             // 4, 0 without OOFS.BIN)
        "block filled: 24\r\n",
        "a 4-byte block: error 0, filled 4, 2.0, build left 65535\r\n",
        "function $7F00: error 1\r\n",
        "function $0042: error 1\r\n",
        "function $01FF: error 1\r\n",
        "through a pointer: 42\r\n",
        "controls: A\tB\aC\bD\r\n", // COM1 is sent every byte as it is
        "status, no key: 0\r\n",
    };
    size_t at = 0;
    for (const std::string &w : want)
    {
        const size_t f = m.out.find(w, at);
        if (f == std::string::npos)
            std::printf("  no \"%s\" in order in:\n%s\n", w.c_str(), m.out.c_str());
        CHECK(f != std::string::npos);
        if (f != std::string::npos)
            at = f + w.size();
    }
    // The screen: the same lines; the control characters but CR and LF show nothing, and backspace moved back.
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("\nHello from C\n") != std::string::npos);
    CHECK(screen.find("\nthrough a pointer: 42\n") != std::string::npos);
    CHECK(screen.find("\ncontrols: ABD\n") != std::string::npos);

    // Waiting in CON_IN: the program's record holds its S, D and data bank, as os_entry kept them; it is the running
    // process, and its ID holds its pages at $020000, its direct page and its stack.
    const uint32_t rec = m.rec();
    CHECK(m.word(label(m, "k_cur")) == (rec & 0xFFFF));
    CHECK(m.rig.peek_physical(rec + PR_ID) == PID);
    CHECK(m.rig.peek_physical(rec + PR_STATE) == 1);
    const uint16_t dp = m.word(rec + PR_DP), stk = m.word(rec + PR_STACK), stksz = m.word(rec + PR_STKSZ);
    CHECK(m.word(rec + PR_SAVED) == dp);
    CHECK(m.rig.peek_physical(rec + PR_SAVEB) == 0x02);
    const uint16_t s = m.word(rec + PR_SAVES);
    CHECK(s >= stk && s < stk + stksz);
    CHECK(dp != 0); // not where vbcc linked its pseudo-registers: the call through a pointer read them through D
    const Held during = held(m, PID);
    CHECK(during.run_at_bank2 && during.pages == 256); // crt0.s's header asks for all of bank 2
    CHECK(during.pool == 1u + stksz / 256);

    // Two keys on COM1: the first taken by CON_IN, the second seen by CON_STATUS, then taken.
    m.rig.type("kz");
    REQUIRE(m.until("OODOS: program 2 ended, exit code 42\r\n"));
    CHECK(m.said("type two keys: got k then z\r\n"));
    CHECK(m.rig.screen_text().find("OODOS: program 2 ended, exit code 42") != std::string::npos);
    CHECK(m.word(rec + PR_EXIT) == 42);
    CHECK(m.rig.peek_physical(rec + PR_STATE) == 0);
    CHECK(m.word(label(m, "k_cur")) == (label(m, "k_procs") & 0xFFFF));
    CHECK(m.word(label(m, "k_prog")) == 0);
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    CHECK(memory_line(m) == before); // all of it back
    CHECK(!m.rig.stopped());
    CHECK(m.rig.regs816().pbr == 0x01); // the kernel's idle loop
}

// ---- a program in assembly -----------------------------------------------------------------------------------

TEST(an_assembly_program_calls_os_call_itself_and_ends_by_rtl_with_its_exit_code)
{
    Run m(HELLO);
    REQUIRE(m.start("OODOS: program 2 ended, exit code 3\r\n"));
    CHECK(m.said("Hello from assembly\r\nOS_VERSION: 02.00\r\nfunction $7F00: E_NOFUNC\r\n"));
    CHECK(!m.said("unexpected"));
    CHECK(m.word(m.rec() + PR_EXIT) == 3);
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    // And again: the same program, the same ID, the same end.
    REQUIRE(m.start("OODOS: program 2 ended, exit code 3\r\n"));
    CHECK(m.said("Hello from assembly\r\n"));
}

// ---- how else a program ends -----------------------------------------------------------------------------------

TEST(break_ends_a_program_in_its_own_code_and_in_a_calls_wait)
{
    {
        Run m(HELLO);
        REQUIRE(m.rig.add_labels(HELLO_LBL));
        const auto mode = m.rig.label_long("mode");
        REQUIRE(mode.has_value());
        m.rig.poke_physical(*mode, 1); // spin
        m.out.clear();
        m.rig.take_output();
        m.rig.type("\x12");
        m.rig.run_for(ms(100));
        CHECK(m.rig.regs816().pbr == 0x02); // spinning in its own code
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until("OODOS: program 2 ended by Break, exit code 7\r\n"));
        CHECK(m.word(m.rec() + PR_EXIT) == E_BREAK);
        const Held after = held(m, PID);
        CHECK(after.pages == 0 && after.pool == 0);
        m.rig.type("on\r");
        REQUIRE(m.until("on\r\n")); // the idle loop again
    }
    {
        Run m(CTEST);
        REQUIRE(m.start("type two keys: "));
        REQUIRE(m.rig.usb_key(0x48, true)); // in CON_IN's wait: the kernel's code, so noted, then acted on there
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until("OODOS: program 2 ended by Break, exit code 7\r\n"));
        CHECK(!m.said("got "));
        const Held after = held(m, PID);
        CHECK(after.pages == 0 && after.pool == 0);
        CHECK(!m.rig.stopped());
    }
}

TEST(brk_ends_the_program_that_ran_it)
{
    Run m(HELLO);
    REQUIRE(m.rig.add_labels(HELLO_LBL));
    const auto mode = m.rig.label_long("mode"), at = m.rig.label_long("brk_at");
    REQUIRE(mode.has_value() && at.has_value());
    m.rig.poke_physical(*mode, 2);
    char want[80];
    std::snprintf(want, sizeof want, "OODOS: program 2 ended by BRK at %02X:%04X, exit code 8\r\n", *at >> 16,
                  *at & 0xFFFF);
    REQUIRE(m.start(want));
    CHECK(m.word(m.rec() + PR_EXIT) == E_FAULT);
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    CHECK(!m.rig.stopped());
}

TEST(no_program_or_a_header_s4_doesnt_run_is_refused)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    m.rig.type("\x12");
    // (S8: ^R is the debugging kernel's, and runs only an OO2P image; S7's START.816 went with it.)
    REQUIRE(m.until("OODOS: no OO2P image at 02:0000\r\n"));
    std::vector<uint8_t> img = read_file(HELLO);
    REQUIRE(img.size() > 16);
    img[6] = img[7] = 0; // PH_PAGES 0
    m.rig.write_physical(BASE, img);
    m.rig.type("\x12");
    REQUIRE(m.until("OODOS: the program's header at 02:0000 isn't one S4 runs\r\n"));
    CHECK(held(m, PID).pages == 0);
    m.rig.type("on\r");
    REQUIRE(m.until("on\r\n"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
