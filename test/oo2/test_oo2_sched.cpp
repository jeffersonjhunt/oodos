/**
 * @file test_oo2_sched.cpp
 * @brief OODOS 2.x's P3 on the emulator (hw/future/sched.md): programs beside each other, the tick's preemption, the
 * foreground and Break, the sleeps, the process calls of group $04's interface 2, and the orphans; and
 * (hw/future/p6.md) P6d's PROC_HOLD. (The kernel-lock stress's first form, STRESS.816 and a spinner, is in
 * test_oo2_wait's stress now, beside P6's programs.)
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img, as test_oo2_run's: LAUNCH.816 (progs/launch.c), which the shell runs, runs a script
 * written into its ln_script, with P3's commands (start, wait, kill, killtree, fg, adopt, list, sleep, trun, yield).
 * The programs it starts are in SYSTEM:/System/Commands: SPIN.816 (progs/spin.s: BRA * for ever, no call),
 * and LETTER.816 (progs/letter.c: a letter printed N times, a busy loop between). The
 * shell is ID 2, LAUNCH 3, and what it starts 4 on, the lowest free ID first (question 8 (a)). The seeded cases take a
 * fixed seed; OODOS_SEED picks another.
 *
 * The DS3231 is set before each boot to 2026-12-07 12:00:00 and some milliseconds into that second (OODOS_RTC_MS's
 * if set; else, in a seeded case, the seed's last three digits, and 0 in the rest). Left at the host's time, as the
 * kit starts it, its 1 Hz edges came at different cycles in each run, so a seed didn't repeat a run.
 */

