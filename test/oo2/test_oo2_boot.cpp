/**
 * @file test_oo2_boot.cpp
 * @brief OODOS 2.x's S2, the boot (hw/future/s2-boot.md): the kernel booted from a card by the OO-2's ROM.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The kit (oo2/0.7, BIOS 0.7: the ROM's OS boot) with the test card in its SD slot: tools/mkcard.py's FAT16 card
 * with oodos2/kernel's BOOT.BIN in its root (OODOS_CARD, made by test/oo2/CMakeLists.txt). The ROM loads BOOT.BIN at
 * $010000 and calls it with the boot record; the kernel takes the machine and prints its banner on COM1 and the
 * video card's text layer, then idles, echoing COM1.
 *
 * The cases: the banner on both; the banner's RAM and card lines against the machine as the bus answers (each
 * module's ID byte, and each protocol card's class, firmware and memory from its registers); COM1 echoed, the
 * screen scrolling past its last row; a spurious IRQ (the bridge's entry 15) counted, and the kernel carrying on;
 * Break (the USB keyboard's Pause, an NMI) reported and the machine halted; and a boot record the kernel can't read refused, back to the ROM's monitor.
 */

#include "check.h"

#include "decoder.h"
#include "device.h"
#include "ooe/test_api.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using ooe::test_api::Rig;
using ooe::test_api::ms;

namespace
{
    const std::string KIT = OODOS_OO2_KIT;
    const std::string CARD = OODOS_CARD;
    const std::string LABELS = OODOS_BOOT_LBL;

    const std::string CALLED = "boot: BOOT.BIN at 010000, called\r\n"; // the ROM's last words before the call
    const std::string TITLE = "OODOS 2.0-dev build 1\r\n";
    const std::string IDLE = "Idle: what comes in on COM1 is echoed.\r\n";
    const std::string MONITOR = "monitor: ? for its commands\r\n*";
    constexpr uint32_t IO = 0xF80000, BLOCK = 0x1000;

    std::vector<uint8_t> read_file(const std::string &path)
    {
        std::ifstream f(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }

    /// The kit with the test card in its slot. `out`: everything COM1 printed.
    struct Boot
    {
        Rig rig;
        std::string out;

        Boot()
        {
            const std::vector<uint8_t> card = read_file(CARD);
            if (card.empty() || !rig.load_kit(KIT) || !rig.insert_sd(card) || !rig.add_labels(LABELS))
            {
                std::printf("  %s\n", card.empty() ? ("no card at " + CARD).c_str() : rig.error().c_str());
                REQUIRE(false);
            }
        }
        /// Run until COM1 has said `text` (15 s of the machine's at most: the ROM's window waits for its splash).
        bool until(const std::string &text)
        {
            const bool got = rig.wait_for(text, ms(15000));
            out += rig.take_output();
            if (!got)
                std::printf("  no \"%s\" in:\n%s\n", text.c_str(), out.c_str());
            return got;
        }
        bool said(const std::string &text) const { return out.find(text) != std::string::npos; }
        /// What the kernel said after the ROM called it.
        std::string kernel() const
        {
            const size_t at = out.find(CALLED);
            return at == std::string::npos ? "" : out.substr(at + CALLED.size());
        }
        uint16_t word(uint32_t at) const { return rig.peek_physical(at) | rig.peek_physical(at + 1) << 8; }
    };

    /// A line the banner gives a card, from the bus: "  module 9, ID $93: <name>" then, for a protocol card,
    /// " (protocol class 1, firmware 1.0, 128 x 64 KB)" (its memory in 64 KB units). The name is the ROM's, so only
    /// the part before it (`head`) and the part after it (`tail`) come from here.
    struct CardLine
    {
        std::string head, tail;
    };
    std::vector<CardLine> cards_on_the_bus(const Rig &rig)
    {
        std::vector<CardLine> lines;
        char buf[128];
        for (unsigned mod = 0; mod < 15; ++mod)
        {
            const uint32_t blk = IO + mod * BLOCK;
            const uint8_t id = rig.peek_cpu(blk + 0x7F);
            if (id == 0xFF)
                continue;
            CardLine l;
            std::snprintf(buf, sizeof buf, "  module %X, ID $%02X: ", mod, id);
            l.head = buf;
            if (rig.peek_cpu(blk + 0x80) == 'D' && rig.peek_cpu(blk + 0x81) == 'P')
            {
                std::snprintf(buf, sizeof buf, " (protocol class %u, firmware %u.%u, %u x 64 KB)",
                              rig.peek_cpu(blk + 0x83), rig.peek_cpu(blk + 0x8A), rig.peek_cpu(blk + 0x8B),
                              unsigned(rig.peek_cpu(blk + 0x90) | rig.peek_cpu(blk + 0x91) << 8));
                l.tail = buf;
            }
            lines.push_back(l);
        }
        return lines;
    }

    /// The text's lines (CR LF or LF ended).
    std::vector<std::string> lines_of(const std::string &text)
    {
        std::vector<std::string> v;
        std::string line;
        for (char c : text)
        {
            if (c == '\n')
            {
                v.push_back(line);
                line.clear();
            }
            else if (c != '\r')
                line += c;
        }
        return v;
    }

    /// /IRQ pulled once with no card to answer the bridge's poll: the next time the CPU samples the line with its I
    /// flag clear, and never again. The bridge then finds no card interrupting and vectors to entry 15, the
    /// spurious one: what a card that lets go between /IRQ and the vector fetch looks like (oo-2's hw/design.md,
    /// "Vectored IRQs"). The test API has no call for it, so this is a device of the test's, mapped through
    /// session() with its IRQ wired and no module ID (so the poll never sees it), on one byte of module F's block,
    /// which no card has.
    struct OneIrq : ooe::emu::Device
    {
        const Rig *rig{nullptr};
        mutable bool armed{false};
        mutable unsigned taken{0};

        size_t size() const override { return 1; }
        uint8_t read(uint32_t) override { return 0xFF; }
        uint8_t peek(uint32_t) const override { return 0xFF; }
        void write(uint32_t, uint8_t) override {}
        bool irq() const override
        {
            const auto &r = rig->regs816();
            if (!armed || r.e || (r.p & 0x04))
                return false;
            armed = false;
            ++taken;
            return true;
        }
    };
} // namespace

// ---- the banner -------------------------------------------------------------------------------------------------

TEST(the_rom_boots_the_kernel_and_its_banner_is_on_com1_and_the_screen)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    CHECK(m.said(CALLED));
    CHECK(!m.said("boot: BOOT.BIN came back"));
    const std::string k = m.kernel();
    CHECK(k.find("\r\n" + TITLE) != std::string::npos);
    CHECK(k.find("ROM: BIOS 0.7, boot record version 1\r\n") != std::string::npos);
    CHECK(k.find("Cards:\r\n") != std::string::npos);
    if (k.find("video: ") != std::string::npos)
        std::printf("  the kernel said:\n%s\n", k.c_str());
    CHECK(k.find("video: ") == std::string::npos); // the screen came up: nothing said against it

