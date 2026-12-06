/**
 * @file test_oo2_gwbasic.cpp
 * @brief GW-BASIC on OODOS 2.x, stage GW2 (hw/future/gwbasic2.md, sections 6 and 7): GWBASIC.816 typed at the shell's
 * prompt, and BASIC typed at its own, in the console's mode (its own line editing, on the console group).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card (gwcard.img): the shell and GWBASIC.816 in /System/Commands. The cases:
 *   - the start: the banner, the bytes free (a bank's workspace: the figure is said, not pinned), FRE(0), SYSTEM back
 *     to the shell with every page GW-BASIC held freed;
 *   - T2: each of oodos/gwbasic/test/programs' 44 programs typed in and run, what it prints against PC-BASIC's (its
 *     .out) or the source's (its .differ), as test/programs.py checks them on the flat image;
 *   - the workspace filled (the plan's section 2, the top of the bank): arrays and strings of about 60 KB, read back;
 *   - the clock: DATE$ and TIME$ from the DS3231 as the test set it, set by DATE$ = and TIME$ =, and TIMER;
 *   - the line editor: BS, ^U and ^C.
 * The stack's depth (the header's stack, GW816_STACK in oodos/gwbasic/Makefile) and OS_CALL's cost are measured here
 * and said, not pinned.
 */

#include "kernel_rig.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string GWCARD = OODOS_GWCARD;
    const std::string PROGRAMS = OODOS_GW_PROGRAMS;
    const std::string OK = "Ok\r\n";
    constexpr unsigned GW_ID = 3; // the shell is ID 2, the program it runs 3
    constexpr unsigned PR_STACK = 6, PR_STKSZ = 8, PR_SAVES = 12, RUN_SIZE = 8, B0_PAGES = 0xF8;
    constexpr uint8_t PAINT = 0xA5;

    std::string text_of(const std::string &path)
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream s;
        s << f.rdbuf();
        return s.str();
    }

    /// The kit booted from gwcard.img to the shell's prompt.
    struct Gw : Boot
    {
        explicit Gw(const RtcTime *at = nullptr) : Boot(card_media(GWCARD))
        {
            if (at)
                set_clock(rig, *at);
            REQUIRE(prompt(*this));
        }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        /// The pages (the allocator's and the bank 0 pool's) that ID `owner` holds.
        unsigned held(uint8_t owner) const
        {
            unsigned n = 0;
            const uint32_t runs = label("m_runs"), own = label("b0_own");
            for (unsigned i = 0, k = word(label("m_n")); i < k; ++i)
                if (rig.peek_physical(runs + i * RUN_SIZE + 4) == owner)
                    n += word(runs + i * RUN_SIZE + 2);
            for (unsigned p = 0; p < B0_PAGES; ++p)
                n += rig.peek_physical(own + p) == owner;
            return n;
        }

        /// GW-BASIC's stack (its process record's): its lowest address and the byte past its top.
        std::pair<uint32_t, uint32_t> stack() const
        {
            const uint32_t r = record(*this, GW_ID), base = word(r + PR_STACK);
            return {base, base + word(r + PR_STKSZ)};
        }
        /// The stack below where it is now (S, or the S its record keeps while OODOS runs for it) painted, so that
        /// depth() finds the deepest it went since. Nothing below S is live.
        void paint()
        {
            const auto [base, top] = stack();
            uint32_t s = rig.regs816().s;
            if (s < base || s >= top)
                s = word(record(*this, GW_ID) + PR_SAVES);
            REQUIRE(s >= base && s < top);
            for (uint32_t a = base; a <= s; ++a)
                rig.poke_physical(a, PAINT);
        }
        /// The deepest the stack went since paint(), in bytes from its top.
        unsigned depth() const
        {
            const auto [base, top] = stack();
            uint32_t a = base;
            while (a < top && rig.peek_physical(a) == PAINT)
                ++a;
            return top - a;
        }

        /// GWBASIC typed at the shell's prompt (with `args`), and its first Ok waited for.
        void start(const std::string &args = "")
        {
            command(*this, "GWBASIC" + (args.empty() ? "" : " " + args));
            REQUIRE(until(OK, 60000));
        }
        /// `line` typed at GW-BASIC's prompt (after `first`'s keys) and the next Ok waited for: what was said between
        /// the line's echo (its CR LF) and the Ok.
        std::string say(const std::string &line, unsigned limit_ms = 60000, const std::string &first = "")
        {
            rig.take_output();
            out.clear();
            seen = 0;
            rig.type(first + line + "\r");
            if (!until(OK, limit_ms))
                return "<no Ok>";
            const size_t echo = out.find("\r\n"); // (the line's echo, its rub-outs shown as BS, space, BS, ends at the first)
            const size_t from = echo == std::string::npos ? 0 : echo + 2;
            const size_t ok = out.rfind(OK);
            return out.substr(from, ok - from);
        }
        /// A program typed in after NEW (no Ok after its lines: they are stored), then RUN: what it printed.
        std::string run(const std::string &program, unsigned limit_ms = 300000)
        {
            REQUIRE(say("NEW", 60000, "\x15") == ""); // ^U first: a Syntax error's line, put up to edit, rubbed out
            std::istringstream in(program);
            std::string l;
            while (std::getline(in, l)) // a line at a time, its echo waited for: no more typed ahead than the keys' queue holds
            {
                if (!l.empty() && l.back() == '\r')
                    l.pop_back();
                if (l.empty())
                    continue;
                rig.type(l + "\r");
                REQUIRE(until(l + "\r", 10000));
            }
            return say("RUN", limit_ms);
        }
    };

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// `got` is `want`; else both said, their control characters shown.
    bool same(const std::string &got, const std::string &want)
    {
        if (got == want)
            return true;
        auto show = [](const std::string &t) {
            std::string o;
            for (const unsigned char c : t)
                if (c == '\r')
                    o += "\\r";
                else if (c == '\n')
                    o += "\\n\n    ";
                else if (c < 32 || c > 126)
                {
                    char b[8];
                    std::snprintf(b, sizeof b, "\\x%02X", c);
                    o += b;
                }
                else
                    o += static_cast<char>(c);
            return o;
        };
        std::printf("  got:\n    %s\n  want:\n    %s\n", show(got).c_str(), show(want).c_str());
        return false;
    }

    /// The number after `before`'s last word in `o` ("60406 Bytes free", " 60406 \r\n").
    long number_in(const std::string &o)
    {
        const size_t i = o.find_first_of("-0123456789");
        return i == std::string::npos ? -1 : std::strtol(o.c_str() + i, nullptr, 10);
    }
} // namespace