#include "kernel_rig.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string CMD = "/System/Commands/";
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8, K_PROCS = 64;
    // kernel.inc's: the record's fields, its states, the trace ring's entries and why a switch was made.
    constexpr unsigned PR_STATE = 3, PR_STACK = 6, PR_KSTK = 52, PR_LINK = 56, PR_SFLAGS = 64, PR_TICKS = 68,
                       PR_HOLD = 72, PR_HOLDT = 74, K_TRACE_N = 64, K_TRACE_SIZE = 8;
    constexpr uint8_t PS_FREE = 0, PS_RUNNING = 1, PS_READY = 3, PS_SLEEP = 4;
    constexpr uint16_t K_GUARD = 0xA55A;
    constexpr uint8_t TR_WAIT = 1, TR_TICK = 4, TR_YIELD = 5, SF_HOLD = 0x20;
    // os.inc's.
    constexpr unsigned E_BADARG = 2, E_NOTFOUND = 4, E_BUSY = 6, E_BREAK = 7, PW_BREAK = 1;
    const std::string DONE = "launch: done\r\n";

    const RtcTime CLOCK{2026, 12, 7, 12, 0, 0, 2}; // (a Monday)

    /// The milliseconds into CLOCK's second that the DS3231 starts at: OODOS_RTC_MS's, or `ms`.
    unsigned rtc_ms_of(unsigned ms)
    {
        if (const char *s = std::getenv("OODOS_RTC_MS"))
            ms = static_cast<unsigned>(std::strtoul(s, nullptr, 0));
        return ms % 1000;
    }

    /// A seeded case's seed, and the clock's milliseconds that go with it.
    struct Seed
    {
        unsigned seed, rtc_ms;
    };
    Seed seed_of()
    {
        const unsigned seed = oodos_test::seed(20261218u);
        const unsigned rtc_ms = rtc_ms_of(seed);
        std::printf("  clock %u ms (OODOS_RTC_MS picks another)\n", rtc_ms);
        return {seed, rtc_ms};
    }

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The lines in order, each after the one before.
    bool in_order(const std::string &o, const std::vector<std::string> &lines)
    {
        size_t at = 0;
        for (const std::string &l : lines)
        {
            const size_t f = o.find(l + "\r\n", at);
            if (f == std::string::npos)
            {
                std::printf("  no line \"%s\" (in order) in:\n%s\n", l.c_str(), o.c_str());
                return false;
            }
            at = f + l.size();
        }
        return true;
    }

    /// The number after `key` in its line ("trun: took 123"), or -1.
    long number_after(const std::string &o, const std::string &key, size_t from = 0)
    {
        const size_t at = o.find(key, from);
        if (at == std::string::npos)
            return -1;
        return std::strtol(o.c_str() + at + key.size(), nullptr, 10);
    }

    /// The kit booted from progcard.img to the shell's prompt.
    struct Sched : Boot
    {
        /// The clock set to CLOCK, `rtc_ms` into its second, before the boot.
        /// (2.13, oodos#95) The launchers run on the main screen's terminal, typed on the USB keyboard, what they say
        /// read from the screen: Break and the display are the main screen's.
        explicit Sched(unsigned rtc_ms = rtc_ms_of(0)) : Boot(card_media(PROGCARD))
        {
            set_clock(rig, CLOCK, rtc_ms);
            REQUIRE(prompt(*this));
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }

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
        /// Every ID but the kernel's and the shells' holds nothing, and its record is free ((2.13, oodos#95) the
        /// shells' 2, the main screen's, and K_PROCS, COM1's).
        bool none_held() const
        {
            bool ok = true;
            for (uint8_t id = 3; id < K_PROCS; ++id)
            {
                if (const unsigned n = held(id))
                {
                    std::printf("  ID %u still holds %u pages\n", id, n);
                    ok = false;
                }
                if (state(id) != PS_FREE)
                {
                    std::printf("  ID %u's record is in state %u\n", id, state(id));
                    ok = false;
                }
            }
            return ok;
        }
        /// Every record taken has both its guards whole.
        bool guards_intact() const
        {
            bool ok = true;
            for (unsigned id = 1; id <= K_PROCS; ++id)
            {
                const uint32_t r = record(*this, id);
                if (rig.peek_physical(r + PR_STATE) == PS_FREE)
                    continue;
                for (unsigned f : {PR_STACK, PR_KSTK})
                    if (const uint16_t g = word(word(r + f)); g != K_GUARD)
                    {
                        std::printf("  ID %u's guard at %04X is %04X\n", id, word(r + f), g);
                        ok = false;
                    }
            }
            return ok;
        }
        /// The kernel lock free, and every record on the run queue ready.
        bool lock_and_queue_sound() const
        {
            bool ok = word(label("k_lock")) == 0;
            if (!ok)
                std::printf("  k_lock is %04X\n", word(label("k_lock")));
            const uint32_t base = label("k_procs") & 0xFF0000;
            unsigned n = 0;
            for (uint16_t r = word(label("k_rqh")); r != 0; r = word((base | r) + PR_LINK))
            {
                const uint8_t s = rig.peek_physical((base | r) + PR_STATE);
                if (s != PS_READY || ++n > K_PROCS)
                {
                    std::printf("  a record on the run queue in state %u\n", s);
                    ok = false;
                    break;
                }
            }
            for (unsigned id = 1; id <= K_PROCS; ++id)
            {
                const uint8_t s = state(id);
                if (s != PS_FREE && s != PS_RUNNING && s != PS_READY && s != PS_SLEEP)
                {
                    std::printf("  ID %u in state %u\n", id, s);
                    ok = false;
                }
            }
            return ok;
        }

        /// The trace ring's (from, to, why) entries, oldest first.
        struct Switch
        {
            uint8_t from, to, why;
        };
        std::vector<Switch> trace() const
        {
            std::vector<Switch> v;
            const uint32_t t = label("k_trace");
            const unsigned next = word(label("k_tri"));
            for (unsigned i = 0; i < K_TRACE_N; ++i)
            {
                const uint32_t e = t + ((next + i) % K_TRACE_N) * K_TRACE_SIZE;
                if (rig.peek_physical(e + 2) == 0)
                    continue;
                v.push_back({rig.peek_physical(e), rig.peek_physical(e + 1), rig.peek_physical(e + 2)});
            }
            return v;
        }

        // ---- (P6d) holds ----
        uint32_t dword(uint32_t at) const { return word(at) | static_cast<uint32_t>(word(at + 2)) << 16; }
        bool holding(unsigned id) const { return (rig.peek_physical(record(*this, id) + PR_SFLAGS) & SF_HOLD) != 0; }
        /// The hold's time up, in the mirror's milliseconds (from its beginning's low word and what was granted).
        uint32_t hold_end(unsigned id) const
        {
            const uint32_t now = now_ms(), r = record(*this, id);
            return now - static_cast<uint16_t>(now - word(r + PR_HOLDT)) + word(r + PR_HOLD);
        }
        uint32_t ticks(unsigned id) const { return dword(record(*this, id) + PR_TICKS); }
        uint32_t now_ms() const { return dword(label("k_ms")); }
        uint32_t switches() const { return dword(label("k_nsw")); }
        /// Run in steps of 100 us until `cond` holds (`limit_ms` at most).
        template <typename F> bool step_until(F cond, unsigned limit_ms)
        {
            for (unsigned t = 0; t < limit_ms * 10; ++t)
            {
                if (cond())
                    return true;
                rig.run_for(us(100));
                take();
            }
            return cond();
        }
        /// The switches made since k_nsw was `n` (64 at most), oldest first.
        std::vector<Switch> since(uint32_t n) const
        {
            const std::vector<Switch> t = trace();
            const size_t k = std::min<size_t>(switches() - n, t.size());
            return {t.end() - static_cast<std::ptrdiff_t>(k), t.end()};
        }

        /// ^T's memory line.
        std::string memory_line()
        {
            rig.take_output();
            rig.type("\x14");
            if (!rig.wait_for(" bytes free\r\n", ms(2000)))
                return "";
            const std::string o = rig.take_output();
            const size_t at = o.find("Memory: ");
            return at == std::string::npos ? "" : o.substr(at, o.find("\r\n", at) - at);
        }

        /// LAUNCH run by the shell, `script` written where it says, a key to go on.
        void begin(const std::string &script)
        {
            const auto at = start_at(*this, "LAUNCH", "launch");
            REQUIRE(at.count("script"));
            std::vector<uint8_t> s(script.begin(), script.end());
            s.push_back(0);
            REQUIRE(s.size() <= 2048);
            rig.write_physical(at.at("script"), s);
            REQUIRE(rig.type_usb("G"));
            REQUIRE(until("launch: running\r\n"));
        }
        /// LAUNCH run with `script` to its end and the shell's prompt: what was said.
        std::string launch(const std::string &script, unsigned limit_ms = 120000)
        {
            begin(script);
            return finish(limit_ms);
        }
        std::string finish(unsigned limit_ms = 120000)
        {
            const bool ended = until(DONE, limit_ms);
            if (!ended)
                std::printf("  the launcher didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            REQUIRE(prompt(*this));
            return out;
        }
        /// (oodos#222) Where the last launcher to say "launch: at go=" (its sync) has its go byte, once that line has
        /// come whole; 0 until then.
        uint32_t go() const
        {
            const auto a = addresses(out, "launch");
            return a.count("go") ? a.at("go") : 0;
        }
        /// A launcher that says only a line, and ^T's memory line then: what each later run must leave.
        std::string settled()
        {
            launch("say settled\n");
            const std::string m = memory_line();
            REQUIRE(!m.empty());
            return m;
        }
        /// Run in steps of 1 ms until `cond` holds (`limit_ms` at most).
        template <typename F> bool run_until(F cond, unsigned limit_ms = 5000)
        {
            for (unsigned t = 0; t < limit_ms; ++t)
            {
                if (cond())
                    return true;
                rig.run_for(ms(1));
                take();
            }
            return cond();
        }
        /// At the shell's prompt, once the shell is asleep in CON_IN: until then its call around the prompt (the
        /// console's write, or CON_IN before k_sleep) holds the lock, as it should, and until() returns at the end of
        /// the 16 ms step that saw the prompt, which may be inside that call. Asleep, the shell has passed k_sleep's
        /// KUNLOCK, so a lock still held is a leak.
        bool sound()
        {
            // The shell asleep in CON_IN: its call's lock dropped (k_sleep). ((2.13, oodos#95) on its key queue, not
            // in a short sleep of its own: at a prompt it asks the terminal where its cursor is, and waits for the
            // answer among the keys.)
            constexpr unsigned PR_WAITQ = 58;
            constexpr uint8_t WQ_KEY = 1;
            for (unsigned i = 0; i < 2000 && !(state(2) == PS_SLEEP && word(record(*this, 2) + PR_WAITQ) == WQ_KEY); ++i)
                rig.run_for(us(50));
            const bool a = none_held(), b = guards_intact(), c = lock_and_queue_sound();
            return a && b && c;
        }
    };
} // namespace

