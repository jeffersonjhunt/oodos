/**
 * @file test_oo2_wait.cpp
 * @brief OODOS 2.x's P6b on the emulator (hw/future/p6.md, sections 2-4 and 8): the console's lines whole through
 * COM1's ring and the console lock, the foreground's echo beside a background printer, the polled path's order,
 * Break while a writer waits for room, SIO_WRITE through COM2's ring, SIO_READ and IN_READ asleep, and P5's stress
 * with long lines and bells.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img (the stress's, iocard.img): LAUNCH.816 (progs/launch.c), which the shell runs, runs a
 * script written into its ln_script; the programs it starts are in SYSTEM:/System/Commands: LINES.816
 * (progs/lines.c: lines of 205 characters and CR LF, its letter 200 times and its number; without end, the
 * background printer), ECHO.816 (progs/echo.c: keys echoed), SPIN.816, DEVT.816 (progs/devt.c: the device calls by a
 * script, its `sb` a long SIO_WRITE), STRESS.816 (its `l`: long lines with bells) and COPYT.816. The shell is ID 2,
 * LAUNCH 3, and what it starts 4 on. The DS3231 is pinned to a time before each boot, its milliseconds the seed's in
 * a seeded case (OODOS_SEED to repeat one). What is measured (the echo's delay) is printed; the only bound is the
 * plan's 30 ms.
 */

#include "kernel_rig.h"

