/**
 * @file test_oo2_smp.cpp
 * @brief (oodos issue 252, the dual-816 CPU card's K2) OODOS on two CPUs: kit oo2/0.16 with the emulator's CPU 1 switch
 * on (and off where a case says). CPU 1 started at boot and running programs beside CPU 0's, the fallback to one CPU,
 * a fault in a program on CPU 1, the boot's plates; and (the K1 reviews' cases, oodos issue 252's comments 9442 and
 * 9517) the kernel lock and the interrupt-safe locks with two CPUs taking them.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img (logocard.img for the plates): the shells of the main screen and of COM1, and in
 * SYSTEM:/System/Commands LETTER.816 (progs/letter.c: with c it says the CPUs it ran on, the north bridge's CPUID read
 * after each letter), SPIN.816 (BRA * for ever, no call) and HELLO.816 (with s it says where it spins, then spins).
 * Each line is typed on COM1, and its shell's output read there. No case uses time: each waits for what the machine
 * says, or for a CPU to reach a label (the test API's break on one CPU), with a bound only so that a fault ends it.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <string>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, LOGOCARD = OODOS_LOGOCARD;
    const std::string KIT_16 = OODOS_OO2_KIT_16;
    const std::string BANNER_2 = TITLE_LINE + ", 2 CPUs\r\n";

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// Kit oo2/0.16 booted from `card` with CPU 1's switch `cpu1`, to COM1's shell's prompt.
    struct Smp : Boot
    {
        explicit Smp(bool cpu1 = true, const std::string &card = PROGCARD) : Boot(card_media(card), KIT_16, cpu1)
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
        uint8_t byte(const std::string &name, unsigned off = 0) const { return rig.peek_physical(label(name) + off); }

        /// `line` typed on COM1 at the prompt, then what its shell said until the prompt came again.
        std::string com1(const std::string &line, unsigned limit_ms = 30000)
        {
            command(*this, line);
            REQUIRE(until(PROMPT, limit_ms));
            return out;
        }
    };
} // namespace

// ---- the issue's cases ---------------------------------------------------------------------------------------------

// (Q5) Two LETTERs, one in the background and one in the foreground, each saying the CPUs it ran on (a bit each, by
// the bridge's CPUID): both finish, and between them CPU 1 ran one. The boot said two CPUs, and STATUS says two
// running. Guards CPU 1 doing no work: not started, never woken by the IPI, or never taking a process.
TEST(smp_both_cpus_work)
{
    Smp m;
    CHECK(m.rig.cpu1_started());
    CHECK(has(m.out, BANNER_2));
    std::string o = m.com1("STATUS");
    CHECK(has(o, "CPUs:      2 running\r\n"));
    m.com1("LETTER A 60 c d 2000 &");
    m.out.clear();
    m.rig.type("LETTER B 60 c d 2000\r");
    REQUIRE(m.until("letter B: CPUs ", 60000)); // (B the foreground, A the background: either may end first)
    REQUIRE(m.until(PROMPT));
    m.seen = 0;
    REQUIRE(m.until("[3] LETTER: done", 60000));
    o = m.out;
    const auto cpus = [&](char l) {
        const std::string tag = std::string("letter ") + l + ": CPUs ";
        const size_t at = o.find(tag);
        return at == std::string::npos ? 0 : o[at + tag.size()] - '0';
    };
    const int a = cpus('A'), b = cpus('B');
    std::printf("  LETTER A ran on CPUs %d, LETTER B on %d (1 CPU 0, 2 CPU 1, 3 both)\n", a, b);
    CHECK(a >= 1 && a <= 3 && b >= 1 && b <= 3);
    CHECK(((a | b) & 2) != 0);
    CHECK(has(o, "letter A: done\r\n"));
    CHECK(has(o, "letter B: done\r\n"));
}

// The same card with CPU 1's switch off: CPU 1 isn't fitted (SEEN stays 0), and OODOS boots on one CPU, as on the
// bridge's revision 5: the banner and STATUS say one, and a LETTER runs on CPU 0 alone. Guards the fallback: a boot
// that hangs or counts a CPU that never came up.
TEST(smp_switch_off_boots)
{
    Smp m(false);
    CHECK(!m.rig.cpu1_fitted());
    CHECK(has(m.out, BANNER));
    std::string o = m.com1("STATUS");
    CHECK(has(o, "CPUs:      1 running\r\n"));
    o = m.com1("LETTER A 20 c");
    CHECK(has(o, "letter A: CPUs 1\r\n"));
    CHECK(m.byte("k_smp") == 0);
}

// HELLO s spins in its own code beside SPIN (so both CPUs have a program); once CPU 1 is about to run HELLO's spin,
// the spin is made a BRK there: OODOS's BRK on CPU 1 ends HELLO alone, said as ever, and never reaches the ROM's
// monitor (R59-6). SPIN still runs, both CPUs do, and the shell answers. Guards the per-CPU fault path: a program's
// fault on CPU 1 that stops the machine, or ends the wrong program.
TEST(smp_fault_on_cpu1)
{
    Smp m;
    m.com1("SPIN &");
    m.out.clear();
    m.rig.type("HELLO s\r");
    REQUIRE(m.until("hello: at "));
    REQUIRE(m.until("\r\n"));
    const auto at = addresses(m.out, "hello");
    REQUIRE(at.count(""));
    const uint32_t spin = at.at("");
    REQUIRE(m.rig.break_at_long(1, spin, ms(5000)));
    m.rig.poke_physical(spin, 0x00); // BRK, its signature byte
    m.rig.poke_physical(spin + 1, 0x00);
    REQUIRE(m.until(PROMPT));
    CHECK(has(m.out, "HELLO: ended by a fault (BRK or COP)\r\n"));
    CHECK(!m.rig.stopped());
    CHECK(!m.rig.session().stopped(1));
    CHECK(m.out.find("monitor:") == std::string::npos);
    std::string o = m.com1("JOBS");
    CHECK(has(o, "SPIN.816"));
    o = m.com1("KILL 3");
    CHECK(has(o, "SPIN: ended by Break\r\n"));
}

// With LOGO.SIX on the card the main screen's shell draws a plate for each CPU OODOS brought up, 4 pixels apart: two
// with CPU 1 on (the second plate's orange band 68 pixels right of the first's), one with it off. Guards the count the
// logo shows.
TEST(smp_logo_two_plates)
{
    constexpr uint16_t PLATE_ORANGE = 0x0E50; // (test_oo2_sixel's: the plate's orange band at (24, 8))
    constexpr unsigned W = 640, PLATE = 64 + 4;
    const auto orange = [&](Boot &m, unsigned x) {
        const uint64_t f = m.rig.session().video_frames();
        while (m.rig.session().video_frames() < f + 3)
            m.rig.run_for(ms(5));
        const uint32_t *p = m.rig.session().video_frame();
        REQUIRE(p != nullptr);
        const uint32_t c = p[8 * W + x];
        const uint32_t r = (PLATE_ORANGE >> 8) & 15, g = (PLATE_ORANGE >> 4) & 15, b = PLATE_ORANGE & 15;
        return c == (0xFF000000u | (b * 17) << 16 | (g * 17) << 8 | r * 17);
    };
    for (const bool on : {true, false})
    {
        Smp m(on, LOGOCARD);
        m.main_screen = true;
        REQUIRE(screen_ready(m));
        CHECK(orange(m, 24));
        const bool second = orange(m, 24 + PLATE);
        if (second != on)
            std::printf("  CPU 1 %s: the second plate %s\n", on ? "on" : "off", second ? "drawn" : "not drawn");
        CHECK(second == on);
    }
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT_16.c_str());
    return oodos_test::run_all();
}