// ---- preemption ------------------------------------------------------------------------------------------------

TEST(two_programs_started_beside_each_other_print_interleaved)
{
    const Seed s = seed_of();
    std::mt19937 g(s.seed);
    const unsigned d = 150 + g() % 450, pause = g() % 15;
    std::printf("  busy loop %u, %u ms between the starts\n", d, pause);
    Sched m(s.rtc_ms);
    const std::string before = m.settled();
    const std::string o = m.launch("start " + CMD + "LETTER.816 A 200 d " + std::to_string(d) + "\n" +
                                   "sleep " + std::to_string(pause) + "\n" + //
                                   "start " + CMD + "LETTER.816 B 200 d " + std::to_string(d) + "\n" +
                                   "wait 0\nwait 0\n");
    CHECK(in_order(o, {"start: id 4", "start: id 5"}));
    CHECK(has(o, "letter A: done"));
    CHECK(has(o, "letter B: done"));
    CHECK(has(o, "wait: id 4 code 0"));
    CHECK(has(o, "wait: id 5 code 0"));
    // The letters, in the order they came: each 200 times, and the CPU taken from one to give to the other.
    const size_t from = o.find("launch: running");
    unsigned a = 0, b = 0, changes = 0;
    char last = 0;
    for (size_t i = from; i < o.size(); ++i)
    {
        const char c = o[i];
        if (c != 'A' && c != 'B')
            continue;
        (c == 'A' ? a : b)++;
        if (last && c != last)
            ++changes;
        last = c;
    }
    std::printf("  A %u, B %u, %u changes of letter\n", a, b, changes);
    CHECK(a == 200 + 1 && b == 200 + 1); // (and each "letter X: done" line's)
    CHECK(changes >= 10);
    bool tick = false;
    for (const auto &e : m.trace())
        tick = tick || e.why == TR_TICK;
    CHECK(tick);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(a_hung_program_doesnt_stop_the_foreground_and_proc_kill_ends_it)
{
    Sched m;
    const std::string before = m.settled();
    const std::string letter = "trun " + CMD + "LETTER.816 C 200\n";
    const std::string o = m.launch(letter + "start " + CMD + "SPIN.816\n" + letter + "list\nkill 4\nwait 4\nwait 4\n");
    const size_t second = o.find("start: id 4");
    REQUIRE(second != std::string::npos);
    const long alone = number_after(o, "trun: took "), beside = number_after(o, "trun: took ", second);
    std::printf("  LETTER C: %ld ms alone, %ld ms beside SPIN\n", alone, beside);
    CHECK(alone > 0);
    CHECK(beside > 0 && beside < 2 * alone);
    CHECK(has(o, "spin: going"));
    CHECK(in_order(o, {"trun: code 0 how 0", "start: id 4", "trun: code 0 how 0",
                       // SPIN listed as living, its parent LAUNCH; then ended as Break would end it, and collected.
                       "list: id 4 parent 3", "kill: error 0", "wait: id 4 code " + std::to_string(E_BREAK),
                       "wait: how " + std::to_string(PW_BREAK), "wait: error " + std::to_string(E_NOTFOUND)}));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- Break and the foreground ------------------------------------------------------------------------------------

TEST(break_ends_the_foreground_asleep_in_con_in_and_not_the_background)
{
    Sched m;
    const std::string before = m.settled();
    m.begin("start " + CMD + "SPIN.816\ntrun " + CMD + "LETTER.816 D 5 k\nlist\nkill 4\nwait 4\n");
    REQUIRE(m.until("spin: going\r\n"));
    // LETTER is 5, the foreground (PROC_RUN gave it the console), asleep in CON_IN with SPIN running beside it.
    // ((oodos#207) asleep on its key queue: CON_IN's wait, not a step on the way to it.)
    constexpr unsigned PR_WAITQ = 58;
    constexpr uint8_t WQ_KEY = 1;
    REQUIRE(m.run_until([&] { return m.state(5) == PS_SLEEP && m.word(record(m, 5) + PR_WAITQ) == WQ_KEY; }));
    CHECK(m.state(5) == PS_SLEEP);
    REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
    m.rig.usb_key(0x48, false);
    const std::string o = m.finish();
    CHECK(in_order(o, {"trun: code " + std::to_string(E_BREAK) + " how " + std::to_string(PW_BREAK),
                       "list: id 4 parent 3", // SPIN still there: Break is the foreground's
                       "kill: error 0", "wait: id 4 code " + std::to_string(E_BREAK)}));
    CHECK(o.find("letter D") == std::string::npos);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(break_ends_the_foreground_while_it_is_preempted)
{
    Sched m;
    const std::string before = m.settled();
    // LETTER quiet: no call from its start to its end, so only its switch back in can end it.
    m.begin("start " + CMD + "SPIN.816\ntrun " + CMD + "LETTER.816 E 20000 q\nkill 4\nwait 4\n");
    REQUIRE(m.until("spin: going\r\n"));
    REQUIRE(m.until("letter E: quiet\r\n"));
    // SPIN (4) on the CPU, LETTER (5, the foreground) ready, put off the CPU by the tick.
    const uint32_t spin = record(m, 4) & 0xFFFF;
    REQUIRE(m.run_until([&] { return m.word(m.label("k_cur")) == spin && m.state(5) == PS_READY; }));
    REQUIRE(m.rig.usb_key(0x48, true));
    m.rig.usb_key(0x48, false);
    const std::string o = m.finish();
    CHECK(in_order(o, {"trun: code " + std::to_string(E_BREAK) + " how " + std::to_string(PW_BREAK), "kill: error 0",
                       "wait: id 4 code " + std::to_string(E_BREAK)}));
    CHECK(o.find("letter E: done") == std::string::npos);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(proc_fg_gives_the_console_and_a_background_con_in_waits_for_it)
{
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) "parked 4": the list once LETTER is parked, where the launcher slept 50 ms.)
    m.begin("start " + CMD + "LETTER.816 F 3 k\nparked 4\nlist\nfg 4\nwait 4\nfg 4\nfg 1\nfg 3\n");
    // LETTER (4) in the background, asleep in CON_IN until it is made the foreground: a key now is the launcher's.
    REQUIRE(m.until("list: name LAUNCH"));
    REQUIRE(m.until("fg: had 3\r\n"));
    REQUIRE(m.rig.type_usb("x"));
    const std::string o = m.finish();
    CHECK(in_order(o, {"list: id 4 parent 3", "list: state 3 flags 16", // PLF_PARKED
                       "fg: had 3", "letter F: key x", "letter F: done", "wait: id 4 code 0",
                       "fg: error " + std::to_string(E_NOTFOUND), // collected
                       "fg: error " + std::to_string(E_BADARG),   // OODOS's own
                       "fg: had 3"}));                            // the console back with LAUNCH at LETTER's end
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- the sleeps and the waits ----------------------------------------------------------------------------------

TEST(tm_sleep_keeps_its_time_with_a_spinner_beside_it)
{
    Sched m;
    const std::string before = m.settled();
    const std::string o =
        m.launch("start " + CMD + "SPIN.816\nsleep 100\nsleep 7\nsleep 0\nsleep 250\nkill 4\nwait 4\n");
    for (const unsigned want : {100u, 7u, 0u, 250u})
    {
        const long took = number_after(o, "sleep: " + std::to_string(want) + " took ");
        std::printf("  sleep %u took %ld ms\n", want, took);
        // At least its time, and within two ticks after: the last tick's wait and SPIN's slice.
        CHECK(took >= static_cast<long>(want) && took <= static_cast<long>(want) + 20);
    }
    CHECK(has(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(proc_wait_says_not_found_and_busy_and_proc_kill_refuses_what_it_cant_end)
{
    Sched m;
    const std::string before = m.settled();
    const std::string o = m.launch("wait 0\nwait 9\nwait 0 nohang\n"
                                   "start " + CMD + "LETTER.816 G 1 k\n"
                                   "wait 4 nohang\nwait 0 nohang\nwait 5\nwait 2\n"
                                   "kill 1\nkill 3\nkill 50\nkill 65\nkill 4\nwait 0\nwait 4\nkill 4\n"
                                   "killtree 1\nkilltree 3\n");
    const auto e = [](unsigned c) { return "wait: error " + std::to_string(c); };
    const auto k = [](unsigned c) { return "kill: error " + std::to_string(c); };
    CHECK(in_order(o, {e(E_NOTFOUND), e(E_NOTFOUND), e(E_NOTFOUND), // no children at all; no such ID
                       "start: id 4", e(E_BUSY), e(E_BUSY),          // asleep in CON_IN (the background's wait)
                       e(E_NOTFOUND), e(E_NOTFOUND),                 // not a child: no such ID; the shell
                       k(E_BADARG), k(E_BADARG),                     // OODOS's own; the caller itself
                       k(E_NOTFOUND), k(E_NOTFOUND), k(0),           // no such process; past the table
                       "wait: id 4 code " + std::to_string(E_BREAK), // any child: the one killed
                       e(E_NOTFOUND), k(E_NOTFOUND),                 // collected: gone
                       "killtree: error " + std::to_string(E_BADARG),
                       "killtree: error " + std::to_string(E_BADARG)})); // a tree that holds the caller
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- orphans and trees -------------------------------------------------------------------------------------------

TEST(an_orphan_goes_to_its_adopting_ancestor_and_is_collected)
{
    Sched m;
    const std::string before = m.settled();
    // An inner launcher (4) starts LETTER (5), which waits for a key in the background, and ends: LETTER is an
    // orphan, given to LAUNCH (3), which asked for its descendants' orphans.
    m.begin("adopt 1\nrun " + CMD + "LAUNCH.816 start " + CMD + "LETTER.816 H 2 k\nlist\nfg 5\nwait 5\nadopt 0\n");
    REQUIRE(m.until("fg: had 3\r\n"));
    REQUIRE(m.rig.type_usb("y"));
    const std::string o = m.finish();
    CHECK(in_order(o, {"adopt: was 0", "start: id 5", "launch: inner done", "run: code 0 how 0",
                       "list: id 5 parent 3", "fg: had 3", "letter H: key y", "letter H: done",
                       "wait: id 5 code 0", "adopt: was 1"}));
    CHECK(o.find("list: id 4") == std::string::npos); // the inner launcher collected by its PROC_RUN
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(an_orphan_with_no_adopting_ancestor_is_collected_by_the_kernel)
{
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) "gone 5": the last list once the kernel has collected LETTER, where the launcher slept 1 s.)
    const std::string o = m.launch("run " + CMD + "LAUNCH.816 start " + CMD + "LETTER.816 J 100\n"
                                   "list\ngone 5\nwait 5\nwait 0\nlist\n");
    // (LETTER's letters come in among LAUNCH's lines: each line is one CON_WRITE, so whole.)
    CHECK(in_order(o, {"start: id 5", "launch: inner done", "run: code 0 how 0",
                       "list: id 5 parent 1", // the kernel's now
                       "wait: error " + std::to_string(E_NOTFOUND), // not LAUNCH's to collect
                       "wait: error " + std::to_string(E_NOTFOUND)}));
    // The last list: the kernel's, the shells' ((2.13) the main screen's and COM1's) and LAUNCH's records only,
    // LETTER collected by the kernel.
    CHECK(has(o, "letter J: done"));
    CHECK(has(o, "list: 4 of 4"));
    CHECK(o.find("list: id 5", o.rfind("wait: error")) == std::string::npos);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(proc_killtree_ends_a_process_and_all_below_it)
{
    Sched m;
    const std::string before = m.settled();
    // (P6a) The list once the inner launcher's two SPINs are running: ((oodos#222) "running 5" and "running 6", where
    // the launcher slept 1 s, having had no way to wait for them but time: at 200 ms, with the first spinning beside
    // it, the second came after the list on P6a's layout.) And the last list once the kernel has collected the two
    // orphaned SPINs ("gone"), where it slept 100 ms.
    const std::string o = m.launch("start " + CMD + "LAUNCH.816 start " + CMD + "SPIN.816;start " + CMD +
                                   "SPIN.816;wait 0;wait 0\n"
                                   "running 5\nrunning 6\nlist\nkilltree 4\nwait 4\ngone 5\ngone 6\nlist\n"
                                   "start " + CMD + "SPIN.816\nstart " + CMD + "SPIN.816\nkilltree 0\n"
                                   "wait 0\nwait 0\nwait 0\n");
    CHECK(in_order(o, {"start: id 4", "list: id 6 parent 4", "killtree: n 3",
                       "wait: id 4 code " + std::to_string(E_BREAK), "list: 4 of 4", // the kernel, (2.13) the
                                                                                           // shells, LAUNCH
                       "start: id 4", "start: id 5", "killtree: n 2", "wait: how 1", "wait: how 1",
                       "wait: error " + std::to_string(E_NOTFOUND)}));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- (P6d) PROC_HOLD ----------------------------------------------------------------------------------------------

TEST(proc_hold_is_the_foregrounds_and_the_devices_holders_and_is_cut_to_its_most)
{
    // Fails if: a background program that holds neither device is granted a hold, one that holds the display or the
    // sound card is refused, a hold is granted past PROC_HOLD_MAX, or PROC_HOLD 0 is refused or leaves the hold.
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) The inner launcher's lines after the outer's "start: id 4": it waits at its sync for the test,
    // which sees that line, where it slept 100 ms.)
    m.begin("hold 1000\nhold 0\nhold 50\nhold 51\nhold 7\nhold 50 10\nlist\nhold 50 10\nhold 0\nlist\n"
            "start " + CMD + "LAUNCH.816 sync 1;hold 50;hold 0;vid 1;hold 50;vid 0;hold 50;snd 1;"
            "hold 1000;snd 0;hold 50\nwait 4\n");
    REQUIRE(m.run_until([&] { return m.go() != 0 && m.out.find("start: id 4\r\n") != std::string::npos; }, 10000));
    m.rig.poke_physical(m.go(), 1);
    const std::string o = m.finish();
    const std::string busy = "hold: error " + std::to_string(E_BUSY);
    CHECK(in_order(o, {"hold: granted 50", "hold: granted 0", "hold: granted 50", "hold: granted 50", "hold: granted 7",
                       "hold: granted 50", "list: id 3 parent 2", "list: state 2 flags 3", // PLF_FG, PLF_HOLD
                       "hold: granted 50", "hold: granted 0", "list: id 3 parent 2", "list: state 2 flags 1",
                       "start: id 4"}));
    const size_t bg = o.find("start: id 4");
    REQUIRE(bg != std::string::npos);
    CHECK(in_order(o.substr(bg), {busy, "hold: granted 0", "vid: error 0", "hold: granted 50", "vid: error 0", busy,
                                  "snd: error 0", "hold: granted 50", "snd: error 0", busy, "launch: inner done"}));
    CHECK(has(o, "wait: id 4 code 0"));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(a_spinner_beside_a_holder_runs_after_the_hold_and_not_during_it)
{
    // Fails if: the tick preempts the holder, or a hold outlives its time or PROC_HOLD 0.
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) "running 4": SPIN in its loop before the first hold, where the launcher slept 500 ms. The sleep
    // between the holds is kept, a time that is the point: asleep at least as long as the first hold lasted, the
    // second owes no round (sched.s's SF_HOLDOFF).)
    m.begin("start " + CMD + "SPIN.816\nrunning 4\nhold 50 40\nhold 0\nbusy 60\nsleep 100\nhold 50 80\n"
            "kill 4\nwait 4\n");
    for (const bool by_time : {false, true})
    {
        REQUIRE(m.step_until([&] { return m.holding(3); }, 3000));
        const uint32_t end = m.hold_end(3), sw = m.switches(), spun = m.ticks(4);
        CHECK(m.state(4) == PS_READY);
        REQUIRE(m.step_until([&] { return !m.holding(3); }, 200));
        const uint32_t over = m.now_ms();
        std::printf("  the hold's end %s: %d ms from its time\n", by_time ? "by its time" : "by PROC_HOLD 0",
                    static_cast<int>(over - end));
        CHECK(m.ticks(4) == spun);
        if (by_time) // at the first tick at or after its time
            CHECK(over >= end && over <= end + 11);
        else // (the hold's last 10 ms given up: 40 of its 50 were spun)
            CHECK(over + 12 >= end && over < end);
        // The CPU to SPIN within two ticks, taken from the holder, which was still busy (so not by a wait).
        REQUIRE(m.step_until([&] { return m.switches() != sw; }, 100));
        CHECK(m.now_ms() <= over + 21);
        const auto s = m.since(sw);
        REQUIRE(!s.empty());
        CHECK(s[0].from == 3 && s[0].to == 4);
        CHECK(s[0].why == TR_TICK || s[0].why == TR_YIELD); // (the tick found it in its own code, or in TM_MS)
    }
    const std::string o = m.finish();
    CHECK(has(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(the_foreground_woken_during_a_background_programs_hold_runs_when_it_ends)
{
    // The inner launcher (4) holds the sound card, in the background, and asks for a hold; LETTER (5), the
    // foreground, is asleep in CON_IN, and a key wakes it meanwhile, which without the hold would give it the CPU at
    // once. Fails if: the dispatcher's exit or a call's return (TM_MS, over and over) switches away from a holder.
    // ((2.13, oodos#95) the sound card, not the display: a program that takes the display is its terminal's
    // foreground while it holds it.)
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) "asleep 5": the inner launcher's hold once LETTER is asleep, where it slept 1 s first.)
    m.begin("start " + CMD + "LAUNCH.816 asleep 5;snd 1;hold 50 80;snd 0\ntrun " + CMD + "LETTER.816 K 2 k\nwait 4\n");
    REQUIRE(m.step_until([&] { return m.holding(4); }, 5000));
    const uint32_t end = m.hold_end(4), sw = m.switches();
    REQUIRE(m.state(5) == PS_SLEEP);
    constexpr unsigned PR_WAITQ = 58;
    constexpr uint8_t WQ_KEY = 1;
    REQUIRE(m.word(record(m, 5) + PR_WAITQ) == WQ_KEY); // (in CON_IN, the wait a key ends)
    REQUIRE(m.rig.type_usb("x"));
    REQUIRE(m.step_until([&] { return m.state(5) != PS_SLEEP; }, 30));
    const uint32_t woken = m.now_ms();
    std::printf("  the key woke the foreground %u ms before the hold's time\n", static_cast<unsigned>(end - woken));
    CHECK(woken + 20 < end);
    CHECK(m.state(5) == PS_READY);
    REQUIRE(m.step_until([&] { return m.switches() != sw; }, 100));
    const uint32_t over = m.now_ms();
    CHECK(over >= end && over <= end + 11);
    const auto s = m.since(sw);
    REQUIRE(!s.empty());
    CHECK(s[0].from == 4 && s[0].to == 5);
    CHECK(s[0].why == TR_TICK || s[0].why == TR_YIELD);
    const std::string o = m.finish();
    CHECK(has(o, "letter K: key x"));
    CHECK(has(o, "hold: granted 50"));
    CHECK(has(o, "wait: id 4 code 0"));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(a_hold_asked_for_again_waits_for_the_other_programs)
{
    // A second hold asked for during the first, then one after PROC_HOLD 0: SPIN, ready, runs before each. Fails if: a
    // program can keep the CPU for ever by asking again.
    Sched m;
    const std::string before = m.settled();
    for (const std::string again : {"hold 50 5\n", "hold 0\nhold 50 5\n"})
    {
        // ((oodos#222) "running 4": SPIN in its loop before the hold, where the launcher slept 500 ms.)
        m.begin("start " + CMD + "SPIN.816\nrunning 4\nhold 50 5\n" + again + "kill 4\nwait 4\n");
        REQUIRE(m.step_until([&] { return m.holding(3); }, 3000));
        const uint32_t first = m.hold_end(3), sw = m.switches();
        REQUIRE(m.step_until([&] { return m.holding(3) && m.hold_end(3) != first; }, 200));
        bool spin = false;
        for (const auto &e : m.since(sw))
            spin = spin || e.to == 4;
        std::printf("  %zu switches between the holds\n", m.since(sw).size());
        CHECK(spin);
        const std::string o = m.finish();
        CHECK(has(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    }
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(a_hold_waited_off_owes_no_round_and_a_hog_still_owes_it)
{
    // With SPIN ready: 5 ms held a frame, and the rest of the frame asleep for the vertical blank, each hold comes with no
    // yield first (3 to 4, TR_YIELD); 50 ms held and the rest of a frame asleep, or (TM_SLEEP 1, which yields to SPIN
    // itself) 1 ms, SPIN has its round before each. Fails if: a hold waited off still owes the round, or any wait
    // or switch forgives it.
    Sched m;
    const std::string before = m.settled();
    struct
    {
        const char *what, *script;
        bool owes;
        unsigned yields; // at least, in a round that is owed
    } const cases[] = {{"5 ms, then the blank", "frames 6 5 4\n", false, 0},
                       {"50 ms, then the blank", "frames 6 50 45\n", true, 1},
                       {"50 ms, then TM_SLEEP 1", "frames 6 50 45 1\n", true, 2}};
    for (const auto &c : cases)
    {
        // ("frames 1 0 0": no hold, the next vertical blank waited for, so the first hold starts at a frame's start.)
        // ((oodos#222) "running 4": SPIN in its loop first, where the launcher slept 500 ms.)
        m.begin("vid 1\nstart " + CMD + "SPIN.816\nrunning 4\nframes 1 0 0\n" + std::string(c.script) +
                "vid 0\nkill 4\nwait 4\n");
        REQUIRE(m.step_until([&] { return m.holding(3); }, 5000));
        for (unsigned i = 1; i < 6; ++i)
        {
            const uint32_t last = m.hold_end(3), sw = m.switches();
            REQUIRE(m.step_until([&] { return m.holding(3) && m.hold_end(3) != last; }, 300));
            unsigned yields = 0, waits = 0;
            for (const auto &e : m.since(sw))
            {
                yields += e.from == 3 && e.to == 4 && e.why == TR_YIELD;
                waits += e.from == 3 && e.to == 4 && e.why == TR_WAIT;
            }
            std::printf("  %s: hold %u after %u waits, %u yields\n", c.what, i + 1, waits, yields);
            if (c.owes)
                CHECK(yields >= c.yields);
            else
                CHECK(yields == 0 && waits >= 1);
        }
        const std::string o = m.finish();
        CHECK(has(o, "frames: error 0"));
        CHECK(has(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    }
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(a_wait_ends_a_hold)
{
    // Fails if: a hold lasts past a wait (TM_SLEEP 1 yields until its time; 30 sleeps first), or SPIN doesn't run in it.
    Sched m;
    const std::string before = m.settled();
    for (const std::string wait : {"sleep 1", "sleep 30"})
    {
        // ((oodos#222) "running 4": SPIN in its loop before the hold, where the launcher slept 500 ms.)
        m.begin("start " + CMD + "SPIN.816\nrunning 4\nhold 50\n" + wait + "\nlist\nkill 4\nwait 4\n");
        REQUIRE(m.step_until([&] { return m.holding(3); }, 3000));
        const uint32_t end = m.hold_end(3), sw = m.switches();
        REQUIRE(m.step_until([&] { return !m.holding(3); }, 200));
        CHECK(m.now_ms() + 20 < end);
        REQUIRE(m.step_until([&] { return m.switches() != sw; }, 100));
        const auto s = m.since(sw);
        REQUIRE(!s.empty());
        CHECK(s[0].from == 3 && s[0].to == 4);
        CHECK(s[0].why == TR_WAIT || s[0].why == TR_YIELD);
        const std::string o = m.finish();
        CHECK(in_order(o, {"hold: granted 50", "list: id 3 parent 2", "list: state 2 flags 1"}));
    }
    // With no other program ready, the yield gives the CPU to no one, and ends the hold all the same. ((oodos#222)
    // "idle": none ready, where the launcher slept 100 ms.)
    const std::string o = m.launch("idle\nhold 50\nyield\nlist\n");
    CHECK(in_order(o, {"hold: granted 50", "yield: error 0", "list: id 3 parent 2", "list: state 2 flags 1"}));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

TEST(break_ends_a_holder_at_once)
{
    // The inner launcher (5, the foreground) in a hold with SPIN beside it. Fails if: a hold keeps Break off.
    Sched m;
    const std::string before = m.settled();
    // ((oodos#222) "running 4": SPIN in its loop before the hold, where the launcher slept 500 ms.)
    m.begin("start " + CMD + "SPIN.816\nrunning 4\ntrun " + CMD + "LAUNCH.816 hold 50 2000\nkill 4\nwait 4\n");
    REQUIRE(m.step_until([&] { return m.holding(5); }, 5000));
    const uint32_t end = m.hold_end(5);
    REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
    m.rig.usb_key(0x48, false);
    // Ended and collected by PROC_RUN, or ended and waiting for that.
    REQUIRE(m.step_until([&] { return m.state(5) != PS_RUNNING; }, 2000));
    std::printf("  ended %d ms before the hold's time\n", static_cast<int>(end - m.now_ms()));
    CHECK(m.now_ms() + 20 < end);
    const std::string o = m.finish();
    CHECK(in_order(o, {"trun: code " + std::to_string(E_BREAK) + " how " + std::to_string(PW_BREAK), "kill: error 0",
                       "wait: id 4 code " + std::to_string(E_BREAK)}));
    CHECK(o.find("hold: granted") == std::string::npos);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
