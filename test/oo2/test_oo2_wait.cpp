/**
 * @file test_oo2_wait.cpp
 * @brief OODOS 2.x's P6b on the emulator (hw/future/p6.md, sections 2-4 and 8): the console's lines whole through
 * COM1's ring and the console lock, the foreground's echo beside a background printer, the polled path's order,
 * Break while a writer waits for room, SIO_WRITE through COM2's ring, SIO_READ and IN_READ asleep, and P5's stress
 * with long lines and bells. And P6c's (section 5): VOP_VSYNC and the FLOADs asleep beside SPIN, two cards' FLOADs at
 * once, the bell during a long load, VID_INFO and SND_INFO from a second program while a holder's command waits for
 * its reply, and (oodos issue 75) a second program's VID_INFO and SND_INFO answered while a holder still uses its card
 * call after call; and the stress with the cards' programs beside it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img (the stress's, iocard.img): LAUNCH.816 (progs/launch.c), which the shell runs, runs a
 * script written into its ln_script; the programs it starts are in SYSTEM:/System/Commands: LINES.816
 * (progs/lines.c: lines of 205 characters and CR LF, its letter 200 times and its number; without end, the
 * background printer), ECHO.816 (progs/echo.c: keys echoed), SPIN.816, DEVT.816 (progs/devt.c: the device calls by a
 * script, its `sb` a long SIO_WRITE), STRESS.816 (its `l`: long lines with bells), COPYT.816 and (P6c) CARDW.816
 * (progs/cardw.c: the video and sound calls by a script, each line "cw T: ..."). The shell is ID 2,
 * LAUNCH 3, and what it starts 4 on. The DS3231 is pinned to a time before each boot, its milliseconds the seed's in
 * a seeded case (a fixed seed; OODOS_SEED picks another). What is measured (the echo's delay) is printed; the only bound is
 * 50 ms: the echo takes 22-33, and a kernel that makes it wait behind the printer 64 or more.
 */

#include "kernel_rig.h"

