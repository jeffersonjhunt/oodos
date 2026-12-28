/**
 * @file test_oo2_threads.cpp
 * @brief (OODOS 2.17, oodos issue 264, step T1) threads in one program: TH_START, TH_EXIT, TH_JOIN and TH_SELF (group
 * $04's interface 5), the program's end ending every thread, the process calls with threads beside them, a thread's
 * children and the program's state, and a detached thread freed: the oocs wiki's "OODOS threads and OOGS jobs",
 * section 10's tests 2, 5 (its kill and exit cases), 9, 11 and 12; and the review of pull request 266's cases (R266-1,
 * R266-2, R266-3, R266-7): a PROC_RUN child kept for its runner, a fault's place with threads, a background worker
 * woken by FG, and TH_JOIN's cases.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Kit oo2/0.16 with CPU 1 on, booted from progcard.img to COM1's shell, which runs THTEST.816 (progs/thtest.c), a case
 * a line. No case uses time: where the test must hold the program, the program's main thread spins on its go word
 * (a hold) until the test writes it, and the test waits on what the program says or on its stage word, both read
 * through the emulator's memory interface, with a bound only so that a fault ends it.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string KIT_16 = OODOS_OO2_KIT_16;
    // kernel.inc's: a record's fields, its states, its flags; the bank 0 pool's pages.
    constexpr unsigned PR_ID = 2, PR_STATE = 3, PR_FLAGS = 5, PR_NAME = 30, PR_WAITQ = 58, PR_CPU = 66, PR_TICKS = 68,
                       PR_TFLAGS = 106, K_PROCS = 64, B0_PAGES = 0xF8, T_COM1 = 4;
    constexpr uint8_t PS_RUNNING = 1, PS_LOADING = 2, PS_SLEEP = 4, PS_ZOMBIE = 5, PF_THREAD = 0x08,
                      TF_ENDING = 0x04, WQ_FG = 2, FK_BRK = 0;
    constexpr unsigned E_BADARG = 2, E_NOTFOUND = 4, E_FULL = 5, E_BUSY = 6, E_BREAK = 7;

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// Kit oo2/0.16 with CPU 1 on, booted from progcard.img to COM1's shell's prompt.
    struct Th : Boot
    {
        Th() : Boot(card_media(PROGCARD), KIT_16, true) { REQUIRE(prompt(*this)); }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        uint8_t at8(uint32_t a) const { return rig.peek_physical(a); }

        /// `line` typed on COM1 at the prompt, then what its shell said until the prompt came again.
        std::string com1(const std::string &line, unsigned limit_ms = 60000)
        {
            command(*this, line);
            REQUIRE(until(PROMPT, limit_ms));
            return out;
        }
        /// The program's stage and go words (its "NAME: at stage=... go=..." line), once it has said them.
        std::map<std::string, uint32_t> where(const std::string &name = "THTEST", const std::string &key = "go")
        {
            const bool got = run_until(*this, [&] { return addresses(out, name).count(key) != 0; }, 30000);
            if (!got)
                std::printf("  no \"%s: at\" line in:\n%s\n", name.c_str(), out.c_str());
            REQUIRE(got);
            return addresses(out, name);
        }
        /// The number on the line `tag` begins, once the whole line has come (COM1's output lags the program).
        long number(const std::string &tag)
        {
            long n = -1;
            const bool got = run_until(*this, [&] {
                const size_t at = out.rfind(tag);
                if (at == std::string::npos || out.find("\r\n", at) == std::string::npos)
                    return false;
                n = std::strtol(out.c_str() + at + tag.size(), nullptr, 10);
                return true;
            }, 30000);
            if (!got)
                std::printf("  no line \"%s...\" in:\n%s\n", tag.c_str(), out.c_str());
            REQUIRE(got);
            return n;
        }
        /// Hold `n`: the program's main thread at its stage n (spinning, or asleep between looks, on its go word).
        void reach(const std::map<std::string, uint32_t> &a, unsigned n)
        {
            const bool got = run_until(*this, [&] { return word(a.at("stage")) == n; }, 60000);
            if (!got)
                std::printf("  never at stage %u; it said:\n%s\n", n, out.c_str());
            REQUIRE(got);
        }
        /// Hold `n` let go.
        void release(const std::map<std::string, uint32_t> &a, unsigned n) { rig.poke_physical(a.at("go"), n); }

        /// Bank 0's pool's pages free (b0_own 0), kernel stacks among those taken.
        unsigned pool_free() const
        {
            unsigned n = 0;
            const uint32_t own = label("b0_own");
            for (unsigned p = 0; p < B0_PAGES; ++p)
                n += at8(own + p) == 0;
            return n;
        }
        /// The records taken whose PR_ID is `id`: a program's main record and its threads'.
        std::vector<uint32_t> records_of(unsigned id) const
        {
            std::vector<uint32_t> v;
            for (unsigned i = 1; i <= K_PROCS; ++i)
            {
                const uint32_t r = record(*this, i);
                if (at8(r + PR_STATE) != 0 && at8(r + PR_ID) == id)
                    v.push_back(r);
            }
            return v;
        }

        /// The first record taken that `pick` takes, 0 if none (within `limit_ms`).
        template <typename F> uint32_t find_record(F pick, unsigned limit_ms = 30000)
        {
            uint32_t got = 0;
            run_until(*this, [&] {
                for (unsigned i = 2; i <= K_PROCS && !got; ++i)
                    if (const uint32_t r = record(*this, i); at8(r + PR_STATE) && pick(r))
                        got = r;
                return got != 0;
            }, limit_ms);
            return got;
        }
        /// Record `id` in state `st` within `limit_ms`.
        bool state_is(unsigned id, uint8_t st, unsigned limit_ms = 30000)
        {
            const bool ok = run_until(*this, [&] { return at8(record(*this, id) + PR_STATE) == st; }, limit_ms);
            if (!ok)
                std::printf("  record %u never in state %u (it is %u)\n", id, st, at8(record(*this, id) + PR_STATE));
            return ok;
        }

        /// ^T's memory line (the line alone).
        std::string memory_line()
        {
            take();
            rig.take_output();
            rig.type("\x14");
            if (!rig.wait_for(" bytes free\r\n", ms(2000)))
                return "";
            const std::string o = rig.take_output();
            const size_t at = o.find("Memory: ");
            return at == std::string::npos ? "" : o.substr(at, o.find("\r\n", at) - at);
        }
    };

} // namespace

// Test 2. A worker sums 1-100 into a C global and returns 7: th_join gives 7, the global holds 5050, and bank 0's
// pool (its stack, direct page and kernel stack) is back to its count before the start, as the program's OS_STATUS
// and the pool's pages both say. Fails if: a thread is entered with the wrong D, S or data bank (the sum lands
// elsewhere or the RTL goes astray), the join returns before the end, or the stacks are never given back.
TEST(thread_join_gives_its_code_and_frees_it)
{
    Th m;
    command(m, "THTEST join");
    const auto a = m.where();
    m.reach(a, 1);
    const unsigned before = m.pool_free();
    m.release(a, 1);
    m.reach(a, 2);
    CHECK(m.pool_free() == before);
    m.release(a, 2);
    REQUIRE(m.until(PROMPT, 30000));
    CHECK(has(m.out, "thtest: join code 7 sum 5050 pool same\r\n"));
}

// Test 5 (its kill and exit cases; Break's is step T2's). A program with three workers (one spinning in its own code,
// one asleep in TH_JOIN of the spinner (TH_WAIT, which the design names, is step T3's), one writing with CON_OUT) is
// ended by its parent's PROC_KILL, then by OS_EXIT from a worker. Each time every record of it is free, bank 0's pool
// and the page allocator are back to their counts before it ran, its parent's PROC_WAIT gets one end (the kill's, or
// the worker's exit code), and the shell answers. Fails if: memory is freed under a running thread (R263-1), a thread
// is left running, or a worker's OS_EXIT ends only the worker.
TEST(the_end_of_a_program_ends_every_thread_then_frees)
{
    Th m;
    for (const std::string how : {"kill", "exit"})
    {
        std::printf("  ended by %s\n", how == "kill" ? "PROC_KILL" : "a worker's OS_EXIT");
        const std::string before = m.memory_line();
        REQUIRE(!before.empty());
        command(m, "THTEST parent " + how);
        const auto p = m.where();
        REQUIRE(m.until("thtest: victim ready\r\n"));
        const auto v = m.where("THV");
        const long child = m.number("thtest: parent child ");
        REQUIRE(child > 0);
        // ((review R266-8) the end lands with one of its threads running on CPU 1: the cross-CPU end exercised)
        REQUIRE(run_until(m, [&] {
            for (uint32_t r : m.records_of(static_cast<unsigned>(child)))
                if ((m.at8(r + PR_FLAGS) & PF_THREAD) && m.at8(r + PR_STATE) == PS_RUNNING && m.at8(r + PR_CPU) == 1)
                    return true;
            return false;
        }, 30000));
        const auto recs = m.records_of(static_cast<unsigned>(child));
        CHECK(recs.size() == 4);
        for (uint32_t r : recs)
            std::printf("    record %06X: state %u, CPU %u%s\n", r, m.at8(r + PR_STATE), m.at8(r + PR_CPU),
                        m.at8(r + PR_FLAGS) & PF_THREAD ? ", a thread" : "");
        m.reach(p, 1);
        if (how == "exit")
            m.release(v, 1);
        m.release(p, 1);
        const std::string ends = "thtest: parent wait " + std::to_string(child) + " code " +
                                 (how == "kill" ? std::to_string(E_BREAK) + " how 1" : std::string("42 how 0"));
        REQUIRE(m.until(ends + "\r\n", 30000));
        CHECK(m.number("thtest: parent again ") != 0); // (no second end to collect)
        m.reach(p, 2);
        CHECK(m.records_of(static_cast<unsigned>(child)).empty());
        m.release(p, 2);
        REQUIRE(m.until(PROMPT, 30000));
        CHECK(m.memory_line() == before);
        const std::string o = m.com1("STATUS");
        CHECK(has(o, "running"));
    }
}

// Test 9. The limits, and the process calls with threads beside them: the ninth TH_START is E_FULL, and with the
// seven workers zombies not yet joined too; TH_JOIN of a non-thread is E_NOTFOUND; TH_EXIT from the main thread is
// E_BADARG; PROC_KILL and PROC_FG of a thread's ID are E_NOTFOUND; PROC_KILL of its own program from a worker is
// E_BADARG; PROC_LIST and OS_STATUS's count don't count threads; PROC_SELF in a worker is the program's; a worker's
// PROC_KILLTREE of 0 ends the program's child, and of the program's parent is E_BADARG; TH_JOIN 0 from a worker is
// E_BADARG; the program's PLE_TICKS includes a worker's and doesn't go down at its join. Then with the table's records
// 2-63 taken, TH_START is E_FULL and COM1's shell (the last record's) still starts. Fails if: threads leak into the
// process calls' frozen meanings (RT-1, RT-11, RT-14, RT-21, RT2-2, RT2-4), a limit isn't kept, or a program's CPU
// count falls when a thread is collected (RT2-9).
TEST(thread_limits_and_the_process_calls)
{
    Th m;
    command(m, "THTEST limits");
    const auto a = m.where();
    m.reach(a, 1);
    // The seven quick workers each a zombie, not yet joined.
    unsigned prog = 0;
    for (unsigned i = 2; i <= K_PROCS && !prog; ++i)
        if (const uint32_t r = record(m, i); m.at8(r + PR_STATE) && (m.at8(r + PR_FLAGS) & PF_THREAD))
            prog = m.at8(r + PR_ID);
    REQUIRE(prog != 0);
    REQUIRE(run_until(m, [&] {
        unsigned z = 0;
        for (uint32_t r : m.records_of(prog))
            z += (m.at8(r + PR_FLAGS) & PF_THREAD) && m.at8(r + PR_STATE) == PS_ZOMBIE;
        return z == 7;
    }, 30000));
    m.release(a, 1);
    m.reach(a, 2);
    const long ticks = m.number("thtest: limits ticks ");
    const uint32_t lead = record(m, prog);
    const uint32_t own = m.word(lead + PR_TICKS) | m.word(lead + PR_TICKS + 2) << 16;
    std::printf("  the program's PLE_TICKS %ld, its main record's own %u\n", ticks, own);
    CHECK(ticks > static_cast<long>(own));
    m.release(a, 2);
    REQUIRE(m.until("thtest: limits done\r\n", 60000));
    REQUIRE(m.until(PROMPT));
    const std::string &o = m.out;
    CHECK(has(o, "thtest: limits ninth " + std::to_string(E_FULL) + "\r\n"));
    CHECK(has(o, "thtest: limits list 1 status 1\r\n"));
    CHECK(has(o, "thtest: limits kill thread " + std::to_string(E_NOTFOUND) + " fg thread " +
                     std::to_string(E_NOTFOUND) + "\r\n"));
    CHECK(has(o, "thtest: limits join not a thread " + std::to_string(E_NOTFOUND) + " exit main " +
                     std::to_string(E_BADARG) + "\r\n"));
    CHECK(has(o, "thtest: limits worker kill program " + std::to_string(E_BADARG) + " worker join 0 " +
                     std::to_string(E_BADARG) + "\r\n"));
    CHECK(has(o, "thtest: limits worker self 1 parent 1\r\n"));
    CHECK(o.find("thtest: limits join error") == std::string::npos);
    CHECK(has(o, "thtest: limits ninth with zombies " + std::to_string(E_FULL) + "\r\n"));
    CHECK(has(o, "thtest: limits killtree 0 ended 1\r\n"));
    CHECK(has(o, "thtest: limits killtree wait 0 how 1\r\n"));
    CHECK(has(o, "thtest: limits killtree parent " + std::to_string(E_BADARG) + "\r\n"));
    CHECK(o.find(" kept 1\r\n") != std::string::npos);

    // (review R266-5) The table full but for COM1's shell's record, that record free at the call (the shell ended,
    // its start held by its terminal marked closed, run.s's tr_cl): TH_START is E_FULL, and the shell starts again in
    // it once let go.
    command(m, "THTEST full &");
    const auto f = m.where();
    REQUIRE(m.until(PROMPT));
    m.reach(f, 1);
    std::vector<uint32_t> faked;
    for (unsigned i = 2; i < K_PROCS; ++i)
        if (const uint32_t r = record(m, i); m.at8(r + PR_STATE) == 0)
        {
            m.rig.poke_physical(r + PR_STATE, PS_LOADING); // (taken, as a record a load is filling: no walk acts on it)
            faked.push_back(r);
        }
    std::printf("  %zu records marked taken\n", faked.size());
    const uint32_t closed = m.label("tr_cl") + T_COM1;
    m.rig.poke_physical(closed, 0x80);
    m.release(f, 1);
    REQUIRE(m.until("thtest: full kill 0\r\n"));
    CHECK(m.number("thtest: full start ") == E_FULL);
    m.reach(f, 2);
    CHECK(m.at8(record(m, K_PROCS) + PR_STATE) == 0); // (COM1's shell's record still free: no thread took it)
    for (uint32_t r : faked)
        m.rig.poke_physical(r + PR_STATE, 0);
    m.rig.poke_physical(closed, 0);
    m.release(f, 2);
    REQUIRE(m.until(PROMPT, 30000)); // (COM1's shell again, in record 64, once the program's end woke the kernel)
    CHECK(m.at8(record(m, K_PROCS) + PR_STATE) != 0);
    CHECK(has(m.com1("STATUS"), "running"));
}

// Test 11. In a program whose output is redirected to a file, a worker's printf reaches the file; its FS_CHDIR is the
// main thread's PROC_CWD, and its PROC_ENVGET sees the program's variables; a worker's PROC_RUN gets its child's exit
// code, and another's PROC_WAIT sees its child's end. Fails if: a worker has state of its own that the program's
// other threads don't share (RT-3), or a child's end wakes only the main thread (RT-2).
TEST(a_threads_children_and_the_programs_state)
{
    Th m;
    REQUIRE(has(m.com1("MOUNT W: WORK.IMG"), "W: mounted"));
    m.com1("SET THV=yes");
    m.com1("THTEST state W:/ > W:/T.TXT", 120000);
    const std::string o = m.com1("TYPE W:/T.TXT");
    CHECK(has(o, "thtest: worker printf\r\n"));
    CHECK(has(o, "thtest: state chdir 0 envget 0\r\n"));
    CHECK(has(o, "thtest: state env yes\r\n"));
    CHECK(has(o, "thtest: state cwd W:/\r\n"));
    CHECK(has(o, "thtest: state run 0 code 9\r\n"));
    CHECK(has(o, "thtest: state start 0 wait 0\r\n"));
    CHECK(has(o, "thtest: state start code 5\r\n"));
}

// Test 12. A detached worker returns; at the program's next TH_SELF (the count 1) its record is free and bank 0's
// pool is back to its count. Fails if: a detached zombie is never collected (RT-5).
TEST(a_detached_thread_is_freed)
{
    Th m;
    command(m, "THTEST detach");
    const auto a = m.where();
    m.reach(a, 1);
    const unsigned before = m.pool_free();
    m.release(a, 1);
    m.reach(a, 2);
    REQUIRE(m.until(" count 1 pool same\r\n", 30000));
    const long id = m.number("thtest: detach id ");
    REQUIRE(id > 1);
    CHECK(m.at8(record(m, static_cast<unsigned>(id)) + PR_STATE) == 0);
    CHECK(m.pool_free() == before);
    m.release(a, 2);
    REQUIRE(m.until(PROMPT));
}

// (Review R266-1) A worker's PROC_RUN child, held running, while another thread of the program waits for any child
// and for it by ID: neither takes it (E_NOTFOUND: it is the runner's alone), and the runner gets its code. Fails if:
// another thread's PROC_WAIT collects the child a k_runwait waits for, leaving the runner asleep for ever.
TEST(proc_run_child_not_taken_by_other_thread)
{
    Th m;
    command(m, "THTEST runwait");
    const auto c = m.where("THC");
    CHECK(m.number("thtest: runwait wait any ") == E_NOTFOUND);
    CHECK(has(m.out, "by id " + std::to_string(E_NOTFOUND) + "\r\n"));
    m.reach(c, 1);
    m.release(c, 1);
    REQUIRE(m.until("thtest: runwait run 0 code 3\r\n", 30000));
    REQUIRE(m.until(PROMPT));
}

// (Review R266-2) A fault's kind and place are the program's own when its end is said, though another program's
// fault (here the test's writes to k_tkind, k_tpc and k_tpbr) changed the globals meanwhile: (a) the main thread's
// BRK while a worker, interrupts off, holds the end in its wait (th_lend); (b) a detached worker's BRK, its record
// swept before the main thread's end (no wait). After each, the globals hold th_brk's address. Fails if: the place is
// read from the globals after a sleep (RT-12 for the main thread), or only from inside th_lend. (Review R266-13) Each
// case requires the places it means: a thread spinning with interrupts off is a hold only on CPU 0 (on CPU 1,
// c1_watch resets it after K_C1WAIT ticks), so (a)'s spinner, and (b)'s main thread, are on CPU 0, and the other
// thread on CPU 1; and (a)'s main record is still asleep in its end's wait after the writes.
TEST(fault_place_with_threads)
{
    for (const std::string c : {"mfault", "wfault"})
    {
        std::printf("  %s\n", c.c_str());
        Th m;
        command(m, "THTEST " + c);
        const auto a = m.where();
        const uint32_t brk = m.where("THB", "brk").at("brk");
        m.reach(a, 1);
        unsigned prog = 0;
        for (unsigned i = 2; i < K_PROCS && !prog; ++i)
            if (const uint32_t r = record(m, i); m.at8(r + PR_STATE) && !(m.at8(r + PR_FLAGS) & PF_THREAD) &&
                                                 m.at8(r + PR_NAME) == 'T' && m.at8(r + PR_NAME + 1) == 'H' &&
                                                 m.at8(r + PR_NAME + 2) == 'T')
                prog = i; // (THTEST's main record)
        REQUIRE(prog != 0);
        const uint32_t lead = record(m, prog);
        auto thread_on = [&](uint8_t st, unsigned cpu) {
            for (uint32_t r : m.records_of(prog))
                if ((m.at8(r + PR_FLAGS) & PF_THREAD) && m.at8(r + PR_STATE) == st && m.at8(r + PR_CPU) == cpu)
                    return r;
            return uint32_t{0};
        };
        m.release(a, 1);
        m.reach(a, 2);
        if (c == "mfault")
        {
            // The spinner on CPU 0, interrupts off; the main thread on CPU 1, in its own code at its hold.
            REQUIRE(thread_on(PS_RUNNING, 0) != 0);
            REQUIRE(m.at8(lead + PR_STATE) == PS_RUNNING);
            REQUIRE(m.at8(lead + PR_CPU) == 1);
            m.release(a, 2); // (the main thread's BRK; its end waits for the spinner)
            REQUIRE(run_until(m, [&] {
                return (m.at8(lead + PR_TFLAGS) & TF_ENDING) && m.at8(lead + PR_STATE) == PS_SLEEP;
            }, 30000));
        }
        else
        {
            // The main thread on CPU 0, interrupts off; the worker on CPU 1, to fault there.
            REQUIRE(m.at8(lead + PR_STATE) == PS_RUNNING);
            REQUIRE(m.at8(lead + PR_CPU) == 0);
            REQUIRE(thread_on(PS_RUNNING, 1) != 0);
            m.release(a, 2); // (the worker's BRK)
            REQUIRE(run_until(m, [&] {
                for (uint32_t r : m.records_of(prog))
                    if ((m.at8(r + PR_FLAGS) & PF_THREAD) && m.at8(r + PR_STATE) == PS_ZOMBIE)
                        return true;
                return false;
            }, 30000));
        }
        const uint32_t kind = m.label("k_tkind"), pc = m.label("k_tpc"), pbr = m.label("k_tpbr");
        m.rig.poke_physical(kind, 1); // (another program's COP at 77:1234)
        m.rig.poke_physical(kind + 1, 0);
        m.rig.poke_physical(pc, 0x34);
        m.rig.poke_physical(pc + 1, 0x12);
        m.rig.poke_physical(pbr, 0x77);
        if (c == "mfault") // (the writes made while the end still waits: its restore comes after them)
            REQUIRE(((m.at8(lead + PR_TFLAGS) & TF_ENDING) && m.at8(lead + PR_STATE) == PS_SLEEP));
        else // (the main thread not yet ended: still on CPU 0 at its stage, its record unswept)
            REQUIRE((m.at8(lead + PR_STATE) == PS_RUNNING && m.at8(lead + PR_CPU) == 0 && !(m.at8(lead + PR_TFLAGS) & TF_ENDING)));
        m.release(a, 3);
        REQUIRE(m.until(PROMPT, 30000));
        CHECK(m.out.find("wfault not ended") == std::string::npos);
        CHECK(m.word(kind) == FK_BRK);
        CHECK(m.word(pc) == (brk & 0xFFFF));
        CHECK(m.at8(pbr) == (brk >> 16));
    }
}

// (Review R266-3) A worker of a background program asleep on WQ_FG, in CON_IN or (parked, PRF_PARK) in VID_OPEN,
// wakes when FG brings its program forward. Fails if: bringing a program forward wakes only its main record.
TEST(background_worker_wakes_on_fg)
{
    Th m;
    for (const std::string c : {"bg", "bg park"})
    {
        std::printf("  %s\n", c.c_str());
        command(m, "THTEST " + c + " &");
        REQUIRE(m.until(PROMPT));
        const uint32_t w = m.find_record([&](uint32_t r) {
            return (m.at8(r + PR_FLAGS) & PF_THREAD) && m.at8(r + PR_STATE) == PS_SLEEP && m.word(r + PR_WAITQ) == WQ_FG;
        });
        REQUIRE(w != 0);
        command(m, "FG");
        if (c == "bg")
        {
            REQUIRE(run_until(m, [&] { return m.word(w + PR_WAITQ) != WQ_FG; }, 30000));
            m.rig.type("x");
            REQUIRE(m.until("thtest: bg key x\r\n", 30000));
        }
        else
            REQUIRE(m.until("thtest: bg park open ", 30000));
        REQUIRE(m.until(PROMPT, 30000));
    }
}

// (Review R266-7) TH_JOIN's cases: TJF_NOHANG's E_BUSY; a join of the main thread's ID, of the caller's own, or with a
// flag not listed, E_BADARG; TJF_DETACH on a running thread (then E_NOTFOUND to a join) and on a zombie (collected at
// once); a second join E_NOTFOUND; a detached zombie collected by TH_START (its place the new thread's) and by
// TH_JOIN. Fails if: a join's flag or ID check is wrong, or a detached zombie stays until the program's end.
TEST(th_join_cases)
{
    Th m;
    command(m, "THTEST joins");
    const auto a = m.where();
    m.reach(a, 1);
    const unsigned q2 = static_cast<unsigned>(m.number("thtest: joins zombie id "));
    REQUIRE(m.state_is(q2, PS_ZOMBIE));
    m.release(a, 1);
    m.reach(a, 2);
    CHECK(m.at8(record(m, q2) + PR_STATE) == 0);
    m.release(a, 2);
    m.reach(a, 3);
    REQUIRE(m.until("thtest: joins detached id "));
    const unsigned d1 = static_cast<unsigned>(m.number("thtest: joins detached id "));
    REQUIRE(m.state_is(d1, PS_ZOMBIE));
    m.release(a, 3);
    m.reach(a, 4);
    REQUIRE(m.until("thtest: joins start took "));
    REQUIRE(m.until("thtest: joins detached id "));
    const unsigned d2 = static_cast<unsigned>(m.number("thtest: joins detached id "));
    REQUIRE(m.state_is(d2, PS_ZOMBIE));
    m.release(a, 4);
    m.reach(a, 5);
    CHECK(m.at8(record(m, d2) + PR_STATE) == 0);
    m.release(a, 5);
    REQUIRE(m.until("thtest: joins last 0 code 3\r\n", 30000));
    REQUIRE(m.until(PROMPT));
    const std::string &o = m.out;
    const std::string bad = std::to_string(E_BADARG), nf = std::to_string(E_NOTFOUND), busy = std::to_string(E_BUSY);
    CHECK(has(o, "thtest: joins nohang " + busy + "\r\n"));
    CHECK(has(o, "thtest: joins main's own " + bad + " bad flag " + bad + "\r\n"));
    CHECK(has(o, "thtest: joins worker itself " + bad + " worker main " + bad + "\r\n"));
    CHECK(has(o, "thtest: joins detach running 0 then join " + nf + "\r\n"));
    CHECK(has(o, "thtest: joins first 0 code 9\r\n"));
    CHECK(has(o, "thtest: joins second " + nf + "\r\n"));
    CHECK(has(o, "thtest: joins detach zombie 0\r\n"));
    CHECK(has(o, "swept's place 1\r\n"));
    CHECK(has(o, "thtest: joins nohang again " + busy + "\r\n"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT_16.c_str());
    return oodos_test::run_all();
}