#include "serial_card.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace oodos_rig;
using ooe::emu::SerialCard;
using ooe::emu::UartChannel;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, IOCARD = OODOS_IOCARD;
    const std::string CMD = "/System/Commands/";
    constexpr unsigned K_PROCS = 64;
    // kernel.inc's: the record's fields, its states, the waits, the trace ring's entries and why a switch was made.
    constexpr unsigned PR_STATE = 3, PR_WAITQ = 58, K_TRACE_N = 64, K_TRACE_SIZE = 8, C1_RING = 512;
    constexpr uint8_t PS_SLEEP = 4;
    constexpr uint8_t WQ_CON = 6, WQ_C1TX = 7, WQ_INPUT = 8, WQ_SIORX = 9, WQ_SIOTX = 10;
    constexpr uint8_t TR_WAIT = 1, TR_YIELD = 5;
    constexpr unsigned E_BREAK = 7;
    constexpr unsigned WIDTH = 200; // lines.c's: its letter 200 times, a space, four digits
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI
    const std::string DONE = "launch: done\r\n";
    const RtcTime CLOCK{2026, 12, 7, 12, 0, 0, 2};

    unsigned seed_of()
    {
        unsigned seed = std::random_device{}();
        if (const char *s = std::getenv("OODOS_SEED"))
            seed = static_cast<unsigned>(std::strtoul(s, nullptr, 0));
        std::printf("  seed %u (OODOS_SEED to repeat it)\n", seed);
        return seed;
    }

    bool said_line(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    std::shared_ptr<ooe::emu::MemoryMedia> media_of(const std::string &path)
    {
        std::vector<uint8_t> bytes = read_file(path);
        if (bytes.empty())
            std::printf("  no card at %s\n", path.c_str());
        REQUIRE(!bytes.empty());
        return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
    }

    /// The pieces of `o` between `sep`s (a last one without its `sep` too).
    std::vector<std::string> split(const std::string &o, const std::string &sep)
    {
        std::vector<std::string> v;
        size_t at = 0;
        for (size_t f; (f = o.find(sep, at)) != std::string::npos; at = f + sep.size())
            v.push_back(o.substr(at, f - at));
        if (at < o.size())
            v.push_back(o.substr(at));
        return v;
    }

    /// LINES.816's lines in `o`: each line holding ten of a letter in `letters` must be one whole line of LINES's,
    /// its letter 200 times, a space and four digits (a BEL before the CR LF allowed), its numbers from 1 in order for
    /// each letter. Each letter's count into `n`, the changes of letter from line to line into `changes`.
    /// `partial_last`: the last line of `o` may be a part of one.
    bool lines_whole(const std::string &o, const std::string &letters, std::map<char, unsigned> &n,
                     unsigned *changes = nullptr, bool partial_last = false)
    {
        bool ok = true;
        char last = 0;
        unsigned ch = 0;
        const std::vector<std::string> v = split(o, "\r\n");
        for (size_t i = 0; i < v.size(); ++i)
        {
            std::string l = v[i];
            char who = 0;
            for (char c : letters)
                if (l.find(std::string(10, c)) != std::string::npos)
                    who = c;
            if (!who)
                continue;
            if (!l.empty() && l.back() == '\x07')
                l.pop_back();
            const bool whole =
                l.size() == WIDTH + 5 && l.compare(0, WIDTH, std::string(WIDTH, who)) == 0 && l[WIDTH] == ' ' &&
                std::all_of(l.begin() + WIDTH + 1, l.end(), [](char c) { return c >= '0' && c <= '9'; });
            if (!whole)
            {
                if (partial_last && i + 1 == v.size())
                    continue;
                std::printf("  line %zu not whole (%zu characters): \"%s\"\n", i, l.size(), l.c_str());
                ok = false;
                continue;
            }
            const unsigned k = static_cast<unsigned>(std::stoul(l.substr(WIDTH + 1)));
            if (k != n[who] + 1)
            {
                std::printf("  %c's line %u after its %u\n", who, k, n[who]);
                ok = false;
            }
            n[who] = k;
            if (last && who != last)
                ++ch;
            last = who;
        }
        if (changes)
            *changes = ch;
        return ok;
    }

    /// The kit booted from a card to the shell's prompt, the DS3231 pinned to CLOCK (`rtc_ms` into its second).
    struct Wait : Boot
    {
        std::set<std::tuple<uint8_t, uint8_t, uint8_t>> seen_sw; // (from, to, why): switches sampled from the ring

        explicit Wait(unsigned rtc_ms = 0, const std::string &card = PROGCARD) : Boot(media_of(card))
        {
            set_clock(rig, CLOCK, rtc_ms % 1000);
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
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }
        uint8_t waitq(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_WAITQ); }
        bool asleep_on(unsigned id, uint8_t wq) const { return state(id) == PS_SLEEP && waitq(id) == wq; }

        /// The trace ring's switches as they are now, into seen_sw.
        void sample()
        {
            const uint32_t t = label("k_trace");
            const unsigned next = word(label("k_tri"));
            for (unsigned i = 0; i < K_TRACE_N; ++i)
            {
                const uint32_t e = t + ((next + i) % K_TRACE_N) * K_TRACE_SIZE;
                if (rig.peek_physical(e + 2) != 0)
                    seen_sw.insert({rig.peek_physical(e), rig.peek_physical(e + 1), rig.peek_physical(e + 2)});
            }
        }
        bool switched(uint8_t from, uint8_t why) const
        {
            return std::any_of(seen_sw.begin(), seen_sw.end(),
                               [&](const auto &s) { return std::get<0>(s) == from && std::get<2>(s) == why; });
        }
        bool switched_to(uint8_t to) const
        {
            return std::any_of(seen_sw.begin(), seen_sw.end(), [&](const auto &s) { return std::get<1>(s) == to; });
        }

        /// Run in steps of 1 ms until `cond` holds (`limit_ms` at most), the trace ring sampled as it goes.
        template <typename F> bool run_until(F cond, unsigned limit_ms = 5000)
        {
            for (unsigned t = 0; t < limit_ms; ++t)
            {
                if (cond())
                    return true;
                rig.run_for(ms(1));
                out += rig.take_output();
                if (t % 4 == 0)
                    sample();
            }
            return cond();
        }
        void run_ms(unsigned n)
        {
            run_until([] { return false; }, n);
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
            rig.type("g");
            REQUIRE(until("launch: running\r\n"));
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

        /// The console lock and the kernel lock free, once the shell is asleep at its prompt (stepped until it is:
        /// before, its call round the prompt rightly holds the kernel lock), and no record asleep on the console's
        /// waits.
        bool settled()
        {
            for (unsigned i = 0; i < 100 && state(2) != PS_SLEEP; ++i)
                rig.run_for(us(50));
            bool ok = true;
            if (const uint16_t c = word(label("cl_own")); c != 0)
            {
                std::printf("  the console lock held, by %04X\n", c);
                ok = false;
            }
            if (const uint16_t k = word(label("k_lock")); k != 0)
            {
                std::printf("  k_lock is %04X\n", k);
                ok = false;
            }
            for (unsigned id = 1; id <= K_PROCS; ++id)
                if (state(id) == PS_SLEEP && (waitq(id) == WQ_CON || waitq(id) == WQ_C1TX))
                {
                    std::printf("  ID %u asleep on %u\n", id, waitq(id));
                    ok = false;
                }
            return ok;
        }

        /// DEVT's `go` byte, from its "devt: at go=" line.
        uint32_t devt_go()
        {
            REQUIRE(until("devt: at "));
            for (unsigned t = 0; t < 1000 && addresses(out, "devt").empty(); ++t)
            {
                rig.run_for(ms(1));
                out += rig.take_output();
            }
            const auto a = addresses(out, "devt");
            REQUIRE(a.count("go"));
            return a.at("go");
        }
        void sync(unsigned n)
        {
            char b[16];
            std::snprintf(b, sizeof b, "sync %X\r\n", n);
            REQUIRE(until(b));
        }
        /// The next line starting `tag`, whole.
        std::string line(const std::string &tag, unsigned limit_ms = 15000)
        {
            REQUIRE(until(tag, limit_ms));
            const size_t from = seen - tag.size();
            if (out.find("\r\n", from) == std::string::npos)
                REQUIRE(until("\r\n", limit_ms));
            const size_t to = out.find("\r\n", from);
            seen = to;
            return out.substr(from, to - from);
        }
        UartChannel &com2()
        {
            auto *s = dynamic_cast<SerialCard *>(rig.session().device("serial"));
            REQUIRE(s != nullptr);
            return s->com(1);
        }
        void brk()
        {
            REQUIRE(rig.usb_key(PAUSE, true));
            rig.usb_key(PAUSE, false);
        }
    };

    /// DEVT's `sb N` bytes: byte i is (i + i / 256) & 255.
    std::string pattern(unsigned n)
    {
        std::string s;
        for (unsigned i = 0; i < n; ++i)
            s += static_cast<char>((i + (i >> 8)) & 0xFF);
        return s;
    }
    /// `got` is DEVT's `n` bytes; if not, where it parts from them.
    bool is_pattern(const std::string &got, unsigned n)
    {
        const std::string want = pattern(n);
        if (got == want)
            return true;
        size_t i = 0;
        while (i < got.size() && i < want.size() && got[i] == want[i])
            ++i;
        std::printf("  the peer got %zu bytes of %u, the first %zu right\n", got.size(), n, i);
        return false;
    }
} // namespace

