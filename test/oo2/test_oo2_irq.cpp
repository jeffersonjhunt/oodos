/**
 * @file test_oo2_irq.cpp
 * @brief OODOS 2.x's S3 on the emulator (hw/future/s3-irq-mem.md): the dispatcher, the time-base, the kernel's
 * memory and process record, with the kernel booted from the test card as S2's test boots it (kernel_rig.h).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The cases: the banner's memory, time-base and process lines, and the record and handler table behind them; the
 * tick's count and the millisecond mirror against the machine's own clock, and ^T's status line agreeing; a
 * spurious IRQ counted while the tick has its handler; an IRQ from a card no driver claimed (the VIA's timer 1,
 * turned on behind the kernel's back) counted, its card silenced and said, the kernel carrying on; and a card the
 * kernel can't silence (ID 4's poll line stuck low, a fault a real board can have) reported and the machine halted.
 * No figure here is incidental: the free memory is the RAM less banks 0, 1 and (P6a) 2, and the pool's is $F800 less
 * the kernel's stack and its handlers' direct page, as s3-irq-mem.md lays them out.
 */

#include "kernel_rig.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace oodos_rig;

namespace
{
        constexpr uint32_t VIA = 0xF86040, VIA_T1CL = VIA + 4, VIA_T1CH = VIA + 5, VIA_ACR = VIA + 0x0B,
                       VIA_IER = VIA + 0x0E;
    // kernel.inc's layouts.
    constexpr unsigned IH_SIZE = 8, IH_DP = 4, IH_DBR = 6, IH_FLAGS = 7, IHF_CLAIMED = 0x80;
    constexpr unsigned PR_LEN = 0, PR_ID = 2, PR_STATE = 3, PR_FLAGS = 5, PR_STACK = 6, PR_STKSZ = 8, PR_DP = 10,
                       PR_NAME = 30, PR_SP = 54;
    constexpr uint8_t OWN_KERNEL = 1;
    constexpr unsigned TICK_MS = 10;

    uint32_t dword(const Rig &rig, uint32_t at)
    {
        return rig.peek_physical(at) | rig.peek_physical(at + 1) << 8 | rig.peek_physical(at + 2) << 16 |
               uint32_t{rig.peek_physical(at + 3)} << 24;
    }
    uint32_t label(const Boot &m, const std::string &name)
    {
        const auto a = m.rig.label_long(name);
        if (!a)
            std::printf("  no label %s\n", name.c_str());
        REQUIRE(a.has_value());
        return *a;
    }
    /// The machine's time since power-on, in ms, by its cycles.
    double machine_ms(const Rig &rig) { return double(rig.cycles()) * 1000.0 / rig.cpu_hz(); }

    /// ^T's status: the milliseconds and ticks it says. Typed, then waited for.
    struct Status
    {
        unsigned long ms = 0, ticks = 0;
        std::string irqs;
    };
    Status status(Boot &m)
    {
        m.rig.take_output();
        m.rig.type("\x14");
        Status s;
        const std::string end = " unclaimed\r\n";
        if (!m.rig.wait_for(end, ms(2000)))
        {
            std::printf("  no status line\n");
            return s;
        }
        const std::string o = m.rig.take_output();
        const size_t at = o.find("Status: up ");
        if (at == std::string::npos)
            return s;
        char *p = nullptr;
        s.ms = std::strtoul(o.c_str() + at + 11, &p, 10);
        if (std::string(p, 5) == " ms, ")
            s.ticks = std::strtoul(p + 5, &p, 10);
        const size_t irq = o.find("IRQs: ", at);
        if (irq != std::string::npos)
            s.irqs = o.substr(irq, o.find(end, irq) + end.size() - irq);
        return s;
    }
} // namespace

// ---- what the banner says, and the state behind it ----------------------------------------------------------------