#include "dp_sound.h"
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
    // (2.13, oodos#158) kernel.inc's K_VTS: the main screen's terminals, 0 to K_VTS - 1; COM1's is the next (T_COM1).
    constexpr unsigned K_VTS = 4;
    // (2.13, oodos#95) COM1's terminal's console lock: WQ_CONT (17) + T_COM1 - 1 (terminal 0's is WQ_CON).
    constexpr uint8_t WQ_CONT = 17 + K_VTS - 1;
    constexpr unsigned SL_SIZE = 4; // a sleep lock's bytes: COM1's console lock the (T_COM1 + 1)th at cl_own
    // (P6c) the cards' locks, the FLOAD lock, the cards' events, DMA's terminal counts; the SD card's and the file lock.
    constexpr uint8_t WQ_FILE = 4, WQ_SD = 5, WQ_VIDEO = 11, WQ_SOUND = 12, WQ_FLOAD = 13, WQ_DPV = 14, WQ_DPS = 15, WQ_DMA = 16;
    constexpr uint8_t VIDEO_MODULE = 9, SOUND_MODULE = 0xA;
    constexpr unsigned LOUD = 1000; // the bell heard (test_oo2_sound's)
    constexpr uint8_t TR_WAIT = 1, TR_TICK = 4, TR_YIELD = 5;
    constexpr unsigned E_BREAK = 7;
    constexpr unsigned WIDTH = 200; // lines.c's: its letter 200 times, a space, four digits
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI
    const std::string DONE = "launch: done\r\n";
    const RtcTime CLOCK{2026, 12, 7, 12, 0, 0, 2};

    unsigned seed_of()
    {
        return oodos_test::seed(20261218u);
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

        /// (2.13, oodos#95) `screen`: the launcher run on the main screen's terminal, typed on the USB keyboard, what
        /// it says read from the screen: for the display, the input device and Break, the main screen's. Else on
        /// COM1's, whose ring and console lock the console's tests are about.
        explicit Wait(unsigned rtc_ms = 0, const std::string &card = PROGCARD, bool screen = false)
            : Boot(media_of(card))
        {
            set_clock(rig, CLOCK, rtc_ms % 1000);
            REQUIRE(prompt(*this));
            if (screen)
                on_screen();
        }
        /// From now on, the main screen's terminal (as `screen` above).
        void on_screen()
        {
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }
        /// COM1's terminal's console lock's holder.
        uint16_t com1_lock() const { return word(label("cl_own") + K_VTS * SL_SIZE); }
        /// (2.13) The bytes in COM1's transmit ring not yet sent (console.s's c1_rb, from c1_tail to c1_head).
        std::string com1_ring() const
        {
            constexpr unsigned C1_RING = 512; // kernel.inc's
            const uint32_t rb = label("c1_rb");
            std::string s;
            for (uint16_t i = word(label("c1_tail")), h = word(label("c1_head")); i != h; ++i)
                s += static_cast<char>(rig.peek_physical(rb + (i & (C1_RING - 1))));
            return s;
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
        /// The whole word: a program waiting for a child sleeps on its own record, whose low byte may be any tag's.
        uint16_t waitq(unsigned id) const { return word(record(*this, id) + PR_WAITQ); }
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
                take();
                if (t % 4 == 0)
                    sample();
            }
            return cond();
        }
        /// (oodos#222) SPIN (ID 4) has run a round of the scheduler's ticks from now (kernel_rig.h's spun and
        /// SCHED_ROUND), the trace ring sampled as it goes: the span over which a program asleep beside it is watched
        /// staying asleep, in the scheduler's count, not a fixed time. Were the sleeper on the run queue, it would have
        /// had its turn.
        bool spun()
        {
            const uint32_t t0 = cpu_ticks(*this, "SPIN");
            if (run_until([&] { return cpu_ticks(*this, "SPIN") - t0 >= SCHED_ROUND; }))
                return true;
            std::printf("  SPIN not run %u ticks\n", SCHED_ROUND);
            return false;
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
        /// Any switch made for `why` seen in the trace ring's samples.
        bool switched_for(uint8_t why) const
        {
            return std::any_of(seen_sw.begin(), seen_sw.end(), [&](const auto &s) { return std::get<2>(s) == why; });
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
            if (main_screen)
                REQUIRE(rig.type_usb("G"));
            else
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

        /// The console locks and the kernel lock free, once the shells are asleep at their prompts (stepped until
        /// they are: before, a call round the prompt rightly holds the kernel lock), and no record asleep on the
        /// console's waits. ((2.13, oodos#95) Two shells, the main screen's (2) and COM1's (K_PROCS), each with its
        /// terminal's console lock.)
        bool settled()
        {
            for (unsigned i = 0; i < 100 && (state(2) != PS_SLEEP || state(K_PROCS) != PS_SLEEP); ++i)
                rig.run_for(us(50));
            bool ok = true;
            if (const uint16_t c = word(label("cl_own")); c != 0)
            {
                std::printf("  the main screen's console lock held, by %04X\n", c);
                ok = false;
            }
            if (const uint16_t c = com1_lock(); c != 0)
            {
                std::printf("  COM1's console lock held, by %04X\n", c);
                ok = false;
            }
            if (const uint16_t k = word(label("k_lock")); k != 0)
            {
                std::printf("  k_lock is %04X\n", k);
                ok = false;
            }
            for (unsigned id = 1; id <= K_PROCS; ++id)
                if (state(id) == PS_SLEEP && (waitq(id) == WQ_CON || waitq(id) == WQ_CONT || waitq(id) == WQ_C1TX))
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
                take();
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

        // ---- (P6c) the cards' programs ----

        /// CARDW `t`'s go byte, from its "cw T: at go=" line.
        uint32_t go_of(char t, unsigned limit_ms = 30000)
        {
            const std::string name = std::string("cw ") + t;
            if (!run_until([&] { return !addresses(out, name).empty(); }, limit_ms))
            {
                std::printf("  no \"%s: at\" line in:\n%s\n", name.c_str(), out.c_str());
                REQUIRE(false);
            }
            return addresses(out, name).at("go");
        }
        /// CARDW `t`'s line starting `what` ("cw T: what..."), whole, waited for (`limit_ms`): from its first word on.
        std::string cw(char t, const std::string &what, unsigned limit_ms = 30000)
        {
            const std::string tag = std::string("cw ") + t + ": " + what;
            const auto whole = [&] {
                const size_t f = out.find(tag);
                return f != std::string::npos && out.find("\r\n", f) != std::string::npos;
            };
            if (!run_until(whole, limit_ms))
            {
                std::printf("  no line \"%s\" in:\n%s\n", tag.c_str(), out.c_str());
                REQUIRE(false);
            }
            const size_t f = out.find(tag) + tag.size() - what.size();
            return out.substr(f, out.find("\r\n", f) - f);
        }
        bool cw_said(char t, const std::string &what) const
        {
            return out.find(std::string("cw ") + t + ": " + what) != std::string::npos;
        }
        /// The number after `key` ("e=", "h=") in `line`.
        static unsigned field(const std::string &line, const std::string &key)
        {
            const size_t f = line.find(" " + key);
            REQUIRE(f != std::string::npos);
            return static_cast<unsigned>(std::stoul(line.substr(f + 1 + key.size())));
        }
        /// The (ID, wait) pairs seen asleep, IDs 4 to 12, as run_while samples them.
        std::set<std::pair<unsigned, uint8_t>> seen_wq;
        void sample_waits()
        {
            for (unsigned id = 4; id <= 12; ++id)
                if (state(id) == PS_SLEEP)
                    seen_wq.insert({id, waitq(id)});
        }
        bool slept(unsigned id, uint8_t wq) const { return seen_wq.count({id, wq}) != 0; }
        /// Run in steps of 50 us until `cond` holds (`limit_ms` at most), the waits and the trace ring sampled.
        template <typename F> bool run_while(F cond, unsigned limit_ms)
        {
            for (unsigned t = 0; t < limit_ms * 20; ++t)
            {
                if (cond())
                    return true;
                rig.run_for(us(50));
                take();
                sample_waits();
                if (t % 80 == 0)
                    sample();
            }
            return cond();
        }
        uint16_t rec16(unsigned id) const { return static_cast<uint16_t>(record(*this, id)); }
        ooe::emu::DpCard &card(uint8_t module) const
        {
            ooe::emu::DpCard *c = rig.dp_card(module);
            REQUIRE(c != nullptr);
            return *c;
        }
        ooe::emu::SoundFw &fw() const
        {
            auto *s = dynamic_cast<ooe::emu::DpSound *>(&card(SOUND_MODULE));
            REQUIRE(s != nullptr);
            return s->firmware();
        }
        /// The cards' locks and the FLOAD lock free, once the shell is asleep at its prompt (settled()'s too).
        bool cards_free()
        {
            bool ok = settled();
            for (const char *l : {"vd_lk", "sn_lk", "fl_own"})
                if (const uint16_t v = word(label(l)))
                {
                    std::printf("  %s is %04X\n", l, v);
                    ok = false;
                }
            if (const uint8_t b = rig.peek_physical(label("sn_bells")))
            {
                std::printf("  %u bells still counted\n", b);
                ok = false;
            }
            return ok;
        }
    };

    /// How many times `what` is in `o`.
    unsigned count_of(const std::string &o, const std::string &what)
    {
        unsigned n = 0;
        for (size_t f = o.find(what); f != std::string::npos; f = o.find(what, f + what.size()))
            ++n;
        return n;
    }
    /// cardw.c's pat(): byte i of a file its mk makes.
    std::vector<uint8_t> pat(uint32_t n)
    {
        std::vector<uint8_t> v(n);
        for (uint32_t i = 0; i < n; ++i)
            v[i] = static_cast<uint8_t>((i ^ (i >> 8) ^ (i >> 16) ^ 0x5A) & 255);
        return v;
    }
    /// `got` is pat(n); if not, where it parts from it.
    bool is_pat(const std::vector<uint8_t> &got, uint32_t n, const char *what)
    {
        const std::vector<uint8_t> want = pat(n);
        if (got == want)
            return true;
        size_t i = 0;
        while (i < got.size() && i < want.size() && got[i] == want[i])
            ++i;
        std::printf("  %s: %zu bytes of %u, the first %zu right\n", what, got.size(), n, i);
        return false;
    }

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
    // room in the middle of a line without the lock, or the foreground's path cuts into a line. (2.13, oodos#95)
    // On COM1's terminal (its console lock WQ_CONT's), then again on the main screen's, whose lines go to the
    // screen alone, never waiting for room.
    Wait m;
    m.begin("start " + CMD + "LINES.816 A 120\nstart " + CMD + "LINES.816 B 120\nwait 4\nwait 5\n");
    bool room = false, lock = false;
    m.run_until(
        [&] {
            room = room || m.asleep_on(4, WQ_C1TX) || m.asleep_on(5, WQ_C1TX);
            lock = lock || m.asleep_on(4, WQ_CONT) || m.asleep_on(5, WQ_CONT);
            return room && lock;
        },
        60000);
    CHECK(room && lock);
    const std::string o = m.finish();
    std::map<char, unsigned> n;
    unsigned changes = 0;
    CHECK(lines_whole(o, "AB", n, &changes));
    CHECK(n['A'] == 120 && n['B'] == 120);
    std::printf("  the letter changed %u times on COM1\n", changes); // ((oodos#209) reported, not pinned)
    CHECK(changes > 0);
    CHECK(said_line(o, "lines A: done") && said_line(o, "lines B: done"));
    CHECK(m.settled());
    m.on_screen();
    m.begin("start " + CMD + "LINES.816 A 120\nstart " + CMD + "LINES.816 B 120\nwait 4\nwait 5\n");
    m.finish();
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
    std::printf("  %u lines whole on the screen\n", whole); // ((oodos#209) reported, not pinned)
    CHECK(whole > 0);
    CHECK(m.settled());
}

// ---- 2: the foreground's echo beside a background printer -----------------------------------------------------

TEST(beside_a_background_printer_every_foreground_echo_comes_and_none_inside_a_line)
{
    // ECHO in the foreground echoes each key (CON_IN, CON_OUT) while LINES prints in the background without end. Every
    // key's echo comes, and none lands inside one of the printer's lines, 20 keys at seeded intervals: (2.13,
    // oodos#95) on COM1's terminal, typed on COM1 and echoed there, the foreground's character going into its share of
    // COM1's ring at once, without the console lock (in the ring is out: the line's pace, not the kernel's, sends it
    // after the background's bytes before it); then on the main screen's, typed on the USB keyboard and echoed on the
    // screen. (oodos#209) The time each echo took is measured and the slowest reported, not pinned (it was 50 ms,
    // which P6a's kernel, build 30, where the echo waits behind each whole background CON_WRITE, failed). Fails if an
    // echo never comes, or comes inside a line.
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    Wait m(seed);
    double worst = 0;
    const std::string keys = "#$%&*+)?@!<[]^_{}~|(";
    std::string o;
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass == 1)
            m.on_screen();
        m.begin("start " + CMD + "LINES.816 P 0\nrun " + CMD + "ECHO.816\nkill 4\nwait 4\n");
        REQUIRE(m.until("echo: ready\r\n", 30000));
        if (pass == 0) // the printer at work, asleep for room with COM1's console lock held
            REQUIRE(m.run_until([&] { return m.com1_lock() != 0 && m.asleep_on(4, WQ_C1TX); }, 10000));
        else // the printer at work on the screen, none of the keys there yet
            REQUIRE(m.run_until(
                [&] {
                    // ((oodos#207) as the screen is sent it)
                    return m.scr.find(std::string(40, 'P')) != std::string::npos &&
                           m.scr.find_first_of(keys) == std::string::npos;
                },
                10000));
        std::string com1; // (pass 0) what COM1 was sent since the keys began
        for (int k = 0; k < 20; ++k)
        {
            m.rig.run_for(ms(5 + g() % 40));
            const char c = keys[static_cast<size_t>(k)];
            const auto count = [c](const std::string &s) { return std::count(s.begin(), s.end(), c); };
            const auto echoed = [&] {
                if (pass == 1)
                {
                    m.take(); // ((oodos#207) the screen's output so far: a key's echo there once it is sent it)
                    return count(m.scr);
                }
                com1 += m.rig.take_output();
                return count(com1) + count(m.com1_ring());
            };
            const long n0 = echoed();
            const uint64_t c0 = m.rig.cycles();
            if (pass == 0)
                m.rig.type(std::string(1, c));
            else
                REQUIRE(m.rig.type_usb(std::string(1, c)));
            const auto since = [&] { return static_cast<double>(m.rig.cycles() - c0) * 1000.0 / m.rig.cpu_hz(); };
            // (oodos#209) Until the echo is out (5 s of the machine's at most: the failure's stop); the time it took
            // measured and reported, not pinned.
            bool got = false;
            while (!got && since() < 5000)
            {
                m.rig.run_for(us(250));
                got = echoed() > n0;
            }
            const double took = since();
            worst = std::max(worst, took);
            if (!got)
                std::printf("  %s key '%c': its echo not seen after %.1f ms\n", pass ? "USB" : "COM1", c, took);
            CHECK(got);
        }
        if (pass == 0)
        {
            m.out += com1; // (what was taken here is COM1's too)
            m.rig.type(".");
        }
        else
            REQUIRE(m.rig.type_usb("."));
        REQUIRE(m.until("echo: done\r\n", 30000));
        const std::string f = m.finish();
        if (pass == 0)
            o = f;
    }
    std::printf("  the slowest echo: %.1f ms\n", worst);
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