// ---- 1: long lines beside each other, every line whole ---------------------------------------------------------

TEST(two_programs_writing_long_lines_write_every_line_whole_on_com1_and_the_screen)
{
    // Each writes 120 lines of 207 characters, half one line to a CON_WRITE and half ten, far more than COM1's ring
    // holds: both sleep (the console lock's holder for room, the other on the lock). Fails if a writer sleeps for
    // room in the middle of a line without the lock, or the foreground's path cuts into a line.
    Wait m;
    m.begin("start " + CMD + "LINES.816 A 120\nstart " + CMD + "LINES.816 B 120\nwait 4\nwait 5\n");
    bool room = false, lock = false;
    m.run_until(
        [&] {
            room = room || m.asleep_on(4, WQ_C1TX) || m.asleep_on(5, WQ_C1TX);
            lock = lock || m.asleep_on(4, WQ_CON) || m.asleep_on(5, WQ_CON);
            return room && lock;
        },
        60000);
    CHECK(room && lock);
    const std::string o = m.finish();
    std::map<char, unsigned> n;
    unsigned changes = 0;
    CHECK(lines_whole(o, "AB", n, &changes));
    CHECK(n['A'] == 120 && n['B'] == 120);
    std::printf("  the letter changed %u times on COM1\n", changes);
    CHECK(changes >= 10);
    CHECK(said_line(o, "lines A: done") && said_line(o, "lines B: done"));
    // The screen, 80 columns: a line is two rows of its letter and a third of 40 and its number. Each such third row
    // there has its two before it.
    const std::vector<std::string> r = split(m.rig.screen_text(), "\n");
    unsigned whole = 0;
    for (size_t i = 2; i < r.size(); ++i)
    {
        const std::string &l = r[i];
        if (l.size() != WIDTH - 160 + 5 || (l[0] != 'A' && l[0] != 'B') || l.compare(0, 40, std::string(40, l[0])))
            continue;
        const bool ok = r[i - 1] == std::string(80, l[0]) && r[i - 2] == std::string(80, l[0]);
        if (!ok)
            std::printf("  a line on the screen not whole, its rows:\n%s\n%s\n%s\n", r[i - 2].c_str(),
                        r[i - 1].c_str(), l.c_str());
        CHECK(ok);
        whole += ok;
    }
    std::printf("  %u lines whole on the screen\n", whole);
    CHECK(whole >= 5);
    CHECK(m.settled());
}