TEST(gwbasic_starts_says_its_bytes_free_and_system_returns_to_the_shell_freeing_its_pages)
{
    Gw m;
    m.start();
    CHECK(has(m.out, "GW-BASIC for the OO-2\r\n"));
    CHECK(has(m.out, "(C) Copyright Microsoft 1982"));
    const size_t bf = m.out.find(" Bytes free");
    REQUIRE(bf != std::string::npos);
    const size_t ls = m.out.rfind("\r\n", bf);
    const long free_start = number_in(m.out.substr(ls + 2, bf - ls - 2));
    const long fre = number_in(m.say("PRINT FRE(0)"));
    std::printf("  GW-BASIC: %ld Bytes free at the start, FRE(0) %ld\n", free_start, fre);
    CHECK(free_start > 55000); // a bank's workspace, as against 1.x's TPA: the figure itself is said, not pinned
    CHECK(fre > 55000 && fre <= free_start);
    CHECK(m.held(GW_ID) > 0);
    command(m, "SYSTEM");
    REQUIRE(prompt(m));
    CHECK(m.held(GW_ID) == 0); // its bank, its stack and its segments freed at its end
}

TEST(t2_the_44_programs_typed_in_print_what_pc_basic_or_the_source_prints)
{
    std::vector<std::string> names;
    if (DIR *d = opendir(PROGRAMS.c_str()))
    {
        while (const dirent *e = readdir(d))
        {
            const std::string n = e->d_name;
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".bas") == 0)
                names.push_back(n.substr(0, n.size() - 4));
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    std::printf("  %zu programs in %s\n", names.size(), PROGRAMS.c_str());
    CHECK(names.size() == 44);
    Gw m;
    m.start();
    m.paint();
    unsigned failed = 0;
    for (const std::string &n : names)
    {
        const std::string src = text_of(PROGRAMS + "/" + n + ".bas");
        std::string want = text_of(PROGRAMS + "/" + n + ".out");
        want.erase(std::remove(want.begin(), want.end(), '\xff'), want.end());
        const std::string differ = text_of(PROGRAMS + "/" + n + ".differ");
        if (!differ.empty())
        {
            std::istringstream in(differ);
            std::string l;
            std::getline(in, l); // "# why"
            want.clear();
            while (std::getline(in, l))
                want += l + "\r\n";
        }
        const std::string got = m.run(src);
        if (got != want)
        {
            ++failed;
            std::printf("  %s: got\n%s\n  want\n%s\n", n.c_str(), got.c_str(), want.c_str());
        }
    }
    std::printf("  T2: %zu programs, %u differ\n", names.size(), failed);
    CHECK(failed == 0);
    const auto [base, top] = m.stack();
    std::printf("  the stack: %u bytes at most over T2, of %u\n", m.depth(), top - base);
    CHECK(m.depth() < top - base);
}

