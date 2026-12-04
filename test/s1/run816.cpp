/**
 * @file run816.cpp
 * @brief Stage S1's harness (hw/future/s1-toolchain.md): a trial image run on the emulated OO-2 through ooe-6502's
 *        test API, as the ROM monitor's C command runs a program.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * A minimal harness of S1's own, to fold onto S0's rig (test/oo2/) when that lands:
 *
 *   run816 KIT IMAGE OUTDIR [--expect LINES] [--ref IMAGE]
 *
 * 1. Kit KIT (oo2/0.5) is booted to the monitor's first prompt.
 * 2. Bank 0's stack ($4000-$7FFF) and direct page ($3F00-$3FFF) are filled with a pattern; the trial's zeroed data
 *    (banks 4-5) and its RAM device (banks $10-$1F) are cleared; IMAGE is written at $010000 by write_physical.
 * 3. "10000 C" is typed on COM1: the monitor calls the image by JSL.
 * 4. The harness stops at every s1_mark ($010004: an RTL) and records the cycle count and A (the marker's id),
 *    until the monitor's prompt comes back.
 * 5. It reports what COM1 printed (OUTDIR/com1.txt), the markers' cycles (OUTDIR/marks.txt and a summary), the
 *    stack's depth and the direct page's bytes used, and writes the RAM device's 1 MiB to OUTDIR/ramdisk.img.
 *    With --expect, COM1's trial lines must be LINES's (the host's); with --ref, the device must be IMAGE's, byte
 *    for byte. Exit 0 if every check held.
 */

#include "ooe/test_api.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace ooe::test_api;

namespace
{
    constexpr uint32_t LOAD = 0x010000, MARK = 0x010004;
    constexpr uint32_t DP_LO = 0x3F00, DP_HI = 0x3FFF;
    constexpr uint32_t STACK_LO = 0x4000, STACK_HI = 0x7FFF;
    constexpr uint32_t BSS_LO = 0x040000, BSS_SIZE = 0x20000;
    constexpr uint32_t DISK_LO = 0x100000, DISK_SIZE = 0x100000;
    constexpr uint8_t FILL = 0xA5;
    const std::string READY = "? for its commands\r\n*";

