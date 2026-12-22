/**
 * @file test_oo2_boot.cpp
 * @brief OODOS 2.x's S2, the boot (hw/future/s2-boot.md): the kernel booted from a card by the OO-2's ROM.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The kit (oo2/0.11, BIOS 0.11; the ROM's OS boot since BIOS 0.7) with the test card in its SD slot: tools/mkcard.py's FAT16 card
 * with oodos2/kernel's BOOT.BIN in its root (OODOS_CARD, made by test/oo2/CMakeLists.txt). The ROM loads BOOT.BIN at
 * $010000 and calls it with the boot record; the kernel takes the machine and prints its banner on COM1 and the
 * video card's text layer, then idles, echoing COM1.
 *
 * The cases: the banner on both; the banner's RAM and card lines against the machine as the bus answers (each
 * module's ID byte, and each protocol card's class, firmware and memory from its registers); COM1 echoed, the
 * screen scrolling past its last row; a spurious IRQ (the bridge's entry 15) counted, and the kernel carrying on;
 * Break (the USB keyboard's Pause, an NMI) said, and a second within a second
 * leaving to the ROM's monitor (S4); and a boot record the kernel can't read
 * refused (P6a: its RAM too, ending in bank 2 or below), back to the ROM's monitor; (2.1) no line for the cards this OODOS knows, and a line for a later board
 * revision and for firmware features it doesn't know (boot.s's cards_new, its known tables patched as it is reached).
 * The kit booted with the card is kernel_rig.h's (shared with S3's test_oo2_irq);
 * the spurious /IRQ is the test API's spurious_irq().
 */

#include "kernel_rig.h"
#include "kit.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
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

} // namespace

// ---- the banner -------------------------------------------------------------------------------------------------

TEST(the_rom_boots_the_kernel_and_its_banner_is_on_com1_and_the_screen)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    CHECK(m.said(CALLED));
    CHECK(!m.said("boot: BOOT.BIN came back"));
    const std::string k = m.kernel();
    CHECK(k.find("\r\n" + BANNER) != std::string::npos);
    CHECK(k.find("ROM: BIOS " + oodos_kit::bios() + ", boot record version 1\r\n") != std::string::npos);
    CHECK(k.find("Cards:\r\n") != std::string::npos);
    if (k.find("video: ") != std::string::npos)
        std::printf("  the kernel said:\n%s\n", k.c_str());
    CHECK(k.find("video: ") == std::string::npos); // the screen came up: nothing said against it

    // The screen: the kernel's lines, and none of the ROM's (it cleared it).
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find(BANNER.substr(0, BANNER.size() - 2) + "\n") != std::string::npos);
    CHECK(screen.find("ROM: BIOS " + oodos_kit::bios() + ", boot record version 1\n") != std::string::npos);
    CHECK(screen.find("OODOS: no shell. Return tries again") != std::string::npos); // (82 characters: it wraps)
    CHECK(screen.find("boot:") == std::string::npos);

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

// (P6a: hw/future/p6.md) Nothing the boot does writes into BOOT.BIN's own bytes in bank 1: the code, the read-only data
// and the system area's image are as the file has them once the kernel idles. Fails if: a buffer moved to bank 2 is
// still written through the kernel's bank (a #OS_BANK where its ^label belongs: IDENTIFY's DMA into sd_id2, which lands
// on the system area's image as the banks are laid out today, harmless to everything else the tests look at).
// (2.14, oodos issue 171) The file's tail is FARRO's image, which the boot copies to bank 2 and then zeroes as BSS: so
// bank 1 as the file has it up to that image, and FARRO in bank 2 as the image is. Fails too if: the copy is wrong or
// short, or anything writes into FARRO. (2.14, oodos issue 13) FARCODE's image, the code in bank 2 (ooap.s), follows
// FARRO's in the file and in bank 2, copied with it: the same holds for it.
TEST(the_kernels_image_in_bank_1_is_as_the_file_has_it_after_the_boot)
{
    const std::vector<uint8_t> file = read_file(OODOS_BOOT_BIN);
    REQUIRE(!file.empty());
    Boot m;
    REQUIRE(m.until(IDLE));
    const auto label = [&](const char *name) {
        const auto a = m.rig.label_long(name);
        REQUIRE(a.has_value());
        return static_cast<size_t>(*a);
    };
    const size_t image = label("__FARRO_LOAD__") - 0x010000, size = label("__FARRO_SIZE__"), run = label("__FARRO_RUN__");
    const size_t code = label("__FARCODE_SIZE__");
    REQUIRE(label("__FARCODE_LOAD__") - 0x010000 == image + size); // (FARCODE's image after FARRO's: kernel.cfg)
    REQUIRE(label("__FARCODE_RUN__") == run + size);
    REQUIRE(image + size + code == file.size()); // (and last in the file)
    const auto compare = [&](uint32_t at, size_t from, size_t n, const char *what) {
        const std::vector<uint8_t> now = m.rig.read_physical(at, n);
        size_t diff = 0, first = n;
        for (size_t i = 0; i < n; ++i)
            if (now[i] != file[from + i])
            {
                ++diff;
                first = std::min(first, i);
            }
        if (diff)
            std::printf("  %s: %zu bytes changed, the first at %06zX\n", what, diff, at + first);
        CHECK(diff == 0);
    };
    compare(0x010000, 0, image, "bank 1");
    compare(static_cast<uint32_t>(run), image, size, "FARRO, in bank 2");
    compare(static_cast<uint32_t>(run + size), image + size, code, "FARCODE, in bank 2");
}


