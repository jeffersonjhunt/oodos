/**
 * @file test_oo2_threads.cpp
 * @brief (OODOS 2.17, oodos issue 264, steps T1 to T3) threads in one program: TH_START, TH_EXIT, TH_JOIN and
 * TH_SELF (group $04's interface 5), the program's end ending every thread, the process calls with threads beside them,
 * a thread's children and the program's state, and a detached thread freed: the oocs wiki's "OODOS threads and OOGS
 * jobs", section 10's tests 2, 5 (its kill and exit cases), 9, 11 and 12; the review of pull request 266's cases
 * (R266-1, R266-2, R266-3, R266-7): a PROC_RUN child kept for its runner, a fault's place with threads, a background
 * worker woken by FG, and TH_JOIN's cases; and step T2's tests 1, 5 (its Break case), 6, 7 and 10: threads on both
 * CPUs, Break, a worker's fault, a worker spinning with interrupts off on CPU 1, and a foreground program's worker;
 * and step T3's tests 3, 4 and 8 and test 5's thread asleep in TH_WAIT: th_lock's count exact and a timed waiter that
 * leaves, TH_WAIT's look under the kernel's lock, and the same answers on one CPU (kit oo2/0.16 with CPU 1 off, and
 * oo2/0.15); and review R274-1's two: how a TH_WAIT ended, and TH_WAKE's count and oldest-first order.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Kit oo2/0.16 with CPU 1 on unless said, booted from progcard.img to COM1's shell, which runs THTEST.816 (progs/thtest.c), a case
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
    const std::string KIT_15 = OODOS_OO2_KIT_15; // (step T3, test 8) revision 5: one CPU
    // kernel.inc's: a record's fields, its states, its flags; the bank 0 pool's pages.
    constexpr unsigned PR_ID = 2, PR_STATE = 3, PR_FLAGS = 5, PR_NAME = 30, PR_WAITQ = 58, PR_CPU = 66, PR_TICKS = 68,
                       PR_TFLAGS = 106, PR_SIZE = 114, K_PROCS = 64, B0_PAGES = 0xF8, T_COM1 = 4;
    constexpr uint8_t PS_RUNNING = 1, PS_LOADING = 2, PS_SLEEP = 4, PS_ZOMBIE = 5, PF_THREAD = 0x08,
                      TF_ENDING = 0x04, WQ_FG = 2, FK_BRK = 0, PF_FG = 0x04,
                      WQ_ADDR = 25; // (step T3) TH_WAIT's tag: WQ_N, WQ_KEYT + K_TERMS - 1
    constexpr unsigned TWH_CHANGED = 1;
    constexpr unsigned E_BADARG = 2, E_NOTFOUND = 4, E_FULL = 5, E_BUSY = 6, E_BREAK = 7;
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI (test_oo2_shell's)

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// Kit oo2/0.16 with CPU 1 on (or `kit`, with CPU 1 as `cpu1` says), booted from progcard.img to COM1's shell's
    /// prompt.
    struct Th : Boot
    {
        explicit Th(const std::string &kit = KIT_16, bool cpu1 = true) : Boot(card_media(PROGCARD), kit, cpu1)
        {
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

        /// (Step T2) The main screen's shell from here (Boot's main_screen and screen_log): lines typed on the USB
        /// keyboard, `out` what the screen is sent, COM1's in `com1`. Break is the USB keyboard's, for the screen's
        /// foreground (k_fgv).
        void to_screen()
        {
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }
        void press_break()
        {
            REQUIRE(rig.usb_key(PAUSE, true));
            rig.usb_key(PAUSE, false);
        }
        /// The main record THTEST's (its name's first letters, not a thread), 0 if none.
        unsigned thtest_id(unsigned skip = 0) const
        {
            for (unsigned i = 2; i <= K_PROCS; ++i)
                if (const uint32_t r = record(*this, i); at8(r + PR_STATE) && !(at8(r + PR_FLAGS) & PF_THREAD) &&
                                                         at8(r + PR_NAME) == 'T' && at8(r + PR_NAME + 1) == 'H' &&
                                                         at8(r + PR_NAME + 2) == 'T' && i != skip)
                    return i;
            return 0;
        }
        /// The thread records of program `id` in state `st` on CPU `cpu`.
        uint32_t thread_on(unsigned id, uint8_t st, unsigned cpu) const
        {
            for (uint32_t r : records_of(id))
                if ((at8(r + PR_FLAGS) & PF_THREAD) && at8(r + PR_STATE) == st && at8(r + PR_CPU) == cpu)
                    return r;
            return 0;
        }

        /// (Step T3) Program `id`'s thread records asleep in TH_WAIT (on WQ_ADDR), at least `n` of them, within the
        /// bound.
        bool asleep_on_addr(unsigned id, unsigned n)
        {
            unsigned got = 0;
            const bool ok = run_until(*this, [&] {
                got = 0;
                for (uint32_t r : records_of(id))
                    got += (at8(r + PR_FLAGS) & PF_THREAD) && at8(r + PR_STATE) == PS_SLEEP &&
                           word(r + PR_WAITQ) == WQ_ADDR;
                return got >= n;
            }, 30000);
            if (!ok)
                std::printf("  %u of program %u's threads asleep in TH_WAIT, not %u\n", got, id, n);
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
void join_case(Th &m)
{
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

TEST(thread_join_gives_its_code_and_frees_it)
{
    Th m;
    join_case(m);
}

// (Step T3) Test 3's case on `m`; with `two`, its four adders must have run on both CPUs (the CPUs' bits 3), so that
// the count is shared across them. (On one CPU there is no placement to need: revision 5 has no NB_CPUID to read.)
void lock_case(Th &m, bool two)
{
    command(m, "THTEST lock");
    const auto a = m.where();
    const unsigned id = m.thtest_id();
    REQUIRE(id != 0);
    const long n = m.number("thtest: lock count ");
    CHECK(n == 8000);
    if (two)
        REQUIRE(has(m.out, "thtest: lock count " + std::to_string(n) + " cpus 3\r\n"));
    // the holder holds it; both plain waiters asleep in TH_WAIT on it before the timed one comes
    m.reach(a, 1);
    REQUIRE(m.asleep_on_addr(id, 2));
    m.release(a, 1);
    REQUIRE(m.until("thtest: lock timed 0\r\n", 30000));
    m.reach(a, 2);
    m.release(a, 2); // (the holder's drop: one wake, for a plain waiter, whose drop wakes the other)
    REQUIRE(m.until("thtest: lock after 3\r\n", 30000));
    REQUIRE(m.until(PROMPT, 30000));
}

// (Step T3) Test 4's case on `m`.
void look_case(Th &m)
{
    command(m, "THTEST look");
    const auto a = m.where();
    m.reach(a, 1); // the worker has read the word and is held before its TH_WAIT
    REQUIRE(m.until("thtest: look wake 0 n 0\r\n", 30000));
    m.release(a, 1);
    REQUIRE(m.until("thtest: look wait 0 how " + std::to_string(TWH_CHANGED) + "\r\n", 30000));
    REQUIRE(m.until(PROMPT, 30000));
}

// Test 3. Four threads each add 1 to a shared 32-bit count 2,000 times under th_lock, by a load, an add and a store,
// on both CPUs: the total is exactly 8,000. Then a holder keeps the lock while two plain waiters sleep on it (asleep
// in TH_WAIT) and a th_timedlock of 1 ms gives up; the holder's drop lets every waiter finish, each taking it once.
// Fails if: a lock isn't atomic across the CPUs (a count lost), a wake is lost and a thread sleeps for ever, or a timed
// waiter clears the waiting bit as it leaves, so the drop wakes nobody (review R274-2: the timed waiter gives up at its
// own deadline, before any drop; that a waiter woken by TH_WAKE tries before it looks at the time is kept by review).
TEST(thread_lock_keeps_a_count_exact)
{
    Th m;
    lock_case(m, true);
}

// Test 4. A worker reads a word, then is held before its TH_WAIT on the value it read; meanwhile the main thread
// changes the word and calls TH_WAKE (no thread asleep: 0 woken). Let go, the worker's TH_WAIT comes back TWH_CHANGED
// at once. Fails if: the kernel trusts the caller's look instead of looking again as it takes the sleep, so the wake
// that came between is lost and the worker sleeps for ever.
TEST(thread_wait_sees_a_change_after_its_own_look)
{
    Th m;
    look_case(m);
}

// (Review R274-1) A TH_WAIT of 1 ms that nobody wakes ends TWH_TIME; a worker's TH_WAIT of 60,000 ms, woken by
// TH_WAKE once it is asleep on WQ_ADDR, ends TWH_WOKEN (1 woken). Fails if: TH_WAIT says the wrong way it ended (a
// deadline as a wake, or a wake as a deadline: the woken bit never set).
TEST(thread_wait_says_how_it_ended)
{
    Th m;
    command(m, "THTEST how");
    const auto a = m.where();
    const unsigned id = m.thtest_id();
    REQUIRE(id != 0);
    REQUIRE(m.until("thtest: how time 0 how 2\r\n", 30000)); // (TWH_TIME)
    m.reach(a, 1);
    REQUIRE(m.asleep_on_addr(id, 1));
    m.release(a, 1);
    REQUIRE(m.until("thtest: how woken 0 n 1 how 0\r\n", 30000)); // (TWH_WOKEN)
    REQUIRE(m.until(PROMPT, 30000));
}

// (Review R274-1) Three workers asleep in TH_WAIT on one word, put to sleep in a known order (each asleep on WQ_ADDR
// before the next starts). A TH_WAKE of 1 wakes the first to sleep alone, and the other two stay asleep; a TH_WAKE of
// all wakes those two, each TWH_WOKEN. Fails if: a count wakes every sleeper, or the newest is woken first (the
// starvation PR_WSEQ's order is there to prevent).
TEST(thread_wake_counts_oldest_first)
{
    Th m;
    command(m, "THTEST order");
    const auto a = m.where();
    const unsigned id = m.thtest_id();
    REQUIRE(id != 0);
    for (unsigned i = 1; i <= 3; ++i)
    {
        m.reach(a, i);
        REQUIRE(m.asleep_on_addr(id, i));
        m.release(a, i);
    }
    REQUIRE(m.until("thtest: order first n 1 woke 1 0 0\r\n", 30000));
    m.reach(a, 4);
    REQUIRE(m.asleep_on_addr(id, 2));
    m.release(a, 4);
    REQUIRE(m.until("thtest: order all n 2 how 0 0 0\r\n", 30000));
    REQUIRE(m.until(PROMPT, 30000));
}

// Test 8. Tests 2, 3 and 4's cases on one CPU: kit oo2/0.16 with CPU 1 off, and revision 5 (kit oo2/0.15). The same
// answers. Fails if: a lock spins on one CPU and hangs (or gives the slice away to no one), or a call needs CPU 1.
TEST(threads_on_one_cpu_give_the_same_answers)
{
    for (const std::string &kit : {KIT_16, KIT_15})
    {
        std::printf("  kit %s, one CPU\n", kit.c_str());
        Th m(kit, false);
        join_case(m);
        lock_case(m, false);
        look_case(m);
    }
}

// Test 5. A program with four workers (one spinning in its own code, one asleep in TH_JOIN of the spinner, (step T3)
// one asleep in TH_WAIT, one writing with CON_OUT) is ended by its parent's PROC_KILL, then by OS_EXIT
// from a worker, then (step T2) by Break, the main screen's foreground given it by its parent (PROC_FG). Each time
// every record of it is free, bank 0's pool and the page allocator are back to their counts before it ran, its
// parent's PROC_WAIT gets one end (the kill's or Break's, or the worker's exit code), and the shell answers. Fails if: memory is freed under a running thread (R263-1), a thread
// is left running, or a worker's OS_EXIT ends only the worker.
TEST(the_end_of_a_program_ends_every_thread_then_frees)
{
    Th m;
    for (const std::string how : {"kill", "exit", "break"})
    {
        std::printf("  ended by %s\n", how == "kill" ? "PROC_KILL" : how == "exit" ? "a worker's OS_EXIT" : "Break");
        if (how == "break")
            m.to_screen(); // (Break is the main screen's USB keyboard's)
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
        REQUIRE(m.asleep_on_addr(static_cast<unsigned>(child), 1)); // ((step T3) the end lands on a TH_WAIT too)
        const auto recs = m.records_of(static_cast<unsigned>(child));
        CHECK(recs.size() == 5);
        for (uint32_t r : recs)
            std::printf("    record %06X: state %u, CPU %u%s\n", r, m.at8(r + PR_STATE), m.at8(r + PR_CPU),
                        m.at8(r + PR_FLAGS) & PF_THREAD ? ", a thread" : "");
        m.reach(p, 1);
        if (how == "exit")
            m.release(v, 1);
        if (how == "break")
        {
            // (Step T2) Break for the screen's foreground: the program, its leader (k_fgv holds only main records).
            REQUIRE(m.word(m.label("k_fgv")) == (record(m, static_cast<unsigned>(child)) & 0xFFFF));
            m.press_break();
            REQUIRE(m.state_is(static_cast<unsigned>(child), PS_ZOMBIE));
        }
        m.release(p, 1);
        const std::string ends = "thtest: parent wait " + std::to_string(child) + " code " +
                                 (how != "exit" ? std::to_string(E_BREAK) + " how 1" : std::string("42 how 0"));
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
// thread on CPU 1; and (a)'s main record is still asleep in its end's wait after the writes. (b) is the one case
// that ends the program with no thread left (PR_NTHR 0), so th_lend doesn't run (review R270-1); test 6 is the
// case with a real second program's fault, and th_lend's wait.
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

// Test 1 (step T2). A worker and the main thread each write their NB_CPUID into a shared byte, then spin on plain reads
// until the other has written: CPUs 0 and 1 both appear. Fails if: a thread is never placed on CPU 1 (the two would
// name one CPU: the second only runs once the first's slice ends), or a thread doesn't share the program's memory
// (each would spin for ever on its own copy).
TEST(threads_run_on_both_cpus)
{
    Th m;
    const std::string o = m.com1("THTEST cpus");
    const bool one = o.find("thtest: cpus main 0 worker 1\r\n") != std::string::npos;
    const bool other = o.find("thtest: cpus main 1 worker 0\r\n") != std::string::npos;
    if (!one && !other)
        std::printf("  no line naming both CPUs in:\n%s\n", o.c_str());
    CHECK((one || other));
}

// Test 6 (step T2). A detached worker on CPU 1 runs a BRK while another worker spins on CPU 0 with interrupts off, so
// the program's end, which its main thread runs (woken from TH_JOIN by the fault's mark), waits for it (th_lend);
// meanwhile another program, held asleep until then, faults too, on CPU 1. Both are the kernel's (their launcher
// ended), so the kernel says each end. The first is said once, with its thread's number and the worker's BRK's own
// address, though the other's fault changed the globals between and the worker's record was collected before the line;
// its other worker is ended with it, and every record of it freed. The second's line names its own BRK's address.
// Fails if: a fault ends only the thread, ends the wrong program, stops the machine, or reports another program's
// fault place (RT-12). It requires the places it means: the faulting worker on CPU 1, the held one on CPU 0 (a hold
// only there: on CPU 1 c1_watch resets it), and the first's end asleep in its wait while the second faults.
// (Beside fault_place_with_threads, whose cases poke the globals, (b) with no th_lend: here a real second fault and
// the kernel's line, with th_lend's wait.)
TEST(a_fault_in_a_thread_ends_its_program)
{
    Th m;
    command(m, "THTEST tfl");
    const auto a = m.where("THA");
    const auto r = m.where("THR", "armed");
    const auto b = m.where("THD");
    const uint32_t abrk = m.where("THB", "brk").at("brk"), bbrk = m.where("THE", "brk").at("brk");
    REQUIRE(m.until(PROMPT));
    long aid = 0, bid = 0;
    const size_t tl = m.out.find("thtest: tfl a ");
    REQUIRE(tl != std::string::npos);
    REQUIRE(std::sscanf(m.out.c_str() + tl, "thtest: tfl a %ld b %ld", &aid, &bid) == 2);
    REQUIRE(aid > 1);
    REQUIRE(bid > 1);
    const uint32_t lead = record(m, static_cast<unsigned>(aid));
    m.reach(a, 1);
    m.reach(b, 1);
    m.release(a, 1);
    REQUIRE(run_until(m, [&] { return m.word(r.at("held")) == 1 && m.word(r.at("armed")) == 1; }, 30000));
    // The places it means: the held worker on CPU 0 with interrupts off, the one to fault on CPU 1.
    const uint32_t held = m.thread_on(static_cast<unsigned>(aid), PS_RUNNING, 0);
    const uint32_t armed = m.thread_on(static_cast<unsigned>(aid), PS_RUNNING, 1);
    REQUIRE(held != 0);
    REQUIRE(armed != 0);
    const unsigned worker = (armed - record(m, 1)) / PR_SIZE + 1; // (a thread's ID: its record's place)
    m.release(a, 2); // (the worker's BRK)
    REQUIRE(run_until(m, [&] {
        return (m.at8(lead + PR_TFLAGS) & TF_ENDING) && m.at8(lead + PR_STATE) == PS_SLEEP;
    }, 30000));
    m.release(b, 1); // (the other program's BRK, on CPU 1)
    REQUIRE(run_until(m, [&] { return m.records_of(static_cast<unsigned>(bid)).empty(); }, 30000));
    // (the first's end still waiting. Its line, and the other's, are said on COM1 once CPU 0 takes interrupts again:
    // COM1's sending is CPU 0's)
    REQUIRE(((m.at8(lead + PR_TFLAGS) & TF_ENDING) && m.at8(lead + PR_STATE) == PS_SLEEP));
    m.release(a, 3);
    char place[16];
    std::snprintf(place, sizeof place, "%02X:%04X", static_cast<unsigned>(abrk >> 16),
                  static_cast<unsigned>(abrk & 0xFFFF));
    const std::string line = "OODOS: program " + std::to_string(aid) + " (thread " + std::to_string(worker) +
                             ") ended by BRK at " + place;
    REQUIRE(m.until(line, 30000));
    std::snprintf(place, sizeof place, "%02X:%04X", static_cast<unsigned>(bbrk >> 16),
                  static_cast<unsigned>(bbrk & 0xFFFF));
    CHECK(has(m.out, "OODOS: program " + std::to_string(bid) + " ended by BRK at " + place));
    REQUIRE(run_until(m, [&] { return m.records_of(static_cast<unsigned>(aid)).empty(); }, 30000));
    const std::string said = "OODOS: program " + std::to_string(aid) + " ";
    size_t n = 0;
    for (size_t at = m.out.find(said); at != std::string::npos; at = m.out.find(said, at + 1))
        ++n;
    CHECK(n == 1);
    CHECK(m.out.find("thtest: tfa not ended") == std::string::npos);
    CHECK(has(m.com1("STATUS"), "running"));
}

// Test 7 (step T2). A worker spins on CPU 1 with interrupts off, and its program is killed (KILL, from COM1's shell):
// CPU 1 is reset and started again (smp.s's c1_watch), the program ends and every record of it is freed, and CPU 1
// runs a program's thread afterwards (test 1's case). Fails if: a thread spinning with interrupts off on CPU 1 keeps
// its program from ending, or CPU 1 doesn't run threads afterwards. (Review R270-3: T1 passes it too, its k_mark of
// the thread naming it to c1_watch; it guards the end and the reset working together, not T2's change to c1_watch.)
TEST(a_thread_spinning_with_interrupts_off_on_cpu1_is_ended)
{
    Th m;
    command(m, "THTEST c1spin &");
    const auto a = m.where();
    REQUIRE(m.until(PROMPT));
    m.reach(a, 1); // (the worker's: on CPU 1, interrupts off)
    const unsigned id = m.thtest_id();
    REQUIRE(id != 0);
    REQUIRE(m.thread_on(id, PS_RUNNING, 1) != 0);
    m.com1("KILL " + std::to_string(id));
    REQUIRE(run_until(m, [&] { return m.records_of(id).empty(); }, 30000));
    CHECK(m.out.find("thtest: c1spin joined") == std::string::npos);
    const std::string o = m.com1("THTEST cpus");
    CHECK((o.find("thtest: cpus main 0 worker 1\r\n") != std::string::npos ||
           o.find("thtest: cpus main 1 worker 0\r\n") != std::string::npos));
}

// Test 10 (step T2). A program started in the background, its worker started then, is brought to the main screen's
// foreground (FG); the worker, let go, writes with CON_OUT (it doesn't park), and as the foreground's: PROC_HOLD
// granted, PROC_FG of 1 E_BADARG (not E_BUSY), its PROC_RUN child given the console (the child's PROC_LIST entry has
// PLF_FG), and VID_OPEN; it is joined. Then the screen's foreground (k_fg's and k_fgv) is the program's main record,
// PROC_LIST's foreground flag is on the program's ID, and Break ends the program. Fails if: a worker is made the
// foreground and then collected, leaving k_fg naming a free record (RT-4: VID_OPEN's k_setfg of K_CUR), or a thread's
// PF_FG is a stale copy of its program's (review R266-6: PROC_FG, PROC_HOLD and k_runwait read the running record's).
TEST(a_foreground_programs_thread_is_the_program)
{
    Th m;
    m.to_screen();
    command(m, "THTEST fgw &");
    const auto a = m.where();
    REQUIRE(m.until(PROMPT));
    m.reach(a, 1); // (the worker's, started in the background)
    const unsigned id = m.thtest_id();
    REQUIRE(id != 0);
    const uint32_t lead = record(m, id);
    REQUIRE(!(m.at8(lead + PR_FLAGS) & PF_FG)); // (not yet the foreground)
    command(m, "FG");
    REQUIRE(run_until(m, [&] { return m.word(m.label("k_fgv")) == (lead & 0xFFFF); }, 30000));
    m.release(a, 1);
    m.reach(a, 2);
    REQUIRE(m.until("thtest: fgw listfg ", 30000));
    CHECK(m.word(m.label("k_fg")) == (lead & 0xFFFF)); // (terminal 0's)
    CHECK(m.word(m.label("k_fgv")) == (lead & 0xFFFF));
    for (uint32_t r : m.records_of(id))
        CHECK(!(m.at8(r + PR_FLAGS) & PF_THREAD)); // (the worker collected)
    const std::string &o = m.out;
    CHECK(has(o, "thtest: fgw worker out\r\n"));
    CHECK(has(o, "thtest: fgw hold 0 fg " + std::to_string(E_BADARG) + "\r\n"));
    CHECK(has(o, "thtest: fgw run 0 code 1\r\n"));
    CHECK(has(o, "thtest: fgw open 0 joined 5\r\n"));
    CHECK(has(o, "thtest: fgw listfg 1\r\n"));
    m.press_break();
    REQUIRE(m.until("ended by Break", 30000));
    REQUIRE(run_until(m, [&] { return m.records_of(id).empty(); }, 30000));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT_16.c_str());
    return oodos_test::run_all();
}