    std::vector<uint8_t> bytes_of(const std::string &path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    bool write_file(const std::string &path, const std::string &s)
    {
        std::ofstream out(path, std::ios::binary);
        out << s;
        return bool(out);
    }

    /// The lines from "S1 BEGIN" to "S1 END ..." (CR LF cut to LF), the part both builds print alike.
    std::string trial_lines(const std::string &text)
    {
        std::string s;
        for (char c : text)
            if (c != '\r')
                s += c;
        const auto b = s.find("S1 BEGIN");
        if (b == std::string::npos)
            return "";
        auto e = s.find("S1 END", b);
        if (e == std::string::npos)
            return s.substr(b);
        e = s.find('\n', e);
        return s.substr(b, e == std::string::npos ? std::string::npos : e + 1 - b);
    }

    struct Stats
    {
        uint64_t n{0}, sum{0}, min{UINT64_MAX}, max{0};
        std::vector<uint64_t> all;
        void add(uint64_t v)
        {
            n++;
            sum += v;
            min = std::min(min, v);
            max = std::max(max, v);
            all.push_back(v);
        }
        uint64_t median()
        {
            if (all.empty())
                return 0;
            std::sort(all.begin(), all.end());
            return all[all.size() / 2];
        }
    };
} // namespace

int main(int argc, char **argv)
{
    if (argc < 4)
    {
        std::printf("usage: run816 KIT IMAGE OUTDIR [--expect LINES] [--ref IMAGE]\n");
        return 2;
    }
    const std::string kit = argv[1], image = argv[2], outdir = argv[3];
    std::string expect, ref;
    for (int i = 4; i + 1 < argc; i += 2)
    {
        const std::string opt = argv[i];
        if (opt == "--expect")
            expect = argv[i + 1];
        else if (opt == "--ref")
            ref = argv[i + 1];
    }
    int failed = 0;
    auto check = [&](bool ok, const std::string &what) {
        std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
        failed += !ok;
    };

    std::printf("run816: test API %s, kit %s, image %s\n", version_string().c_str(), kit.c_str(), image.c_str());
    Rig rig;
    if (!rig.load_kit(kit))
    {
        std::printf("  FAIL load_kit: %s\n", rig.error().c_str());
        return 1;
    }
    check(rig.wait_for(READY, seconds(10)), "the kit boots to the monitor's prompt");
    rig.take_output();

    const std::vector<uint8_t> img = bytes_of(image);
    check(!img.empty() && img.size() <= 0x30000, "the image: " + std::to_string(img.size()) + " bytes");
    rig.write_physical(DP_LO, std::vector<uint8_t>(DP_HI - DP_LO + 1, FILL));
    rig.write_physical(STACK_LO, std::vector<uint8_t>(STACK_HI - STACK_LO + 1, FILL));
    rig.write_physical(BSS_LO, std::vector<uint8_t>(BSS_SIZE, 0));
    rig.write_physical(DISK_LO, std::vector<uint8_t>(DISK_SIZE, 0));
    rig.write_physical(LOAD, img);

    rig.type("10000 C\r");
    std::string out;
    std::vector<std::pair<uint16_t, uint64_t>> marks;
    const uint64_t t0 = rig.cycles();
    bool back = false;
    // Up to ten minutes of the machine's time, far more than the trial takes, half a second at a time; a return to
    // the monitor (its prompt after what the image printed: a normal end, or a BRK's) ends it.
    const auto prompt_back = [&] {
        const auto c = out.find("10000 C");
        return c != std::string::npos && out.find("\r\n*", c) != std::string::npos;
    };
    for (int slice = 0; slice < 1200 && !back; slice++)
    {
        if (rig.break_at_long(MARK, ms(500)))
        {
            marks.emplace_back(uint16_t(rig.regs816().a), rig.cycles());
            rig.run(1); // the RTL
        }
        out += rig.take_output();
        back = prompt_back();
        if (!back && !marks.empty() && marks.back().first == 9)
        {
            rig.wait_for("\r\n*", seconds(5));
            out += rig.take_output();
            back = prompt_back();
        }
    }
    out += rig.take_output();
    const uint64_t t1 = rig.cycles();
    write_file(outdir + "/com1.txt", out);
    check(back, "the image returned to the monitor (" + std::to_string(t1 - t0) + " cycles after C)");
    if (!back)
    {
        const auto &r = rig.regs816();
        std::printf("  where: PC %02X:%04X  A %04X X %04X Y %04X S %04X D %04X DBR %02X P %02X\n", r.pbr, r.pc, r.a,
                    r.x, r.y, r.s, r.d, r.dbr, r.p);
        // The return addresses on the stack (3 bytes each, as JSL leaves them) are a rough call chain: a word
        // dump of the top of the stack.
        std::printf("  stack:");
        for (uint32_t a = r.s + 1u; a <= std::min<uint32_t>(r.s + 48u, STACK_HI); a++)
            std::printf(" %02X", rig.peek_physical(a));
        std::printf("\n");
    }

    // The markers: each create's and lookup's cycles, from its _IN to its _OUT (a JSL and an RTL inside, 14 cycles).
    std::string ml;
    std::map<uint16_t, Stats> st;
    for (size_t i = 0; i < marks.size(); i++)
    {
        ml += std::to_string(marks[i].first) + " " + std::to_string(marks[i].second - t0) + "\n";
        if (i + 1 < marks.size() && marks[i + 1].first == marks[i].first + 1)
            st[marks[i].first].add(marks[i + 1].second - marks[i].second);
    }
    write_file(outdir + "/marks.txt", ml);
    const double hz = rig.cpu_hz();
    auto show = [&](const char *what, uint16_t id) {
        Stats &s = st[id];
        if (!s.n)
            return;
        std::printf("  %-14s n %3llu  min %9llu  median %9llu  mean %9llu  max %9llu cycles (median %.2f ms)\n",
                    what, (unsigned long long)s.n, (unsigned long long)s.min, (unsigned long long)s.median(),
                    (unsigned long long)(s.sum / s.n), (unsigned long long)s.max, s.median() * 1000.0 / hz);
    };
    std::printf("  CPU %u Hz; markers %zu\n", rig.cpu_hz(), marks.size());
    show("mkfs", 6);
    show("create (4 KB)", 2);
    show("lookup", 4);
    if (marks.size() >= 2)
        std::printf("  main           %llu cycles (%.1f ms)\n",
                    (unsigned long long)(marks.back().second - marks.front().second),
                    (marks.back().second - marks.front().second) * 1000.0 / hz);

    // The stack's depth: the lowest byte the run changed from the fill, the interrupts' frames included.
    const std::vector<uint8_t> stack = rig.read_physical(STACK_LO, STACK_HI - STACK_LO + 1);
    size_t low = 0;
    while (low < stack.size() && stack[low] == FILL)
        low++;
    std::printf("  stack          %zu bytes deep (from $%04X down to $%04zX)\n", stack.size() - low, STACK_HI,
                STACK_LO + low);
    const std::vector<uint8_t> dp = rig.read_physical(DP_LO, DP_HI - DP_LO + 1);
    size_t dp_used = 0, dp_top = 0;
    for (size_t i = 0; i < dp.size(); i++)
        if (dp[i] != FILL)
        {
            dp_used++;
            dp_top = i + 1;
        }
    std::printf("  direct page    %zu bytes changed, the highest at offset $%02zX\n", dp_used, dp_top ? dp_top - 1 : 0);

    const std::string lines = trial_lines(out);
    write_file(outdir + "/trial.txt", lines);
    check(lines.find("S1 END 0") != std::string::npos, "the trial says S1 END 0");
    if (!expect.empty())
    {
        std::ifstream in(expect, std::ios::binary);
        const std::string want = trial_lines(std::string((std::istreambuf_iterator<char>(in)), {}));
        check(!want.empty() && lines == want, "COM1's lines are the host's (" + expect + ")");
    }

    const std::vector<uint8_t> disk = rig.read_physical(DISK_LO, DISK_SIZE);
    {
        std::ofstream o(outdir + "/ramdisk.img", std::ios::binary);
        o.write(reinterpret_cast<const char *>(disk.data()), std::streamsize(disk.size()));
    }
    if (!ref.empty())
    {
        const std::vector<uint8_t> want = bytes_of(ref);
        size_t diff = 0, first = SIZE_MAX;
        for (size_t i = 0; i < std::min(want.size(), disk.size()); i++)
            if (want[i] != disk[i])
            {
                diff++;
                first = std::min(first, i);
            }
        check(want.size() == disk.size() && diff == 0,
              "the RAM device is the host's image byte for byte (" + std::to_string(diff) + " bytes differ" +
                  (diff ? ", the first at " + std::to_string(first) : std::string()) + ")");
    }
    std::printf("run816: %s\n", failed ? "FAILED" : "all held");
    return failed ? 1 : 0;
}