// ---- 2: the foreground's echo beside a background printer -----------------------------------------------------

TEST(a_background_printer_doesnt_slow_the_foregrounds_echo)
{
    // ECHO in the foreground echoes each key (CON_IN, CON_OUT) while LINES prints in the background without end. Each
    // key's echo is on the screen within 30 ms of machine time (a foreground slice and a tick), typed on COM1 and
    // then on the USB keyboard, 20 keys each at seeded intervals: the foreground's character goes into its share of
    // COM1's ring at once, without the console lock. Fails if the foreground's line waits behind the background's
    // for room or for the lock: checked once against P6a's kernel (build 30), where the echo waits behind each whole
    // background CON_WRITE.
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    Wait m(seed);
    m.begin("start " + CMD + "LINES.816 P 0\nrun " + CMD + "ECHO.816\nrun " + CMD + "ECHO.816\nkill 4\nwait 4\n");
    double worst = 0;
    const std::string keys = "#$%&*+)?@!<[]^_{}~|(";
    for (int pass = 0; pass < 2; ++pass)
    {
        REQUIRE(m.until("echo: ready\r\n", 30000));
        // The printer at work, asleep for room with the console lock held.
        REQUIRE(m.run_until([&] { return m.word(m.label("cl_own")) != 0 && m.asleep_on(4, WQ_C1TX); }, 10000));
        // Keys nothing else on the screen has, none left there from the first pass (scrolled off by now).
        REQUIRE(m.run_until(
            [&] {
                const std::string t = m.rig.screen_text();
                return t.find_first_of(keys) == std::string::npos;
            },
            5000));
        for (int k = 0; k < 20; ++k)
        {
            m.rig.run_for(ms(5 + g() % 40));
            const char c = keys[static_cast<size_t>(k)];
            const auto count = [c](const std::string &s) { return std::count(s.begin(), s.end(), c); };
            const long n0 = count(m.rig.screen_text());
            const uint64_t c0 = m.rig.cycles();
            if (pass == 0)
                m.rig.type(std::string(1, c));
            else
                REQUIRE(m.rig.type_usb(std::string(1, c)));
            const auto since = [&] { return static_cast<double>(m.rig.cycles() - c0) * 1000.0 / m.rig.cpu_hz(); };
            bool got = false;
            while (!got && since() < 300)
            {
                m.rig.run_for(us(250));
                got = count(m.rig.screen_text()) > n0;
            }
            const double took = since();
            worst = std::max(worst, took);
            if (!got || took > 30)
                std::printf("  %s key '%c': its echo %s after %.1f ms\n", pass ? "USB" : "COM1", c,
                            got ? "on the screen" : "not seen", took);
            CHECK(got && took <= 30);
        }
        if (pass == 0)
            m.rig.type(".");
        else
            REQUIRE(m.rig.type_usb("."));
        REQUIRE(m.until("echo: done\r\n", 30000));
    }
    std::printf("  the slowest echo: %.1f ms\n", worst);
    const std::string o = m.finish();
    // On COM1 each echo comes between the printer's lines, never in one: each key's character at a line's start (or
    // after another's). Taken out, the printer's lines are whole.
    std::string bare;
    for (size_t i = 0; i < o.size(); ++i)
    {
        if (keys.find(o[i]) == std::string::npos)
        {
            bare += o[i];
            continue;
        }
        size_t j = i;
        while (j > 0 && keys.find(o[j - 1]) != std::string::npos)
            --j;
        const bool at_start = j == 0 || o[j - 1] == '\n';
        if (!at_start)
            std::printf("  an echo inside a line, at %zu: \"%s\"\n", i, o.substr(i < 20 ? 0 : i - 20, 40).c_str());
        CHECK(at_start);
    }
    std::map<char, unsigned> n;
    CHECK(lines_whole(bare, "P", n));
    CHECK(m.settled());
}

// ---- 3: the polled path drains the ring first ------------------------------------------------------------------