TEST(the_banner_says_the_memory_free_the_time_base_and_the_kernels_process)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    const std::string k = m.kernel();
    const size_t ram = k.find("RAM: ");
    REQUIRE(ram != std::string::npos);
    const unsigned long kb = std::strtoul(k.c_str() + ram + 5, nullptr, 10);
    // The page allocator: the RAM less bank 0 (the pool and the system area), bank 1 (the kernel) and (P6a) bank 2
    // (its FARBSS, hw/future/p6.md). The pool:
    // $0000-$F7FF less the boot's stack ($F000-$F7FF), the kernel's handlers' direct page, (S4) what was the
    // kernel's stack and is (P2) the file stack, (OODOS 2.6) 8 pages (kernel.inc's OS_KSTACK_PAGES), and (P2) the kernel's
    // process's own kernel stack, (P3) 1 page (K_KSTK_PAGES).
    const std::string mem = "Memory: " + std::to_string(kb - 192) + " KB free; bank 0's pool " +
                            std::to_string(0xF800 - 0x800 - 0x100 - 0x800 - 0x100) + " bytes free\r\n";
    if (k.find(mem) == std::string::npos)
        std::printf("  wanted \"%s\" in:\n%s\n", mem.c_str(), k.c_str());
    CHECK(k.find(mem) != std::string::npos);
    CHECK(k.find("Time: the tick every 10 ms, the millisecond mirror on\r\n") != std::string::npos);
    CHECK(m.rig.screen_text().find("Time: the tick every 10 ms") != std::string::npos);

    // The process record: the kernel's own, (P3) asleep at its console until a key or the next tick (boot.s's
    // kc_wait), or running.
    const uint32_t procs = label(m, "k_procs");
    const auto word = [&](uint32_t a) { return m.word(a); };
    const bool asleep = m.rig.peek_physical(procs + PR_STATE) == 4;
    CHECK((asleep || m.rig.peek_physical(procs + PR_STATE) == 1));
    CHECK(word(label(m, "k_cur")) == (asleep ? 0 : (procs & 0xFFFF)));
    CHECK(word(procs + PR_LEN) >= PR_NAME + 16);
    CHECK(m.rig.peek_physical(procs + PR_ID) == OWN_KERNEL);
    CHECK(m.rig.peek_physical(procs + PR_FLAGS) & 1);
    // Its stack: (P2) its kernel stack, (P3) 256 bytes of the pool, the kernel's (the stack it had until then is the file
    // stack), as the banner says.
    const uint16_t stk = word(procs + PR_STACK);
    CHECK((stk & 0xFF) == 0 && stk < 0xF000 && word(procs + PR_STKSZ) == 0x100 && word(procs + PR_DP) == 0xF900);
    for (unsigned p = stk >> 8; p < (stk + 0x100u) >> 8; ++p)
        CHECK(m.rig.peek_physical(label(m, "b0_own") + p) == OWN_KERNEL);
    char line[80];
    std::snprintf(line, sizeof line, "Process 1: OODOS, its stack $%04X-$%04X, its direct page $F900\r\n", stk,
                  stk + 0xFF);
    CHECK(k.find(line) != std::string::npos);
    const uint16_t s = asleep ? word(procs + PR_SP) : m.rig.regs816().s; // the kernel's thread runs on it
    CHECK(s >= stk && s < stk + 0x100);
    std::string name;
    for (uint32_t a = procs + PR_NAME; m.rig.peek_physical(a); ++a)
        name += static_cast<char>(m.rig.peek_physical(a));
    CHECK(name == "OODOS");

    // The handlers: the tick's (ID $D), from S5 the SD card's (ID 7: a card put in or taken out), and from S4's P9
    // the keys' (kbd.s): the serial card's (ID 6, COM1's input) and the USB card's (ID $B), and from S12e the sound
    // card's (ID $A, its events), and from P5 DMA's (ID 8, channel 0's terminal count: the SD card's transfers by
    // interrupts) registered, and from P6c the video card's (ID 9, its events: dp_wait's sleeps); every other ID
    // the kernel's irq_unclaimed. Each runs on a page of the pool the kernel holds, with the kernel's
    // data bank.
    const uint32_t ih = label(m, "k_irqh"), unclaimed = label(m, "irq_unclaimed");
    const uint16_t idp = word(label(m, "k_idp"));
    CHECK((idp & 0xFF) == 0 && idp < 0xF000);
    CHECK(m.rig.peek_physical(label(m, "b0_own") + (idp >> 8)) == OWN_KERNEL);
    for (unsigned id = 0; id < 15; ++id)
    {
        const uint32_t e = ih + id * IH_SIZE;
        const bool claimed = m.rig.peek_physical(e + IH_FLAGS) & IHF_CLAIMED;
        CHECK(claimed == (id == 0xD || id == 0x7 || id == 0x6 || id == 0xB || id == 0xA || id == 0x8 ||
                         id == 0x9));
        if (id == 0x7)
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "sd_irq"));
        else if (id == 0x8) // (P5)
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "sd_dirq"));
        else if (id == 0x6)
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "ser_irq"));
        else if (id == 0xB)
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "usb_irq"));
        else if (id == 0x9) // (P6c) the video card's events, its interrupt off but while a call sleeps for one
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "vd_irq"));
        else if (id == 0xA) // (S12e) the sound card's events, its interrupt off until a program listens
            CHECK((dword(m.rig, e) & 0xFFFFFF) == label(m, "snd_irq"));
        else if (id != 0xD)
            CHECK((dword(m.rig, e) & 0xFFFFFF) == unclaimed);
        CHECK(word(e + IH_DP) == idp);
        CHECK(m.rig.peek_physical(e + IH_DBR) == 0x01);
    }
}

