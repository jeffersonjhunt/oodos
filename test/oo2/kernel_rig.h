#pragma once

/**
 * @file kernel_rig.h
 * @brief What OODOS 2.x's emulator tests share (S2's test_oo2_boot, S3's test_oo2_irq, S4's test_oo2_call): the kit
 * booted with the test card in its slot, and the kernel's labels. A spurious /IRQ is the test API's (0.11.0's
 * spurious_irq()), since S4: S2 and S3 had a device of their own for it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The including test defines OODOS_OO2_KIT, OODOS_CARD and OODOS_BOOT_LBL (test/oo2/CMakeLists.txt).
 */

#include "check.h"

#include "ooe/test_api.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace oodos_rig
{
    using ooe::test_api::Rig;
    using ooe::test_api::ms;

    const std::string KIT = OODOS_OO2_KIT;
    const std::string CARD = OODOS_CARD;
    const std::string LABELS = OODOS_BOOT_LBL;

    const std::string CALLED = "boot: BOOT.BIN at 010000, called\r\n"; // the ROM's last words before the call
    const std::string TITLE = "OODOS 2.0-dev build 4\r\n";
    const std::string IDLE = "Idle: what comes in on COM1 is echoed; ^T gives the status, ^R runs 02:0000.\r\n";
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
        /// The kit with `media` in its slot (S5's test: a card that logs what reaches it).
        explicit Boot(std::shared_ptr<ooe::emu::SdMedia> media)
        {
            if (!rig.load_kit(KIT) || !rig.insert_sd(std::move(media)) || !rig.add_labels(LABELS))
            {
                std::printf("  %s\n", rig.error().c_str());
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
} // namespace oodos_rig