TEST(the_polled_path_sends_what_the_ring_holds_before_a_faults_report)
{
    // A printer keeps COM1's ring full; then a fault the kernel reports polled, with interrupts off (an IRQ it can't
    // silence: ID 4's poll line stuck low). What the ring held comes out first, in order, then the report, whole.
    // (The plan's form, a program's BRK, is reported by the shell the queued way, not by the polled path.) Fails if
    // the polled path doesn't drain the ring first: its bytes lost, or the report among them.
    Wait m;
    command(m, "LINES Q 0");
    REQUIRE(m.until(std::string(WIDTH, 'Q')));
    const uint32_t head = m.label("c1_head"), tail = m.label("c1_tail"), rb = m.label("c1_rb");
    REQUIRE(m.run_until([&] { return static_cast<uint16_t>(m.word(head) - m.word(tail)) > 300; }, 5000));
    REQUIRE(m.rig.fault_poll_low(4));
    REQUIRE(m.until("; halted\r\n"));
    const std::string o = m.out;
    const size_t rep = o.find("\r\nOODOS: an IRQ with no driver, from module 4 at 01:");
    REQUIRE(rep != std::string::npos);
    CHECK(o.find(": not silenced; halted\r\n", rep) != std::string::npos);
    // The ring empty, and its last 100 bytes the last 100 before the report.
    CHECK(m.word(head) == m.word(tail));
    const unsigned h = m.word(head);
    std::string ring;
    for (unsigned i = 100; i > 0; --i)
        ring += static_cast<char>(m.rig.peek_physical(rb + ((h - i) & (C1_RING - 1))));
    REQUIRE(rep >= 100);
    const bool same = o.compare(rep - 100, 100, ring) == 0;
    if (!same)
        std::printf("  the ring's last bytes:\n%s\n  before the report:\n%s\n", ring.c_str(),
                    o.substr(rep - 100, 100).c_str());
    CHECK(same);
    std::map<char, unsigned> n;
    CHECK(lines_whole(o.substr(0, rep), "Q", n, nullptr, true));
    CHECK(n['Q'] >= 3);
}

// ---- 4: Break while a writer sleeps for room -------------------------------------------------------------------

TEST(break_while_a_writer_sleeps_for_room_ends_it_with_its_lines_whole)
{
    // The foreground writes 50 lines one at a time, then 50 lines, 10,350 characters, by one CON_WRITE; Break while
    // it sleeps for room in that one: it ends by Break, the next prompt comes, and every line before the "ended" line
    // is whole. Fails if the console lock is left held (the next prompt never comes) or a half line is written.
    Wait m;
    command(m, "LINES C 100 g 50");
    REQUIRE(m.until(" 0055\r\n", 30000)); // into the long write
    REQUIRE(m.run_until([&] { return m.asleep_on(3, WQ_C1TX); }, 2000));
    m.brk();
    REQUIRE(m.until("LINES: ended by Break\r\n", 5000));
    REQUIRE(prompt(m));
    const std::string o = m.out;
    std::map<char, unsigned> n;
    CHECK(lines_whole(o.substr(0, o.find("LINES: ended by Break")), "C", n));
    CHECK(n['C'] >= 55 && n['C'] < 100);
    CHECK(!m.said("lines C: done"));
    CHECK(m.settled());
}

// ---- 5: SIO_WRITE through COM2's ring --------------------------------------------------------------------------

