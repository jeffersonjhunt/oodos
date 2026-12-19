#pragma once

/**
 * @file kernel_rig.h
 * @brief What OODOS 2.x's emulator tests share (S2's test_oo2_boot, S3's test_oo2_irq, S4's test_oo2_call, and on): the kit
 * booted with the test card in its slot, and the kernel's labels. A spurious /IRQ is the test API's (0.11.0's
 * spurious_irq()), since S4: S2 and S3 had a device of their own for it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The including test defines OODOS_OO2_KIT, OODOS_CARD and OODOS_BOOT_LBL (test/oo2/CMakeLists.txt); a test that runs
 * programs, OODOS_PROGCARD too: the card with the shell and the earlier stages' programs, which it types the names of
 * at the shell's prompt (build 9; until then they were OO2P images a debugging kernel's ^R started).
 *
 * The real-time clock (hw/future/s-rtc.md): the kit's DS3231 starts at the host's time, so a test that cares sets it
 * (set_clock, the test API's Session::set_rtc_time) or stops it (lose_clock: OSF set, as a flat battery leaves it)
 * before the kernel boots, and reads it back by chip_ms.
 */

#include "check.h"

#include "ooe/test_api.h"

#include "dma_controller.h"
#include "ds3231.h"
#include "oo2_bridge.h"
#include "sd_card.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace oodos_rig
{
    using ooe::test_api::Rig;
    using ooe::test_api::ms;
    using ooe::test_api::us;

    const std::string KIT = OODOS_OO2_KIT;
    const std::string CARD = OODOS_CARD;
    const std::string LABELS = OODOS_BOOT_LBL;

    const std::string CALLED = "boot: BOOT.BIN at 010000, called\r\n"; // the ROM's last words before the call
    /// The kernel's version as kernel.inc says it (test/oo2/CMakeLists.txt reads it): "2.12", and the banner's title
    /// line, "OODOS 2.12 build 72" ("OODOS 2.12 beta build 71" while OS_DEV is 1), which VER says too.
    const std::string VERSION = std::to_string(OODOS_OS_MAJOR) + "." + std::to_string(OODOS_OS_MINOR);
    const std::string TITLE_LINE =
        std::string(OODOS_OS_TITLE) + (OODOS_OS_DEV ? " beta" : "") + " build " + std::to_string(OODOS_OS_BUILD);
    const std::string TITLE = TITLE_LINE + "\r\n";
    /// The title before its build number: what a test looks for when the number doesn't matter.
    const std::string TITLE_START = TITLE_LINE.substr(0, TITLE_LINE.rfind(' ') + 1);
    /// (S8) The kernel's console, where a card with no SYSTEM.OOF (card.img: BOOT.BIN alone) ends its boot.
    const std::string IDLE = "OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.\r\n";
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
        /// COM1 until `text` (`limit_ms` of the machine's time), into `out`. Text already in `out` past what the last
        /// until() found counts (build 9: a program's lines can come in with its "at" line), so a test never waits for
        /// what was said already.
        bool until(const std::string &text, unsigned limit_ms = 15000)
        {
            if (seen > out.size())
                seen = 0; // (`out` cleared)
            out += rig.take_output(); // (what came since, not yet taken)
            size_t f = out.find(text, seen);
            // (P4) The machine run 16 ms at a time, `out` searched after each: the rig's wait_for() looks only at
            // what came after the take above, so a text whose first part had already come in was never found there,
            // and the wait ran to its limit (test_oo2_sched's first launch in each case waited its 120 s for
            // "launch: done").
            for (unsigned t = 0; f == std::string::npos && t < limit_ms; t += 16)
            {
                rig.run_for(ms(16));
                out += rig.take_output();
                f = out.find(text, seen);
            }
            if (f == std::string::npos)
            {
                std::printf("  no \"%s\" in:\n%s\n", text.c_str(), out.c_str());
                return false;
            }
            seen = f + text.size();
            return true;
        }
        size_t seen = 0; // until()'s mark in `out`
        bool said(const std::string &text) const { return out.find(text) != std::string::npos; }
        /// (S8) `text` said after `mark` (the console's line, IDLE): what the kernel said once it was up, past the
        /// boot's own "OODOS: " lines (no OOFS.BIN, no shell) on card.img.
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

    // ---- programs run by the shell (build 9) ----------------------------------------------------------------------

    /// The shell's prompt in SYSTEM:/ (at a line's start: until() may already be past the CR LF before it).
    const std::string PROMPT = "SYSTEM:/> ";

    /// A card image's bytes in a card in memory, its bytes the test's to read.
    inline std::shared_ptr<ooe::emu::MemoryMedia> card_media(const std::string &path)
    {
        std::vector<uint8_t> bytes = read_file(path);
        if (bytes.empty())
            std::printf("  no card at %s\n", path.c_str());
        REQUIRE(!bytes.empty());
        return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
    }

    /// COM1 until the shell's prompt comes again (`limit_ms` of the machine's time).
    inline bool prompt(Boot &m, unsigned limit_ms = 30000) { return m.until(PROMPT, limit_ms); }

    /// `line` typed on COM1 at the shell's prompt, what was said before cleared from `out`.
    inline void command(Boot &m, const std::string &line)
    {
        m.rig.take_output();
        m.out.clear();
        m.seen = 0;
        m.rig.type(line + "\r");
    }

    /// Where a test program says its variables are: its line "NAME: at go=XXXXXX op=XXXXXX ..." in `o` (a bare
    /// XXXXXX is the key ""), each address in hex; empty if it hasn't said.
    inline std::map<std::string, uint32_t> addresses(const std::string &o, const std::string &name)
    {
        std::map<std::string, uint32_t> m;
        const std::string tag = name + ": at";
        const size_t at = o.rfind(tag);
        if (at == std::string::npos)
            return m;
        const size_t end = o.find("\r\n", at);
        if (end == std::string::npos)
            return m;
        std::string rest = o.substr(at + tag.size(), end - at - tag.size());
        size_t i = 0;
        while (i < rest.size())
        {
            while (i < rest.size() && rest[i] == ' ')
                ++i;
            const size_t j = std::min(rest.find(' ', i), rest.size());
            const std::string w = rest.substr(i, j - i);
            const size_t eq = w.find('=');
            if (!w.empty())
                m[eq == std::string::npos ? "" : w.substr(0, eq)] =
                    static_cast<uint32_t>(std::strtoul(w.substr(eq == std::string::npos ? 0 : eq + 1).c_str(),
                                                       nullptr, 16));
            i = j;
        }
        return m;
    }

    /// The program `line` names started at the prompt, and its line "NAME: at ..." waited for: what it says.
    inline std::map<std::string, uint32_t> start_at(Boot &m, const std::string &line, const std::string &name)
    {
        command(m, line);
        REQUIRE(m.until(name + ": at "));
        for (unsigned t = 0; t < 1000 && addresses(m.out, name).empty(); ++t)
        {
            m.rig.run_for(ms(1));
            m.out += m.rig.take_output();
        }
        const auto a = addresses(m.out, name);
        if (a.empty())
            std::printf("  no \"%s: at ...\" line in:\n%s\n", name.c_str(), m.out.c_str());
        REQUIRE(!a.empty());
        return a;
    }

    /// The address of process ID `id`'s record (ID n is k_procs's nth record: the kernel's is ID 1, the shell's 2),
    /// each as long as the kernel's own says (its PR_LEN, at +0: kernel.inc's PR_SIZE, set by proc.s at boot).
    // ---- (S12e) a read error part way through a file load ----------------------------------------------------------

    /// The image unit (1-7) and its sector holding `sector` (512 bytes), searched on the card through each mounted
    /// unit's extents: the one place a file's sector is once its volume's cache was written out. REQUIREs one.
    inline std::pair<unsigned, uint64_t> unit_sector_of(Rig &rig, const std::vector<uint8_t> &sector)
    {
        ooe::emu::SdCard *sd = rig.sd();
        REQUIRE(sd != nullptr && sd->media() != nullptr && sector.size() == ooe::emu::SdCard::SECTOR);
        std::vector<std::pair<unsigned, uint64_t>> found;
        uint8_t buf[ooe::emu::SdCard::SECTOR];
        for (unsigned u = 1; u < ooe::emu::SdCard::UNITS; ++u)
        {
            const auto &unit = sd->unit(u);
            if (!unit.mounted)
                continue;
            for (const auto &e : unit.extents)
                for (uint64_t i = 0; i < e.count; ++i)
                    if (sd->media()->read(e.card + i, buf) && std::equal(sector.begin(), sector.end(), buf))
                        found.emplace_back(u, e.first + i);
        }
        if (found.size() != 1)
            std::printf("  the sector is in %zu places on the mounted units, not 1\n", found.size());
        REQUIRE(found.size() == 1);
        return found[0];
    }

    /// DMA channel `ch`'s ENABLE: set while it is moving (or waiting on its card).
    inline bool dma_enabled(Rig &rig, unsigned ch)
    {
        auto *d = rig.session().machine().find<ooe::emu::DmaController>();
        REQUIRE(d != nullptr);
        return (d->peek_channel(ch, ooe::emu::DmaController::CTRL) & ooe::emu::DmaController::ENABLE) != 0;
    }

    inline uint32_t record(const Boot &m, unsigned id)
    {
        const auto k = m.rig.label_long("k_procs");
        REQUIRE(k.has_value());
        const uint32_t size = m.word(*k); // (PR_LEN)
        REQUIRE(size != 0);
        return *k + (id - 1) * size;
    }
} // namespace oodos_rig
