/**
 * @file test_oo2_bench.cpp
 * @brief (OODOS 2.16, oodos issue 261) BENCH, the benchmark: every kernel runs and passes its own check on kit
 * oo2/0.15, BENCH 1.0's reference; an answer altered in memory is WRONG, with no score; the OO-AP's rows with the
 * card fitted, "no OO-AP" without it; and on kit oo2/0.16 with CPU 1 on, its two threads on CPUs 0 and 1 (OODOS
 * 2.18, oodos issue 264, step B1: one program, its second thread, not a second copy of BENCH).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to the shell on apcard.img (every test card carries the commands, BENCH among them), BENCH typed on COM1.
 * No figure is checked: not a score, a time or a count. BENCH times itself by the machine's own clock (TM_MS); the
 * cases check only that the checks pass and the rows are there, and print what BENCH said.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string APCARD = OODOS_APCARD;
    const std::string KIT_15 = OODOS_OO2_KIT_15;
    const std::string KIT_16 = OODOS_OO2_KIT_16;
    const char *const KERNELS[] = {"int", "mem", "sort", "str", "fix", "float", "frame"};
    // BENCH's whole run is about 30 s of the machine's time on the reference; a limit well past it, never a pass.
    constexpr unsigned RUN_MS = 300000;

    /// `kit` (oo2/0.15, or 0.16 with CPU 1's switch `cpu1`) with apcard.img in its slot, the OO-AP fitted if `ap`,
    /// at the shell's prompt on COM1.
    struct Bench : Boot
    {
        explicit Bench(bool ap, const std::string &kit = KIT_15, bool cpu1 = false)
            : Boot(card_media(APCARD), kit, cpu1)
        {
            if (ap)
            {
                rig.set_ooap(true);
                if (!rig.load_kit(kit) || !rig.insert_sd(card_media(APCARD)) || !rig.add_labels(LABELS))
                {
                    std::printf("  %s\n", rig.error().c_str());
                    REQUIRE(false);
                }
            }
            REQUIRE(prompt(*this));
        }
        /// `line` typed, and what it printed up to the prompt again.
        std::string run(const std::string &line)
        {
            command(*this, line);
            REQUIRE(until(PROMPT, RUN_MS));
            std::printf("%s\n", out.c_str());
            return out;
        }
    };

    /// The rest of the line in `o` that starts with `label` (after a CR LF), or nothing.
    bool row(const std::string &o, const std::string &label, std::string &rest)
    {
        const size_t at = o.find("\r\n" + label);
        if (at == std::string::npos)
            return false;
        const size_t from = at + 2 + label.size(), end = o.find("\r\n", from);
        rest = o.substr(from, end == std::string::npos ? std::string::npos : end - from);
        return true;
    }

    /// The kernel row `label` is there with a score and a time: a number, then a number of milliseconds.
    bool scored(const std::string &o, const std::string &label, bool say = true)
    {
        std::string r;
        if (!row(o, label + " ", r))
        {
            if (say)
                std::printf("  no row \"%s\"\n", label.c_str());
            return false;
        }
        unsigned score = 0, ms = 0;
        char tail[4] = {};
        const bool ok = std::sscanf(r.c_str(), " %u %u %3s", &score, &ms, tail) == 3 && std::string(tail) == "ms";
        if (!ok && say)
            std::printf("  row \"%s\" is \"%s\"\n", label.c_str(), r.c_str());
        return ok;
    }

    /// The total row `label` is there with a score.
    bool total(const std::string &o, const std::string &label)
    {
        std::string r;
        unsigned score = 0;
        return row(o, label, r) && std::sscanf(r.c_str(), " %u", &score) == 1;
    }
} // namespace

TEST(bench_runs_and_checks)
{
    Bench m(false);
    const std::string o = m.run("BENCH");
    for (const char *k : KERNELS)
        CHECK(scored(o, k));
    CHECK(o.find("WRONG") == std::string::npos);
    CHECK(total(o, "BENCH score"));
    CHECK(o.find("\r\nfloat, frame    no OO-AP\r\n") != std::string::npos);
}

namespace
{
    /// BENCH's own record, once the shell has started the `command` already typed; then its first TM_MS (main's,
    /// before any kernel runs): there its program is loaded and no kernel has run yet.
    uint32_t at_bench_start(Bench &m)
    {
        uint32_t rec = 0;
        REQUIRE(run_until(m, [&] { return (rec = program(m, "BENCH")) != 0; }, 15000));
        const auto cur = m.rig.label_long("k_cur");
        REQUIRE(cur.has_value());
        REQUIRE(m.rig.break_at_long("tm_getms", ms(15000),
                                    [&](const Rig &) { return m.word(*cur) == (rec & 0xFFFF); }));
        return rec;
    }

    /// Where `mark` is in BENCH's memory (its data bank, then its code bank), or 0.
    uint32_t find_mark(Bench &m, uint32_t rec, const std::string &mark)
    {
        constexpr unsigned PR_ENTRY = 20, PR_DBR = 51; // kernel.inc's
        uint32_t found = 0;
        for (const uint8_t bank : {m.rig.peek_physical(rec + PR_DBR), m.rig.peek_physical(rec + PR_ENTRY + 2)})
            for (uint32_t a = static_cast<uint32_t>(bank) << 16; !found && a < (static_cast<uint32_t>(bank) + 1) << 16;
                 ++a)
            {
                size_t i = 0;
                while (i < mark.size() && m.rig.peek_physical(a + i) == static_cast<uint8_t>(mark[i]))
                    ++i;
                if (i == mark.size())
                    found = a;
            }
        return found;
    }

    /// The int kernel's copy marked `mark` gives a wrong answer: the marker, then the program's LIT (one byte) and its
    /// value's low byte, one bit of it changed.
    void break_int(Bench &m, uint32_t rec, const std::string &mark)
    {
        const uint32_t found = find_mark(m, rec, mark);
        REQUIRE(found != 0);
        const uint32_t lit = found + static_cast<uint32_t>(mark.size()) + 1;
        m.rig.poke_physical(lit, m.rig.peek_physical(lit) ^ 0x01);
    }
} // namespace

TEST(bench_catches_a_wrong_answer)
{
    Bench m(false);
    command(m, "BENCH -K=int");
    // The first thread's copy of the int kernel (benchk.c's, its own marker), whatever the order the copies are linked.
    break_int(m, at_bench_start(m), "BnchInt1"); // benchk.h's BK_INT_MARK
    REQUIRE(m.until(PROMPT, RUN_MS));
    std::printf("%s\n", m.out.c_str());
    std::string r;
    REQUIRE(row(m.out, "int ", r));
    CHECK(r.find("WRONG") != std::string::npos);
    CHECK(!scored(m.out, "int", false));
    REQUIRE(row(m.out, "BENCH score", r));
    CHECK(r.find("none") != std::string::npos);
    CHECK(!total(m.out, "BENCH score"));
    // And its exit code says so, for a script: the shell's line for it.
    CHECK(m.out.find("\r\nBENCH: exit code 1\r\n") != std::string::npos);
}

TEST(bench_catches_a_wrong_answer_in_the_second_copy)
{
    // (oodos#287) The second thread's own answer is checked: its copy of the int kernel (benchk2.c's, BnchInt2) alone
    // made wrong, the 1-core row is scored and the 2-core row is WRONG, with no 2-core score.
    Bench m(false, KIT_16, true);
    command(m, "BENCH -K=int");
    break_int(m, at_bench_start(m), "BnchInt2"); // benchk.h's BK_INT_MARK2
    REQUIRE(m.until(PROMPT, RUN_MS));
    std::printf("%s\n", m.out.c_str());
    const size_t two = m.out.find("\r\n2 cores: two copies at once\r\n");
    REQUIRE(two != std::string::npos);
    const std::string one = m.out.substr(0, two), t = m.out.substr(two);
    CHECK(scored(one, "int"));
    CHECK(total(one, "BENCH score"));
    std::string r;
    REQUIRE(row(t, "int ", r));
    CHECK(r.find("WRONG") != std::string::npos);
    REQUIRE(row(t, "BENCH score", r));
    CHECK(r.find("none: a kernel's answer was WRONG") != std::string::npos);
    CHECK(m.out.find("\r\nBENCH: exit code 1\r\n") != std::string::npos);
}

TEST(bench_says_when_the_halves_did_not_overlap)
{
    // (oodos#287) A 2-core row whose two halves didn't run at once is said so, not scored. The rig makes it so: when
    // BENCH's main thread joins the second (its own half done, its start and end kept), its start and end are moved a
    // quarter of the clock's range past its end, as if it had started only after the second had ended.
    Bench m(false, KIT_16, true);
    command(m, "BENCH -K=int");
    const uint32_t rec = at_bench_start(m);
    const uint32_t mate = find_mark(m, rec, "BnchMate"); // bench.c's struct mate: the marker, then m0 and m1
    REQUIRE(mate != 0);
    // (oodos#289) The join on either CPU: BENCH's main thread joins on whichever CPU it is on then, and each CPU's
    // PC_CUR is its own, CPU 0's at k_cur, CPU 1's in its private page at k_cpu1 (kernel.inc's PC_CUR, 2). A break
    // watches one CPU, so the run goes an instruction at a time (Session::run_one(), of either core) and after each
    // both CPUs are asked as break_at_long(cpu, ...) asks, with no limit: about to fetch at th_join_h, between
    // instructions, running BENCH.
    const auto cur = m.rig.label_long("k_cur"), cpu1 = m.rig.label_long("k_cpu1"),
               join = m.rig.label_long("th_join_h");
    REQUIRE(cur.has_value());
    REQUIRE(cpu1.has_value());
    REQUIRE(join.has_value());
    const uint32_t curs[2] = {*cur, *cpu1 + 2};
    auto joined = [&] {
        for (unsigned c = 0; c < 2; ++c)
            if ((c == 1 || m.rig.session().at_boundary(0)) &&
                m.rig.break_at_long(c, *join, ms(0), [&](const Rig &) { return m.word(curs[c]) == (rec & 0xFFFF); }))
                return true;
        return false;
    };
    const uint64_t end = m.rig.cycles() + ms(RUN_MS).at(m.rig.cpu_hz());
    while (m.rig.cycles() < end && !joined())
        if (m.rig.session().run_one().why != ooe::emu::Session::Stop::Budget)
            break;
    REQUIRE(joined());
    uint32_t m1 = 0;
    for (unsigned i = 0; i < 4; ++i)
        m1 |= static_cast<uint32_t>(m.rig.peek_physical(mate + 12 + i)) << (8 * i);
    const uint32_t late = m1 + 0x40000000u; // (BENCH compares by signed difference)
    for (unsigned i = 0; i < 4; ++i)
    {
        m.rig.poke_physical(mate + 8 + i, static_cast<uint8_t>(late >> (8 * i)));  // m0
        m.rig.poke_physical(mate + 12 + i, static_cast<uint8_t>(late >> (8 * i))); // m1
    }
    REQUIRE(m.until(PROMPT, RUN_MS));
    std::printf("%s\n", m.out.c_str());
    const size_t two = m.out.find("\r\n2 cores: two copies at once\r\n");
    REQUIRE(two != std::string::npos);
    const std::string one = m.out.substr(0, two), t = m.out.substr(two);
    CHECK(scored(one, "int"));
    std::string r;
    REQUIRE(row(t, "int ", r));
    CHECK(r.find_first_not_of(' ') != std::string::npos && r.substr(r.find_first_not_of(' ')) == "not at once");
    CHECK(t.find("WRONG") == std::string::npos);
    CHECK(!row(t, "BENCH score", r)); // the row isn't in the 2-core total, and it was the only one
    CHECK(t.find("\r\nCopy 1 ran on ") != std::string::npos);
    CHECK(m.out.find("\r\nBENCH: exit code 1\r\n") != std::string::npos);
}

TEST(bench_ooap)
{
    {
        Bench m(true);
        const std::string o = m.run("BENCH -AP");
        CHECK(scored(o, "float (OO-AP)"));
        CHECK(scored(o, "frame (OO-AP)"));
        CHECK(o.find("WRONG") == std::string::npos);
        CHECK(o.find("\r\nfloat, frame    no OO-AP\r\n") == std::string::npos);
    }
    {
        Bench m(false);
        const std::string o = m.run("BENCH -AP");
        CHECK(o.find("\r\nfloat, frame    no OO-AP\r\n") != std::string::npos);
        CHECK(o.find("(OO-AP) ") == std::string::npos);
        CHECK(o.find("WRONG") == std::string::npos);
    }
}

TEST(bench_two_cores)
{
    Bench m(false, KIT_16, true);
    // (B1) The two-core rows are run by a second thread of the one BENCH, never by a second program: looked at in the
    // process table at each step of the run, BENCH's main records (live, not threads) are never more than one, and a
    // live thread record of BENCH's program (PF_THREAD, its PR_ID BENCH's) is seen.
    constexpr unsigned PR_ID = 2, PR_STATE = 3, PR_FLAGS = 5, PR_NAME = 30, PS_FREE = 0, PS_ZOMBIE = 5,
                       PF_THREAD = 0x08, K_PROCS = 64; // kernel.inc's
    unsigned most = 0;
    bool thread = false;
    auto look = [&] {
        unsigned mains = 0, id = 0;
        std::vector<uint32_t> threads;
        for (unsigned i = 1; i <= K_PROCS; ++i)
        {
            const uint32_t r = record(m, i);
            const unsigned st = m.rig.peek_physical(r + PR_STATE);
            if (st == PS_FREE || st == PS_ZOMBIE)
                continue;
            if (m.rig.peek_physical(r + PR_FLAGS) & PF_THREAD)
                threads.push_back(r);
            else if (m.rig.peek_physical(r + PR_NAME) == 'B' && m.rig.peek_physical(r + PR_NAME + 1) == 'E' &&
                     m.rig.peek_physical(r + PR_NAME + 2) == 'N' && m.rig.peek_physical(r + PR_NAME + 3) == 'C' &&
                     m.rig.peek_physical(r + PR_NAME + 4) == 'H') // (its name's first letters, as program()'s)
            {
                ++mains;
                id = m.rig.peek_physical(r + PR_ID);
            }
        }
        for (const uint32_t r : threads)
            if (mains && m.rig.peek_physical(r + PR_ID) == id)
                thread = true;
        if (mains > most)
            most = mains;
    };
    command(m, "BENCH -K=int,str");
    REQUIRE(run_until(m, [&] { look(); return line_and_prompt(m.out, PROMPT); }, RUN_MS));
    const std::string o = m.out;
    std::printf("%s\n", o.c_str());
    std::printf("  BENCH's main records at most %u at once; a thread of BENCH's seen: %s\n", most,
                thread ? "yes" : "no");
    CHECK(most == 1);
    CHECK(thread);
    CHECK(o.find("OO-2, 2 CPUs,") != std::string::npos);
    CHECK(o.find("WRONG") == std::string::npos);
    const size_t two = o.find("\r\n2 cores: two copies at once\r\n");
    REQUIRE(two != std::string::npos);
    const std::string t = o.substr(two);
    for (const char *k : {"int", "str"})
    {
        std::string r;
        unsigned score = 0, whole = 0, part = 0;
        CHECK(row(t, std::string(k) + " ", r) && std::sscanf(r.c_str(), " %u %u.%u", &score, &whole, &part) == 3);
    }
    CHECK(total(t, "BENCH score"));
    // Where each copy's work ran (copy 1 the main thread, copy 2 the second): one on CPU 0, the other on CPU 1.
    CHECK(t.find("\r\nCopy 1 ran on CPU 0, copy 2 on CPU 1\r\n") != std::string::npos ||
          t.find("\r\nCopy 1 ran on CPU 1, copy 2 on CPU 0\r\n") != std::string::npos);
    CHECK(t.find("Both copies ran on") == std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT_15.c_str());
    return oodos_test::run_all();
}