TEST(sio_write_of_4_kb_goes_through_the_ring_asleep_and_close_waits_for_it)
{
    // DEVT (ID 5) beside SPIN (4). 4,096 bytes by one SIO_WRITE through the 256-byte ring: A 4,096, every byte at the
    // peer in order, the writer switched out by TR_WAIT, never TR_YIELD, and SPIN run meanwhile. With flow control
    // and CTS held off: the writer asleep on WQ_SIOTX, no more than the FIFO sent; CTS on, the rest. SIO_CLOSE
    // straight after a write: every byte at the peer before the close returns. Fails if a full ring loses or repeats
    // bytes (a restart from the top), the writer polls, or the close cuts them.
    Wait m;
    std::string sent;
    m.com2().on_transmit([&sent](uint8_t b) { sent += static_cast<char>(b); });
    m.begin("start " + CMD + "SPIN.816\nrun " + CMD +
            "DEVT.816 so 2;sf 2 115200 8 0 1 0;sync 1;sb 4096;sync 2;sf 2 115200 8 0 1 1;sync 3;sb 1000;sync 4;"
            "sb 600;sc 2\nkill 4\nwait 4\n");
    const uint32_t go = m.devt_go();
    m.sync(1);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 1);
    REQUIRE(m.run_until([&] { return m.said("sb: "); }, 5000));
    CHECK(m.line("sb: ") == "sb: e=0 n=1000");
    m.run_until([&] { return sent.size() >= 4096; }, 1000); // (queued when it returned: the ring's last still going)
    CHECK(is_pattern(sent, 4096));
    CHECK(m.switched(5, TR_WAIT));
    CHECK(!m.switched(5, TR_YIELD));
    CHECK(m.switched_to(4));
    m.sync(2);
    m.rig.poke_physical(go, 2);
    m.sync(3);
    sent.clear();
    m.com2().set_cts(false);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 3);
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_SIOTX); }, 2000));
    m.run_ms(100);
    CHECK(m.asleep_on(5, WQ_SIOTX));
    CHECK(!m.said("sb: e=0 n=3E8"));
    std::printf("  %zu bytes sent with CTS off\n", sent.size());
    CHECK(sent.size() <= 16);
    CHECK(!m.switched(5, TR_YIELD));
    CHECK(m.switched_to(4));
    m.com2().set_cts(true);
    CHECK(m.line("sb: ") == "sb: e=0 n=3E8");
    m.run_until([&] { return sent.size() >= 1000; }, 1000);
    CHECK(is_pattern(sent, 1000));
    m.sync(4);
    sent.clear();
    m.rig.poke_physical(go, 4);
    CHECK(m.line("sb: ") == "sb: e=0 n=258");
    CHECK(m.line("sc: ") == "sc: e=0");
    CHECK(is_pattern(sent, 600)); // all of it at the peer by the close's return
    const std::string o = m.finish();
    CHECK(said_line(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.settled());
}

// ---- 6: SIO_READ and IN_READ asleep ---------------------------------------------------------------------------

TEST(sio_read_and_in_read_sleep_until_their_data_comes_and_break_ends_each)
{
    // DEVT (ID 5) beside SPIN (4): SIO_READ waiting for a byte, then IN_READ waiting for a key; each switched out by
    // TR_WAIT (not TR_YIELD), asleep on its wait, and woken with the right data. Then Break while each sleeps. Fails
    // if a wake is lost (the reader sleeps on with data queued) or the reads still yield.
    Wait m;
    m.begin("start " + CMD + "SPIN.816\nrun " + CMD + "DEVT.816 so 2;sync 1;sr 8 1;io 1 0;sync 2;ir 4 1;ic;sc 2\n"
            "run " + CMD + "DEVT.816 so 2;sr 8 1\nrun " + CMD + "DEVT.816 io 1 0;ir 4 1\nkill 4\nwait 4\n");
    const uint32_t go = m.devt_go();
    m.sync(1);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 1);
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_SIORX); }, 2000));
    m.run_ms(50);
    CHECK(m.asleep_on(5, WQ_SIORX));
    CHECK(m.switched(5, TR_WAIT));
    CHECK(!m.switched(5, TR_YIELD));
    CHECK(m.switched_to(4));
    m.com2().send_paced("Z");
    CHECK(m.line("sr: ") == "sr: e=0 n=1 d=5A");
    m.sync(2);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 2);
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_INPUT); }, 2000));
    m.run_ms(50);
    CHECK(m.asleep_on(5, WQ_INPUT));
    CHECK(m.switched(5, TR_WAIT));
    CHECK(!m.switched(5, TR_YIELD));
    REQUIRE(m.rig.type_usb("q"));
    const std::string ir = m.line("ir: ");
    CHECK(ir.compare(0, 9, "ir: e=0 n") == 0 && ir != "ir: e=0 n=0");
    REQUIRE(m.until("run: code 0 how 0\r\n"));
    // Break while each sleeps (DEVT again as ID 5 each time).
    for (uint8_t wq : {WQ_SIORX, WQ_INPUT})
    {
        REQUIRE(m.run_until([&] { return m.asleep_on(5, wq); }, 10000));
        m.brk();
        REQUIRE(m.until("run: code " + std::to_string(E_BREAK), 5000));
    }
    const std::string o = m.finish();
    CHECK(said_line(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.settled());
}

