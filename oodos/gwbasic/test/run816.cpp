/**
 * @file run816.cpp
 * @brief Runs GW-BASIC's 65816 test image (stage GW1) on ooe-6502's 65816 core, as OODOS 2.x would run it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 *   run816 flat.bin [--load ADDR:FILE]... [--dump ADDR:LEN:FILE]... [--count ADDR]... [--outcount ADDR]
 *                   [--max N] [--input FILE] [--trace N]
 *
 * run6502.cpp's arguments, for check.py and programs.py (hw/future/gwbasic2.md, section 6, T1). The image is
 * tools/gw816.py join's: code bank A's link (816a.cfg, T1's harness first) padded to 64 KB, then code bank B's.
 * They load at banks $02 and $03, and the workspace is bank $01: DBR, so a 16-bit address of --load, --dump and
 * --outcount is the workspace's, where 1.x's flat image had its test data. The direct page and the stack are
 * bank 0's, as OODOS 2.x gives a program: D = 0, S = $01FF. It starts at $02:0000 (the harness's START) in
 * native mode with 8-bit registers, as OODOS 2.x starts a program.
 *
 * OODOS 2.x's one entry, OS_CALL ($00:F800, JSL; the function in X, 16-bit registers), is answered here, not run,
 * for the console group alone, as GW1's BDOS shim (816/bdos.s) calls it; anything else stops the run, an error:
 *
 *   $0001 OS_EXIT     stop
 *   $0100 CON_OUT     A's low byte, to stdout
 *   $0101 CON_IN      the next character of --input's lines, each ended by a CR; with none left it stops, as
 *                     run6502's function 10 does when GW-BASIC's READY asks for another line
 *   $0102 CON_STATUS  no key, A = 0 (as run6502's functions 6 and 11: --input is read by lines only)
 *
 * Each returns with carry clear, the result in A, as by RTL. STP stops too. Then each --dump writes LEN bytes
 * from the workspace's ADDR to FILE; --count reports how many times PBR:PC reached ADDR (24 bits: the links'
 * labels); --outcount keeps a 16-bit count of the characters output at the workspace's ADDR, as run6502's.
 * --trace N: on a run that doesn't stop, the last N instructions' PBR:PC, A, X, Y, S and P, to stderr. Numbers
 * are hex with an optional $ or 0x, except --max and --trace, which are decimal.
 *
 * Everything outside the CPU is 16 MB of RAM: the image touches no I/O.
 */

#include "cpu65816.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace ooe::emu;

namespace
{
    class FlatBus : public Bus
    {
    public:
        FlatBus() : mem_(1u << 24, 0) {}
        uint8_t read(uint16_t addr) override { return mem_[addr]; }
        void write(uint16_t addr, uint8_t data) override { mem_[addr] = data; }
        uint8_t peek(uint16_t addr) const override { return mem_[addr]; }
        uint8_t read_long(uint32_t addr) override { return mem_[addr & 0xFFFFFF]; }
        void write_long(uint32_t addr, uint8_t data) override { mem_[addr & 0xFFFFFF] = data; }
        uint8_t peek_long(uint32_t addr) const override { return mem_[addr & 0xFFFFFF]; }

        uint8_t &at(uint32_t addr) { return mem_[addr & 0xFFFFFF]; }

    private:
        std::vector<uint8_t> mem_;
    };

    constexpr uint32_t BANK_A = 0x020000;
    constexpr uint32_t BANK_B = 0x030000;
    constexpr uint32_t WS = 0x010000; // the workspace's bank (DBR)
    constexpr uint32_t OS_CALL = 0x00F800;

    unsigned long parse_hex(const std::string &s)
    {
        std::string t = s;
        if (!t.empty() && t[0] == '$')
            t = t.substr(1);
        return std::strtoul(t.c_str(), nullptr, 16);
    }