    // The screen: the kernel's lines, and none of the ROM's (it cleared it).
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("OODOS 2.0-dev build 1\n") != std::string::npos);
    CHECK(screen.find("ROM: BIOS 0.7, boot record version 1\n") != std::string::npos);
    CHECK(screen.find("Idle: what comes in on COM1 is echoed.\n") != std::string::npos);
    CHECK(screen.find("boot:") == std::string::npos);

    // The kernel runs in native mode from bank 1, its direct page in the system area.
    const auto &r = m.rig.regs816();
    CHECK(!r.e);
    CHECK(r.pbr == 0x01);
    CHECK(r.dbr == 0x01);
    CHECK(r.d == 0xF900);
}

TEST(the_banners_ram_and_cards_are_the_machines)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    const std::string k = m.kernel();
    // The RAM: the standard machine's 15 MB of CPU RAM (oo-2's hw/bios.md, the record's RB_RAM), in KB.
    CHECK(k.find("RAM: 15360 KB\r\n") != std::string::npos);

    // A line for each card the bus answers for, in module order, on COM1 and on the screen.
    const std::vector<CardLine> want = cards_on_the_bus(m.rig);
    REQUIRE(!want.empty());
    for (const std::string &where : {k, m.rig.screen_text()})
    {
        std::vector<std::string> got;
        for (const std::string &l : lines_of(where))
            if (l.rfind("  module ", 0) == 0)
                got.push_back(l);
        CHECK(got.size() == want.size());
        for (size_t i = 0; i < want.size() && i < got.size(); ++i)
        {
            const std::string &g = got[i];
            const bool head = g.rfind(want[i].head, 0) == 0;
            const bool tail = want[i].tail.empty() ? g.find(" (protocol class") == std::string::npos
                                                   : g.size() > want[i].tail.size() &&
                                                         g.compare(g.size() - want[i].tail.size(),
                                                                   want[i].tail.size(), want[i].tail) == 0;
            const bool named = g.size() > want[i].head.size() + want[i].tail.size(); // the ROM's name between
            if (!head || !tail || !named)
                std::printf("  got \"%s\", wanted \"%s<name>%s\"\n", g.c_str(), want[i].head.c_str(),
                            want[i].tail.c_str());
            CHECK(head && tail && named);
        }
    }
    CHECK(k.find("  module 7, ID $72: SD card\r\n") != std::string::npos); // a name, as the ROM gives it
}

