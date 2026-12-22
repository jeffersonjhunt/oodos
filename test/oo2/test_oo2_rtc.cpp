/**
 * @file test_oo2_rtc.cpp
 * @brief OODOS 2.x's real-time clock on the emulator (hw/future/s-rtc.md): the kernel's time of day from the
 * DS3231 behind the north bridge, kept by the millisecond mirror between reads, the banner's line, and group $00's
 * OS_TIME_GET and OS_TIME_SET, through progs/clk.s.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The kit's DS3231 starts at the host's clock, so each case sets it first (Session::set_rtc_time, the test API's) or
 * stops it (lose_clock: OSF), before the boot; the chip's own time, read back from the model (chip_ms), is what the
 * kernel's is held against. clk.s, a .816 the shell runs as CLK (build 9: until then an OO2P image a debugging
 * kernel's ^R started), says where its variables are, waits for `go`, makes the call `op` names with its block `tm`,
 * and leaves A and the carry for the test, as S5's blkt.s does. The cases: the time read matches the chip's, in the banner and by
 * OS_TIME_GET; set and read back (a month's end, a leap day, the 22nd century's bit), and the bad ones refused; a LOST
 * clock (the banner, E_NOTIME, then set); the mirror keeping the time between the RTC's reads; a bridge that never
 * answers. The codes are os.h's; no figure is incidental: bounds are the machine's own times.
 */

#include "kernel_rig.h"

#include "os.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    enum Op : uint16_t
    {
        GET,
        SET,
        EXIT
    };

    struct Tm
    {
        unsigned len{12}, year{0}, month{0}, day{0}, hour{0}, minute{0}, second{0}, weekday{0}, ms{0};
        int64_t at() const { return ms_of(year, month, day, hour, minute, second, ms); }
        std::string str() const
        {
            char b[64];
            std::snprintf(b, sizeof b, "%04u-%02u-%02u %02u:%02u:%02u.%03u (day %u)", year, month, day, hour, minute,
                          second, ms, weekday);
            return b;
        }
    };

    struct Result
    {
        bool carry;
        uint16_t a;
        Tm tm;
        std::vector<uint8_t> raw; // the block and the 4 bytes after it, as the call left them
    };

    /// (oodos#207) The bank of the code of the live program named `name` (its record's PR_ENTRY, kernel.inc's): where
    /// the CPU is while it runs its own code. (Its data, and so the addresses it says, may be in another bank.)
    uint8_t code_bank(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_STATE = 3, PR_ENTRY = 20, PR_NAME = 30, PS_FREE = 0, PS_ZOMBIE = 5;
        for (unsigned id = 1; id <= 32; ++id)
        {
            const uint32_t r = record(m, id);
            const unsigned st = m.rig.peek_physical(r + PR_STATE);
            std::string n;
            for (unsigned i = 0; i < name.size(); ++i)
                n += static_cast<char>(m.rig.peek_physical(r + PR_NAME + i));
            if (st != PS_FREE && st != PS_ZOMBIE && n == name)
                return m.rig.peek_physical(r + PR_ENTRY + 2);
        }
        std::printf("  no live program %s\n", name.c_str());
        REQUIRE(false);
        return 0;
    }

    /// The kit booted to the shell's prompt, the clock set to `at` first (or LOST, with `at` null), CLK ready to
    /// start.
    struct Clk : Boot
    {
        std::map<std::string, uint32_t> prog; // CLK's variables, where it said they are

        explicit Clk(const RtcTime *at, unsigned ms = 0) : Boot(card_media(PROGCARD))
        {
            if (at)
                set_clock(rig, *at, ms);
            else
                lose_clock(rig);
            REQUIRE(prompt(*this));
        }
        uint32_t p(const std::string &name) const
        {
            const auto a = prog.find(name);
            if (a == prog.end())
                std::printf("  CLK didn't say where %s is\n", name.c_str());
            REQUIRE(a != prog.end());
            return a->second;
        }
        void start()
        {
            prog = start_at(*this, "CLK", "clk");
            // (oodos#207) Until CLK spins in its own code, waiting for `go`, not a fixed time.
            const uint8_t code = code_bank(*this, "CLK");
            REQUIRE(run_until(*this, [&] { return rig.regs816().pbr == code; }, 5000));
        }
        uint16_t pw(const std::string &name) const { return word(p(name)); }
        /// The call `op` with the block `in` (its length word as given), the block's 16 bytes first filled with $EE.
        Result call(Op op, const Tm &in = Tm{})
        {
            std::vector<uint8_t> b(16, 0xEE);
            b[0] = static_cast<uint8_t>(in.len);
            b[1] = static_cast<uint8_t>(in.len >> 8);
            b[2] = static_cast<uint8_t>(in.year);
            b[3] = static_cast<uint8_t>(in.year >> 8);
            b[4] = static_cast<uint8_t>(in.month);
            b[5] = static_cast<uint8_t>(in.day);
            b[6] = static_cast<uint8_t>(in.hour);
            b[7] = static_cast<uint8_t>(in.minute);
            b[8] = static_cast<uint8_t>(in.second);
            rig.write_physical(p("tm"), b);
            rig.write_physical(p("op"), {static_cast<uint8_t>(op), 0});
            rig.write_physical(p("go"), {1, 0});
            for (unsigned t = 0; pw("go") != 0; ++t)
            {
                if (t == 5000)
                {
                    std::printf("  op %u didn't come back in 5 s\n", op);
                    REQUIRE(false);
                }
                rig.run_for(ms(1));
            }
            Result r{pw("resc") != 0, pw("res"), {}, rig.read_physical(p("tm"), 16, false)};
            const auto &o = r.raw;
            r.tm = Tm{static_cast<unsigned>(o[0] | o[1] << 8), static_cast<unsigned>(o[2] | o[3] << 8), o[4], o[5],
                      o[6], o[7], o[8], o[9], static_cast<unsigned>(o[10] | o[11] << 8)};
            return r;
        }
        /// OS_TIME_GET, and the chip's time just after it: what it read must be at most a few ms behind (the test's
        /// own steps are 1 ms) and never ahead.
        Tm get_near_chip()
        {
            const Result r = call(GET);
            const int64_t chip = chip_ms(rig);
            if (r.carry || r.tm.at() > chip || chip - r.tm.at() > 5)
                std::printf("  OS_TIME_GET: carry %d A %u, %s; the chip %lld ms later\n", r.carry, r.a,
                            r.tm.str().c_str(), static_cast<long long>(chip - r.tm.at()));
            CHECK(!r.carry && r.a == 0);
            CHECK(r.tm.at() <= chip && chip - r.tm.at() <= 5);
            return r.tm;
        }
    };

    /// The banner's clock line, "Clock: ...", without its CR LF.
    std::string clock_line(const Boot &b)
    {
        const std::string k = b.kernel();
        const size_t at = k.find("Clock: ");
        if (at == std::string::npos)
            return "";
        return k.substr(at, k.find("\r\n", at) - at);
    }
} // namespace

