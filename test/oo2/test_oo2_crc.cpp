/**
 * @file test_oo2_crc.cpp
 * @brief OOFS.BIN's CRCs in 65C816 assembly (oodos2/fs/crc.s) against liboofs's C, run on the host.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * oofs_crc32 and oofs_crc32c are crc.s's in OOFS.BIN, liboofs's C (oofs's lib/bytes.c) on the host. These cases load
 * OOFS.BIN at $040000 into a flat 16 MB of RAM and call the two by their labels (OOFS.lbl) in ooe-6502's W65C816S
 * core, as OOFS.BIN's C calls them (oocc's calling convention, large model: crc in A and X, p and n on the stack, by
 * JSL from a stub; D a page of its own, DBR the image's data bank), and hold each result to the host's C over the
 * same bytes. No machine, no card, no ROM.
 *
 * The cases: the check values ("123456789"); the lengths 0, 1, 2, 255, 256, 257, 511, 512 (a sector), 513 and the
 * header's and the log's; chaining (a CRC carried from one call into the next); random lengths, start CRCs, bytes and
 * alignments, in bank 0 and the banks above OOFS.BIN, a buffer from its bank's first byte and one to its last (no C
 * object crosses a bank: oocc's spec/abi-65816.md, 9.3; a 64 KiB run more for each of n's high word, which only
 * the routine's own arithmetic can reach, steps within the bank as the C does); and what each call keeps: D, DBR, S,
 * the direct page past r3, the 16-bit widths, the decimal flag, the bytes read. OODOS_SEED changes the seed. The
 * cycles of a call of 32 and of 512 bytes are printed with OODOS_MEASURE=1, not held.
 */

#include "check.h"

#include "bus.h"
#include "cpu65816.h"
#include "ooe/test_api.h"

