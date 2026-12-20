/**
 * @file test_oo2_mem.cpp
 * @brief OODOS 2.x's S3 allocator (hw/future/s3-irq-mem.md, "The allocator"), its own code run on the host.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The allocator is the kernel's assembly (oodos2/kernel/mem.s), as it ships in BOOT.BIN: no model of it in C. These
 * cases load BOOT.BIN at $010000 into a flat 16 MB of RAM and run its routines in ooe-6502's W65C816S core (the
 * test API's package, ooe::emu_cpu65816), each by a JSR from a stub in bank 1 (P6a: just past the kernel's BSS, its
 * place from BOOT.lbl, so a larger kernel never puts it on live variables), with the kernel's conventions: native
 * mode, A 8 bits, X and Y 16, D the kernel's ($F900) and the data bank 1. The routines are found by BOOT.lbl's
 * labels; the boot record's RAM size is put where mem_init reads it (kr_hdr's RB_RAM). No machine, no card, no ROM:
 * a few million cycles a case, in well under a second.
 *
 * The cases: the RAM from the record and the fixed regions held (banks 0, 1 and, from P6a, 2: the kernel's FARBSS;
 * the kernel's stack in the pool);
 * allocate and free, the owner checked; the flags (within a bank, on a bank boundary); the refusals; exhaustion,
 * with every run inside the RAM and none over the fixed regions; free by owner; the run table full; the bank 0 pool;
 * k_owner_free across both; and a seeded random sequence held to a model's free count and overlap rules
 * (OODOS_SEED to change the seed). And (S4) k_oserr, the kernel's errors in OS_CALL's set. And (P2,
 * hw/future/sched.md, section 8) the shared or private mark each allocation sets: the kernel's shared, a program's
 * segments, stack, direct page and command line private, and each kernel stack private though the kernel's; a mark
 * gone with its page.
 */

#include "check.h"

