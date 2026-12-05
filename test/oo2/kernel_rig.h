#pragma once

/**
 * @file kernel_rig.h
 * @brief What OODOS 2.x's emulator tests share (S2's test_oo2_boot, S3's test_oo2_irq, S4's test_oo2_call, and on): the kit
 * booted with the test card in its slot, and the kernel's labels. A spurious /IRQ is the test API's (0.11.0's
 * spurious_irq()), since S4: S2 and S3 had a device of their own for it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The including test defines OODOS_OO2_KIT, OODOS_CARD and OODOS_BOOT_LBL (test/oo2/CMakeLists.txt).
 *
 * The real-time clock (hw/future/s-rtc.md): the kit's DS3231 starts at the host's time, so a test that cares sets it
 * (set_clock, the test API's Session::set_rtc_time) or stops it (lose_clock: OSF set, as a flat battery leaves it)
 * before the kernel boots, and reads it back by chip_ms.
 */

#include "check.h"

#include "ooe/test_api.h"

#include "ds3231.h"
#include "oo2_bridge.h"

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
    const std::string TITLE = "OODOS 2.0-dev build 8\r\n";
    /// (S8) The debugging kernel's console, where S2-S7's cards (no SYSTEM.OOF, so no shell) end their boot: its ^R
    /// starts their programs, as the idle loop's did.
    const std::string IDLE = "OODOS: no shell. Return tries again, ^T gives the status, ^R runs 02:0000.\r\n";
    const std::string MONITOR = "monitor: ? for its commands\r\n*";
    constexpr uint32_t IO = 0xF80000, BLOCK = 0x1000;

    std::vector<uint8_t> read_file(const std::string &path)
    {
        std::ifstream f(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }

    using ooe::emu::RtcTime;

    /// The OO-2's DS3231 (its north bridge holds it: Oo2Bridge::clock()), brought up to now.
    inline ooe::emu::Ds3231 &rtc_chip(Rig &rig)
    {
        auto *b = rig.session().machine().find<ooe::emu::Oo2Bridge>();
        REQUIRE(b != nullptr);
        b->clock().catch_up();
        return *b->clock().rtc();
    }
    /// The clock set to `t`, `ms` into its second, as a programmer on the bench sets it (OSF as it was).
    inline void set_clock(Rig &rig, const RtcTime &t, unsigned ms = 0) { rig.session().set_rtc_time(t, ms); }
    /// The clock's oscillator stopped once (EOSC set as the power goes): OSF set, the time meaningless until set.
    inline void lose_clock(Rig &rig)
    {
        ooe::emu::Ds3231 &c = rtc_chip(rig);
        const uint8_t ctl = c.read(ooe::emu::Ds3231::CONTROL);
        c.write(ooe::emu::Ds3231::CONTROL, static_cast<uint8_t>(ctl | ooe::emu::Ds3231::EOSC));
        c.power_off();
        c.write(ooe::emu::Ds3231::CONTROL, ctl);
        REQUIRE((c.read(ooe::emu::Ds3231::STATUS) & ooe::emu::Ds3231::OSF) != 0);
    }
    /// The days from 2000-01-01 to y-m-d (y 2000 on; every fourth year a leap year, the DS3231's rule).
    inline int64_t days_since_2000(unsigned y, unsigned m, unsigned d)
    {
        static const unsigned cum[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
        const int64_t n = static_cast<int64_t>(y) - 2000;
        return n * 365 + (n + 3) / 4 + cum[m - 1] + ((m > 2 && y % 4 == 0) ? 1 : 0) + d - 1;
    }
    /// A time as milliseconds since 2000-01-01 00:00:00.
    inline int64_t ms_of(unsigned y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s, unsigned ms)
    {
        return ((days_since_2000(y, mo, d) * 24 + h) * 60 + mi) * 60000 + s * 1000 + ms;
    }
    /// The chip's time now, in ms since 2000-01-01.
    inline int64_t chip_ms(Rig &rig)
    {
        ooe::emu::Ds3231 &c = rtc_chip(rig);
        const RtcTime t = c.time();
        return ms_of(t.year, t.month, t.date, t.hour, t.minute, t.second, c.ms());
    }
    /// The day of the week, 1-7 from Sunday, of y-m-d (2000-01-01 a Saturday).
    inline unsigned weekday(unsigned y, unsigned m, unsigned d)
    {
        return static_cast<unsigned>((days_since_2000(y, m, d) + 6) % 7 + 1);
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
        /// (S8) `text` said after `mark` (the console's line, IDLE): what the kernel said once it was up, past the
        /// boot's own "OODOS: " lines (no OOFS.BIN, no shell) on S2-S7's cards.
        bool said_after(const std::string &mark, const std::string &text) const
        {
            const size_t at = out.find(mark);
            return at != std::string::npos && out.find(text, at + mark.size()) != std::string::npos;
        }
        /// What the kernel said after the ROM called it.
        std::string kernel() const
        {
            const size_t at = out.find(CALLED);
            return at == std::string::npos ? "" : out.substr(at + CALLED.size());
        }
        uint16_t word(uint32_t at) const { return rig.peek_physical(at) | rig.peek_physical(at + 1) << 8; }
    };
} // namespace oodos_rig