TEST(com1_is_echoed_and_a_spurious_irq_is_counted_and_the_kernel_carries_on)
{
    const std::string NOFS = "OODOS: no file calls (no OOFS.BIN): no system volume and no shell\r\n";
    Boot m;
    REQUIRE(m.until(IDLE));
    const auto counter = m.rig.label_long("k_spurious");
    REQUIRE(counter.has_value());
    CHECK(m.word(*counter) == 0);

    m.rig.type("hello\r");
    REQUIRE(m.until("hello\r\n"));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    CHECK(m.rig.screen_text().find("\nhello\n") != std::string::npos);

    // One /IRQ that no card answers for (the test API's): the bridge's entry 15.
    REQUIRE(m.rig.spurious_irq());
    run_until(m, [&] { return !m.rig.irq_held(); }, 1000); // (oodos#207: until taken, not a fixed time)
    CHECK(!m.rig.irq_held()); // taken
    CHECK(m.word(*counter) == 1);

    // And on: still echoing, still in bank 1, not stopped.
    m.rig.type("again\r");
    REQUIRE(m.until("again\r\n"));
    // (S8: Return tries the system again, and says why not.) (oodos#207) Until it has, and the machine is quiet
    // again: all it said, whenever the test looks.
    REQUIRE(m.until(NOFS + IDLE));
    REQUIRE(settle(m));
    CHECK(m.said("again\r\n" + NOFS + IDLE));
    CHECK(!m.rig.stopped());
    CHECK(m.rig.regs816().pbr == 0x01);
    CHECK(m.word(*counter) == 1);
    // (S8) Return at the console tries the system again: on this card, with no OOFS.BIN, it says why not and comes
    // back. Past those lines, nothing from the kernel.
    {
        std::string after = m.out.substr(m.out.find(IDLE) + IDLE.size());
        for (const std::string &l : {IDLE, NOFS})
            for (size_t at; (at = after.find(l)) != std::string::npos;)
                after.erase(at, l.size());
        CHECK(after.find("OODOS: ") == std::string::npos);
    }

    // Past the screen's 30 rows: it scrolls (by the layer's VSCROLL), the banner's title off the top.
    for (int i = 0; i < 30; ++i)
        m.rig.type("line " + std::to_string(i) + "\r");
    REQUIRE(m.until("line 29\r\n"));
    // The scroll is latched at the next vertical blank: (oodos#207) until a frame has begun and ended since, not a
    // fixed time.
    const uint64_t f = m.rig.session().video_frames();
    REQUIRE(run_until(m, [&] { return m.rig.session().video_frames() >= f + 2; }, 1000));
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("line 29\n") != std::string::npos);
    CHECK(screen.find(TITLE_START) == std::string::npos);
}

TEST(break_at_idle_is_said_and_a_second_within_a_second_leaves_to_the_roms_monitor)
{
    // S4 (hw/future/s4-oscall.md): Break with no program running is said; a second within a second leaves to the
    // ROM's monitor by BIOS_MONITOR, safe after the kernel's take-over since BIOS 0.8. (S2 halted on it.)
    Boot m;
    REQUIRE(m.until(IDLE));
    const auto pause = [&m] {
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI, which the kernel left routed
        m.rig.usb_key(0x48, false);
    };
    const std::string once = "OODOS: Break (another within a second: the ROM's monitor)\r\n";
    pause();
    REQUIRE(m.until(once));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    CHECK(m.rig.screen_text().find("OODOS: Break (another within a second") != std::string::npos);
    m.rig.run_for(ms(1500));
    pause(); // more than a second after: said again, and the kernel stays
    REQUIRE(m.until(once));
    m.rig.type("still\r");
    REQUIRE(m.until("still\r\n"));
    CHECK(!m.rig.stopped());
    m.rig.run_for(ms(100));
    pause(); // within a second of the last
    REQUIRE(m.until("OODOS: Break twice: to the ROM's monitor\r\n"));
    REQUIRE(m.until(MONITOR));
    m.rig.type("?\r");
    REQUIRE(m.until("\r\n*")); // the monitor answers
    CHECK(!m.rig.stopped());
}

