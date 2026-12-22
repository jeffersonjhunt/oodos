#pragma once

/**
 * @file fs_rig.h
 * @brief What the tests of progs/fstest.c's scripts share (S6's test_oo2_fs, S9's test_oo2_cpm): the kit booted from a
 * card, FSTEST run by the shell with a script, its log read back; files read from the card's FAT root; the logs
 * compared. Moved here from test_oo2_fs.cpp unchanged (S9).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The including test includes kernel_rig.h first and defines OODOS_PROGCARD.
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace oodos_rig
{
    const std::string RUNNING = "fstest: running\r\n", ENDED = "fstest: done\r\n";
    /// Before each script on the OO-2: the system volume out of the way (its line taken out of the log).
    const std::string UNSYS = "umount SYSTEM\n";

    /// A link's symbols, each name's address: ld65's label file ("al 030024 .imp_read").
    std::map<std::string, uint32_t> symbols(const std::string &path)
    {
        std::map<std::string, uint32_t> m;
        std::ifstream f(path);
        std::string line;
        while (std::getline(f, line))
        {
            if (line.rfind("al ", 0) == 0)
            {
                std::istringstream in(line.substr(3));
                std::string addr, name;
                if (in >> addr >> name && name.size() > 1 && name[0] == '.')
                    m[name.substr(1)] = static_cast<uint32_t>(std::strtoul(addr.c_str(), nullptr, 16));
            }
        }
        return m;
    }

    uint32_t sym(const std::map<std::string, uint32_t> &m, const std::string &name)
    {
        const auto i = m.find(name);
        if (i == m.end())
            std::printf("  no symbol %s\n", name.c_str());
        REQUIRE(i != m.end());
        return i->second;
    }

    /// A file in a card's FAT16 root (tools/mkcard.py's card: each file one run of clusters): its bytes.
    std::vector<uint8_t> fat_file(const std::vector<uint8_t> &card, const std::string &name)
    {
        auto u16 = [&](size_t at) { return static_cast<unsigned>(card[at] | card[at + 1] << 8); };
        const unsigned bps = u16(11), spc = card[13], reserved = u16(14), fats = card[16], roots = u16(17),
                       fatsz = u16(22);
        const size_t root = static_cast<size_t>(reserved + fats * fatsz) * bps;
        const size_t data = root + static_cast<size_t>(roots) * 32;
        char want[11];
        std::memset(want, ' ', sizeof want);
        const size_t dot = name.find('.');
        std::memcpy(want, name.data(), std::min<size_t>(dot, 8));
        if (dot != std::string::npos)
            std::memcpy(want + 8, name.data() + dot + 1, std::min<size_t>(name.size() - dot - 1, 3));
        for (unsigned i = 0; i < roots; ++i)
        {
            const size_t e = root + i * 32;
            if (std::memcmp(&card[e], want, 11) != 0)
                continue;
            const unsigned cluster = u16(e + 26);
            const uint32_t size = card[e + 28] | card[e + 29] << 8 | card[e + 30] << 16 | card[e + 31] << 24;
            const size_t at = data + static_cast<size_t>(cluster - 2) * spc * bps;
            return {card.begin() + static_cast<std::ptrdiff_t>(at),
                    card.begin() + static_cast<std::ptrdiff_t>(at + size)};
        }
        std::printf("  no %s on the card\n", name.c_str());
        REQUIRE(false);
        return {};
    }

    /// The kit booted from `card` in a card in memory (its bytes the test's to read), to the shell's prompt.
    struct Fs : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;
        std::map<std::string, uint32_t> prog; // FSTEST's script, log and loglen, where it said they are
        std::string logged;                   // its log, read as it said it was done

        static std::shared_ptr<ooe::emu::MemoryMedia> make(const std::string &card)
        {
            std::vector<uint8_t> bytes = read_file(card);
            if (bytes.empty())
                std::printf("  no card at %s\n", card.c_str());
            REQUIRE(!bytes.empty());
            return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
        }
        /// `at`: the clock set to it before the boot; none, the clock LOST, so liboofs writes no dates (s-rtc.md) and
        /// the volumes compare byte for byte with the host's, which has no clock.
        explicit Fs(const std::string &card = OODOS_PROGCARD, const RtcTime *at = nullptr) : Fs(make(card), at) {}
        explicit Fs(std::shared_ptr<ooe::emu::MemoryMedia> m, const RtcTime *at = nullptr)
            : Boot(m), media(std::move(m))
        {
            if (at)
                set_clock(rig, *at);
            else
                lose_clock(rig);
            REQUIRE(prompt(*this));
        }

        /// FSTEST run by the shell, `script` (after UNSYS) written where it says; `before_go` then (the card's switch,
        /// say), and a key: back once it says it is running.
        void start(const std::string &script, void (*before_go)(Fs &) = nullptr)
        {
            prog = start_at(*this, "FSTEST", "fstest");
            const std::string all = UNSYS + script;
            std::vector<uint8_t> s(all.begin(), all.end());
            s.push_back(0);
            REQUIRE(s.size() <= 8192);
            rig.write_physical(sym(prog, "script"), s);
            if (before_go)
                before_go(*this);
            rig.type("g");
            REQUIRE(until(RUNNING));
        }
        /// Run on until the program says it is done (limit: the machine's own time); its log read then, before the
        /// shell's prompt; then the prompt. The log.
        std::string finish(unsigned limit_ms = 600000)
        {
            const bool ended = rig.wait_for(ENDED, ms(limit_ms));
            out += rig.take_output();
            if (!ended)
                std::printf("  the program didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            logged = log();
            // The shell's prompt again, whatever its folder: with the card's switch on it can't mount SYSTEM.OOF
            // again, and says so ("(no volume)> ").
            REQUIRE(until("> ", 30000));
            return logged;
        }
        std::string run(const std::string &script, unsigned limit_ms = 600000)
        {
            start(script);
            return finish(limit_ms);
        }
        /// The log as it is now, UNSYS's line taken out.
        std::string log() const
        {
            const uint32_t n = rig.peek_physical(sym(prog, "loglen")) | rig.peek_physical(sym(prog, "loglen") + 1) << 8 |
                               rig.peek_physical(sym(prog, "loglen") + 2) << 16;
            const std::vector<uint8_t> b = rig.read_physical(sym(prog, "log"), n);
            std::string l(b.begin(), b.end());
            if (l.compare(0, 14, "umount SYSTEM:") == 0)
                l.erase(0, l.find('\n') + 1);
            return l;
        }
        std::vector<uint8_t> image(const std::string &name) const { return fat_file(media->bytes(), name); }
        /// The card out, and the same bytes back in as a new card (a card change: what the card held is kept).
        /// (oodos#209) Then run until the card has started up (its STATUS's READY) and the kernel has noticed the
        /// change: the card's interrupt served, its handler (sd_irq) noting it in sd_chg, or the note already taken
        /// (bc_chg), in place of a fixed 80 ms. The next block call takes it (blk_enter), which the test then checks.
        void change()
        {
            auto next = std::make_shared<ooe::emu::MemoryMedia>(media->bytes(), "card");
            rig.eject_sd();
            rig.run_for(ms(5)); // (the card out of its slot a moment)
            REQUIRE(rig.insert_sd(next));
            media = std::move(next);
            const auto chg = rig.label_long("sd_chg"), told = rig.label_long("bc_chg");
            REQUIRE(chg.has_value() && told.has_value());
            ooe::emu::SdCard *sd = rig.sd();
            REQUIRE(sd != nullptr);
            const bool noticed = run_until(
                *this,
                [&] {
                    return (sd->peek(ooe::emu::SdCard::STATUS) & ooe::emu::SdCard::READY) && !sd->irq() &&
                           ((rig.peek_physical(*chg) & 0x80) || rig.peek_physical(*told) != 0);
                },
                5000);
            if (!noticed)
                std::printf("  the card change not noticed by the kernel\n");
            REQUIRE(noticed);
        }
    };

    /// The logs the same, line for line; the first difference said.
    bool same_log(const std::string &oo2, const std::string &host)
    {
        if (oo2 == host)
            return true;
        std::istringstream a(oo2), b(host);
        std::string la, lb;
        for (unsigned n = 1;; ++n)
        {
            const bool ga = static_cast<bool>(std::getline(a, la)), gb = static_cast<bool>(std::getline(b, lb));
            if (!ga && !gb)
                break;
            if (!ga || !gb || la != lb)
            {
                std::printf("  the logs differ at line %u:\n    OO-2: %s\n    host: %s\n", n, ga ? la.c_str() : "(end)",
                            gb ? lb.c_str() : "(end)");
                break;
            }
        }
        return false;
    }

    bool has(const std::string &log, const std::string &line)
    {
        const bool got = log.find(line + "\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in the log:\n%s\n", line.c_str(), log.c_str());
        return got;
    }

    std::string e(unsigned code) { return "e=" + std::to_string(code); }
} // namespace oodos_rig