// ---- the time-base ------------------------------------------------------------------------------------------------

TEST(the_tick_and_the_mirror_keep_the_machines_time)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    const uint32_t mirror = label(m, "k_ms"), ticks = label(m, "k_ticks");
    CHECK(mirror == 0x00FFC4); // the system area's (s3-irq-mem.md)
    const double t0 = machine_ms(m.rig);
    const uint32_t ms0 = dword(m.rig, mirror), tk0 = dword(m.rig, ticks);
    m.rig.run_for(ms(1000));
    const double dt = machine_ms(m.rig) - t0;
    const uint32_t dms = dword(m.rig, mirror) - ms0, dtk = dword(m.rig, ticks) - tk0;
    std::printf("  %.1f ms of the machine's: the mirror %u ms, %u ticks\n", dt, dms, dtk);
    CHECK(std::abs(double(dms) - dt) <= 2.0);              // a write a millisecond
    CHECK(std::abs(double(dtk) - dt / TICK_MS) <= 1.0);    // a tick every 10 ms
    // The mirror is the bridge's count, which started with the machine: its milliseconds since power-on. (Not read
    // from MS0-MS3 here: a read of MS0 latches the rest, and a peek can't.)
    const double since = machine_ms(m.rig), mir = dword(m.rig, mirror);
    if (std::abs(mir - since) > 2.0)
        std::printf("  the mirror %.0f, the machine %.1f ms\n", mir, since);
    CHECK(std::abs(mir - since) <= 2.0);
    CHECK(m.rig.peek_physical(label(m, "t_flags")) & 0x80); // and the kernel reads it

    // ^T says the same: its milliseconds and ticks move together.
    const Status a = status(m);
    m.rig.run_for(ms(500));
    const Status b = status(m);
    REQUIRE(a.ms && b.ms);
    const double dsm = double(b.ms - a.ms), dst = double(b.ticks - a.ticks);
    std::printf("  ^T: %lu ms, %lu ticks; then %lu ms, %lu ticks\n", a.ms, a.ticks, b.ms, b.ticks);
    CHECK(dsm >= 500);
    CHECK(std::abs(dst - dsm / TICK_MS) <= 1.0);
    CHECK(a.irqs == "IRQs: 0 spurious, 0 unclaimed\r\n");
}