TEST(the_workspace_filled_to_the_top_of_its_bank_arrays_and_strings_read_back)
{
    Gw m;
    m.start();
    m.paint();
    // An integer array to within a few hundred bytes of the strings, its last elements written and read back at the
    // top; then a string in what is left.
    const std::string array =
        "10 CLEAR ,&HFFFF\n"
        "20 N%=(FRE(0)-600)/2\n"
        "30 DIM A%(N%)\n"
        "40 FOR I=N%-300 TO N% : A%(I)=I-N% : NEXT\n"
        "50 E=0 : FOR I=N%-300 TO N% : IF A%(I)<>I-N% THEN E=E+1\n"
        "60 NEXT\n"
        "70 PRINT \"N\";N%>29000;\"E\";E;\"LOW\";FRE(0)<700\n"
        "80 A$=STRING$(200,\"Z\") : PRINT LEN(A$);ASC(RIGHT$(A$,1))\n";
    CHECK(same(m.run(array), "N-1 E 0 LOW-1 \r\n 200  90 \r\n"));
    // Strings to the top of the bank: about 57,000 bytes of them, every other one dropped and made again so the
    // garbage collector moves them about the top, each read back.
    const std::string strings =
        "10 CLEAR ,&HFFFF\n"
        "20 N=INT(FRE(0)/260) : DIM S$(N)\n"
        "30 FOR I=0 TO N : S$(I)=STRING$(250,33+I MOD 90) : NEXT\n"
        "40 FOR I=0 TO N STEP 2 : S$(I)=\"\" : NEXT\n"
        "50 FOR I=0 TO N STEP 2 : S$(I)=STRING$(250,33+(I+1) MOD 90) : NEXT\n"
        "60 E=0 : FOR I=0 TO N : C=33+(I+1-(I MOD 2)) MOD 90\n"
        "70 IF LEN(S$(I))<>250 OR ASC(S$(I))<>C OR ASC(RIGHT$(S$(I),1))<>C THEN E=E+1\n"
        "80 NEXT\n"
        "90 PRINT \"N\";N>200;\"E\";E;\"LOW\";FRE(\"\")<2000\n";
    CHECK(same(m.run(strings), "N-1 E 0 LOW-1 \r\n"));
    // T2's corpus in what the strings leave: CLEAR's and /M:'s tops to &HFFFF (and below).
    CHECK(same(m.say("CLEAR ,&HFFFF"), ""));
    const long top = number_in(m.say("PRINT FRE(0)"));
    CHECK(same(m.say("CLEAR ,&H8000"), ""));
    const long half = number_in(m.say("PRINT FRE(0)"));
    std::printf("  FRE(0): %ld after CLEAR ,&HFFFF; %ld after CLEAR ,&H8000\n", top, half);
    CHECK(top - half == 0x10000 - 1 - 0x8000);
    CHECK(same(m.say("CLEAR ,&H10000"), "Overflow\r\n"));
    const auto [base, stop] = m.stack();
    std::printf("  the stack: %u bytes at most, of %u\n", m.depth(), stop - base);
    CHECK(m.depth() < stop - base);
    command(m, "SYSTEM");
    REQUIRE(prompt(m));
    m.start("/M:&H9000");
    const long low = number_in(m.say("PRINT FRE(0)"));
    command(m, "SYSTEM");
    REQUIRE(prompt(m));
    m.start("/M:&HFFFF");
    const long all = number_in(m.say("PRINT FRE(0)"));
    std::printf("  FRE(0) after /M:&HFFFF: %ld; after /M:&H9000: %ld\n", all, low);
    CHECK(all - low == 0x10000 - 1 - 0x9000);
    CHECK(all > top); // (CLEAR keeps its own room below the top; the start, as 1.x's, doesn't)
}