TEST(an_end_while_a_writer_sleeps_for_room_leaves_its_lines_whole)
{
    // The foreground writes 50 lines one at a time, then 50 lines, 10,350 characters, by one CON_WRITE; ended while
    // it sleeps for room in that one: it ends by Break, the next prompt comes, and every line before the "ended" line
    // is whole. Fails if the console lock is left held (the next prompt never comes) or a half line is written.
    // (2.13, oodos#95; it was "Break while a writer sleeps for room") A writer asleep for COM1's room is on COM1's
    // terminal, which has no Break (the USB keyboard's is the main screen's): it is ended by KILL, typed at the main
    // screen's shell, as Break ends one (E_BREAK, PW_BREAK).
    Wait m;
    command(m, "LINES C 100 g 50");
    REQUIRE(m.until(" 0055\r\n", 30000)); // into the long write
    REQUIRE(m.run_until([&] { return m.asleep_on(3, WQ_C1TX); }, 2000));
    REQUIRE(m.rig.type_usb("KILL 3\r"));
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
    REQUIRE(m.spun());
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
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("start " + CMD + "SPIN.816\nrun " + CMD + "DEVT.816 so 2;sync 1;sr 8 1;io 1 0;sync 2;ir 4 1;ic;sc 2\n"
            "run " + CMD + "DEVT.816 so 2;sr 8 1\nrun " + CMD + "DEVT.816 io 1 0;ir 4 1\nkill 4\nwait 4\n");
    const uint32_t go = m.devt_go();
    m.sync(1);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 1);
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_SIORX); }, 2000));
    REQUIRE(m.spun());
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
    REQUIRE(m.spun());
    CHECK(m.asleep_on(5, WQ_INPUT));
    CHECK(m.switched(5, TR_WAIT));
    CHECK(!m.switched(5, TR_YIELD));
    REQUIRE(m.rig.type_usb("Q"));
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

