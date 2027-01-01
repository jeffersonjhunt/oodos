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
#include "dp_card.h"
#include "ds3231.h"
#include "oo2_bridge.h"
#include "sd_card.h"
#include "usb_card.h"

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
    /// The kernel's version as kernel.inc says it (test/oo2/CMakeLists.txt reads it): "2.18", and the banner's title
    /// line, "OODOS 2.18 build 119" (" beta" before " build" while OS_DEV is 1), which VER says too.
    const std::string VERSION = std::to_string(OODOS_OS_MAJOR) + "." + std::to_string(OODOS_OS_MINOR);
    const std::string TITLE_LINE =
        std::string(OODOS_OS_TITLE) + (OODOS_OS_DEV ? " beta" : "") + " build " + std::to_string(OODOS_OS_BUILD);
    const std::string TITLE = TITLE_LINE + "\r\n";
    /// (2.14, oodos issue 186) The banner's first line: the title line, then the CPUs OODOS brought up (one).
    const std::string BANNER = TITLE_LINE + ", 1 CPU\r\n";
    /// The title before its build number: what a test looks for when the number doesn't matter.
    const std::string TITLE_START = TITLE_LINE.substr(0, TITLE_LINE.rfind(' ') + 1);
    /// (S8) The kernel's console, where a card with no SYSTEM.OOF (card.img: BOOT.BIN alone) ends its boot.
    const std::string IDLE = "OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.\r\n";
    const std::string MONITOR = "monitor: ? for its commands\r\n*";
    constexpr uint32_t IO = 0xF80000, BLOCK = 0x1000;

    std::vector<uint8_t> read_file(const std::string &path)
    {
        // (oodos#254) One sized read: a card is 128 MB, too slow a character at a time in an unoptimised build.
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f)
            return {};
        std::vector<uint8_t> bytes(static_cast<size_t>(f.tellg()));
        f.seekg(0);
        f.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        return f ? bytes : std::vector<uint8_t>{};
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

    /// (oodos#207) The main screen's terminals' output as a stream, as COM1's is its bytes: each byte TERM.BIN's parser
    /// takes (term.s's t_do stores each one in t_ch, whoever sent it: a program's line, the kernel's own messages),
    /// kept for the terminal it went to (vt_at as it is stored: console.s sets it before each call of TERM.BIN's), in
    /// the order the CPU stored them. A sixel image's data (ESC P ... q) isn't in it: TERM.BIN's image reader takes
    /// those bytes, not the parser; a test of an image reads its pixels. Read from the bus as a logic analyser would
    /// (the test API's cycle observer), so OODOS runs as it does without it, and what a test reads doesn't depend on
    /// when it looks: the screen's own rows (console_text) are its picture of the same bytes, read once the output is
    /// complete. Empty again for each machine built (a power cycle's).
    ///
    /// It also watches, the same way: kbd.s's kb_usb, the USB card's pass, from its entry to its return (usb_idle),
    /// and the bytes the CPU took from COM1's receive FIFO (its RBR read with LCR's DLAB clear: com1_rx).
    struct TermStream : ooe::emu::MachineObserver
    {
        static constexpr unsigned VTS = 4; // kernel.inc's K_VTS: the main screen's terminals
        std::string term[VTS];
        uint32_t ch = 0, vt = 0; // t_ch's and vt_at's addresses
        const Rig *rig = nullptr;
        uint32_t kb_usb = 0; // kb_usb's address
        bool in_usb = false; // in kb_usb: from its first opcode fetched to the fetch at its return address
        uint32_t usb_ret = 0;
        uint64_t com1_rx = 0; // COM1's received bytes the CPU took (RBR reads, DLAB clear)
        static constexpr uint32_t COM1_RBR = 0xF86000; // backplane.inc's COM1 + UART_RBR
        static constexpr uint16_t COM1_LCR = 0x6003;   // (its LCR, by peek_io: DLAB $80)
        ReadCpu cpu;

        void on_cycle(const ooe::emu::BusCycle &c) override
        {
            if (c.dma || c.master)
                return;
            const uint32_t a = uint32_t{c.bank} << 16 | c.addr;
            if (c.sync)
            {
                if (a == kb_usb && !in_usb && cpu)
                {
                    // Its caller's return: the JSR's last byte's address, on the stack (bank 0), plus one.
                    const uint16_t s = cpu().s;
                    const uint16_t r = static_cast<uint16_t>(rig->peek_cpu(uint16_t(s + 1)) | rig->peek_cpu(uint16_t(s + 2)) << 8);
                    usb_ret = (a & 0xFF0000) | static_cast<uint16_t>(r + 1);
                    in_usb = true;
                }
                else if (in_usb && a == usb_ret)
                    in_usb = false;
            }
            else if (c.write)
            {
                if (a == ch)
                {
                    const unsigned t = rig->peek_physical(vt);
                    if (t < VTS)
                        term[t] += static_cast<char>(c.data);
                }
            }
            else if (a == COM1_RBR && !(rig->session().peek_io(COM1_LCR) & 0x80))
                ++com1_rx;
        }
        void attach(const ooe::emu::Decoder &, const std::string &, ReadCpu read) override
        {
            for (std::string &t : term)
                t.clear();
            in_usb = false;
            com1_rx = 0;
            cpu = std::move(read);
        }
        void detach() override {}
    };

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
            watch();
        }
        /// The kit with `media` in its slot (S5's test: a card that logs what reaches it); (2.14) or another kit, `kit`;
        /// (oodos issue 252) with the emulator's CPU 1 switch `cpu1` (the dual-816 card's kit, oo2/0.16: its second CPU
        /// fitted only with it on).
        explicit Boot(std::shared_ptr<ooe::emu::SdMedia> media, const std::string &kit = KIT, bool cpu1 = false)
        {
            rig.set_cpu1(cpu1);
            if (!rig.load_kit(kit) || !rig.insert_sd(std::move(media)) || !rig.add_labels(LABELS))
            {
                std::printf("  %s\n", rig.error().c_str());
                REQUIRE(false);
            }
            watch();
        }
        ~Boot() { rig.set_observer(nullptr); }
        Boot(const Boot &) = delete;
        Boot &operator=(const Boot &) = delete;

        /// (oodos#207) The main screen's terminals' output, a stream each (TermStream), from the machine's start.
        std::unique_ptr<TermStream> stream = std::make_unique<TermStream>();
        void watch()
        {
            const auto ch = rig.label_long("t_ch"), vt = rig.label_long("vt_at");
            REQUIRE(ch.has_value());
            REQUIRE(vt.has_value());
            stream->ch = *ch;
            stream->vt = *vt;
            const auto usb = rig.label_long("kb_usb");
            REQUIRE(usb.has_value());
            stream->kb_usb = *usb;
            stream->rig = &rig;
            rig.set_observer(stream.get());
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
        /// (2.13) With main_screen: `out` the main screen's output as it comes, COM1's in `com1`, for a test that
        /// reads what a program on the main screen prints. (oodos#207) The output is the terminal's stream
        /// (TermStream), as `out` is COM1's bytes without it: what was sent to the screen, in its order, whatever the
        /// screen showed when.
        bool screen_log = false;
        std::string com1;
        /// (oodos#207) The main screen's terminal `vt`'s output since screen_mark() (or the machine's start), its ESC _
        /// strings hidden as the screen drops them; take() adds to it. With screen_log, `out` gets the same.
        std::string scr;
        unsigned vt = 0;
        size_t taken = 0; // take()'s: the bytes of terminal vt's stream already in `screen`
        int sapc = 0;     // the screen's ESC _ strings' state (hide_apc)

        /// What came since the last take: COM1's into `out`, or with screen_log, into `com1`, and (oodos#207) the main
        /// screen's terminal's into `scr`, and with screen_log into `out`.
        void take()
        {
            const std::string &t = stream->term[vt];
            if (taken > t.size())
                taken = 0; // (a new machine)
            const std::string s = hide_apc(t.substr(taken), sapc);
            taken = t.size();
            scr += s;
            if (!screen_log)
            {
                out += com1_text(rig.take_output());
                return;
            }
            com1 += com1_text(rig.take_output());
            out += s;
        }

        /// (2.14, oodos#182) COM1's bytes as a terminal shows them: each APC string, ESC _ ... ESC \ (the debug
        /// channel's markers: its lines' and the setting's), hidden, so a test matches COM1's text as it reads on a
        /// terminal, whatever marker OODOS sent between. A string cut between two takes is hidden whole (held here).
        /// With com1_raw, the bytes as they came: the debug channel's own tests, which read the markers.
        bool com1_raw = false;
        std::string com1_text(const std::string &bytes) { return com1_raw ? bytes : hide_apc(bytes, apc); }
        int apc = 0; // com1_text's state
        /// `bytes` with their APC strings hidden, `apc` the state between calls: 0 ground, 1 an ESC held, 2 in an APC
        /// string, 3 there after an ESC.
        static std::string hide_apc(const std::string &bytes, int &apc)
        {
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
    /// (oodos#207) What the shell sends the main screen's terminal before each prompt: ESC [ 6 n, where is the cursor
    /// (its answer says whether the prompt needs a row of its own), as the screen's output stream holds it.
    const std::string ASK = "\x1b[6n";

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

    /// (oodos#207) The machine run until `done` holds (`limit_ms` of the machine's time at most, the failure's stop),
    /// what came taken (Boot::take) before each look: a condition on what has arrived, never on when it is looked at.
    template <typename Done> inline bool run_until(Boot &m, Done done, unsigned limit_ms)
    {
        for (unsigned t = 0;; t += 16)
        {
            m.take();
            if (done())
                return true;
            if (t >= limit_ms)
                return false;
            m.rig.run_for(ms(16));
        }
    }

    /// (oodos#207) A line typed and its answer in `s`, a terminal's output from the line on: the line ended (its CR LF,
    /// the first), then `prompt` (" > " alone: a prompt in any folder) after it: the shell back at its prompt.
    inline bool line_and_prompt(const std::string &s, const std::string &prompt)
    {
        const size_t first = s.find("\r\n");
        return first != std::string::npos && s.find(prompt, first + 2) != std::string::npos;
    }

    /// Run until the main screen's terminal has been sent `text` since the last screen_mark() (`limit_ms` of the
    /// machine's time); COM1's output gathered into `out` (or with screen_log, `com1`).
    inline bool screen_until(Boot &m, const std::string &text, unsigned limit_ms = 15000)
    {
        if (run_until(m, [&] { return m.scr.find(text) != std::string::npos; }, limit_ms))
            return true;
        std::printf("  no \"%s\" sent to the screen:\n%s\n", text.c_str(), m.scr.c_str());
        return false;
    }

    /// The main screen's shell at its prompt again after a line typed there (usb_command): the line ended, then
    /// `prompt`, in the screen's output since the mark (line_and_prompt). (oodos#207) That output, the line's echo
    /// on (with screen_log `out`, which the test may have cleared meanwhile); empty if the prompt didn't come in
    /// `limit_ms`, said.
    inline std::string screen_prompt(Boot &m, unsigned limit_ms = 30000, const std::string &prompt = PROMPT);
    inline std::string screen_prompt(Boot &m, unsigned limit_ms, const std::string &prompt)
    {
        const std::string &o = m.screen_log ? m.out : m.scr;
        if (run_until(m, [&] { return line_and_prompt(o, prompt); }, limit_ms))
            return o;
        std::printf("  no prompt again sent to the screen:\n%s\n", o.c_str());
        return {};
    }

    /// (oodos#207) What the main screen's terminal is sent from now on, alone: `scr` (and with screen_log `out`)
    /// begun afresh, what came before taken first (COM1's into `com1` with screen_log); the terminal read from now
    /// the one shown (vt_show), the one the USB keyboard types to.
    inline void screen_mark(Boot &m)
    {
        m.take();
        const auto shown = m.rig.label_long("vt_show"); // (the terminal the USB keyboard types to: its output from now)
        REQUIRE(shown.has_value());
        const unsigned vt = m.rig.peek_physical(*shown);
        if (vt < TermStream::VTS && vt != m.vt)
        {
            m.vt = vt;
            m.taken = m.stream->term[vt].size();
            m.sapc = 0;
        }
        m.scr.clear();
        if (m.screen_log)
            m.out.clear();
        m.seen = 0;
    }

    /// `line` typed on the USB keyboard at the main screen's prompt, so that what the screen is sent after is this
    /// line's (screen_mark): with screen_log in `out`; else the screen cleared first (CLS, its prompt then its only
    /// row), and COM1's output so far cleared from `out`.
    inline void usb_command(Boot &m, const std::string &line)
    {
        if (m.screen_log)
        {
            screen_mark(m);
            REQUIRE(m.rig.type_usb(line + "\r"));
            return;
        }
        screen_mark(m);
        REQUIRE(m.rig.type_usb("CLS\r"));
        if (!run_until(m, [&] { return line_and_prompt(m.scr, "> "); }, 30000))
            std::printf("  no prompt after CLS sent to the screen:\n%s\n", m.scr.c_str());
        screen_mark(m);
        m.rig.take_output();
        m.out.clear();
        m.com1.clear();
        REQUIRE(m.rig.type_usb(line + "\r"));
    }

    /// `line` (CLS, CLEAR) typed on the USB keyboard at the main screen's prompt, and the screen until it is cleared:
    /// the line sent to the screen, Return, its prompt sent after it; then the screen's layout, the prompt alone on
    /// its top row (any folder's). What came after is the screen's from then (screen_mark).
    inline bool usb_clear(Boot &m, const std::string &line, unsigned limit_ms = 15000)
    {
        screen_mark(m);
        REQUIRE(m.rig.type_usb(line));
        if (!screen_until(m, line, limit_ms))
            return false;
        REQUIRE(m.rig.type_usb("\r"));
        if (!run_until(m, [&] { return line_and_prompt(m.scr, "> "); }, limit_ms))
        {
            std::printf("  no prompt after %s sent to the screen:\n%s\n", line.c_str(), m.scr.c_str());
            return false;
        }
        screen_mark(m);
        const auto rows = screen_rows(m.rig);
        if (rows.size() == 1 && !rows[0].empty() && rows[0].back() == '>')
            return true;
        std::printf("  no clear on the screen:\n%s\n", console_text(m.rig).c_str());
        return false;
    }

    /// The main screen's shell at its prompt: its prompt sent to the screen since the last screen_mark() (or the
    /// machine's start: the first prompt, after Startup, whose lines are the screen's).
    inline bool screen_ready(Boot &m, unsigned limit_ms = 30000)
    {
        if (run_until(m, [&] { return m.scr.find(PROMPT) != std::string::npos; }, limit_ms))
            return true;
        std::printf("  no prompt sent to the screen:\n%s\n", m.scr.c_str());
        return false;
    }

    /// (oodos#207) The USB keyboard and mouse idle: the card's queues empty (keys and buttons), its interrupt and its
    /// DMA request not pending, and kbd.s's kb_usb, the kernel's pass over the card, not running (from its entry to
    /// its return, whichever path called it: the card's interrupt, usb_irq, or the poll): the last report read and
    /// acted on (queued for the console, or taken by a program's events).
    inline bool usb_idle(const Boot &m)
    {
        const auto *usb = const_cast<Rig &>(m.rig).session().machine().find<ooe::emu::UsbCard>();
        REQUIRE(usb != nullptr);
        return usb->queued() == 0 && usb->buttons_queued() == 0 && !usb->irq() && !usb->drq() && !m.stream->in_usb;
    }

    /// (oodos#207) What the USB keyboard sent read (usb_idle) and no one inside a console call on terminal 0 (its
    /// console lock, console.s's cl_own, free): what was written to the main screen's first terminal drawn in its
    /// cells, whether or not other programs run on meanwhile.
    inline bool console_free(const Boot &m)
    {
        const auto own = m.rig.label_long("cl_own");
        REQUIRE(own.has_value());
        return usb_idle(m) && (m.rig.peek_physical(*own) | m.rig.peek_physical(*own + 1)) == 0;
    }

    /// (oodos#207) Run until every key typed on the USB keyboard has been read by the kernel (usb_idle, `limit_ms` at
    /// most). Keys typed ahead, there before what comes next.
    inline bool keys_sent(Boot &m, unsigned limit_ms = 15000)
    {
        if (run_until(m, [&] { return usb_idle(m); }, limit_ms))
            return true;
        std::printf("  the USB keyboard's keys not all sent in %u ms\n", limit_ms);
        return false;
    }

    /// (oodos#207) No one asleep on a device, a lock or the console (sched.s's k_nslp, a word a WQ_ tag). The tags a
    /// sleeper may wait on and still be quiet (kernel.inc's WQ_): WQ_KEY 1, WQ_FG 2, WQ_TIME 3, WQ_INPUT 8, WQ_SIORX
    /// 9, WQ_SIOTX 10, and WQ_KEYT's, 21-24; the rest (a file, the SD card, the console, COM1's output, the video,
    /// sound, DMA and the cards' events, the locks, (2.18) the OO-AP's WQ_AP 25) busy.
    inline bool none_busy(const Rig &rig)
    {
        const auto k = rig.label_long("k_nslp");
        REQUIRE(k.has_value());
        static const unsigned busy[] = {4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 25};
        for (unsigned tag : busy)
            if (rig.peek_physical(*k + tag * 2) | rig.peek_physical(*k + tag * 2 + 1))
                return false;
        return true;
    }

    /// (oodos#207) The machine quiet: every key typed on the USB keyboard reported and read (usb_idle; each
    /// terminal's key queue and input queue empty), nothing on the run queue and the CPU in the idle loop, and
    /// no one asleep on a device, a lock or the console (only on a key, an input event, the foreground, a deadline or
    /// COM2): what the keys asked for done, the programs waiting for more. The stable end state a test of keys checks
    /// after, in place of a fixed time.
    /// With `deadlines`, a sleeper on a deadline (WQ_TIME: a program's TM_SLEEP, a time-out it waits out) is busy
    /// too: what the keys asked for done, the time-outs they started run out.
    inline bool quiet(const Boot &m, bool deadlines = false)
    {
        const Rig &rig = m.rig;
        constexpr unsigned TERMS = TermStream::VTS + 1; // kernel.inc's K_TERMS
        const auto at = [&](const char *name) {
            const auto a = rig.label_long(name);
            REQUIRE(a.has_value());
            return *a;
        };
        const auto word = [&](uint32_t a) { return static_cast<unsigned>(rig.peek_physical(a) | rig.peek_physical(a + 1) << 8); };
        if (!usb_idle(m))
            return false;
        for (unsigned t = 0; t < TERMS; ++t)
            if (rig.peek_physical(at("kq_head") + t) != rig.peek_physical(at("kq_tail") + t))
                return false;
        for (unsigned t = 0; t < TermStream::VTS; ++t)
            if (rig.peek_physical(at("iq_head") + t) != rig.peek_physical(at("iq_tail") + t))
                return false;
        if (word(at("k_rqh")))
            return false;
        const auto &r = rig.regs816();
        const uint32_t pc = uint32_t{r.pbr} << 16 | r.pc, idle = at("k_idle_loop");
        if (pc < idle || pc >= idle + 0x20) // (the loop: the queue looked at, WAI)
            return false;
        if (!none_busy(rig))
            return false;
        return !deadlines || !word(at("k_nslp") + 3 * 2); // (WQ_TIME)
    }
    /// (oodos#207) Run until quiet() (`limit_ms` of the machine's time at most), what came taken meanwhile.
    inline bool settle(Boot &m, unsigned limit_ms = 15000, bool deadlines = false)
    {
        if (run_until(m, [&] { return quiet(m, deadlines); }, limit_ms))
            return true;
        std::printf("  the machine not quiet in %u ms\n", limit_ms);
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

    /// (oodos#207) The record of the live program named `name` (its record's PR_NAME, 0-padded; a live state: not
    /// free, not ended), or 0 if there is none.
    inline uint32_t program(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_STATE = 3, PR_NAME = 30, PS_FREE = 0, PS_ZOMBIE = 5; // kernel.inc's
        for (unsigned id = 1; id <= 32; ++id)
        {
            const uint32_t r = record(m, id);
            const unsigned st = m.rig.peek_physical(r + PR_STATE);
            std::string n;
            for (unsigned i = 0; i < name.size(); ++i)
                n += static_cast<char>(m.rig.peek_physical(r + PR_NAME + i));
            if (st != PS_FREE && st != PS_ZOMBIE && n == name)
                return r;
        }
        return 0;
    }
    /// (oodos#207) The bank of the code of the live program named `name` (its record's PR_ENTRY, kernel.inc's): where
    /// the CPU is while it runs its own code. (Its data, and so the addresses it says, may be in another bank.)
    inline uint8_t code_bank(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_ENTRY = 20; // kernel.inc's
        const uint32_t r = program(m, name);
        if (!r)
            std::printf("  no live program %s\n", name.c_str());
        REQUIRE(r != 0);
        return m.rig.peek_physical(r + PR_ENTRY + 2);
    }

    // ---- (oodos#222) waits on a state, in place of a fixed time ---------------------------------------------------
    // Each runs until what it names holds, and fails (false, said) if it doesn't within its limit of the machine's
    // time: never a hang, and never a pass on the limit.

    /// The video card: its commands all taken and carried out (DP_CMDTAIL up to DP_CMDHEAD) and no transfer under way
    /// (DP_STATUS's XFER): what the kernel and the programs sent it is in its registers and memory. (The low bytes
    /// alone: DP_CMDTAIL's high byte reads what the CPU's last read of its low byte latched, not the tail now. The
    /// ring is 1 KB, so a backlog of a multiple of 256 bytes would read as none: shown_frame looks only once the
    /// machine is quiet, when the kernel isn't feeding the card.)
    inline bool video_card_idle(const Rig &rig)
    {
        constexpr uint8_t VIDEO = 9; // the OO-2's video card's module
        const ooe::emu::DpCard *c = rig.dp_card(VIDEO);
        REQUIRE(c != nullptr);
        namespace dp = ooe::emu::dp;
        return c->peek(dp::CMDHEAD) == c->peek(dp::CMDTAIL) && !(c->peek(dp::STATUS) & dp::ST_XFER);
    }

    /// (oodos#222) The screen showing what was drawn: the machine quiet (settle(): the programs and the kernel done
    /// drawing), the video card idle (video_card_idle: every command carried out), then two frames on: a vertical
    /// blank that latched the registers as they now are, and a frame drawn whole from them. The card's registers
    /// read back as written and its memory as the commands left it (the test API's peek and handle_read), so a test
    /// of those needs no frame; one of the frame's pixels needs this. `limit_ms` of the machine's time at most.
    inline bool shown_frame(Boot &m, unsigned limit_ms = 15000)
    {
        if (!settle(m, limit_ms))
            return false;
        if (!run_until(m, [&] { return video_card_idle(m.rig); }, limit_ms))
        {
            std::printf("  the video card not idle in %u ms\n", limit_ms);
            return false;
        }
        const uint64_t f = m.rig.session().video_frames();
        if (run_until(m, [&] { return m.rig.session().video_frames() >= f + 2; }, limit_ms))
            return true;
        std::printf("  no two frames drawn in %u ms\n", limit_ms);
        return false;
    }

    /// (oodos#222) The SD card taken out (the test API's eject_sd()) and the kernel has served it: the card's "put in
    /// or taken out" cause cleared, which only sd.s's sd_irq does, noting the change in sd_chg for the block layer.
    /// The eject sets the cause at once, so this is the kernel's own doing, not a time.
    inline bool card_out_seen(Boot &m, unsigned limit_ms = 5000)
    {
        ooe::emu::SdCard *sd = m.rig.sd();
        REQUIRE(sd != nullptr);
        if (run_until(m, [&] { return !(sd->peek(ooe::emu::SdCard::ISR) & ooe::emu::SdCard::IRQ_CARD); }, limit_ms))
            return true;
        std::printf("  the card's removal not served in %u ms\n", limit_ms);
        return false;
    }

    /// (oodos#222, factored from fs_rig.h's change(), oodos#209) A card put in: it has started up (STATUS's READY),
    /// its "put in" cause served (sd_irq), and the kernel holds the change: noted in sd_chg, or already taken by the
    /// block layer for each unit's next call (blk.s's bc_chg).
    inline bool card_noticed(Boot &m, unsigned limit_ms = 5000)
    {
        ooe::emu::SdCard *sd = m.rig.sd();
        REQUIRE(sd != nullptr);
        const auto chg = m.rig.label_long("sd_chg"), told = m.rig.label_long("bc_chg");
        REQUIRE(chg.has_value() && told.has_value());
        if (run_until(
                m,
                [&] {
                    return (sd->peek(ooe::emu::SdCard::STATUS) & ooe::emu::SdCard::READY) && !sd->irq() &&
                           !(sd->peek(ooe::emu::SdCard::ISR) & ooe::emu::SdCard::IRQ_CARD) &&
                           ((m.rig.peek_physical(*chg) & 0x80) || m.rig.peek_physical(*told) != 0);
                },
                limit_ms))
            return true;
        std::printf("  the card change not noticed in %u ms\n", limit_ms);
        return false;
    }

    /// (oodos#222) The bytes the CPU has taken from COM1's receiver (TermStream's com1_rx: its RBR read) since `since`
    /// (a count read from m.stream->com1_rx before they were typed), `n` at least, or `stop` holding (a state in which
    /// the next byte is rightly left in the FIFO).
    template <typename Stop>
    inline bool com1_took(Boot &m, uint64_t since, uint64_t n, Stop stop, unsigned limit_ms = 1000)
    {
        if (run_until(m, [&] { return m.stream->com1_rx - since >= n || stop(); }, limit_ms))
            return true;
        std::printf("  COM1's %llu bytes not taken in %u ms\n", static_cast<unsigned long long>(n), limit_ms);
        return false;
    }
    inline bool com1_took(Boot &m, uint64_t since, uint64_t n, unsigned limit_ms = 1000)
    {
        return com1_took(m, since, n, [] { return false; }, limit_ms);
    }

    /// The ticks the live program `name` has run (its record's PR_TICKS, kernel.inc's), REQUIREd live.
    inline uint32_t cpu_ticks(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_TICKS = 68; // kernel.inc's
        const uint32_t r = program(m, name);
        if (!r)
            std::printf("  no live program %s\n", name.c_str());
        REQUIRE(r != 0);
        return static_cast<uint32_t>(m.word(r + PR_TICKS) | uint32_t{m.word(r + PR_TICKS + 2)} << 16);
    }
    /// (oodos#222) A round of the scheduler's: more ticks than a slice (kernel.inc's K_SLICE_FG, 2; a background
    /// program's is 1). A program on the run queue beside one that runs this long has had the CPU meanwhile.
    constexpr unsigned SCHED_ROUND = 2 + 1;
    /// (oodos#222) SPIN (or `name`), a program that only computes, has run `ticks` ticks on the CPU (PR_TICKS) from
    /// now: with another program asleep, the span a sleeper is watched over, in the scheduler's own count. With
    /// `ticks` SCHED_ROUND, a program that should sleep but were on the run queue would have had its turn.
    inline bool spun(Boot &m, const std::string &name = "SPIN", unsigned ticks = SCHED_ROUND, unsigned limit_ms = 5000)
    {
        const uint32_t t0 = cpu_ticks(m, name);
        if (run_until(m, [&] { return cpu_ticks(m, name) - t0 >= ticks; }, limit_ms))
            return true;
        std::printf("  %s not run %u ticks in %u ms\n", name.c_str(), ticks, limit_ms);
        return false;
    }

    /// (oodos#222) The live program `name` asleep on a deadline in IN_WAIT (WQ_INPUT, SF_TIMED), woken by it and
    /// asleep again on a new one, `n` times: its record's PR_WAKE seen to change while it sleeps so. A D-Flat program
    /// (EDIT, Basic's IDE) waits so between its timers' ticks, so this is the span over which it has done what its
    /// timers do, `n` times over, with no key or event: what bounds a check that nothing is drawn meanwhile.
    inline bool timer_wakes(Boot &m, const std::string &name, unsigned n, unsigned limit_ms = 15000)
    {
        constexpr unsigned PR_STATE = 3, PR_WAITQ = 58, PR_WAKE = 60, PR_SFLAGS = 64; // kernel.inc's
        constexpr unsigned PS_SLEEP = 4, WQ_INPUT = 8, SF_TIMED = 0x10;
        const uint32_t r = program(m, name);
        if (!r)
            std::printf("  no live program %s\n", name.c_str());
        REQUIRE(r != 0);
        const auto waiting = [&](uint32_t &wake) {
            if (m.rig.peek_physical(r + PR_STATE) != PS_SLEEP || m.word(r + PR_WAITQ) != WQ_INPUT ||
                !(m.rig.peek_physical(r + PR_SFLAGS) & SF_TIMED))
                return false;
            wake = static_cast<uint32_t>(m.word(r + PR_WAKE) | uint32_t{m.word(r + PR_WAKE + 2)} << 16);
            return true;
        };
        bool have = false;
        uint32_t last = 0;
        unsigned wakes = 0;
        if (run_until(
                m,
                [&] {
                    uint32_t w = 0;
                    if (waiting(w))
                    {
                        wakes += have && w != last;
                        have = true;
                        last = w;
                    }
                    return wakes >= n;
                },
                limit_ms))
            return true;
        std::printf("  %s woken by its deadline %u times of %u in %u ms\n", name.c_str(), wakes, n, limit_ms);
        return false;
    }
} // namespace oodos_rig