// ---- after the banner -------------------------------------------------------------------------------------------

TEST(com1_is_echoed_and_a_spurious_irq_is_counted_and_the_kernel_carries_on)
{
    OneIrq one; // (before the machine, which maps it, so it outlives it)
    Boot m;
    REQUIRE(m.until(IDLE));
    const auto counter = m.rig.label_long("k_spurious");
    REQUIRE(counter.has_value());
    CHECK(*counter == 0x00FFC0);
    CHECK(m.word(*counter) == 0);

    m.rig.type("hello\r");
    REQUIRE(m.until("hello\r\n"));
    CHECK(m.rig.screen_text().find("\nhello\n") != std::string::npos);

    // One /IRQ that no card answers for: the bridge's entry 15.
    one.rig = &m.rig;
    ooe::emu::Mapping map;
    map.first = ooe::emu::bus_address(ooe::emu::Space::Io, 0xF800);
    map.last = map.first;
    map.device = &one;
    map.irq_wired = true; // its module stays NO_MODULE: the poll never sees it
    REQUIRE(m.rig.session().machine().bus().map(map));
    one.armed = true;
    m.rig.run_for(ms(20));
    CHECK(one.taken == 1);
    CHECK(m.word(*counter) == 1);

    // And on: still echoing, still in bank 1, not stopped.
    m.rig.type("again\r");
    REQUIRE(m.until("again\r\n"));
    CHECK(!m.rig.stopped());
    CHECK(m.rig.regs816().pbr == 0x01);
    CHECK(m.word(*counter) == 1);
    CHECK(!m.said("OODOS: "));

    // Past the screen's 30 rows: it scrolls (by the layer's VSCROLL), the banner's title off the top.
    for (int i = 0; i < 30; ++i)
        m.rig.type("line " + std::to_string(i) + "\r");
    REQUIRE(m.until("line 29\r\n"));
    m.rig.run_for(ms(40)); // the scroll is latched at the next vertical blank
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("line 29\n") != std::string::npos);
    CHECK(screen.find("OODOS 2.0-dev") == std::string::npos);
}

TEST(break_is_reported_and_the_machine_halts)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI, which the kernel left routed
    m.rig.usb_key(0x48, false);
    REQUIRE(m.until("; halted\r\n"));
    CHECK(m.kernel().find("\r\nOODOS: NMI (Break) at 01:") != std::string::npos);
    m.rig.run_for(ms(10));
    CHECK(m.rig.stopped()); // STP: only a reset goes on
    CHECK(m.rig.screen_text().find("OODOS: NMI (Break) at 01:") != std::string::npos);
}

// ---- a record the kernel can't read -------------------------------------------------------------------------------

TEST(a_record_too_short_too_old_or_whose_table_doesnt_fit_is_refused_and_the_rom_takes_back)
{
    struct Case
    {
        const char *what;
        unsigned offset; // in the record: a word changed
        uint16_t value;
        std::string said;
    };
    const std::vector<Case> cases = {
        {"short", 0x00, 0x0010, "it is shorter than its header (length $0010, version $0001)"},
        {"old", 0x02, 0x0000, "its version is older than 1 (length $"},
        {"table", 0x1E, 0x280F, "its card table doesn't fit in it (length $"}, // 15 entries, RB_CARDSZ kept
    };
    for (const Case &c : cases)
    {
        Boot m;
        // Stopped at BOOT.BIN's first byte: the record is where A and Y say (the ROM's call), changed there.
        REQUIRE(m.rig.break_at_long(0x010000, ms(15000)));
        const auto &r = m.rig.regs816();
        const uint32_t rec = uint32_t{r.y} << 16 | r.a;
        const uint16_t was = m.word(rec + c.offset);
        uint16_t v = c.value;
        if (c.offset == 0x1E)
            v = static_cast<uint16_t>((was & 0xFF00) | 0x0F); // RB_NCARDS 15, the entry size as it was
        m.rig.poke_physical(rec + c.offset, static_cast<uint8_t>(v));
        m.rig.poke_physical(rec + c.offset + 1, static_cast<uint8_t>(v >> 8));
        const bool back = m.until(MONITOR);
        const bool ok = back && m.said("OODOS: the boot record is refused: " + c.said) &&
                        m.said("boot: BOOT.BIN came back") && !m.said("OODOS 2.0-dev");
        if (!ok)
            std::printf("  %s\n", c.what);
        CHECK(ok);
    }
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