// ---- IN_WAIT (the input group's interface 4: hw/future/input-wait.md) ----------------------------------------

namespace
{
    /// A field of DEVT's line, in hex ("n=1F"), as devt.c writes them.
    unsigned hexf(const std::string &line, const std::string &key)
    {
        const size_t f = line.find(key);
        REQUIRE(f != std::string::npos);
        return static_cast<unsigned>(std::stoul(line.substr(f + key.size()), nullptr, 16));
    }
} // namespace

TEST(in_wait_returns_on_a_key_a_mouse_move_a_button_or_its_time_asleep_meanwhile)
{
    // DEVT (ID 5) beside SPIN (4): IN_WAIT before the open (E_NOTFOUND); with 0 (no wait); with 300 and 50 ms and
    // nothing coming (0 events, at least that long, the time it took said); then with 5 s, ended by a key, a mouse
    // move and a mouse button, each time with the event still queued for IN_READ (read once the USB card's reports
    // have all been read, keys_sent: (oodos#222) at DEVT's sync, where it slept 50 ms, so that the key's release,
    // which may come in a later pass, is read with it); asleep on the input queue
    // meanwhile, switched out by a wait and not a yield. Then Break while it waits. Fails if the call polls, returns
    // early, misses the mouse's interrupt or the key's, or takes the events.
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("start " + CMD + "SPIN.816\nrun " + CMD +
            "DEVT.816 iw 5;io 3 0;iw 0;sync 1;iw 300;iw 50;sync 2;iw 5000;sync 5;ir 8 0;sync 3;iw 5000;sync 6;ir 8 0;"
            "sync 4;iw 5000;sync 7;ir 8 0;iw 60000;ic\nkill 4\nwait 4\n");
    const uint32_t go = m.devt_go();
    CHECK(hexf(m.line("iw: "), "e=") == 4); // E_NOTFOUND: not open
    CHECK(m.line("io: ") == "io: e=0");
    const std::string now = m.line("iw: ");
    CHECK(hexf(now, "e=") == 0);
    CHECK(hexf(now, "n=") == 0);
    // The timeouts, with SPIN beside: asleep, not yielding.
    m.sync(1);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 1);
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_INPUT); }, 2000));
    REQUIRE(m.spun());
    CHECK(m.asleep_on(5, WQ_INPUT));
    for (const unsigned want : {300u, 50u})
    {
        const std::string l = m.line("iw: ");
        CHECK(hexf(l, "e=") == 0);
        CHECK(hexf(l, "n=") == 0);
        const unsigned took = hexf(l, "ms=");
        CHECK(took >= want);
        std::printf("  IN_WAIT %u ms, nothing coming: back after %u ms by TM_MS (beside SPIN)\n", want, took);
    }
    CHECK(m.switched(5, TR_WAIT));
    CHECK(!m.switched(5, TR_YIELD));
    CHECK(m.switched_to(4));
    // A key, a mouse move, a mouse button: each ends the wait at once, its event left for IN_READ.
    struct Wake
    {
        const char *what;
        unsigned kind;
    };
    const Wake wakes[] = {{"a key", 1}, {"a mouse move", 2}, {"a mouse button", 2}};
    for (unsigned i = 0; i < 3; ++i)
    {
        m.sync(2 + i);
        m.rig.poke_physical(go, static_cast<uint8_t>(2 + i));
        REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_INPUT); }, 2000));
        REQUIRE(m.spun());
        CHECK(m.asleep_on(5, WQ_INPUT));
        if (i == 0)
        {
            REQUIRE(m.rig.usb_key(0x04, true)); // A, pressed and let go
            m.rig.usb_key(0x04, false);
        }
        else if (i == 1)
            m.rig.session().usb()->mouse_move(5, -3);
        else
            m.rig.session().usb()->mouse_buttons(1);
        const std::string l = m.line("iw: ");
        CHECK(hexf(l, "e=") == 0);
        CHECK(hexf(l, "n=") >= 1);
        CHECK(hexf(l, "ms=") < 5000);
        std::printf("  IN_WAIT 5,000 ms, %s after about 200: back after %u ms, %u waiting\n", wakes[i].what,
                    hexf(l, "ms="), hexf(l, "n="));
        m.sync(5 + i);
        REQUIRE(keys_sent(m)); // (the key's release read too)
        m.rig.poke_physical(go, static_cast<uint8_t>(5 + i));
        const std::string r = m.line("ir: ");
        CHECK(hexf(r, "n=") >= 1);
        CHECK(hexf(m.line("ev "), "ev ") == wakes[i].kind);
    }
    // Break while it waits.
    REQUIRE(m.run_until([&] { return m.asleep_on(5, WQ_INPUT); }, 5000));
    m.brk();
    REQUIRE(m.until("run: code " + std::to_string(E_BREAK), 5000));
    const std::string o = m.finish();
    CHECK(said_line(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.settled());
}

// ---- P6c (hw/future/p6.md, section 8): the cards --------------------------------------------------------------

// ---- P6c 1: VOP_VSYNC asleep -----------------------------------------------------------------------------------