#include "bus.h"
#include "cpu65816.h"
#include "ooe/test_api.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
    const std::string BIN = OODOS_BOOT_BIN;
    const std::string LBL = OODOS_BOOT_LBL;

    // The interface's numbers (kernel.inc).
    constexpr uint8_t OWN_KERNEL = 1, OWN_FIXED = 0xFF;
    constexpr uint16_t MF_NOCROSS = 1, MF_BANK = 2, MF_PROG = 4, MF_SHARED = 8;
    constexpr uint8_t E_BADARG = 1, E_NOMEM = 2, E_NOTFOUND = 3, E_FULL = 4;
    constexpr uint32_t RB_RAM = 0x08;
    constexpr unsigned B0_PAGES = 0xF8;        // the pool: $0000-$F7FF
    constexpr unsigned KSTACK = 0xF0, KSTACK_PAGES = 8; // the kernel's stack, $F000-$F7FF
    constexpr unsigned RUN_SIZE = 8;
    // (P6a) The fixed runs: banks 0, 1 and 2 (the kernel's data by long addressing, FARBSS: hw/future/p6.md), so the
    // first page the allocator can hand out is bank 3's.
    constexpr unsigned FIXED_RUNS = 3;
    constexpr uint16_t FIRST = 0x0300;

    /// 16 MB of RAM, nothing else: the bus the core runs on.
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

    struct Result
    {
        bool carry;
        uint8_t a;
        uint16_t x, y;
    };

    /// BOOT.BIN in RAM, its labels, and a call of its routines.
    struct Kernel
    {
        Flat bus;
        ooe::emu::Cpu65816 cpu{bus};
        ooe::test_api::Labels labels;
        uint32_t STUB = 0; // (P6a) just past the kernel's BSS, in bank 1, from the map: JSR routine, then NOP

        explicit Kernel(uint32_t ram_bytes = 15u << 20)
        {
            std::ifstream f(BIN, std::ios::binary);
            const std::vector<uint8_t> img{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
            std::string err;
            if (img.empty() || !labels.load(LBL, err))
            {
                std::printf("  %s\n", img.empty() ? ("no BOOT.BIN at " + BIN).c_str() : err.c_str());
                REQUIRE(false);
            }
            std::copy(img.begin(), img.end(), bus.m.begin() + 0x010000);
            // (2.14, oodos issue 171) as the boot's start does: FARRO from its image in the file to bank 2, then
            // BSS, which lies over that image, zeroed (k_oserr's table is FARRO's).
            std::copy_n(bus.m.begin() + at("__FARRO_LOAD__"), at("__FARRO_SIZE__"), bus.m.begin() + at("__FARRO_RUN__"));
            std::fill_n(bus.m.begin() + at("__BSS_RUN__"), at("__BSS_SIZE__"), uint8_t{0});
            STUB = at("__BSS_RUN__") + at("__BSS_SIZE__");
            REQUIRE(STUB >> 16 == 0x01 && (STUB + 3) >> 16 == 0x01); // (room for it in the kernel's bank)
            for (unsigned i = 0; i < 4; ++i)
                bus.m[at("kr_hdr") + RB_RAM + i] = static_cast<uint8_t>(ram_bytes >> (8 * i));
            REQUIRE(!call("mem_init").carry);
        }
        uint32_t at(const std::string &name) const
        {
            const auto a = labels.find_long(name);
            if (!a)
                std::printf("  no label %s in %s\n", name.c_str(), LBL.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        uint16_t word(uint32_t a) const { return bus.m[a] | bus.m[a + 1] << 8; }
        /// `name` called with A (8 bits), X and Y (16): until it returns to the stub, or 50 M cycles.
        Result call(const std::string &name, uint8_t a = 0, uint16_t x = 0, uint16_t y = 0)
        {
            const uint32_t to = at(name);
            REQUIRE(to >> 16 == 0x01);
            bus.m[STUB] = 0x20; // JSR abs
            bus.m[STUB + 1] = static_cast<uint8_t>(to);
            bus.m[STUB + 2] = static_cast<uint8_t>(to >> 8);
            bus.m[STUB + 3] = 0xEA; // NOP
            ooe::emu::Registers816 r;
            r.e = false;
            r.p = 0x20; // M: A 8 bits; X clear: X and Y 16
            r.pbr = 0x01;
            r.pc = STUB & 0xFFFF;
            r.dbr = 0x01;
            r.d = 0xF900;
            r.s = 0xF7FF;
            r.a = a;
            r.x = x;
            r.y = y;
            cpu.set_regs(r);
            const uint64_t limit = cpu.cycles() + 50'000'000;
            while (!(cpu.regs().pbr == 0x01 && cpu.regs().pc == ((STUB + 3) & 0xFFFF)))
            {
                cpu.step();
                if (cpu.cycles() > limit || cpu.state() != ooe::emu::Cpu65816::State::Running)
                {
                    std::printf("  %s didn't return: pc %02X:%04X\n", name.c_str(), cpu.regs().pbr, cpu.regs().pc);
                    REQUIRE(false);
                }
            }
            const auto &q = cpu.regs();
            REQUIRE(q.s == 0xF7FF);       // the stack as it was
            REQUIRE((q.p & 0x30) == 0x20); // the widths as they were
            return {(q.p & 1) != 0, static_cast<uint8_t>(q.a), q.x, q.y};
        }

        // The routines, as the kernel calls them.
        Result alloc(uint8_t owner, uint16_t pages, uint16_t flags = 0)
        {
            return call("mem_alloc", owner, pages, flags);
        }
        Result free(uint8_t owner, uint16_t page) { return call("mem_free", owner, page); }
        Result free_owner(uint8_t owner) { return call("mem_free_owner", owner); }
        uint16_t avail() { return call("mem_avail").x; }
        Result b0_alloc(uint8_t owner, uint16_t pages) { return call("b0_alloc", owner, pages); }
        Result b0_free(uint8_t owner, uint16_t addr) { return call("b0_free", owner, addr); }
        Result b0_free_owner(uint8_t owner) { return call("b0_free_owner", owner); }
        Result b0_alloc_priv(uint8_t owner, uint16_t pages) { return call("b0_alloc_priv", owner, pages); }
        /// (P2) Pool page `page`'s mark in b0_shr: true shared.
        bool b0_shared(unsigned page) const { return (bus.m[at("b0_shr") + page / 8] >> (page % 8)) & 1; }
        /// (P2) The flags of the run that starts at `page` (none: 0xFF).
        uint8_t run_flags(uint16_t page) const
        {
            const uint32_t t = at("m_runs");
            for (unsigned i = 0, n = word(at("m_n")); i < n; ++i)
                if (word(t + i * RUN_SIZE) == page)
                    return bus.m[t + i * RUN_SIZE + 5];
            return 0xFF;
        }
        uint16_t b0_avail() { return call("b0_avail").x; }

        /// The page allocator's table as it is: (first page, pages, owner).
        struct Run
        {
            uint16_t start, count;
            uint8_t owner;
        };
        std::vector<Run> runs() const
        {
            std::vector<Run> v;
            const uint32_t t = at("m_runs");
            for (unsigned i = 0, n = word(at("m_n")); i < n; ++i)
                v.push_back({word(t + i * RUN_SIZE), word(t + i * RUN_SIZE + 2), bus.m[t + i * RUN_SIZE + 4]});
            return v;
        }
    };

    /// The table is sorted, its runs inside the RAM and apart, and the free count is what they leave.
    bool table_sound(const Kernel &k, uint16_t pages, uint16_t avail)
    {
        uint32_t used = 0, end = 0;
        for (const auto &r : k.runs())
        {
            if (r.count == 0 || r.start < end || uint32_t{r.start} + r.count > pages)
            {
                std::printf("  run %04X+%04X (owner %02X) out of place\n", r.start, r.count, r.owner);
                return false;
            }
            end = uint32_t{r.start} + r.count;
            used += r.count;
        }
        if (pages - used != avail)
            std::printf("  avail %u, the table leaves %u\n", avail, pages - used);
        return pages - used == avail;
    }
} // namespace

// ---- the page allocator -----------------------------------------------------------------------------------------

TEST(the_ram_comes_from_the_boot_record_and_the_fixed_regions_are_held)
{
    for (uint32_t mb : {15u, 1u})
    {
        Kernel k(mb << 20);
        const uint16_t pages = static_cast<uint16_t>(mb << 12);
        CHECK(k.word(k.at("m_pages")) == pages);
        CHECK(k.avail() == pages - FIRST); // banks 0, 1 and 2 held
        const auto runs = k.runs();
        REQUIRE(runs.size() == FIXED_RUNS);
        CHECK(runs[0].start == 0x0000 && runs[0].count == 0x100 && runs[0].owner == OWN_FIXED); // bank 0
        CHECK(runs[1].start == 0x0100 && runs[1].count == 0x100 && runs[1].owner == OWN_FIXED); // the kernel's
        CHECK(runs[2].start == 0x0200 && runs[2].count == 0x100 && runs[2].owner == OWN_FIXED); // (P6a) its FARBSS
        CHECK(table_sound(k, pages, k.avail()));
    }
    // A record claiming more than the CPU can reach: 15 MB of pages, no more.
    Kernel big(16u << 20);
    CHECK(big.word(big.at("m_pages")) == 0xF000);
}

TEST(a_run_is_allocated_and_freed_by_its_owner_only)
{
    Kernel k;
    const uint16_t all = k.avail();
    const Result r = k.alloc(2, 3);
    REQUIRE(!r.carry);
    CHECK(r.x == FIRST); // first fit: the first page above the kernel's banks
    CHECK(k.avail() == all - 3);
    const Result wrong = k.free(3, r.x);
    CHECK(wrong.carry && wrong.a == E_NOTFOUND);
    CHECK(k.avail() == all - 3);
    const Result mid = k.free(2, r.x + 1); // not a run's first page
    CHECK(mid.carry && mid.a == E_NOTFOUND);
    CHECK(!k.free(2, r.x).carry);
    CHECK(k.avail() == all);
    const Result again = k.free(2, r.x);
    CHECK(again.carry && again.a == E_NOTFOUND);
    // A freed gap is used again, first fit.
    const Result a = k.alloc(2, 1), b = k.alloc(3, 1), c = k.alloc(2, 1);
    REQUIRE(!a.carry && !b.carry && !c.carry);
    CHECK(!k.free(3, b.x).carry);
    const Result d = k.alloc(4, 1);
    CHECK(!d.carry && d.x == b.x);
    CHECK(table_sound(k, 0xF000, k.avail()));
}

TEST(the_flags_keep_a_run_within_a_bank_or_on_a_bank_boundary)
{
    Kernel k;
    REQUIRE(k.alloc(2, 0x80).x == 0x0300);
    const Result within = k.alloc(2, 0x100, MF_NOCROSS); // 256 pages from $0380 would cross into bank 4
    CHECK(!within.carry && within.x == 0x0400);
    const Result small = k.alloc(2, 0x40, MF_NOCROSS); // fits in bank 3's gap
    CHECK(!small.carry && small.x == 0x0380);
    const Result aligned = k.alloc(2, 1, MF_BANK);
    CHECK(!aligned.carry && (aligned.x & 0xFF) == 0 && aligned.x == 0x0500);
    const Result both = k.alloc(2, 0x10, MF_BANK | MF_NOCROSS);
    CHECK(!both.carry && both.x == 0x0600);
    const Result over = k.alloc(2, 0x101, MF_NOCROSS); // can't be within one bank
    CHECK(over.carry && over.a == E_BADARG);
    CHECK(table_sound(k, 0xF000, k.avail()));
}

TEST(the_refusals)
{
    Kernel k;
    const uint16_t all = k.avail();
    for (const Result &r : {k.alloc(0, 1), k.alloc(OWN_FIXED, 1), k.alloc(2, 0), k.free(0, 0x200),
                            k.free(OWN_FIXED, 0x0000), k.free_owner(0), k.free_owner(OWN_FIXED)})
        CHECK(r.carry && r.a == E_BADARG);
    // The fixed regions: no owner's free reaches them.
    for (uint16_t page : {0x0000, 0x0100, 0x0200})
        for (uint8_t owner : {OWN_KERNEL, uint8_t{2}})
        {
            const Result r = k.free(owner, page);
            CHECK(r.carry && r.a == E_NOTFOUND);
        }
    CHECK(k.free_owner(OWN_KERNEL).x == 0);
    CHECK(k.avail() == all);
    CHECK(k.runs().size() == FIXED_RUNS);
}

TEST(exhaustion_hands_out_every_free_page_and_none_of_the_fixed_ones)
{
    for (uint32_t mb : {15u, 1u})
    {
        Kernel k(mb << 20);
        const uint16_t pages = static_cast<uint16_t>(mb << 12), all = k.avail();
        uint32_t got = 0;
        for (uint16_t ask : {0x1000, 0x100, 0x10, 0x1})
            for (;;)
            {
                const Result r = k.alloc(2, ask);
                if (r.carry)
                {
                    CHECK(r.a == E_NOMEM);
                    break;
                }
                CHECK(r.x >= FIRST);                      // never bank 0 or the kernel's banks
                CHECK(uint32_t{r.x} + ask <= pages);      // never past the RAM
                got += ask;
            }
        CHECK(got == all);
        CHECK(k.avail() == 0);
        CHECK(table_sound(k, pages, 0));
        const Result r = k.free_owner(2);
        CHECK(!r.carry && r.x == all);
        CHECK(k.avail() == all);
        CHECK(k.runs().size() == FIXED_RUNS);
    }
}

TEST(free_by_owner_frees_everything_that_owner_holds_and_nothing_else)
{
    Kernel k;
    const uint16_t all = k.avail();
    std::map<uint8_t, std::vector<uint16_t>> held;
    std::map<uint8_t, uint32_t> pages;
    for (unsigned i = 0; i < 30; ++i)
    {
        const uint8_t owner = static_cast<uint8_t>(2 + i % 3);
        const uint16_t n = static_cast<uint16_t>(1 + (i * 7) % 13);
        const Result r = k.alloc(owner, n);
        REQUIRE(!r.carry);
        held[owner].push_back(r.x);
        pages[owner] += n;
    }
    const Result r = k.free_owner(3);
    CHECK(!r.carry && r.x == pages[3]);
    CHECK(k.avail() == all - pages[2] - pages[4]);
    for (const auto &run : k.runs())
        CHECK(run.owner != 3);
    for (uint16_t p : held[3])
        CHECK(k.free(3, p).carry); // gone
    for (uint16_t p : held[2])
        CHECK(!k.free(2, p).carry); // still there, each its owner's
    CHECK(k.free_owner(4).x == pages[4]);
    CHECK(k.avail() == all);
    CHECK(k.runs().size() == FIXED_RUNS);
}

TEST(a_full_run_table_is_refused_and_a_free_makes_room)
{
    Kernel k;
    unsigned n = 0;
    Result r{};
    for (;; ++n)
    {
        r = k.alloc(2, 1); // a run a page: the table fills long before the RAM
        if (r.carry)
            break;
        REQUIRE(n < 100000);
    }
    CHECK(r.a == E_FULL);
    CHECK(n > 100); // room for a good many (the table's size is the kernel's)
    CHECK(table_sound(k, 0xF000, k.avail()));
    REQUIRE(!k.free(2, FIRST).carry);
    CHECK(!k.alloc(3, 1).carry);
    CHECK(k.alloc(3, 1).a == E_FULL);
}

TEST(a_random_sequence_keeps_to_the_rules)
{
    const char *env = std::getenv("OODOS_SEED");
    const unsigned seed = env ? static_cast<unsigned>(std::strtoul(env, nullptr, 0)) : 20261204u;
    std::printf("  seed %u (OODOS_SEED)\n", seed);
    std::mt19937 rng(seed);
    for (uint32_t mb : {15u, 1u})
    {
        Kernel k(mb << 20);
        const uint16_t pages = static_cast<uint16_t>(mb << 12);
        std::map<uint16_t, std::pair<uint16_t, uint8_t>> model; // first page -> (pages, owner)
        uint32_t free_pages = k.avail();
        for (unsigned step = 0; step < 400; ++step)
        {
            const unsigned what = rng() % 10;
            if (what < 6 || model.empty())
            {
                const uint8_t owner = static_cast<uint8_t>(2 + rng() % 4);
                const uint16_t n = static_cast<uint16_t>(rng() % 4 ? 1 + rng() % 64 : 1 + rng() % 0x600);
                uint16_t flags = rng() % 3 == 0 ? static_cast<uint16_t>(rng() % 4) : 0;
                if ((flags & MF_NOCROSS) && n > 0x100)
                    flags &= ~MF_NOCROSS;
                const Result r = k.alloc(owner, n, flags);
                if (r.carry)
                {
                    CHECK(r.a == E_NOMEM); // (the model can't say where it fits: only that it reports so)
                    continue;
                }
                CHECK(r.x >= FIRST && uint32_t{r.x} + n <= pages);
                if (flags & MF_BANK)
                    CHECK((r.x & 0xFF) == 0);
                if (flags & MF_NOCROSS)
                    CHECK((r.x >> 8) == ((r.x + n - 1) >> 8));
                const auto next = model.lower_bound(r.x);
                if (next != model.end())
                    CHECK(uint32_t{r.x} + n <= next->first);
                if (next != model.begin())
                {
                    const auto prev = std::prev(next);
                    CHECK(uint32_t{prev->first} + prev->second.first <= r.x);
                }
                model[r.x] = {n, owner};
                free_pages -= n;
            }
            else if (what < 9)
            {
                auto it = model.begin();
                std::advance(it, rng() % model.size());
                const uint8_t owner = it->second.second;
                if (rng() % 5 == 0)
                {
                    const uint8_t other = static_cast<uint8_t>(owner == 5 ? 2 : owner + 1);
                    CHECK(k.free(other, it->first).carry); // not its owner's
                }
                CHECK(!k.free(owner, it->first).carry);
                free_pages += it->second.first;
                model.erase(it);
            }
            else
            {
                const uint8_t owner = static_cast<uint8_t>(2 + rng() % 4);
                uint32_t n = 0;
                for (auto it = model.begin(); it != model.end();)
                    if (it->second.second == owner)
                    {
                        n += it->second.first;
                        it = model.erase(it);
                    }
                    else
                        ++it;
                CHECK(k.free_owner(owner).x == n);
                free_pages += n;
            }
            REQUIRE(k.avail() == free_pages);
        }
        CHECK(table_sound(k, pages, k.avail()));
        CHECK(k.runs().size() == model.size() + FIXED_RUNS);
    }
}

// ---- the bank 0 pool --------------------------------------------------------------------------------------------

TEST(the_bank_0_pool_hands_out_pages_below_the_kernels_stack)
{
    Kernel k;
    CHECK(k.b0_avail() == B0_PAGES - KSTACK_PAGES); // the kernel's stack held
    CHECK(k.bus.m[k.at("b0_own") + KSTACK] == OWN_FIXED);
    const Result one = k.b0_alloc(2, 1);
    CHECK(!one.carry && one.x == 0x0000);
    const Result two = k.b0_alloc(3, 4);
    CHECK(!two.carry && two.x == 0x0100);
    CHECK(k.b0_avail() == B0_PAGES - KSTACK_PAGES - 5);
    // The refusals.
    for (const Result &r : {k.b0_alloc(0, 1), k.b0_alloc(OWN_FIXED, 1), k.b0_alloc(2, 0),
                            k.b0_alloc(2, B0_PAGES + 1), k.b0_free(OWN_FIXED, KSTACK << 8)})
        CHECK(r.carry && r.a == E_BADARG);
    for (const Result &r : {k.b0_free(2, 0x0100), k.b0_free(3, 0x0180), k.b0_free(3, 0x0200),
                            k.b0_free(2, KSTACK << 8), k.b0_free(OWN_KERNEL, KSTACK << 8), k.b0_free(2, 0xF800)})
        CHECK(r.carry && r.a == E_NOTFOUND);
    CHECK(!k.b0_free(3, 0x0100).carry);
    CHECK(!k.b0_free(2, 0x0000).carry);
    CHECK(k.b0_avail() == B0_PAGES - KSTACK_PAGES);
    // Exhaustion: every page but the kernel's stack, none at or above it.
    unsigned got = 0;
    for (;;)
    {
        const Result r = k.b0_alloc(static_cast<uint8_t>(2 + got % 2), 1);
        if (r.carry)
        {
            CHECK(r.a == E_NOMEM);
            break;
        }
        CHECK((r.x & 0xFF) == 0 && r.x < (KSTACK << 8));
        ++got;
    }
    CHECK(got == B0_PAGES - KSTACK_PAGES);
    CHECK(k.b0_alloc(2, 2).carry);
    // A run of several pages needs them together: one page freed in the middle doesn't make room for two.
    CHECK(!k.b0_free(3, 0x0300).carry);
    CHECK(k.b0_alloc(4, 2).a == E_NOMEM);
    CHECK(k.b0_alloc(4, 1).x == 0x0300);
    const Result by = k.b0_free_owner(2);
    CHECK(!by.carry && by.x == (B0_PAGES - KSTACK_PAGES) / 2); // owner 2 took every other page
    CHECK(k.b0_avail() == by.x);
    CHECK(k.bus.m[k.at("b0_own") + KSTACK] == OWN_FIXED);
}

// ---- (P2) shared or private ----------------------------------------------------------------------------------------

TEST(every_allocation_is_marked_shared_or_private_and_the_mark_goes_with_its_page)
{
    Kernel k;
    // The fixed regions are the kernel's: shared. Banks 0, 1 and 2's runs, and the boot's stack in the pool; no other
    // pool page.
    for (const uint16_t page : {0x0000, 0x0100, 0x0200})
        CHECK(k.run_flags(page) & MF_SHARED);
    for (unsigned p = 0; p < B0_PAGES; ++p)
        CHECK(k.b0_shared(p) == (p >= KSTACK));

    // The page allocator: the kernel's runs shared (OOFS.BIN's, kf_alloc's); a program's private, its segments (the
    // loader's kf_own) and its blocks (MEM_ALLOC's, MF_PROG); one asked for with MF_SHARED shared (P3's MAF_SHARED).
    const Result kern = k.alloc(OWN_KERNEL, 3, MF_NOCROSS), seg = k.alloc(5, 4, MF_NOCROSS),
                 blk = k.alloc(5, 2, MF_PROG | MF_NOCROSS), lent = k.alloc(5, 1, MF_PROG | MF_SHARED);
    REQUIRE(!kern.carry && !seg.carry && !blk.carry && !lent.carry);
    CHECK(k.run_flags(kern.x) == (MF_NOCROSS | MF_SHARED));
    CHECK(k.run_flags(seg.x) == MF_NOCROSS);
    CHECK(k.run_flags(blk.x) == (MF_PROG | MF_NOCROSS));
    CHECK(k.run_flags(lent.x) == (MF_PROG | MF_SHARED));

    // The pool: the kernel's pages shared (its handlers' direct page, the file stack, OOFS.BIN's direct page); a
    // program's direct page, stack and command line private (run.s's run_load); a kernel stack private, though it is
    // OWN_KERNEL's (b0_alloc_priv), so that its process's end doesn't free what it runs on.
    const Result kdp = k.b0_alloc(OWN_KERNEL, 1), dp = k.b0_alloc(5, 1), stk = k.b0_alloc(5, 16),
                 cmd = k.b0_alloc(5, 1), kstk = k.b0_alloc_priv(OWN_KERNEL, 2);
    REQUIRE(!kdp.carry && !dp.carry && !stk.carry && !cmd.carry && !kstk.carry);
    CHECK(k.b0_shared(kdp.x >> 8));
    for (const Result &r : {dp, cmd})
        CHECK(!k.b0_shared(r.x >> 8));
    for (unsigned p = 0; p < 16; ++p)
        CHECK(!k.b0_shared((stk.x >> 8) + p));
    for (unsigned p = 0; p < 2; ++p)
        CHECK(!k.b0_shared((kstk.x >> 8) + p) && k.bus.m[k.at("b0_own") + (kstk.x >> 8) + p] == OWN_KERNEL);
    // b0_alloc_priv's private is for that run alone: the kernel's next is shared again.
    const Result kdp2 = k.b0_alloc(OWN_KERNEL, 1);
    REQUIRE(!kdp2.carry);
    CHECK(k.b0_shared(kdp2.x >> 8));

    // Freed, each mark goes with its page: the runs are gone from the table, the pool's bits cleared, and a page the
    // kernel held is private when a program has it next.
    CHECK(!k.free(OWN_KERNEL, kern.x).carry);
    CHECK(k.run_flags(kern.x) == 0xFF);
    CHECK(!k.b0_free(OWN_KERNEL, kdp.x).carry);
    CHECK(!k.b0_shared(kdp.x >> 8));
    const Result again = k.b0_alloc(6, 1);
    REQUIRE(!again.carry && again.x == kdp.x);
    CHECK(!k.b0_shared(again.x >> 8));
    CHECK(!k.b0_free(OWN_KERNEL, kdp2.x).carry); // (a shared page freed among private ones: its bit alone cleared)
    CHECK(!k.b0_shared(kdp2.x >> 8));
    CHECK(!k.call("k_owner_free", 5).carry); // a program's end: all of its own
    for (const uint16_t page : {seg.x, blk.x, lent.x})
        CHECK(k.run_flags(page) == 0xFF);
    CHECK(!k.b0_free(OWN_KERNEL, kstk.x).carry); // its kernel stack, by whoever collects it
    CHECK(!k.b0_free(6, again.x).carry);
    // Every pool page's mark now as the boot left it: the boot's stack's alone.
    for (unsigned p = 0; p < B0_PAGES; ++p)
        CHECK(k.b0_shared(p) == (p >= KSTACK));
    // A shared page freed by owner (b0_free_owner) loses its mark too.
    const Result ka = k.b0_alloc(OWN_KERNEL, 3);
    REQUIRE(!ka.carry);
    CHECK(k.b0_shared(ka.x >> 8) && k.b0_shared((ka.x >> 8) + 2));
    CHECK(!k.b0_free_owner(OWN_KERNEL).carry);
    for (unsigned p = 0; p < B0_PAGES; ++p)
        CHECK(k.b0_shared(p) == (p >= KSTACK));
}

TEST(k_owner_free_frees_an_owner_in_both)
{
    Kernel k;
    const uint16_t all = k.avail(), b0 = k.b0_avail();
    REQUIRE(!k.alloc(2, 5).carry && !k.alloc(3, 7).carry && !k.alloc(2, 9).carry);
    REQUIRE(!k.b0_alloc(2, 2).carry && !k.b0_alloc(3, 1).carry && !k.b0_alloc(2, 1).carry);
    const Result r = k.call("k_owner_free", 2);
    CHECK(!r.carry && r.x == 14 && r.y == 3);
    CHECK(k.avail() == all - 7 && k.b0_avail() == b0 - 1);
    const Result bad = k.call("k_owner_free", OWN_FIXED);
    CHECK(bad.carry && bad.a == E_BADARG);
}

TEST(the_kernels_errors_map_into_os_calls_set)
{
    // S4: oscall.s's k_oserr, K_E_ codes (as above) into os.inc's E_ codes, which a call returns; a code it doesn't
    // know is E_BADARG.
    Kernel k;
    constexpr uint16_t E_BADARG_D1 = 2, E_NOMEM_D1 = 3, E_NOTFOUND_D1 = 4, E_FULL_D1 = 5, E_BUSY_D1 = 6;
    // S5's: K_E_IO 6, K_E_NOMEDIA 7, K_E_WPROT 8, K_E_CHANGED 9 into E_IO 9 to E_CHANGED 12; the clock's K_E_NOTIME 10
    // into E_NOTIME $15 (s-rtc.md).
    const std::pair<uint8_t, uint16_t> map[] = {{E_BADARG, E_BADARG_D1}, {E_NOMEM, E_NOMEM_D1},
                                                {E_NOTFOUND, E_NOTFOUND_D1}, {E_FULL, E_FULL_D1},
                                                {5, E_BUSY_D1}, {6, 9}, {7, 10}, {8, 11}, {9, 12}, {10, 0x15},
                                                {0, E_BADARG_D1}, {11, E_BADARG_D1}, {99, E_BADARG_D1}};
    for (const auto &[kernel, d1] : map)
    {
        const Result r = k.call("k_oserr", kernel);
        if (r.x != d1)
            std::printf("  K_E_ %u: %u, wanted %u\n", kernel, r.x, d1);
        CHECK(r.x == d1);
    }
}

// ---- DMA-only memory (S5) ------------------------------------------------------------------------------------------
// mem.s's dm_: the RAM under the top megabyte in 4 KB units, which only DMA reaches. dm_probe needs the DMA controller
// (the emulator's test, test_oo2_blk, sees the cache placed there); the allocator itself runs here.

TEST(dma_only_memory_is_allocated_in_runs_and_freed_by_run_and_by_owner)
{
    constexpr uint16_t UNITS = 256;
    Kernel k;
    REQUIRE(!k.call("dm_init", 0, UNITS).carry);
    CHECK(k.call("dm_avail").x == UNITS);
    const Result a = k.call("dm_alloc", 2, 64);
    CHECK(!a.carry && a.x == 0);
    const Result b = k.call("dm_alloc", 3, 100);
    CHECK(!b.carry && b.x == 64);
    const Result c = k.call("dm_alloc", 2, 50);
    CHECK(!c.carry && c.x == 164);
    CHECK(k.call("dm_avail").x == UNITS - 214);
    CHECK(k.call("dm_alloc", 4, 43).a == E_NOMEM); // 42 left
    CHECK(k.call("dm_alloc", 4, 0).a == E_BADARG);
    CHECK(k.call("dm_alloc", OWN_FIXED, 1).a == E_BADARG);
    // Freed by run: only its owner's, only at its first unit; the hole is reused first fit.
    CHECK(k.call("dm_free", 2, 64).a == E_NOTFOUND);
    CHECK(k.call("dm_free", 3, 65).a == E_NOTFOUND);
    CHECK(!k.call("dm_free", 3, 64).carry);
    CHECK(k.call("dm_avail").x == UNITS - 114);
    const Result d = k.call("dm_alloc", 4, 30);
    CHECK(!d.carry && d.x == 64);
    // Freed by owner, and by k_owner_free with the rest of what an owner holds.
    const Result e = k.call("dm_free_owner", 2);
    CHECK(!e.carry && e.x == 114);
    CHECK(k.call("dm_avail").x == UNITS - 30);
    REQUIRE(!k.alloc(4, 3).carry);
    const Result f = k.call("k_owner_free", 4);
    CHECK(!f.carry && f.x == 3);
    CHECK(k.call("dm_avail").x == UNITS);
    // None there (dm_probe found none): nothing to give.
    REQUIRE(!k.call("dm_init", 0, 0).carry);
    CHECK(k.call("dm_alloc", 2, 1).a == E_NOMEM);
}

int main()
{
    std::printf("BOOT.BIN %s\n", BIN.c_str());
    return oodos_test::run_all();
}