    bool read_file(const std::string &path, std::vector<char> &bytes)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            std::fprintf(stderr, "run816: cannot read %s\n", path.c_str());
            return false;
        }
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return true;
    }

    bool load(FlatBus &bus, uint32_t addr, const std::string &path, uint32_t limit)
    {
        std::vector<char> bytes;
        if (!read_file(path, bytes))
            return false;
        if ((addr & 0xFFFF) + bytes.size() > limit)
        {
            std::fprintf(stderr, "run816: %s does not fit at $%06X\n", path.c_str(), addr);
            return false;
        }
        for (size_t i = 0; i < bytes.size(); ++i)
            bus.at(static_cast<uint32_t>(addr + i)) = static_cast<uint8_t>(bytes[i]);
        return true;
    }

    uint32_t ws(unsigned long addr) { return WS | static_cast<uint32_t>(addr & 0xFFFF); }

    struct Dump
    {
        uint32_t addr;
        size_t len;
        std::string path;
    };

    struct Count
    {
        uint32_t addr;
        unsigned long hits;
    };
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: run816 flat.bin [--load ADDR:FILE]... [--dump ADDR:LEN:FILE]... "
                             "[--count ADDR]... [--outcount ADDR] [--max N] [--input FILE]\n");
        return 2;
    }

    FlatBus bus;
    std::vector<Dump> dumps;
    std::vector<Count> counts;
    unsigned long long max_steps = 2'000'000'000ULL;
    long outcount = -1;
    std::string input; // --input's lines, each ended by a CR, for CON_IN
    size_t next = 0;
    std::vector<Registers816> trace; // --trace's ring
    size_t trace_n = 0, trace_at = 0;

    {
        std::vector<char> image;
        if (!read_file(argv[1], image))
            return 2;
        if (image.size() <= 0x10000 || image.size() > 0x20000)
        {
            std::fprintf(stderr, "run816: %s isn't bank A's 64 KB and then bank B's (gw816.py join)\n", argv[1]);
            return 2;
        }
        for (size_t i = 0; i < image.size(); ++i)
            bus.at(static_cast<uint32_t>((i < 0x10000 ? BANK_A : BANK_B - 0x10000) + i)) =
                static_cast<uint8_t>(image[i]);
    }
    for (int i = 2; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--load" && i + 1 < argc)
        {
            const std::string v = argv[++i];
            const size_t colon = v.find(':');
            if (colon == std::string::npos || !load(bus, ws(parse_hex(v.substr(0, colon))), v.substr(colon + 1), 0x10000))
                return 2;
        }
        else if (arg == "--dump" && i + 1 < argc)
        {
            const std::string v = argv[++i];
            const size_t a = v.find(':');
            const size_t b = v.find(':', a + 1);
            if (a == std::string::npos || b == std::string::npos)
                return 2;
            dumps.push_back({ws(parse_hex(v.substr(0, a))), static_cast<size_t>(parse_hex(v.substr(a + 1, b - a - 1))),
                             v.substr(b + 1)});
        }
        else if (arg == "--count" && i + 1 < argc)
            counts.push_back({static_cast<uint32_t>(parse_hex(argv[++i])), 0});
        else if (arg == "--outcount" && i + 1 < argc)
            outcount = static_cast<long>(parse_hex(argv[++i]));
        else if (arg == "--input" && i + 1 < argc)
        {
            std::ifstream f(argv[++i], std::ios::binary);
            if (!f)
                return 2;
            for (std::string l; std::getline(f, l);)
                input += l + '\r';
        }
        else if (arg == "--trace" && i + 1 < argc)
        {
            trace_n = std::strtoul(argv[++i], nullptr, 10);
            trace.resize(trace_n);
        }
        else if (arg == "--max" && i + 1 < argc)
            max_steps = std::strtoull(argv[++i], nullptr, 10);
        else
        {
            std::fprintf(stderr, "run816: unknown argument %s\n", arg.c_str());
            return 2;
        }
    }

    Cpu65816 cpu(bus);
    Registers816 start;
    start.pc = 0;
    start.pbr = BANK_A >> 16;
    start.dbr = WS >> 16;
    start.d = 0;
    start.s = 0x01FF;
    start.p = Cpu65816::FLAG_M | Cpu65816::FLAG_X | Cpu65816::FLAG_I;
    start.e = false;
    cpu.set_regs(start);

    unsigned long long steps = 0;
    bool done = false;
    auto counted = [&](unsigned n) {
        if (outcount < 0)
            return;
        const uint32_t at = ws(static_cast<unsigned long>(outcount));
        const unsigned c = (bus.at(at) | (bus.at(ws(at + 1)) << 8)) + n;
        bus.at(at) = static_cast<uint8_t>(c);
        bus.at(ws(at + 1)) = static_cast<uint8_t>(c >> 8);
    };
    for (; steps < max_steps && !done; ++steps)
    {
        Registers816 r = cpu.regs();
        const uint32_t pc = static_cast<uint32_t>(r.pbr) << 16 | r.pc;
        for (Count &c : counts)
            if (pc == c.addr)
                ++c.hits;
        if (pc == OS_CALL)
        {
            const auto arg = static_cast<uint8_t>(r.a);
            switch (r.x)
            {
            case 0x0001:
                done = true;
                break;
            case 0x0100:
                std::fputc(arg, stdout);
                counted(1);
                r.a = 0;
                break;
            case 0x0101:
                if (next >= input.size())
                {
                    done = true;
                    break;
                }
                r.a = static_cast<uint8_t>(input[next++]);
                break;
            case 0x0102:
                r.a = 0;
                break;
            default:
                std::fprintf(stderr, "run816: OS_CALL function $%04X is not answered here\n", r.x);
                return 1;
            }
            if (done)
                break;
            // Back as by RTL: the return address less one and its bank, from the stack in bank 0.
            const uint16_t lo = bus.at(static_cast<uint16_t>(r.s + 1));
            const uint16_t hi = bus.at(static_cast<uint16_t>(r.s + 2));
            r.pbr = bus.at(static_cast<uint16_t>(r.s + 3));
            r.s = static_cast<uint16_t>(r.s + 3);
            r.pc = static_cast<uint16_t>(((hi << 8) | lo) + 1);
            r.p = static_cast<uint8_t>(r.p & ~Cpu65816::FLAG_C);
            cpu.set_regs(r);
            continue;
        }
        if (trace_n)
            trace[trace_at++ % trace_n] = r;
        if (r.e)
        {
            std::fprintf(stderr, "run816: emulation mode at $%06X\n", pc);
            return 1;
        }
        cpu.step();
        if (cpu.state() == Cpu65816::State::Stopped)
            break;
    }
    std::fflush(stdout);

    if (steps >= max_steps)
    {
        const Registers816 &r = cpu.regs();
        std::fprintf(stderr, "run816: no stop within %llu instructions (PC $%02X:%04X)\n", max_steps, r.pbr, r.pc);
        for (size_t k = trace_at > trace_n ? trace_at - trace_n : 0; k < trace_at; ++k)
        {
            const Registers816 &t = trace[k % trace_n];
            std::fprintf(stderr, "  $%02X:%04X A=%04X X=%04X Y=%04X S=%04X P=%02X DBR=%02X\n", t.pbr, t.pc, t.a, t.x, t.y,
                         t.s, t.p, t.dbr);
        }
        return 1;
    }
    for (const Dump &d : dumps)
    {
        std::ofstream out(d.path, std::ios::binary);
        for (size_t i = 0; i < d.len; ++i)
            out.put(static_cast<char>(bus.at(ws(d.addr + i))));
    }
    std::fprintf(stderr, "run816: %llu instructions, %llu cycles\n", steps,
                 static_cast<unsigned long long>(cpu.cycles()));
    for (const Count &c : counts)
        std::fprintf(stderr, "run816: $%06X reached %lu times\n", c.addr, c.hits);
    return 0;
}