extern "C"
{
#include "oofs.h"
}

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace
{
    const std::string BIN = OODOS_OOFS_BIN;
    const std::string LBL = OODOS_OOFS_LBL;

    constexpr uint32_t OFS_BASE = 0x040000; // (bank 3 until 2.11, when TERM.BIN took it)
    constexpr uint32_t STUB = 0x001000;  // JSL routine, then NOP
    constexpr uint16_t STACK = 0x7FFF;   // S at the call (bank 0)
    constexpr uint16_t DP = 0x2A00;      // D: a page of its own (bank 0)
    // Buffers: bank 0 above the stack, and the banks above OOFS.BIN's (4-7).
    constexpr uint32_t B0_LO = 0x8000;

    /// 16 MB of RAM, nothing else.
    struct Flat : ooe::emu::Bus
    {
        std::vector<uint8_t> m = std::vector<uint8_t>(1u << 24);
        uint8_t read(uint16_t a) override { return m[a]; }
        void write(uint16_t a, uint8_t d) override { m[a] = d; }
        uint8_t peek(uint16_t a) const override { return m[a]; }
        uint8_t read_long(uint32_t a) override { return m[a & 0xFFFFFF]; }
        void write_long(uint32_t a, uint8_t d) override { m[a & 0xFFFFFF] = d; }
        uint8_t peek_long(uint32_t a) const override { return m[a & 0xFFFFFF]; }
    };

    using CFn = uint32_t (*)(uint32_t, const uint8_t *, uint32_t);

    struct Image
    {
        Flat bus;
        ooe::emu::Cpu65816 cpu{bus};
        ooe::test_api::Labels labels;
        uint8_t dbank = 0;
        uint64_t last_cycles = 0;

        Image()
        {
            std::ifstream f(BIN, std::ios::binary);
            const std::vector<uint8_t> img{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
            std::string err;
            if (img.empty() || !labels.load(LBL, err))
            {
                std::printf("  %s\n", img.empty() ? ("no OOFS.BIN at " + BIN).c_str() : err.c_str());
                REQUIRE(false);
            }
            REQUIRE(img.size() < 0x40000);
            std::copy(img.begin(), img.end(), bus.m.begin() + OFS_BASE);
            dbank = static_cast<uint8_t>(at("__RODATA_RUN__") >> 16); // head.s's +14
        }
        uint32_t at(const std::string &name) const
        {
            const auto a = labels.find_long(name);
            if (!a)
                std::printf("  no label %s in %s\n", name.c_str(), LBL.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        void put16(uint32_t a, uint16_t v)
        {
            bus.m[a] = static_cast<uint8_t>(v);
            bus.m[a + 1] = static_cast<uint8_t>(v >> 8);
        }
        /// `name`(crc, p, n) as OOFS.BIN's C calls it; the result, with D's page past r3 and the bytes read checked.
        uint32_t call(const std::string &name, uint32_t crc, uint32_t p, uint32_t n)
        {
            const uint32_t to = at(name);
            REQUIRE(to >= OFS_BASE && to < OFS_BASE + 0x40000);
            bus.m[STUB] = 0x22; // JSL long
            bus.m[STUB + 1] = static_cast<uint8_t>(to);
            bus.m[STUB + 2] = static_cast<uint8_t>(to >> 8);
            bus.m[STUB + 3] = static_cast<uint8_t>(to >> 16);
            bus.m[STUB + 4] = 0xEA; // NOP
            // The arguments after the first, pushed right to left: n, then p (spec 3 and 9.6), so p is at 4,s.
            put16(STACK - 1, static_cast<uint16_t>(n >> 16));
            put16(STACK - 3, static_cast<uint16_t>(n));
            put16(STACK - 5, static_cast<uint16_t>(p >> 16));
            put16(STACK - 7, static_cast<uint16_t>(p));
            const uint16_t s = STACK - 8;
            std::vector<uint8_t> dp_before(bus.m.begin() + DP, bus.m.begin() + DP + 0x100);
            ooe::emu::Registers816 r;
            r.e = false;
            r.p = 0x00; // native, A, X and Y 16 bits, decimal clear
            r.pbr = STUB >> 16;
            r.pc = STUB & 0xFFFF;
            r.dbr = dbank;
            r.d = DP;
            r.s = s;
            r.a = static_cast<uint16_t>(crc);
            r.x = static_cast<uint16_t>(crc >> 16);
            r.y = 0x5A5A;
            cpu.set_regs(r);
            const uint64_t c0 = cpu.cycles();
            const uint64_t limit = c0 + 100'000'000;
            while (!(cpu.regs().pbr == (STUB >> 16) && cpu.regs().pc == ((STUB + 4) & 0xFFFF)))
            {
                cpu.step();
                if (cpu.cycles() > limit || cpu.state() != ooe::emu::Cpu65816::State::Running)
                {
                    std::printf("  %s didn't return: pc %02X:%04X\n", name.c_str(), cpu.regs().pbr, cpu.regs().pc);
                    REQUIRE(false);
                }
            }
            last_cycles = cpu.cycles() - c0;
            const auto &q = cpu.regs();
            CHECK(q.s == s);           // the stack as it was
            CHECK(q.d == DP);          // D kept
            CHECK(q.dbr == dbank);     // DBR kept
            CHECK(!q.e);
            CHECK((q.p & 0x38) == 0);  // A, X and Y 16 bits, decimal clear
            // r0-r3 ($00-$0F) are scratch; r4-r7 and the reserved bytes, and the rest of the page, are kept.
            CHECK(std::equal(dp_before.begin() + 0x10, dp_before.end(), bus.m.begin() + DP + 0x10));
            return static_cast<uint32_t>(q.x) << 16 | q.a;
        }
        /// The bytes the C on the 65C816 reads for (p, n): p steps within its bank (spec 9.5).
        std::vector<uint8_t> bytes(uint32_t p, uint32_t n) const
        {
            std::vector<uint8_t> v(n);
            for (uint32_t k = 0; k < n; ++k)
                v[k] = bus.m[(p & 0xFF0000) | ((p + k) & 0xFFFF)];
            return v;
        }
        /// Both routines at (crc, p, n), each against the host's C; false if either differs (said).
        bool same(uint32_t crc, uint32_t p, uint32_t n)
        {
            const std::vector<uint8_t> v = bytes(p, n);
            bool ok = true;
            for (const auto &[name, fn] : {std::pair<const char *, CFn>{"_oofs_crc32", oofs_crc32},
                                           std::pair<const char *, CFn>{"_oofs_crc32c", oofs_crc32c}})
            {
                const uint32_t want = fn(crc, v.data(), n), got = call(name, crc, p, n);
                if (got != want)
                {
                    std::printf("  %s(%08X, %06X, %u): %08X, the C's %08X\n", name + 1, crc, p, n, got, want);
                    ok = false;
                }
            }
            CHECK(bytes(p, n) == v); // nothing read was written
            return ok;
        }
        void fill(uint32_t p, uint32_t n, std::mt19937 &rng)
        {
            for (uint32_t k = 0; k < n; ++k)
                bus.m[(p & 0xFF0000) | ((p + k) & 0xFFFF)] = static_cast<uint8_t>(rng());
        }
    };

    unsigned seed()
    {
        const char *env = std::getenv("OODOS_SEED");
        const unsigned s = env ? static_cast<unsigned>(std::strtoul(env, nullptr, 0)) : 20261210u;
        std::printf("  seed %u (OODOS_SEED)\n", s);
        return s;
    }
} // namespace

TEST(check_values)
{
    Image im;
    const char s[] = "123456789";
    const uint32_t p = 0x101234;
    std::copy(s, s + 9, im.bus.m.begin() + p);
    CHECK(im.call("_oofs_crc32", 0, p, 9) == 0xCBF43926u);
    CHECK(im.call("_oofs_crc32c", 0, p, 9) == 0xE3069283u);
    CHECK(im.call("_oofs_crc32", 0, p, 0) == 0);
    CHECK(im.call("_oofs_crc32c", 0, p, 0) == 0);
    // Chained: four bytes, then the five after, from the first's result.
    CHECK(im.call("_oofs_crc32", im.call("_oofs_crc32", 0, p, 4), p + 4, 5) == 0xCBF43926u);
    CHECK(im.call("_oofs_crc32c", im.call("_oofs_crc32c", 0, p, 4), p + 4, 5) == 0xE3069283u);
}

TEST(lengths_against_the_c)
{
    Image im;
    std::mt19937 rng(seed());
    // The lengths at the edges of the loop (odd, even, a byte, two) and of a sector, and the header's and the log's
    // (a sector less its CRC).
    const uint32_t lens[] = {0, 1, 2, 3, 4, 5, 31, 32, 33, 255, 256, 257, 508, 509, 510, 511, 512, 513, 1023, 1024, 4096};
    unsigned bad = 0;
    for (uint32_t n : lens)
        for (uint32_t align = 0; align < 4; ++align)
        {
            const uint32_t p = 0x120000 + 0x1000 * align + align;
            im.fill(p, n, rng);
            bad += !im.same(static_cast<uint32_t>(rng()), p, n);
            bad += !im.same(0, p, n);
        }
    CHECK(bad == 0);
}

TEST(random_buffers_against_the_c)
{
    Image im;
    std::mt19937 rng(seed());
    unsigned bad = 0;
    for (unsigned i = 0; i < 400; ++i)
    {
        const uint32_t n = i % 4 == 0 ? rng() % 8 : i % 4 == 1 ? rng() % 600 : rng() % 3000;
        // Bank 0 above the stack, or a bank above OOFS.BIN's; any alignment; within the bank.
        uint32_t p;
        if (i % 5 == 0)
            p = B0_LO + rng() % (0x10000 - B0_LO - n);
        else
            p = (8 + rng() % 0xF7) << 16 | (rng() % (0x10000 - n));
        im.fill(p, n, rng);
        const uint32_t crc = i % 3 == 0 ? 0 : static_cast<uint32_t>(rng());
        bad += !im.same(crc, p, n);
    }
    CHECK(bad == 0);
}

TEST(bank_edges_against_the_c)
{
    Image im;
    std::mt19937 rng(seed() + 1);
    unsigned bad = 0;
    for (uint32_t n : {1u, 2u, 3u, 255u, 256u, 511u, 512u, 513u, 4097u})
    {
        // From the bank's first byte; and to its last (as a page the kernel hands out may reach).
        const uint32_t first = 0x200000, last = 0x21FFFF - n + 1;
        im.fill(first, n, rng);
        im.fill(last, n, rng);
        bad += !im.same(static_cast<uint32_t>(rng()), first, n);
        bad += !im.same(static_cast<uint32_t>(rng()), last, n);
    }
    // A whole bank but its last byte, the largest C object (spec 9.3).
    im.fill(0x300000, 0xFFFF, rng);
    bad += !im.same(static_cast<uint32_t>(rng()), 0x300000, 0xFFFF);
    // n's high word: a 64 KiB run more for each, stepping within the bank as the C's p does (spec 9.5).
    im.fill(0x310000, 0x10000, rng);
    bad += !im.same(static_cast<uint32_t>(rng()), 0x318000, 0x10000);
    bad += !im.same(static_cast<uint32_t>(rng()), 0x310100, 0x20000 + 64);
    CHECK(bad == 0);
}

// The routines' cycles for 0, 32 and 512 bytes: a measurement (OODOS_MEASURE=1).
MEASURE(cycles_measured)
{
    Image im;
    std::mt19937 rng(seed());
    im.fill(0x400000, 512, rng);
    for (const char *name : {"_oofs_crc32", "_oofs_crc32c"})
    {
        std::printf("  %s:", name + 1);
        for (uint32_t n : {0u, 32u, 512u})
        {
            im.call(name, 0, 0x400000, n);
            std::printf(" %u bytes %llu cycles;", n, static_cast<unsigned long long>(im.last_cycles));
        }
        std::printf("\n");
    }
}

int main()
{
    std::printf("OOFS.BIN %s\n", BIN.c_str());
    return oodos_test::run_all();
}