// ---- reading -------------------------------------------------------------------------------------------------------

TEST(the_banner_and_os_time_get_give_the_rtcs_time)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6}; // a Friday
    Clk m(&t0, 250);
    const int64_t set = ms_of(2026, 12, 4, 13, 45, 20, 250);
    // The banner: the date and time when it was printed, between the set and now, to the second.
    const std::string line = clock_line(m);
    unsigned y, mo, d, h, mi, s;
    REQUIRE(std::sscanf(line.c_str(), "Clock: %4u-%2u-%2u %2u:%2u:%2u", &y, &mo, &d, &h, &mi, &s) == 6);
    CHECK(line.size() == std::string("Clock: 2026-12-04 13:45:20").size());
    const int64_t said = ms_of(y, mo, d, h, mi, s, 0);
    CHECK(said >= set - 1000 && said <= chip_ms(m.rig));
    // The screen says it too.
    CHECK(m.rig.screen_text().find(line.substr(0, 18)) != std::string::npos);

    m.start();
    const Tm a = m.get_near_chip();
    CHECK(a.len == 12);
    CHECK(a.weekday == weekday(a.year, a.month, a.day));
    // Nothing past the block's 12 bytes written.
    const Result r = m.call(GET);
    CHECK(std::vector<uint8_t>(r.raw.begin() + 12, r.raw.end()) == std::vector<uint8_t>(4, 0xEE));
    // Later, still the chip's: two seconds on, by the machine's time.
    m.rig.run_for(ms(2000));
    const Tm b = m.get_near_chip();
    CHECK(b.at() - a.at() >= 2000);
}