TEST(vop_vsync_sleeps_on_the_video_cards_event_beside_spin)
{
    // CARDW (ID 5) holding the display waits for 30 vertical blanks (VID_DRAW's VOP_VSYNC) with SPIN (4) beside it:
    // each wait asleep on the card's event (WQ_DPV), switched out by TR_WAIT, SPIN run meanwhile. Fails if dp_wait
    // still polls (on P6b's kernel the drawer never sleeps on the card, and only yields at its calls' ends).
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("start " + CMD + "SPIN.816\nrun " + CMD + "CARDW.816 V vopen;go 1;vsync 30;vclose\nkill 4\nwait 4\n");
    const uint32_t go = m.go_of('V');
    m.cw('V', "sync 1");
    CHECK(Wait::field(m.cw('V', "vopen "), "e=") == 0);
    m.seen_sw.clear();
    m.rig.poke_physical(go, 1);
    unsigned naps = 0;
    bool was = false;
    REQUIRE(m.run_while(
        [&] {
            const bool now = m.asleep_on(5, WQ_DPV);
            naps += now && !was;
            was = now;
            return m.cw_said('V', "vsync ");
        },
        5000));
    const std::string l = m.cw('V', "vsync ");
    CHECK(l == "vsync e=0 n=30");
    std::printf("  the drawer seen asleep on the card's event %u times in 30 blanks\n", naps);
    CHECK(naps >= 10);
    CHECK(m.switched(5, TR_WAIT));
    CHECK(m.switched_to(4));
    CHECK(m.cw('V', "vclose ") == "vclose e=0");
    const std::string o = m.finish();
    CHECK(said_line(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.cards_free());
}

// ---- P6c 2: the FLOADs asleep ----------------------------------------------------------------------------------

TEST(snd_fload_and_vid_fload_sleep_on_their_reads_beside_spin)
{
    // SND_FLOAD of a 96 KB sample, then VID_FLOAD of a 300 KB surface, each by CARDW with SPIN (ID 4: CARDW M's, ended,
    // the first free) beside it: the loader seen asleep on its file's reads (the SD card's transfers, WQ_SD), switched
    // out by TR_WAIT, SPIN run meanwhile; each load's bytes on the card the file's. The files are made first and the
    // volume mounted again, so the loads read the card and not the cache. Fails if a read still polls (P5's fk_poll).
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("mount LW WORK.IMG\nrun " + CMD + "CARDW.816 M mk LW:P6S.BIN 96;mk LW:P6V.BIN 300\numount LW\n"
            "mount LW WORK.IMG\nstart " + CMD + "SPIN.816\nrun " + CMD +
            "CARDW.816 S sopen;go 1;sfl LW:P6S.BIN;go 2;sclose\nrun " + CMD +
            "CARDW.816 V vopen;go 1;vfl LW:P6V.BIN;go 2;vclose\nkill 4\nwait 4\n");
    for (const char t : {'S', 'V'})
    {
        const uint32_t go = m.go_of(t, 120000);
        m.cw(t, "sync 1", 60000);
        m.seen_sw.clear();
        m.seen_wq.clear();
        m.rig.poke_physical(go, 1);
        const std::string what = t == 'S' ? "sfl " : "vfl ";
        REQUIRE(m.run_while([&] { return m.cw_said(t, what); }, 30000));
        const std::string l = m.cw(t, what);
        std::printf("  %s\n", l.c_str());
        CHECK(Wait::field(l, "e=") == 0);
        CHECK(Wait::field(l, "kb=") == (t == 'S' ? 96u : 300u));
        if (t == 'S')
            CHECK(is_pat(m.card(SOUND_MODULE).handle_read(static_cast<uint16_t>(Wait::field(l, "h=")), 0, 96 * 1024),
                         96 * 1024, "the sample"));
        else
            CHECK(is_pat(m.card(VIDEO_MODULE).handle_read(static_cast<uint16_t>(Wait::field(l, "s=")), 0, 640 * 480),
                         640 * 480, "the surface"));
        unsigned id = 0;
        for (const auto &w : m.seen_wq)
            if (w.first != 4 && (w.second == WQ_DMA || w.second == WQ_SD))
                id = w.first;
        REQUIRE(id != 0);
        // (Its pieces' waits are said, not checked: in demand mode a card that takes as fast as the bus gives holds
        // the bus, the CPU stopped, until the piece's terminal count, so dm_wait finds it come and never sleeps.)
        std::printf("  CARDW %c (ID %u): asleep on its reads %s, on its pieces %s\n", t, id,
                    m.slept(id, WQ_SD) ? "yes" : "no", m.slept(id, WQ_DMA) ? "yes" : "no");
        CHECK(m.slept(id, WQ_SD));
        CHECK(m.switched(static_cast<uint8_t>(id), TR_WAIT));
        CHECK(m.switched_to(4));
        m.cw(t, "sync 2");
        m.rig.poke_physical(go, 2);
        CHECK(m.cw(t, t == 'S' ? "sclose " : "vclose ") == (t == 'S' ? "sclose e=0" : "vclose e=0"));
    }
    const std::string o = m.finish();
    CHECK(o.find("cw M: mk e=0\r\ncw M: mk e=0") != std::string::npos);
    CHECK(said_line(o, "umount: error 0"));
    CHECK(said_line(o, "wait: id 4 code " + std::to_string(E_BREAK)));
    CHECK(m.cards_free());
}

// ---- P6c 3: two cards' FLOADs at once --------------------------------------------------------------------------

TEST(two_cards_floads_at_once_each_load_their_own_bytes)
{
    // CARDW V (ID 4: CARDW M's, ended, the first free) fills a 300 KB surface from a file while CARDW S (5) loads a 96 KB sample from another, V let
    // go while S loads (the files made first and the volume mounted again, so both read the card): one waits for the FLOAD
    // lock (WQ_FLOAD) while the other loads, and each card holds its own file's bytes. Fails if fl_buf and fload.s's
    // state are shared without the FLOAD lock.
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("mount LW WORK.IMG\nrun " + CMD + "CARDW.816 M mk LW:P6S.BIN 96;mk LW:P6V.BIN 300\numount LW\n"
            "mount LW WORK.IMG\nstart " + CMD + "CARDW.816 V vopen;go 1;vfl LW:P6V.BIN;go 2;vclose\n"
            "start " + CMD + "CARDW.816 S sopen;go 1;sfl LW:P6S.BIN;go 2;sclose\nwait 4\nwait 5\n");
    const uint32_t gv = m.go_of('V', 120000), gs = m.go_of('S');
    m.cw('V', "sync 1", 60000);
    m.cw('S', "sync 1", 60000);
    m.seen_wq.clear();
    // ((2.13, oodos#95) S let go first, and V once S's load holds the FLOAD lock: V, holding the display, is its
    // terminal's foreground and is run first when woken, so letting both go at once no longer meets them inside
    // their loads together.)
    m.rig.poke_physical(gs, 1);
    REQUIRE(m.run_while([&] { return m.word(m.label("fl_own")) == m.rec16(5); }, 60000));
    m.rig.poke_physical(gv, 1);
    REQUIRE(m.run_while([&] { return m.cw_said('V', "vfl ") && m.cw_said('S', "sfl "); }, 60000));
    const std::string v = m.cw('V', "vfl "), s = m.cw('S', "sfl ");
    std::printf("  %s; %s\n", v.c_str(), s.c_str());
    CHECK(Wait::field(v, "e=") == 0);
    CHECK(Wait::field(s, "e=") == 0);
    CHECK(m.slept(4, WQ_FLOAD) || m.slept(5, WQ_FLOAD));
    CHECK(is_pat(m.card(VIDEO_MODULE).handle_read(static_cast<uint16_t>(Wait::field(v, "s=")), 0, 640 * 480),
                 640 * 480, "the surface"));
    CHECK(is_pat(m.card(SOUND_MODULE).handle_read(static_cast<uint16_t>(Wait::field(s, "h=")), 0, 96 * 1024),
                 96 * 1024, "the sample"));
    m.rig.poke_physical(gv, 2);
    m.rig.poke_physical(gs, 2);
    const std::string o = m.finish();
    CHECK(said_line(o, "wait: id 4 code 0"));
    CHECK(said_line(o, "wait: id 5 code 0"));
    CHECK(m.cards_free());
}

// ---- P6c 4: the bell during a long load ------------------------------------------------------------------------

TEST(the_bell_during_a_long_load_waits_for_nothing_and_rings_after_it)
{
    // CARDW S (ID 4) holds the sound card in a 256 KB SND_FLOAD; CARDW B (5) in the background prints ten lines,
    // each with a BEL. B's lines all come while the load holds the card's lock (the bells counted, none rung, B never
    // asleep on WQ_SOUND), and the bell is heard once the load drops the lock. Fails if BEL waits for the lock, or a
    // pending bell is lost.
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("mount LW WORK.IMG\nstart " + CMD + "CARDW.816 S mk LW:P6B.BIN 256;sopen;go 1;sfl LW:P6B.BIN;sclose\n"
            "start " + CMD + "CARDW.816 B go 1;bell 10\nwait 4\nwait 5\n");
    const uint32_t gs = m.go_of('S'), gb = m.go_of('B');
    m.cw('S', "sync 1", 60000);
    m.cw('B', "sync 1");
    m.rig.poke_physical(gs, 1);
    // The load under way: the card's lock S's, S asleep on its reads or its pieces.
    REQUIRE(m.run_while(
        [&] {
            return m.word(m.label("sn_lk")) == m.rec16(4) && (m.asleep_on(4, WQ_SD) || m.asleep_on(4, WQ_DMA));
        },
        10000));
    m.fw().set_tap(true, ooe::emu::SoundFw::SRC_BEEP);
    m.seen_wq.clear();
    m.rig.poke_physical(gb, 1);
    // ((2.13, oodos#95) B's lines on the screen, in its cells at once: its last bell counted as its CON_WRITE ends.)
    REQUIRE(m.run_while([&] { return m.cw_said('B', "bell 10") && m.rig.peek_physical(m.label("sn_bells")) >= 10; },
                        10000));
    const bool held = m.word(m.label("sn_lk")) == m.rec16(4) && !m.cw_said('S', "sfl ");
    const unsigned counted = m.rig.peek_physical(m.label("sn_bells"));
    std::printf("  B's ten lines out with the load %s, %u bells counted\n", held ? "still under way" : "over", counted);
    CHECK(held);
    CHECK(counted == 10);
    CHECK(!m.slept(5, WQ_SOUND));
    unsigned before = 0;
    for (int16_t x : m.fw().take_tap())
        before = std::max<unsigned>(before, x < 0 ? -x : x);
    CHECK(before < LOUD); // not rung while the load held the card
    const std::string l = m.cw('S', "sfl ", 60000);
    CHECK(Wait::field(l, "e=") == 0);
    // (oodos#209) Until the bell is heard after the load (5 s at most, the failure's stop).
    unsigned after = 0;
    m.run_until(
        [&] {
            for (int16_t x : m.fw().take_tap())
                after = std::max<unsigned>(after, x < 0 ? -x : x);
            return after > LOUD;
        },
        5000);
    m.fw().set_tap(false);
    std::printf("  the bell's loudest: %u before the load ended, %u after\n", before, after);
    CHECK(after > LOUD);
    const std::string o = m.finish();
    for (unsigned k = 1; k <= 10; ++k) // ((oodos#207) as the screen is sent them: the BEL before each CR LF)
        CHECK(said_line(o, "cw B: bell " + std::to_string(k) + "\a"));
    CHECK(m.cards_free());
}

// ---- P6c 5: VID_INFO and SND_INFO while a holder's command waits ---------------------------------------------

TEST(vid_info_and_snd_info_from_a_second_program_wait_for_the_holders_command_and_answer_right)
{
    // CARDW V (ID 4) holds the display waiting for vertical blanks, CARDW S (5) holds the sound card in a 256 KB load;
    // meanwhile CARDW I (6) asks VID_INFO and SND_INFO: each waits for the card's lock (I seen asleep on WQ_VIDEO and
    // WQ_SOUND), then answers right (the card up and held, by 4 and 5), and the holders' commands end right. Fails if
    // dp_cmd, dp_ev or a card's ring is used by two at once (a reply taken by the wrong caller, a holder's wait
    // timed out). Each question is let go only once its holder is seen in its command (V asleep on its vertical
    // blanks, S on its load's reads or pieces), and V and S keep their cards until both are answered, so what each
    // answer says comes by construction, not by a margin of time the code's speed could close.
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("mount LW WORK.IMG\nstart " + CMD + "CARDW.816 V vopen;go 1;vsync 120;go 2;vclose\nstart " + CMD +
            "CARDW.816 S mk LW:P6I.BIN 256;sopen;go 1;sfl LW:P6I.BIN;go 2;sclose\nstart " + CMD +
            "CARDW.816 I go 1;vinfo;go 2;sinfo\nwait 4\nwait 5\nwait 6\n");
    const uint32_t gv = m.go_of('V'), gs = m.go_of('S'), gi = m.go_of('I');
    m.cw('V', "sync 1");
    m.cw('S', "sync 1", 60000);
    m.cw('I', "sync 1");
    m.rig.poke_physical(gv, 1);
    REQUIRE(m.run_while([&] { return m.word(m.label("vd_lk")) == m.rec16(4) && m.asleep_on(4, WQ_DPV); }, 10000));
    m.seen_wq.clear();
    m.rig.poke_physical(gi, 1);
    REQUIRE(m.run_while([&] { return m.cw_said('I', "vinfo "); }, 30000));
    // Then the load, and once it is under way (the card's lock S's, S asleep on its reads or its pieces), SND_INFO.
    m.rig.poke_physical(gs, 1);
    REQUIRE(m.run_while(
        [&] {
            return m.word(m.label("sn_lk")) == m.rec16(5) && (m.asleep_on(5, WQ_SD) || m.asleep_on(5, WQ_DMA));
        },
        10000));
    m.rig.poke_physical(gi, 2);
    REQUIRE(m.run_while([&] { return m.cw_said('I', "sinfo "); }, 30000));
    m.rig.poke_physical(gv, 2); // (the cards given up now, both answers in)
    m.rig.poke_physical(gs, 2);
    const std::string vi = m.cw('I', "vinfo "), si = m.cw('I', "sinfo ");
    std::printf("  %s; %s\n", vi.c_str(), si.c_str());
    CHECK(vi == "vinfo e=0 f=3 o=4");
    CHECK(si == "sinfo e=0 f=3 o=5 id=" + std::to_string(0xA3));
    CHECK(m.slept(6, WQ_VIDEO));
    CHECK(m.slept(6, WQ_SOUND));
    CHECK(m.cw('V', "vsync ", 30000) == "vsync e=0 n=120");
    CHECK(Wait::field(m.cw('S', "sfl ", 60000), "e=") == 0);
    const std::string o = m.finish();
    for (unsigned id = 4; id <= 6; ++id)
        CHECK(said_line(o, "wait: id " + std::to_string(id) + " code 0"));
    CHECK(m.cards_free());
}

// ---- P6c 6: a card's lock handed to its waiter (oodos issue 75) ---------------------------------------------------

TEST(a_card_lock_dropped_between_a_holders_calls_goes_to_the_program_waiting_for_it)
{
    // CARDW V (ID 4) holds the display making VOP_VSYNC calls one after another, and CARDW S (5) the sound card loading
    // a sample from a file by SND_FLOAD and freeing it, again and again, each until the test lets it stop; CARDW I (6)
    // asks VID_INFO, then SND_INFO. Each question is let go once its holder is seen asleep in a call, holding the
    // card's lock, so I waits for the lock (seen asleep on WQ_VIDEO, WQ_SOUND); the holder drops it at the end of that
    // call with I waiting, so it is I's then, and I is answered (the card held, by 4 and 5) while the holder is still
    // at it. SPIN (7) keeps the CPU busy throughout, so a holder woken by its card isn't switched in at once with the
    // switch flag set (as it is when the CPU idles), which would make it give the CPU up as its call returns, before
    // its next. A kernel that lets a holder take its lock again between its calls passes I over until the holder
    // stops: here, never (V and S stop only once both answers are in), so the case fails at its limit. How long I
    // waited is printed.
    Wait m(0, PROGCARD, true); // ((2.13, oodos#95) the main screen's terminal: its devices, its Break)
    m.begin("mount LW WORK.IMG\nstart " + CMD + "CARDW.816 V vopen;go 1;vspin 2;vclose\nstart " + CMD +
            "CARDW.816 S mk LW:P6H.BIN 256;sopen;go 1;sspin LW:P6H.BIN 2;sclose\nstart " + CMD +
            "CARDW.816 I go 1;vinfo;go 2;sinfo\nstart " + CMD + "SPIN.816\nwait 4\nwait 5\nwait 6\nkill 7\nwait 7\n");
    const uint32_t gv = m.go_of('V'), gs = m.go_of('S'), gi = m.go_of('I');
    m.cw('V', "sync 1");
    m.cw('S', "sync 1", 60000);
    m.cw('I', "sync 1");
    m.rig.poke_physical(gv, 1);
    m.rig.poke_physical(gs, 1);
    REQUIRE(m.run_while([&] { return m.word(m.label("vd_lk")) == m.rec16(4) && m.asleep_on(4, WQ_DPV); }, 10000));
    m.seen_wq.clear();
    m.rig.poke_physical(gi, 1);
    const uint64_t tv = m.rig.cycles();
    REQUIRE(m.run_while([&] { return m.cw_said('I', "vinfo "); }, 10000));
    const double vms = static_cast<double>(m.rig.cycles() - tv) * 1000.0 / m.rig.cpu_hz();
    REQUIRE(m.run_while(
        [&] {
            return m.word(m.label("sn_lk")) == m.rec16(5) && (m.asleep_on(5, WQ_SD) || m.asleep_on(5, WQ_DMA));
        },
        10000));
    m.rig.poke_physical(gi, 2);
    const uint64_t ts = m.rig.cycles();
    REQUIRE(m.run_while([&] { return m.cw_said('I', "sinfo "); }, 10000));
    const double sms = static_cast<double>(m.rig.cycles() - ts) * 1000.0 / m.rig.cpu_hz();
    std::printf("  I answered %.1f ms after its VID_INFO was let go, %.1f ms after its SND_INFO\n", vms, sms);
    CHECK(m.slept(6, WQ_VIDEO));
    CHECK(m.slept(6, WQ_SOUND));
    CHECK(!m.cw_said('V', "vspin ") && !m.cw_said('S', "sspin ")); // (the holders still at it)
    m.rig.poke_physical(gv, 2);
    m.rig.poke_physical(gs, 2);
    CHECK(m.cw('I', "vinfo ") == "vinfo e=0 f=3 o=4");
    CHECK(m.cw('I', "sinfo ") == "sinfo e=0 f=3 o=5 id=" + std::to_string(0xA3));
    const std::string vs = m.cw('V', "vspin "), ss = m.cw('S', "sspin ", 60000);
    std::printf("  %s; %s\n", vs.c_str(), ss.c_str());
    CHECK(Wait::field(vs, "e=") == 0);
    CHECK(Wait::field(ss, "e=") == 0);
    const std::string o = m.finish();
    for (unsigned id = 4; id <= 6; ++id)
        CHECK(said_line(o, "wait: id " + std::to_string(id) + " code 0"));
    CHECK(said_line(o, "wait: id 7 code " + std::to_string(E_BREAK)));
    CHECK(m.cards_free());
}

// ---- 7: the stress, P6's form ----------------------------------------------------------------------------------

TEST(the_stress_with_long_lines_and_bells_holds_every_check)
{
    // P5's stress (test_oo2_io) in P6's form: four of P3's STRESS writing long lines (40-239 of their digit, a BEL in
    // one line of four), two COPYT file stresses, LINES with a BEL in every third line, a reader and SPIN, all at
    // once; and (P6c) CARDW V filling a surface from a file twice with vertical blanks between, and CARDW S loading a
    // sample from a file twice, so the cards' locks, the FLOAD lock, the file lock, the console lock and the bell's
    // pending ring are each taken beside the others. Eleven programs beside the shell and the launcher: bank 0's pool
    // holds them from OODOS 2.6 (the file stack 2 KB and the shell's stack 1 KB, hw/future/sched.md, section 8), where
    // before a tenth program's start could find it full (E_NOMEM). Every check held, every console line whole, every
    // load right, every start made, the console lock, the kernel lock, the cards' locks and the FLOAD lock free at the
    // end, nothing asleep on WQ_CON or WQ_C1TX. (The file stress's own checks, fsck among them, are test_oo2_io's.)
    // And P3's (test_oo2_sched's, until it moved here): switches made by the tick and by the waits seen while they ran,
    // and the memory they took all given back, ^T's memory line as it was after a launcher that only said a line.
    // (2.13, oodos#95) Both terminals at once: the launcher on COM1's (its ring and console lock), and CARDW V, which
    // takes the display, typed at the main screen's shell, where the display is. (COM1's shell is one more program in
    // bank 0's pool: with a second launcher, CARDW V's start found it full, E_NOMEM.)
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    Wait m(seed, IOCARD);
    m.begin("say settled\n");
    m.finish();
    const std::string before = m.memory_line();
    REQUIRE(!before.empty());
    const auto copyt = [](const std::string &a) { return CMD + "COPYT.816 " + a; };
    // IDs: COPYT stresses 4-5, STRESS 6-9, LINES 10, the reader 11, SPIN 12, (P6c) CARDW S 13; CARDW V 14, typed at
    // the main screen's shell once COM1's launcher has started the rest.
    std::string script = "mount IO IO.IMG\n";
    for (unsigned i = 1; i <= 2; ++i)
        script += "start " + copyt("stress " + std::to_string(i) + " " + std::to_string(g() % 100000u)) + "\nsleep " +
                  std::to_string(g() % 5) + "\n"; // (a seeded stagger between the starts: the time is the point)
    for (unsigned i = 5; i <= 8; ++i)
        script += "start " + CMD + "STRESS.816 " + std::to_string(i) + " " + std::to_string(g() % 100000u) + " l\n";
    script += "start " + CMD + "LINES.816 S 60 b 3\nstart " + copyt("read IO:/SRC2.BIN 2") + "\nstart " + CMD +
              "SPIN.816\n";
    script += "start " + CMD + "CARDW.816 S mk IO:/P6S.BIN 128;sopen;sfl IO:/P6S.BIN;sfl IO:/P6S.BIN;sclose\n";
    script += "say all started\n";
    for (unsigned id = 4; id <= 13; ++id)
        if (id != 12)
            script += "wait " + std::to_string(id) + "\n";
    // ((oodos#222) IO unmounted once CARDW V has ended, its loads done: the launcher waits at its sync for the test,
    // which sees that, where it slept 5 s.)
    script += "kill 12\nwait 12\nsync 1\numount IO\n";
    m.begin(script);
    REQUIRE(m.until("all started\r\n", 60000));
    REQUIRE(m.rig.type_usb("CARDW V mk IO:/P6V.BIN 300;vopen;vfl IO:/P6V.BIN;vsync 60;vfl IO:/P6V.BIN;vclose\r"));
    bool room = false, lock = false;
    m.run_until(
        [&] {
            for (unsigned id = 4; id <= 12; ++id)
            {
                room = room || m.asleep_on(id, WQ_C1TX);
                lock = lock || m.asleep_on(id, WQ_CONT);
            }
            return room && lock;
        },
        20000);
    CHECK(room && lock);
    REQUIRE(m.run_until(
        [&] {
            return addresses(m.out, "launch").count("go") && m.scr.find("cw V: vclose e=0\r\n") != std::string::npos &&
                   program(m, "CARDW") == 0;
        },
        240000)); // (the ring sampled)
    m.rig.poke_physical(addresses(m.out, "launch").at("go"), 1);
    m.run_until([&] { return m.out.find(DONE, m.seen) != std::string::npos; }, 240000); // (the ring sampled to the end)
    const std::string o = m.finish(240000);
    CHECK(m.switched_for(TR_TICK));
    CHECK(m.switched_for(TR_WAIT));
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
    // (P6c) the cards' programs: every call right, both loads whole each time; and every start made.
    CHECK(said_line(o, "wait: id 13 code 0"));
    CHECK(o.find("start: error") == std::string::npos);
    CHECK(said_line(o, "umount: error 0")); // ((oodos#222) once CARDW V had ended)
    // CARDW V's lines, on the main screen's terminal (kept in its cells while it held the display), and its end with
    // exit code 0 (the shell says nothing for it).
    // ((oodos#207) as the screen's terminal was sent them, its last line whole.)
    REQUIRE(screen_until(m, "cw V: vclose e=0\r\n"));
    const std::string v = m.scr;
    for (const char *l : {"cw V: mk e=0", "cw V: vopen e=0", "cw V: vsync e=0 n=60", "cw V: vclose e=0"})
        CHECK(v.find(l) != std::string::npos);
    CHECK(count_of(v, "cw V: vfl e=0 kb=300 ") == 2);
    CHECK(v.find("CARDW: ") == std::string::npos);
    // And in the terminal's cells, once all is done (settle): written there while CARDW held the display.
    REQUIRE(settle(m));
    const std::string cells = console_text(m.rig);
    for (const char *l : {"cw V: mk e=0", "cw V: vopen e=0", "cw V: vsync e=0 n=60", "cw V: vclose e=0"})
        CHECK(cells.find(l) != std::string::npos);
    CHECK(count_of(cells, "cw V: vfl e=0 kb=300 ") == 2);
    CHECK(cells.find("CARDW: ") == std::string::npos);
    for (const char *l : {"cw S: mk e=0", "cw S: sopen e=0", "cw S: sclose e=0"})
        CHECK(o.find(l) != std::string::npos);
    CHECK(count_of(o, "cw S: sfl e=0 kb=128 ") == 2);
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
    CHECK(m.cards_free());
    CHECK(m.memory_line() == before);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
