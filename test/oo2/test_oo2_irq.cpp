/**
 * @file test_oo2_irq.cpp
 * @brief OODOS 2.x's S3 on the emulator (hw/future/s3-irq-mem.md): the dispatcher, the time-base, the kernel's
 * memory and process record, with the kernel booted from the test card as S2's test boots it (kernel_rig.h).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The cases: the banner's memory, time-base and process lines, and the record and handler table behind them; the
 * tick's count and the millisecond mirror against the machine's own clock, and ^T's status line agreeing; a
 * (oodos issue 251) the kernel's time from the bridge's latched MS0-MS3 on the north bridge's revision 6; a
 * spurious IRQ counted while the tick has its handler; an IRQ from a card no driver claimed (the VIA's timer 1,
 * turned on behind the kernel's back) counted, its card silenced and said, the kernel carrying on; and a card the
 * kernel can't silence (ID 4's poll line stuck low, a fault a real board can have) reported and the machine halted.
 * No figure here is incidental: the free memory is the RAM less banks 0, 1 and (P6a) 2, and the pool's is $F800 less
 * the kernel's stack and its handlers' direct page, as s3-irq-mem.md lays them out.
 */

#include "kernel_rig.h"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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
    // (its FARBSS, hw/future/p6.md). The pool's bytes free are said; how many is the kernel's layout of bank 0, not
    // checked here.
    const std::string mem = "Memory: " + std::to_string(kb - 192) + " KB free; bank 0's pool ";
    const size_t at = k.find(mem);
    const bool said = at != std::string::npos && std::isdigit(static_cast<unsigned char>(k[at + mem.size()])) &&
                      k.find(" bytes free\r\n", at) == k.find_first_not_of("0123456789", at + mem.size());
    if (!said)
        std::printf("  wanted \"%s<n> bytes free\" in:\n%s\n", mem.c_str(), k.c_str());
    CHECK(said);
    CHECK(k.find("Time: the tick every 10 ms, the millisecond mirror on\r\n") != std::string::npos);
    CHECK(m.rig.screen_text().find("Time: the tick every 10 ms") != std::string::npos);

    // The process record: the kernel's own, its fixed fields. Whether it is asleep or running at this moment, and where
    // its stack pointer is, depend on timing (the owner, 2026-12-18): not checked here.
    const uint32_t procs = label(m, "k_procs");
    const auto word = [&](uint32_t a) { return m.word(a); };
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
    std::string name;
    for (uint32_t a = procs + PR_NAME; m.rig.peek_physical(a); ++a)
        name += static_cast<char>(m.rig.peek_physical(a));
    CHECK(name == "OODOS");

    // The handlers: the tick's (ID $D) claimed, and each other ID either claimed by the kernel's handler for its card
    // (the serial card's, the SD card's and DMA's, the video, sound and USB cards') or the kernel's irq_unclaimed.
    // Which cards claim their IDs at boot is each driver's own (their suites); here, that no claimed ID holds the
    // wrong handler. Each runs on a page of the pool the kernel holds, with the kernel's data bank.
    const uint32_t ih = label(m, "k_irqh"), unclaimed = label(m, "irq_unclaimed");
    const std::map<unsigned, const char *> handler = {{0x6, "ser_irq"}, {0x7, "sd_irq"},  {0x8, "sd_dirq"},
                                                      {0x9, "vd_irq"},  {0xA, "snd_irq"}, {0xB, "usb_irq"}};
    const uint16_t idp = word(label(m, "k_idp"));
    CHECK((idp & 0xFF) == 0 && idp < 0xF000);
    CHECK(m.rig.peek_physical(label(m, "b0_own") + (idp >> 8)) == OWN_KERNEL);
    for (unsigned id = 0; id < 15; ++id)
    {
        const uint32_t e = ih + id * IH_SIZE;
        const bool claimed = m.rig.peek_physical(e + IH_FLAGS) & IHF_CLAIMED;
        const uint32_t to = dword(m.rig, e) & 0xFFFFFF;
        if (id == 0xD)
            CHECK(claimed);
        else if (claimed)
        {
            const auto h = handler.find(id);
            CHECK(h != handler.end() && to == label(m, h->second));
        }
        else
            CHECK(to == unclaimed);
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

/// (oodos issue 251) Kit oo2/0.14's machine file (OODOS_OO2_KIT_14, oodos issue 314: its bridge line has no rev=) as
/// the dual-816 card is: its north bridge revision 6 (`rev=6` on its `northbridge` line) and (oodos issue 256) its DMA
/// controller revision 5 (the `dma` line's `rev=4` made `rev=5`), written to the scratch folder: its path, or "" (said) if the kit's file hasn't exactly one of each such line.
static std::string rev6_machine()
{
    const std::string out = std::string(OODOS_SCRATCH) + "/nbrev6.machine";
    std::ifstream in(std::string(OODOS_OO2_KIT_14) + "/oo-2.machine"); // (oodos issue 314) a bridge with no rev=
    std::ofstream o(out);
    unsigned nb = 0, dma = 0;
    for (std::string line; std::getline(in, line);)
    {
        if (line.rfind("northbridge ", 0) == 0)
        {
            const size_t at = line.find(" oo2");
            if (at == std::string::npos || line.find(" rev=") != std::string::npos)
            {
                std::printf("  the kit's northbridge line isn't `northbridge oo2` with no rev=: %s\n", line.c_str());
                return "";
            }
            line.insert(at + 4, " rev=6");
            ++nb;
        }
        else if (line.rfind("dma ", 0) == 0)
        {
            const size_t at = line.find(" rev=4");
            if (at == std::string::npos || (at + 6 < line.size() && line[at + 6] != ' '))
            {
                std::printf("  the kit's dma line hasn't rev=4: %s\n", line.c_str());
                return "";
            }
            line.replace(at, 6, " rev=5");
            ++dma;
        }
        o << line << '\n';
    }
    if (nb != 1 || dma != 1)
    {
        std::printf("  the kit's machine file: %u northbridge and %u dma lines changed, not one of each\n", nb, dma);
        return "";
    }
    return o.good() ? out : "";
}

// (oodos issue 251) On the north bridge's revision 6 the kernel's time is the bridge's own MS0-MS3, not channel 7's
// mirror, and one read is one moment's even across a carry into the high word: MS0's read latches MS1-MS3. The count
// is put just below the carry as k_ms_read starts, then, once MS0 has been read, moved past the next carry into the
// high word; what k_ms_read returns must be the count as MS0 was read. Fails if: the kernel takes the mirror on
// revision 6 (t_flags' bit 6 clear, or k_ms_read never reaching its bridge path); or it reads MS1-MS3 live, not as
// latched, so the carry tears the value.
TEST(ms_read_rev6_latched)
{
    Boot m;
    const std::string machine = rev6_machine();
    REQUIRE(!machine.empty());
    REQUIRE(m.rig.load(machine, std::string(OODOS_OO2_KIT_14) + "/bios.rom",
                       std::string(OODOS_OO2_KIT_14) + "/bios.rom.lbl"));
    REQUIRE(m.rig.insert_sd(read_file(CARD)));
    REQUIRE(m.rig.add_labels(LABELS));
    REQUIRE(m.until(IDLE));
    CHECK(m.rig.peek_physical(label(m, "t_flags")) & 0x40); // revision 6 seen: the bridge's count, not the mirror
    auto *b = m.rig.session().machine().find<ooe::emu::Oo2Bridge>();
    REQUIRE(b != nullptr);

    REQUIRE(m.rig.break_at_long("k_ms_read", ms(1000)));
    const uint16_t s = m.rig.regs816().s;
    b->clock().set_ms(0x0000FFFF); // a millisecond below the carry into the high word
    // The same call (its PHP the one byte on the stack), at its bridge path, MS0 read.
    REQUIRE(m.rig.break_at_long("k_ms_latched", ms(1), [&](const Rig &r) { return r.regs816().s == s - 1; }));
    b->clock().catch_up();
    const uint32_t at = b->clock().ms(); // the count as MS0 was read, or a millisecond on
    b->clock().set_ms((at & 0xFFFF0000u) + 0x10000u + 0x10u); // past the next carry before MS1-MS3 are read
    REQUIRE(m.rig.break_at_long("k_ms_got", ms(1)));
    const uint32_t got = m.rig.regs816().x | uint32_t{m.rig.regs816().y} << 16;
    std::printf("  the count %08X as MS0 was read, moved to %08X; k_ms_read gave %08X\n", at, b->clock().ms(), got);
    CHECK((got == at || got + 1 == at));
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
    run_until(m, [&] { return m.rig.stopped(); }, 1000); // (oodos#207: until it halts, not a fixed time)
    CHECK(m.rig.stopped());
    CHECK(m.rig.screen_text().find(": not silenced; halted") != std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