TEST(date_time_and_timer_read_and_set_the_clock)
{
    const RtcTime t0{2026, 12, 6, 13, 45, 20, 1}; // a Sunday
    Gw m(&t0);
    m.start();
    CHECK(same(m.say("PRINT DATE$"), "12-06-2026\r\n"));
    const std::string t = m.say("PRINT TIME$");
    CHECK(t.size() == 10 && t.compare(0, 6, "13:45:") == 0);
    const long tm = number_in(m.say("PRINT INT(TIMER)"));
    CHECK(tm >= 13 * 3600 + 45 * 60 + 20 && tm < 13 * 3600 + 45 * 60 + 40);
    // DATE$ = and TIME$ = set the clock (TIME$'s seconds 0, as 1.x's), a leap day and the century's last among them.
    CHECK(same(m.say("DATE$=\"02-29-2028\""), ""));
    CHECK(same(m.say("PRINT DATE$"), "02-29-2028\r\n"));
    RtcTime c = rtc_chip(m.rig).time();
    CHECK(c.year == 2028 && c.month == 2 && c.date == 29 && c.hour == 13);
    CHECK(same(m.say("DATE$=\"12-31-2099\""), ""));
    CHECK(same(m.say("PRINT DATE$"), "12-31-2099\r\n"));
    CHECK(same(m.say("DATE$=\"3/1/2024\""), ""));
    CHECK(same(m.say("PRINT DATE$"), "03-01-2024\r\n"));
    CHECK(same(m.say("TIME$=\"08:09:10\""), ""));
    c = rtc_chip(m.rig).time();
    CHECK(c.year == 2024 && c.month == 3 && c.date == 1 && c.hour == 8 && c.minute == 9 && c.second < 5);
    CHECK(same(m.say("PRINT LEFT$(TIME$,6)"), "08:09:\r\n"));
    const long t1 = number_in(m.say("PRINT INT(TIMER)"));
    CHECK(t1 >= 8 * 3600 + 9 * 60 && t1 < 8 * 3600 + 9 * 60 + 5);
    CHECK(same(m.say("DATE$=\"01-01-1999\""), "Illegal function call\r\n"));
}

TEST(the_line_editor_rubs_out_and_ctrl_c_breaks)
{
    Gw m;
    m.start();
    CHECK(same(m.say("PRINT 12\b3"), " 13 \r\n"));   // BS
    CHECK(same(m.say("PRINT 12\x7f" "4"), " 14 \r\n")); // DEL
    CHECK(same(m.say("PRINT 7", 60000, "PRINT 99\x15"), " 7 \r\n")); // ^U: the line rubbed out
    CHECK(same(m.say("PRINT 8", 60000, "PRINT 99\x18"), " 8 \r\n")); // ^X the same
    // ^C in a line: the line dropped, as GW-BASIC's break in direct mode.
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    m.rig.type("PRINT 5\x03");
    REQUIRE(m.until(OK));
    CHECK(m.out.find(" 5 ") == std::string::npos);
    // ^C while a program runs: Break in its line (CHKINT's poll of the console).
    REQUIRE(m.say("NEW", 60000, "\x15") == "");
    m.rig.type("10 GOTO 10\r");
    REQUIRE(m.until("10 GOTO 10\r"));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    m.rig.type("RUN\r");
    m.rig.run_for(ms(200));
    m.rig.type("\x03");
    REQUIRE(m.until(OK));
    CHECK(has(m.out, "Break in 10"));
}

TEST(os_call_cost_measured_con_status_from_gwbasic)
{
    Gw m;
    m.start();
    // A program that polls the console (CHKINT, every 16th statement) and INKEY$ (each): stopped at OS_CALL's entry
    // for CON_STATUS, then at the instruction after its JSL, the cycles between said.
    m.rig.type("10 A$=INKEY$ : GOTO 10\rRUN\r");
    m.rig.run_for(ms(300));
    uint64_t total = 0, n = 0, most = 0;
    for (unsigned i = 0; i < 20; ++i)
    {
        REQUIRE(m.rig.break_at_long(0x00F800, ms(1000), [](const Rig &r) { return r.regs816().x == 0x0102; }));
        const uint16_t sp = m.rig.regs816().s;
        const uint32_t ret = (m.rig.peek_cpu(sp + 1) | m.rig.peek_cpu(sp + 2) << 8 | m.rig.peek_cpu(sp + 3) << 16) + 1;
        const uint64_t c0 = m.rig.cycles();
        REQUIRE(m.rig.break_at_long(ret, ms(1000)));
        const uint64_t c = m.rig.cycles() - c0;
        total += c;
        most = std::max(most, c);
        ++n;
    }
    std::printf("  OS_CALL CON_STATUS from GW-BASIC: %llu cycles on average over %llu calls (at most %llu), "
                "%.1f us at %u Hz\n",
                static_cast<unsigned long long>(total / n), static_cast<unsigned long long>(n),
                static_cast<unsigned long long>(most), 1e6 * static_cast<double>(total) / n / m.rig.cpu_hz(),
                static_cast<unsigned>(m.rig.cpu_hz()));
    m.rig.type("\x03");
    REQUIRE(m.until(OK));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