TEST(os_time_get_refuses_a_block_too_short_and_writes_nothing)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Clk m(&t0);
    m.start();
    Tm in;
    in.len = 11;
    const Result r = m.call(GET, in);
    CHECK(r.carry && r.a == E_BADARG);
    CHECK(r.tm.len == 11 && r.raw[2] == 0 && r.raw[4] == 0); // (call() wrote 0s there; they stay)
}

// ---- setting ------------------------------------------------------------------------------------------------------

TEST(os_time_set_sets_the_ds3231_and_the_time_reads_back_and_runs_over_a_months_end)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Clk m(&t0);
    m.start();
    Tm s;
    s.year = 2031;
    s.month = 2;
    s.day = 28;
    s.hour = 23;
    s.minute = 59;
    s.second = 58;
    const unsigned sets = rtc_chip(m.rig).sets();
    const Result r = m.call(SET, s);
    CHECK(!r.carry && r.a == 0);
    // The chip has it, its second started at the set, with the day of the week worked out (2031-02-28 a Friday).
    ooe::emu::Ds3231 &c = rtc_chip(m.rig);
    CHECK(c.sets() > sets); // (each register written counts)
    const RtcTime ct = c.time();
    CHECK(ct.year == 2031 && ct.month == 2 && ct.date == 28 && ct.hour == 23 && ct.minute == 59 && ct.second == 58);
    CHECK(ct.day == weekday(2031, 2, 28));
    // Read back: the same, and three seconds on, March the 1st.
    const Tm a = m.get_near_chip();
    CHECK(a.year == 2031 && a.month == 2 && a.day == 28 && a.second == 58);
    m.rig.run_for(ms(3000));
    const Tm b = m.get_near_chip();
    CHECK(b.year == 2031 && b.month == 3 && b.day == 1 && b.hour == 0 && b.minute == 0 && b.second == 1);
    CHECK(b.weekday == weekday(2031, 3, 1));
}

TEST(a_leap_day_and_the_22nd_century_are_set_and_read_back)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Clk m(&t0);
    m.start();
    Tm s;
    s.year = 2032;
    s.month = 2;
    s.day = 28;
    s.hour = 23;
    s.minute = 59;
    s.second = 59;
    REQUIRE(!m.call(SET, s).carry);
    m.rig.run_for(ms(1500));
    const Tm a = m.get_near_chip();
    CHECK(a.year == 2032 && a.month == 2 && a.day == 29 && a.hour == 0 && a.second == 0);
    // 2150: the DS3231's century bit; read back as 2150.
    s.year = 2150;
    s.month = 6;
    s.day = 15;
    s.hour = 12;
    s.minute = 0;
    s.second = 0;
    REQUIRE(!m.call(SET, s).carry);
    CHECK((rtc_chip(m.rig).read(ooe::emu::Ds3231::MONTH) & ooe::emu::Ds3231::CENTURY) != 0);
    CHECK(rtc_chip(m.rig).time().year == 2150);
    const Tm b = m.get_near_chip();
    CHECK(b.year == 2150 && b.month == 6 && b.day == 15 && b.hour == 12);
}