// ---- 7: the stress, P6's form ----------------------------------------------------------------------------------

TEST(the_stress_with_long_lines_and_bells_holds_every_check)
{
    // P5's stress (test_oo2_io) in P6's form: four of P3's STRESS writing long lines (40-239 of their digit, a BEL in
    // one line of four), two COPYT file stresses, LINES with a BEL in every third line, a reader and SPIN, all at
    // once. Every check held, every console line whole, the console lock and the kernel lock free at the end, nothing
    // asleep on WQ_CON or WQ_C1TX. (The file stress's own checks, fsck among them, are test_oo2_io's.)
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    Wait m(seed, IOCARD);
    const auto copyt = [](const std::string &a) { return CMD + "COPYT.816 " + a; };
    // IDs: COPYT stresses 4-5, STRESS 6-9, LINES 10, the reader 11, SPIN 12.
    std::string script = "mount IO IO.IMG\n";
    for (unsigned i = 1; i <= 2; ++i)
        script += "start " + copyt("stress " + std::to_string(i) + " " + std::to_string(g() % 100000u)) + "\nsleep " +
                  std::to_string(g() % 5) + "\n";
    for (unsigned i = 5; i <= 8; ++i)
        script += "start " + CMD + "STRESS.816 " + std::to_string(i) + " " + std::to_string(g() % 100000u) + " l\n";
    script += "start " + CMD + "LINES.816 S 60 b 3\nstart " + copyt("read IO:/SRC2.BIN 2") + "\nstart " + CMD +
              "SPIN.816\n";
    for (unsigned id = 4; id <= 11; ++id)
        script += "wait " + std::to_string(id) + "\n";
    script += "kill 12\nwait 12\numount IO\n";
    m.begin(script);
    bool room = false, lock = false;
    m.run_until(
        [&] {
            for (unsigned id = 4; id <= 12; ++id)
            {
                room = room || m.asleep_on(id, WQ_C1TX);
                lock = lock || m.asleep_on(id, WQ_CON);
            }
            return room && lock;
        },
        20000);
    CHECK(room && lock);
    const std::string o = m.finish(240000);
    for (unsigned i = 1; i <= 2; ++i)
    {
        CHECK(said_line(o, "wait: id " + std::to_string(3 + i) + " code 0"));
        CHECK(o.find("copyt stress " + std::to_string(i) + ": ok, ") != std::string::npos);
    }
    for (unsigned i = 5; i <= 8; ++i)
    {
        CHECK(said_line(o, "wait: id " + std::to_string(1 + i) + " code 0"));
        CHECK(o.find("stress " + std::to_string(i) + ": ok, ") != std::string::npos);
    }
    CHECK(said_line(o, "wait: id 10 code 0"));
    CHECK(said_line(o, "wait: id 11 code 0"));
    CHECK(said_line(o, "wait: id 12 code " + std::to_string(E_BREAK)));
    CHECK(said_line(o, "umount: error 0"));
    CHECK(o.find(": bad ") == std::string::npos);
    CHECK(o.find("fault") == std::string::npos && o.find("ended by") == std::string::npos);
    // Every long line whole: STRESS's "sN:", its digit, a BEL at most, "."; and LINES's.
    unsigned longs = 0, bells = 0;
    bool whole = true;
    for (const std::string &l : split(o, "\r\n"))
    {
        const size_t at = l.find(":");
        if (l.size() < 3 || l[0] != 's' || l[1] < '5' || l[1] > '8' || at != 2)
            continue;
        std::string body = l.substr(3);
        const auto b = std::count(body.begin(), body.end(), '\x07');
        body.erase(std::remove(body.begin(), body.end(), '\x07'), body.end());
        const bool ok = b <= 1 && body.size() >= 41 && body.size() <= 240 && body.back() == '.' &&
                        body.find_first_not_of(l[1]) == body.size() - 1;
        if (!ok)
            std::printf("  a STRESS line not whole: \"%s\"\n", l.c_str());
        whole = whole && ok;
        ++longs;
        bells += static_cast<unsigned>(b);
    }
    std::printf("  %u long lines from STRESS, %u with a bell\n", longs, bells);
    CHECK(whole);
    CHECK(longs > 0 && bells > 0);
    std::map<char, unsigned> n;
    CHECK(lines_whole(o, "S", n));
    CHECK(n['S'] == 60);
    CHECK(m.settled());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