// ---- interrupts ---------------------------------------------------------------------------------------------------

TEST(a_spurious_irq_is_counted_while_the_tick_has_its_handler)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    const uint32_t spurious = label(m, "k_spurious"), ticks = label(m, "k_ticks");
    REQUIRE(m.rig.peek_physical(label(m, "k_irqh") + 0xD * IH_SIZE + IH_FLAGS) & IHF_CLAIMED);
    CHECK(m.word(spurious) == 0);
    const uint32_t tk0 = dword(m.rig, ticks);
    REQUIRE(m.rig.spurious_irq()); // the test API's: /IRQ with no card in the poll
    m.rig.run_for(ms(50));
    CHECK(!m.rig.irq_held());
    CHECK(m.word(spurious) == 1);
    CHECK(dword(m.rig, ticks) - tk0 >= 4); // the tick's handler still served
    CHECK(m.word(label(m, "k_unc_total")) == 0);
    const Status s = status(m);
    CHECK(s.irqs == "IRQs: 1 spurious, 0 unclaimed\r\n");
    CHECK(!m.rig.stopped());
    CHECK(!m.said_after(IDLE, "OODOS: "));
}

TEST(an_irq_from_a_card_with_no_driver_is_counted_its_card_silenced_and_said)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    const uint32_t ticks = label(m, "k_ticks"), unc = label(m, "k_unclaimed");
    // The VIA's timer 1, one-shot, its interrupt on: the serial card (ID 6) interrupts, and no driver serves the VIA
    // (S4's P9: COM1's handler has the ID, finds COM1 empty, and treats it as irq_unclaimed would).
    REQUIRE(m.rig.dep(VIA_ACR, 0x00));
    REQUIRE(m.rig.dep(VIA_T1CL, 0x00));
    REQUIRE(m.rig.dep(VIA_IER, 0xC0)); // set: timer 1
    REQUIRE(m.rig.dep(VIA_T1CH, 0x04)); // started
    REQUIRE(m.until("OODOS: an IRQ with no driver, from module 6; its card silenced\r\n"));
    CHECK(m.word(unc + 6 * 2) == 1);
    CHECK(m.word(label(m, "k_unc_total")) == 1);
    CHECK((m.rig.peek_cpu(VIA_IER) & 0x7F) == 0); // the kernel turned the VIA's interrupts off
    // And on: the tick served, COM1 echoed, the count said by ^T.
    const uint32_t tk0 = dword(m.rig, ticks);
    m.rig.type("still here\r");
    REQUIRE(m.until("still here\r\n"));
    CHECK(dword(m.rig, ticks) > tk0);
    const Status s = status(m);
    CHECK(s.irqs == "IRQs: 0 spurious, 1 unclaimed\r\n");
    CHECK(m.word(unc + 6 * 2) == 1); // once: silenced, it came no more
    CHECK(!m.rig.stopped());
    CHECK(m.rig.regs816().pbr == 0x01);
}

TEST(a_card_the_kernel_cant_silence_is_reported_and_the_machine_halts)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    // ID 4's line in the bridge's poll stuck low (a fault a real board can have): the next interrupt, the tick's,
    // is vectored to entry 4, which has no card the kernel knows, so nothing it writes lets the line go.
    REQUIRE(m.rig.fault_poll_low(4));
    REQUIRE(m.until("; halted\r\n"));
    const std::string k = m.kernel();
    CHECK(k.find("\r\nOODOS: an IRQ with no driver, from module 4 at 01:") != std::string::npos);
    CHECK(k.find(": not silenced; halted\r\n") != std::string::npos);
    CHECK(m.word(label(m, "k_unclaimed") + 4 * 2) == 1);
    m.rig.run_for(ms(10));
    CHECK(m.rig.stopped());
    CHECK(m.rig.screen_text().find(": not silenced; halted") != std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