TEST(os_time_set_refuses_a_time_out_of_range_and_leaves_the_clock_alone)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Clk m(&t0);
    m.start();
    const unsigned sets = rtc_chip(m.rig).sets();
    Tm good;
    good.year = 2030;
    good.month = 1;
    good.day = 1;
    struct Bad
    {
        const char *what;
        Tm tm;
    };
    std::vector<Bad> bad;
    auto with = [&](const char *what, auto f) {
        Tm t = good;
        f(t);
        bad.push_back({what, t});
    };
    with("short", [](Tm &t) { t.len = 11; });
    with("1999", [](Tm &t) { t.year = 1999; });
    with("2200", [](Tm &t) { t.year = 2200; });
    with("month 0", [](Tm &t) { t.month = 0; });
    with("month 13", [](Tm &t) { t.month = 13; });
    with("day 0", [](Tm &t) { t.day = 0; });
    with("31 April", [](Tm &t) { t.month = 4; t.day = 31; });
    with("29 Feb 2031", [](Tm &t) { t.year = 2031; t.month = 2; t.day = 29; });
    with("hour 24", [](Tm &t) { t.hour = 24; });
    with("minute 60", [](Tm &t) { t.minute = 60; });
    with("second 60", [](Tm &t) { t.second = 60; });
    for (const Bad &b : bad)
    {
        const Result r = m.call(SET, b.tm);
        if (!r.carry || r.a != E_BADARG)
            std::printf("  %s: carry %d A %u\n", b.what, r.carry, r.a);
        CHECK(r.carry && r.a == E_BADARG);
    }
    CHECK(rtc_chip(m.rig).sets() == sets);
    // And the edges that are good: 2000-01-01 00:00:00, 2199-12-31 23:59:59 and 2032-02-29.
    for (const Tm &t : {Tm{12, 2000, 1, 1, 0, 0, 0}, Tm{12, 2199, 12, 31, 23, 59, 59}, Tm{12, 2032, 2, 29, 9, 30, 0}})
    {
        const Result r = m.call(SET, t);
        CHECK(!r.carry && r.a == 0);
        const RtcTime ct = rtc_chip(m.rig).time();
        CHECK(ct.year == t.year && ct.month == t.month && ct.date == t.day && ct.second == t.second);
        CHECK(ct.day == weekday(t.year, t.month, t.day));
    }
}

// ---- LOST ----------------------------------------------------------------------------------------------------------

TEST(a_lost_clock_is_said_gives_e_notime_until_set_and_set_clears_lost)
{
    Clk m(nullptr);
    CHECK(clock_line(m) == "Clock: not set (the DS3231 lost its time): files are dated 0 until a program sets it");
    m.start();
    const Result r = m.call(GET);
    CHECK(r.carry && r.a == E_NOTIME);
    CHECK(r.tm.year == 0 && r.raw[4] == 0); // nothing written
    Tm s;
    s.year = 2027;
    s.month = 7;
    s.day = 4;
    s.hour = 9;
    s.minute = 15;
    s.second = 0;
    const Result set = m.call(SET, s);
    CHECK(!set.carry && set.a == 0);
    CHECK((rtc_chip(m.rig).read(ooe::emu::Ds3231::STATUS) & ooe::emu::Ds3231::OSF) == 0);
    const Tm a = m.get_near_chip();
    CHECK(a.year == 2027 && a.month == 7 && a.day == 4 && a.hour == 9 && a.minute == 15);
}

// ---- the mirror between reads --------------------------------------------------------------------------------------

TEST(the_millisecond_mirror_keeps_the_time_between_the_rtcs_reads)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Clk m(&t0);
    m.start();
    const Tm a = m.get_near_chip(); // (an anchor read now or lately: up to a minute old)
    // The chip moved an hour on behind the kernel's back: the kernel's time is its anchor's and the mirror's, so it
    // doesn't see it until it reads the RTC again (a minute after its anchor at most: s-rtc.md's P2).
    const RtcTime later{2026, 12, 4, 14, 45, 20, 6};
    set_clock(m.rig, later, 0);
    m.rig.run_for(ms(300));
    const Result r = m.call(GET);
    REQUIRE(!r.carry);
    const int64_t moved = r.tm.at() - a.at();
    if (moved < 300 || moved > 310)
        std::printf("  the kernel's time moved %lld ms in 300\n", static_cast<long long>(moved));
    CHECK(moved >= 300 && moved <= 310);
    // A minute later the kernel has read the RTC again: the chip's time.
    m.rig.run_for(ms(61000));
    const Tm b = m.get_near_chip();
    CHECK(b.hour == 14);
}

// ---- a bridge that doesn't answer ----------------------------------------------------------------------------------

TEST(a_clock_whose_bridge_stays_busy_is_said_and_gives_no_time)
{
    const RtcTime t0{2026, 12, 4, 13, 45, 20, 6};
    Boot m;
    set_clock(m.rig, t0);
    const auto f = m.rig.fault_rtc_busy();
    REQUIRE(f != 0);
    REQUIRE(m.until(IDLE));
    CHECK(clock_line(m) == "Clock: the DS3231 doesn't answer (the bridge stays BUSY): files are dated 0");
}

int main()
{
    return oodos_test::run_all();
}
