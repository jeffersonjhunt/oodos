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
    /// The kernel's version as kernel.inc says it (test/oo2/CMakeLists.txt reads it): "2.15", and the banner's title
    /// line, "OODOS 2.15 beta build 95" (" beta" while OS_DEV is 1), which VER says too.
    const std::string VERSION = std::to_string(OODOS_OS_MAJOR) + "." + std::to_string(OODOS_OS_MINOR);
    const std::string TITLE_LINE =
        std::string(OODOS_OS_TITLE) + (OODOS_OS_DEV ? " beta" : "") + " build " + std::to_string(OODOS_OS_BUILD);
    const std::string TITLE = TITLE_LINE + "\r\n";
    /// (2.15, oodos issue 186) The banner's first line: the title line, then the CPUs OODOS brought up (one).
    const std::string BANNER = TITLE_LINE + ", 1 CPU\r\n";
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

    /// (2.13, oodos#95) The main screen's terminal's text: its cells as the kernel keeps them on the video card (its
    /// surface, console.s's sc_th, its rows from the screen's top row, sc_top), a line a row with its trailing spaces
    /// cut, each ending in '\n', characters outside $20-$7E as '.', as Rig::screen_text gives the screen; but read
    /// whether or not a program holds the display (the terminal's lines go on into its cells meanwhile). Empty with
    /// no video card.
    inline std::string console_text(const Rig &rig)
    {
        constexpr uint8_t VIDEO = 9; // the OO-2's video card's module
        const auto at = [&](const char *name) {
            const auto a = rig.label_long(name);
            REQUIRE(a.has_value());
            return *a;
        };
        const auto word = [&](uint32_t a) { return static_cast<unsigned>(rig.peek_physical(a) | rig.peek_physical(a + 1) << 8); };
        if (!rig.dp_card(VIDEO))
            return {};
        const unsigned cols = word(at("sc_ncol")), rows = word(at("sc_nrow"));
        const uint16_t h = static_cast<uint16_t>(word(at("sc_th")));
        const unsigned top = rig.peek_physical(0xF900 + (at("sc_top") & 0xFF));
        if (!cols || !rows || !h)
            return {};
        const std::vector<uint8_t> b = rig.dp_read(VIDEO, h, 0, size_t{cols} * rows * 2);
        if (b.size() < size_t{cols} * rows * 2)
            return {};
        std::string out;
        for (unsigned r = 0; r < rows; ++r)
        {
            std::string line;
            for (unsigned c = 0; c < cols; ++c)
            {
                const uint8_t ch = b[(((top + r) % rows) * cols + c) * 2];
                line += ch >= 0x20 && ch < 0x7F ? static_cast<char>(ch) : '.';
            }
            line.erase(line.find_last_not_of(' ') + 1);
            out += line + '\n';
        }
        return out;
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
        /// The kit with `media` in its slot (S5's test: a card that logs what reaches it); (2.15) or another kit, `kit`.
        explicit Boot(std::shared_ptr<ooe::emu::SdMedia> media, const std::string &kit = KIT)
        {
            if (!rig.load_kit(kit) || !rig.insert_sd(std::move(media)) || !rig.add_labels(LABELS))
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
            take(); // (what came since, not yet taken)
            size_t f = out.find(text, seen);
            // (P4) The machine run 16 ms at a time, `out` searched after each: the rig's wait_for() looks only at
            // what came after the take above, so a text whose first part had already come in was never found there,
            // and the wait ran to its limit (test_oo2_sched's first launch in each case waited its 120 s for
            // "launch: done").
            for (unsigned t = 0; f == std::string::npos && t < limit_ms; t += 16)
            {
                rig.run_for(ms(16));
                take();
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
        /// (2.13, oodos#95) Commands typed on the USB keyboard at the main screen's shell, and its prompt waited for
        /// on the screen (command(), prompt()), for a test of what needs the screen; else COM1's shell, typed on COM1.
        bool main_screen = false;
        /// (2.13) With main_screen: `out` the main screen's lines as they come (screen_take), COM1's in `com1`, for a
        /// test that reads what a program on the main screen prints.
        bool screen_log = false;
        std::string com1;
        std::vector<std::string> kept, shown; // screen_take's: the rows gone from the screen, and the screen
        size_t old = 0; // screen_take's: the rows at the screen's top from before the last line typed (left out)
        size_t cursor = 0; // screen_take's: the cursor's row when it last read the screen

        /// What came since the last take: COM1's into `out`, or with screen_log, into `com1`, and the screen's lines
        /// into `out`.
        void take()
        {
            if (!screen_log)
            {
                out += com1_text(rig.take_output());
                return;
            }
            com1 += com1_text(rig.take_output());
            screen_take();
        }

        /// (2.14, oodos#182) COM1's bytes as a terminal shows them: each APC string, ESC _ ... ESC \ (the debug
        /// channel's markers: its lines' and the setting's), hidden, so a test matches COM1's text as it reads on a
        /// terminal, whatever marker OODOS sent between. A string cut between two takes is hidden whole (held here).
        /// With com1_raw, the bytes as they came: the debug channel's own tests, which read the markers.
        bool com1_raw = false;
        std::string com1_text(const std::string &bytes)
        {
            if (com1_raw)
                return bytes;
            std::string t;
            for (const char c : bytes)
            {
                switch (apc)
                {
                case 0: // ground
                    if (c == '\x1b')
                        apc = 1;
                    else
                        t += c;
                    break;
                case 1: // ESC: an APC string's start, or the ESC kept
                    if (c == '_')
                        apc = 2;
                    else
                    {
                        t += '\x1b';
                        if (c != '\x1b')
                        {
                            t += c;
                            apc = 0;
                        }
                    }
                    break;
                case 2: // in the string
                    if (c == '\x1b')
                        apc = 3;
                    break;
                default: // in the string, after ESC: \ ends it
                    apc = c == '\\' ? 0 : c == '\x1b' ? 3 : 2;
                    break;
                }
            }
            return t;
        }
        int apc = 0; // com1_text's state: 0 ground, 1 an ESC held, 2 in an APC string, 3 there after an ESC

        /// The screen's rows read into `out`: those that scrolled off or were cleared since the last read (`kept`),
        /// then the screen's own, down to its last row with text, each ended with CR LF as COM1's lines are. A row
        /// is taken as gone when the rows below it moved up into its place; the last row with text may still be
        /// being written, so it isn't compared.
        void screen_take()
        {
            std::vector<std::string> now;
            const std::string s = console_text(rig);
            for (size_t i = 0; i < s.size();)
            {
                const size_t j = s.find('\n', i);
                now.push_back(s.substr(i, j == std::string::npos ? std::string::npos : j - i));
                i = j == std::string::npos ? s.size() : j + 1;
            }
            static const auto row = rig.label_long("sc_row");
            const size_t cur = row ? rig.peek_physical(0xF900 + (*row & 0xFF)) : now.size();
            size_t last = shown.size();
            while (last > 0 && shown[last - 1].empty())
                --last;
            if (last > 0 && now != shown)
            {
                // Unmoved (k 0): the rows above the line the cursor was on, and the row before that, as they were (a
                // line being edited across the last column changes the row before the cursor's).
                const size_t fixed = std::min(last - 1, cursor > 0 ? cursor - 1 : 0);
                size_t k = 0;
                for (; k < last; ++k)
                {
                    bool same = true;
                    for (size_t i = 0; i + k + 1 < last && (k > 0 || i < fixed) && same; ++i)
                        same = i < now.size() && now[i] == shown[i + k];
                    if (same)
                        break;
                }
                // k rows moved off the top; none matching: the screen was cleared, every row of it gone.
                for (size_t i = old; i < (k < last ? k : last); ++i)
                    kept.push_back(shown[i]);
                old = old > k ? old - k : 0;
            }
            shown = now;
            cursor = cur;
            out.clear();
            // A row as wide as the screen went on into the next (a line longer than a row, wrapped): no CR LF after it.
            static const auto ncol = rig.label_long("sc_ncol");
            const size_t cols = ncol ? word(*ncol) : 0;
            const auto end = [&](const std::string &r) { return r.size() == cols ? "" : "\r\n"; };
            for (const auto &r : kept)
                out += r + end(r);
            // The rows above the cursor's ended; the cursor's own row is still being written: no CR LF after it.
            size_t n = now.size();
            while (n > 0 && now[n - 1].empty())
                --n;
            for (size_t i = old; i < n; ++i)
                out += now[i] + (i < cur ? end(now[i]) : "");
        }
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

    inline std::string screen_prompt(Boot &m, unsigned limit_ms, const std::string &prompt);
    inline void usb_command(Boot &m, const std::string &line);

    /// COM1 until the shell's prompt comes again (`limit_ms` of the machine's time); (2.13) with `main_screen`, the
    /// screen until its shell's does (screen_prompt).
    inline bool prompt(Boot &m, unsigned limit_ms = 30000)
    {
        return m.main_screen ? !screen_prompt(m, limit_ms, PROMPT).empty() : m.until(PROMPT, limit_ms);
    }

    /// `line` typed on COM1 at the shell's prompt, what was said before cleared from `out`; (2.13) with
    /// `main_screen`, on the USB keyboard at the screen's (usb_command).
    inline void command(Boot &m, const std::string &line)
    {
        if (m.main_screen)
        {
            usb_command(m, line);
            return;
        }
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

    // ---- (2.13, oodos#95) terminal 0, the main screen's, with the USB keyboard ----------------------------------
    // COM1 is a terminal of its own: what a program on the main screen prints is on the screen alone (its ESC _
    // lines, and (2.14) D-Flat's dfp_say's debug lines, reach COM1 too). These read its rows (console_text).
    // Text typed on the USB keyboard (the test API's type_usb()) comes out exactly as written, whatever the card's
    // Caps Lock is (ooe-6502#66).

    /// The screen's rows, the blank ones at its foot dropped.
    inline std::vector<std::string> screen_rows(const Rig &rig)
    {
        std::vector<std::string> rows;
        const std::string s = console_text(rig);
        size_t i = 0;
        while (i < s.size())
        {
            const size_t j = s.find('\n', i);
            rows.push_back(s.substr(i, j == std::string::npos ? std::string::npos : j - i));
            i = j == std::string::npos ? s.size() : j + 1;
        }
        while (!rows.empty() && rows.back().empty())
            rows.pop_back();
        return rows;
    }

    /// Run until the screen shows `text` (`limit_ms` of the machine's time), COM1's output gathered into `out`.
    inline bool screen_until(Boot &m, const std::string &text, unsigned limit_ms = 15000)
    {
        for (unsigned t = 0; t <= limit_ms; t += 16)
        {
            m.take();
            if (console_text(m.rig).find(text) != std::string::npos)
                return true;
            m.rig.run_for(ms(16));
        }
        std::printf("  no \"%s\" on the screen:\n%s\n", text.c_str(), console_text(m.rig).c_str());
        return false;
    }

    /// The main screen's shell at its prompt again after a line typed there (usb_command): the screen's last row
    /// `prompt` alone, with a row above it (the line's own). What the screen shows from the line's row on, its rows
    /// each ended with CR LF as COM1's would be; empty if the prompt didn't come in `limit_ms`, said.
    inline std::string screen_prompt(Boot &m, unsigned limit_ms = 30000, const std::string &prompt = PROMPT);
    inline std::string screen_prompt(Boot &m, unsigned limit_ms, const std::string &prompt)
    {
        std::string bare = prompt;
        bare.erase(bare.find_last_not_of(' ') + 1);
        for (unsigned t = 0; t <= limit_ms; t += 16)
        {
            m.take();
            const auto rows = screen_rows(m.rig);
            if (m.screen_log) // (the line's own row ended, and a prompt on a row after it: alone, or with what a
            {                 // program in the background printed beside it, or typed after it)
                const size_t first = m.out.find("\r\n");
                if (first != std::string::npos)
                {
                    const std::string rest = "\r\n" + m.out.substr(first + 2) + "\r\n";
                    if (rest.find("\r\n" + bare + "\r\n") != std::string::npos || rest.find(prompt) != std::string::npos)
                        return m.out;
                }
            }
            else if (rows.size() >= 2 && rows.back() == bare)
            {
                std::string o;
                for (const auto &r : rows)
                    o += r + "\r\n";
                return o;
            }
            m.rig.run_for(ms(16));
        }
        std::printf("  no prompt again on the screen:\n%s\n", console_text(m.rig).c_str());
        return {};
    }

    /// `line` typed on the USB keyboard at the main screen's prompt, so that what the screen shows after is this
    /// line's: with screen_log, `out` the screen's lines from the prompt's row on (the rows above it left out);
    /// else the screen cleared first (CLS, its prompt then its only row), and COM1's output so far cleared from `out`.
    /// (screen_log) `out` from the cursor's row on: the screen's lines above it left out.
    inline void screen_mark(Boot &m)
    {
        m.com1 += m.com1_text(m.rig.take_output());
        const auto rows = screen_rows(m.rig);
        m.kept.clear();
        m.shown.clear();
        m.old = rows.empty() ? 0 : rows.size() - 1;
        m.screen_take();
        m.seen = 0;
    }

    inline void usb_command(Boot &m, const std::string &line)
    {
        if (m.screen_log)
        {
            screen_mark(m);
            REQUIRE(m.rig.type_usb(line + "\r"));
            return;
        }
        REQUIRE(m.rig.type_usb("CLS\r"));
        for (unsigned t = 0; t < 30000; t += 16)
        {
            const auto rows = screen_rows(m.rig);
            if (rows.size() == 1 && !rows[0].empty() && rows[0].back() == '>') // (a prompt alone, in any folder)
                break;
            m.rig.run_for(ms(16));
        }
        m.rig.take_output();
        m.out.clear();
        m.com1.clear();
        m.seen = 0;
        m.kept.clear();
        m.shown.clear();
        REQUIRE(m.rig.type_usb(line + "\r"));
    }

    /// `line` (CLS, CLEAR) typed on the USB keyboard at the main screen's prompt, and the screen until it is cleared:
    /// the prompt alone on its top row (any folder's). The line shown first, then Return, so a screen with the prompt
    /// alone before it isn't taken for the clear.
    inline bool usb_clear(Boot &m, const std::string &line, unsigned limit_ms = 15000)
    {
        if (m.screen_log)
            screen_mark(m);
        REQUIRE(m.rig.type_usb(line));
        if (!screen_until(m, "> " + line, limit_ms))
            return false;
        REQUIRE(m.rig.type_usb("\r"));
        for (unsigned t = 0; t <= limit_ms; t += 16)
        {
            m.rig.run_for(ms(16));
            const auto rows = screen_rows(m.rig);
            if (rows.size() == 1 && !rows[0].empty() && rows[0].back() == '>')
            {
                if (m.screen_log)
                    screen_mark(m);
                return true;
            }
        }
        std::printf("  no clear on the screen:\n%s\n", console_text(m.rig).c_str());
        return false;
    }

    /// The main screen's shell at its prompt: the screen until its last row is the prompt alone (after Startup, whose
    /// lines are the screen's).
    inline bool screen_ready(Boot &m, unsigned limit_ms = 30000)
    {
        std::string bare = PROMPT;
        bare.erase(bare.find_last_not_of(' ') + 1);
        for (unsigned t = 0; t <= limit_ms; t += 16)
        {
            const auto rows = screen_rows(m.rig);
            if (!rows.empty() && rows.back() == bare)
                return true;
            m.rig.run_for(ms(16));
        }
        std::printf("  no prompt on the screen:\n%s\n", console_text(m.rig).c_str());
        return false;
    }

    /// Both shells at their first prompts: the boot until COM1's, then the screen's (screen_ready).
    inline bool both_prompts(Boot &m, unsigned limit_ms = 30000)
    {
        return m.until(PROMPT, limit_ms) && screen_ready(m, limit_ms);
    }

    /// The program `line` names started at the prompt, and its line "NAME: at ..." waited for: what it says.
    inline std::map<std::string, uint32_t> start_at(Boot &m, const std::string &line, const std::string &name)
    {
        command(m, line);
        REQUIRE(m.until(name + ": at "));
        for (unsigned t = 0; t < 1000 && addresses(m.out, name).empty(); ++t)
        {
            m.rig.run_for(ms(1));
            m.take();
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