// ---- (2.1) a card newer than this OODOS knows ----------------------------------------------------------------------

namespace
{
    /// The boot's lines about cards newer than the kernel knows (boot.s's cards_new), from what the kernel said.
    std::vector<std::string> newer_lines(const std::string &k)
    {
        std::vector<std::string> v;
        for (size_t at = 0, end; (end = k.find("\r\n", at)) != std::string::npos; at = end + 2)
        {
            const std::string line = k.substr(at, end - at);
            if (line.find(": this OODOS drives revision ") != std::string::npos ||
                line.find(" need a later OODOS") != std::string::npos ||
                line.find(" protocol version ") != std::string::npos)
                v.push_back(line);
        }
        return v;
    }

    /// The kit booted to the kernel's console with `patch` applied to its image as cards_new is reached; on the kit's
    /// ROM with `machine` (oodos_kit::machine_usb_fw's) if one is given.
    std::string booted_with(const std::function<void(Rig &)> &patch, const std::string &machine = "")
    {
        Boot m;
        if (!machine.empty())
        {
            REQUIRE(m.rig.load(machine, std::string(OODOS_OO2_KIT) + "/bios.rom",
                               std::string(OODOS_OO2_KIT) + "/bios.rom.lbl"));
            REQUIRE(m.rig.insert_sd(read_file(CARD)));
            REQUIRE(m.rig.add_labels(LABELS));
        }
        REQUIRE(m.until(CALLED)); // the ROM's last words: the kernel's boot is short from here
        REQUIRE(m.rig.break_at_long("cards_new", ms(5000)));
        patch(m.rig);
        REQUIRE(m.until(IDLE));
        return m.kernel();
    }
} // namespace

TEST(no_line_for_cards_this_oodos_knows)
{
    // The kit's cards are each the revision 2.1 drives, and its USB firmware's features are known (none on 1.2, kit
    // oo2/0.14's; $01, Caps Lock, on 1.1, kits oo2/0.11-0.13).
    Boot m;
    REQUIRE(m.until(IDLE));
    const std::vector<std::string> lines = newer_lines(m.kernel());
    for (const std::string &l : lines)
        std::printf("  said: %s\n", l.c_str());
    CHECK(lines.empty());
}

TEST(a_later_board_revision_is_said_once_and_the_card_still_driven)
{
    // cards_new's known USB revision patched down to $B1: the kit's $B2 then looks later than this OODOS knows. One
    // routine serves every card, so the USB card's line covers the others' form.
    const auto known = [] {
        Boot probe; // (the labels, for the address)
        const auto at = probe.rig.label_long("cn_known");
        REQUIRE(at.has_value());
        return *at;
    }();
    const std::string k = booted_with([known](Rig &rig) {
        REQUIRE(rig.peek_physical(known) == 0xB2); // the USB card's entry, first
        rig.poke_physical(known, 0xB1);
    });
    const std::vector<std::string> lines = newer_lines(k);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == "USB card revision 2: this OODOS drives revision 1");
    CHECK(k.find("Keys: COM1 and the USB keyboard") != std::string::npos); // driven (kbd.s's own check)
}

TEST(firmware_features_this_oodos_doesnt_know_are_said_by_their_bits)
{
    // cards_new's known USB features patched to 0: firmware 1.1's bit 0 (Caps Lock) then looks unknown. Booted with
    // fw=1.1, the firmware with a feature bit (kit oo2/0.14's 1.2 has none).
    if (!oodos_kit::usb_fw_at_least(1, 1, "the features line"))
        return;
    const std::string machine = oodos_kit::machine_usb_fw("1.1", OODOS_SCRATCH);
    REQUIRE(!machine.empty());
    const auto feat = [] {
        Boot probe;
        const auto at = probe.rig.label_long("cn_feat");
        REQUIRE(at.has_value());
        return *at;
    }();
    const std::string k = booted_with([feat](Rig &rig) {
        REQUIRE(rig.peek_physical(feat) == 0x01); // the USB card's: USB_FW_CAPS
        rig.poke_physical(feat, 0x00);
    }, machine);
    const std::vector<std::string> lines = newer_lines(k);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == "USB card firmware 1.1: features $01 need a later OODOS");
}

// ---- a record the kernel can't read -------------------------------------------------------------------------------

// (P6a) And one whose RAM ends in bank 2 or below, the kernel's FARBSS (hw/future/p6.md, section 1).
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
        {"ram", 0x0A, 0x0002, "its RAM ends in bank 2 or below (length $"}, // RB_RAM's bytes 2-3: 128 KB and less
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
                        m.said("boot: BOOT.BIN came back") && !m.said(TITLE_START);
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
