/**
 * @file test_oo2_memory.cpp
 * @brief OODOS 2.x's memory group, $02, of stage S12f (hw/future/s12f-memory.md): blocks of pages allocated, written,
 * read back and freed by their owner; a whole bank, a block across banks, one in a given bank; running out of pages
 * and of the allocator's table; the refusals; a child's blocks its own and freed at its end; and every block freed
 * at the program's end, by exit, by a fault and by Break.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to the shell as the earlier stages' tests are (kernel_rig.h); the program, progs/memt.c, is a .816 the shell
 * runs as MEMT with a script on its command line, and says what each call did. The allocator's own records (mem.s's
 * table of runs, m_runs, each run's owner and flags, and the bank 0 pool's owner bytes, b0_own) are read through the
 * rig by the kernel's labels, so what the program is told is held against what the kernel holds.
 *
 * Proportional: no figure is pinned that the design doesn't fix. The RAM's size, the free pages and the number of
 * banks taken are read from the kernel and compared, not written in; the cases check the design's rules (a block
 * within one bank, on a bank's start, in the bank asked for, owned by its caller, freed at its end).
 */

#include "kernel_rig.h"

#include "os.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string MEMT = "SYSTEM:/System/Commands/MEMT.816";
    constexpr uint8_t PAUSE = 0x48;
    // kernel.inc's: a run is 8 bytes (its first page, its pages, its owner, its MF_ flags); MF_PROG the memory
    // group's; the pool's pages; the kernel's owner bytes.
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8;
    constexpr uint8_t MF_NOCROSS = 0x01, MF_BANK = 0x02, MF_PROG = 0x04, OWN_KERNEL = 1, OWN_FIXED = 0xFF;

    /// A line's fields "k=v" (hex).
    struct Line
    {
        std::string text;
        unsigned long operator[](const std::string &k) const
        {
            const size_t sp = text.find(" " + k + "=");
            const size_t at = sp != std::string::npos ? sp + 1 : text.find(k + "=");
            if (at == std::string::npos)
            {
                std::printf("  no %s= in \"%s\"\n", k.c_str(), text.c_str());
                REQUIRE(false);
            }
            return std::strtoul(text.c_str() + at + k.size() + 1, nullptr, 16);
        }
    };

    /// A run of the allocator's table.
    struct Run
    {
        unsigned start, pages;
        uint8_t owner, flags;
    };

    /// (oodos#207) The bank of the code of the live program named `name` (its record's PR_ENTRY, kernel.inc's): where
    /// the CPU is while it runs its own code. (Its data, and so the addresses it says, may be in another bank.)
    uint8_t code_bank(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_STATE = 3, PR_ENTRY = 20, PR_NAME = 30, PS_FREE = 0, PS_ZOMBIE = 5;
        for (unsigned id = 1; id <= 32; ++id)
        {
            const uint32_t r = record(m, id);
            const unsigned st = m.rig.peek_physical(r + PR_STATE);
            std::string n;
            for (unsigned i = 0; i < name.size(); ++i)
                n += static_cast<char>(m.rig.peek_physical(r + PR_NAME + i));
            if (st != PS_FREE && st != PS_ZOMBIE && n == name)
                return m.rig.peek_physical(r + PR_ENTRY + 2);
        }
        std::printf("  no live program %s\n", name.c_str());
        REQUIRE(false);
        return 0;
    }

    struct Mem : Boot
    {
        uint32_t go = 0, arg = 0;
        unsigned id = 0, db = 0;

        Mem() : Boot(card_media(PROGCARD)) { REQUIRE(prompt(*this)); }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        /// The allocator's table of runs, as the kernel holds it now.
        std::vector<Run> runs() const
        {
            std::vector<Run> v;
            const uint32_t t = label("m_runs");
            for (unsigned i = 0, n = word(label("m_n")); i < n; ++i)
            {
                const uint32_t r = t + i * RUN_SIZE;
                v.push_back({word(r), word(r + 2), rig.peek_physical(r + 4), rig.peek_physical(r + 5)});
            }
            return v;
        }
        unsigned pages() const { return word(label("m_pages")); } ///< the CPU's RAM, in pages
        unsigned used() const { return word(label("m_used")); }   ///< the pages in runs
        /// The pages ID `owner` holds of the allocator's (`blocks`: of them, the runs MF_PROG marks), and of the pool.
        unsigned held(uint8_t owner, unsigned *blocks = nullptr, unsigned *pool = nullptr) const
        {
            unsigned n = 0, b = 0, p = 0;
            for (const Run &r : runs())
                if (r.owner == owner)
                {
                    n += r.pages;
                    b += (r.flags & MF_PROG) != 0;
                }
            const uint32_t own = label("b0_own");
            for (unsigned i = 0; i < B0_PAGES; ++i)
                p += rig.peek_physical(own + i) == owner;
            if (blocks)
                *blocks = b;
            if (pool)
                *pool = p;
            return n;
        }
        /// The run that starts at `addr`, if one does.
        const Run *run_at(const std::vector<Run> &v, uint32_t addr) const
        {
            for (const Run &r : v)
                if (r.start == addr >> 8)
                    return &r;
            return nullptr;
        }

        /// MEMT run with `script`; where it says it is, and its ID.
        void start(const std::string &script)
        {
            const auto a = start_at(*this, "MEMT " + script, "memt");
            REQUIRE(a.count("go") && a.count("arg") && a.count("id") && a.count("db"));
            go = a.at("go");
            arg = a.at("arg");
            id = a.at("id");
            db = a.at("db");
        }
        void sync(unsigned n)
        {
            char b[16];
            std::snprintf(b, sizeof b, "sync %X\r\n", n);
            REQUIRE(until(b));
        }
        void release(unsigned n) { rig.poke_physical(go, static_cast<uint8_t>(n)); }
        /// The next line starting `tag`, whole.
        Line line(const std::string &tag, unsigned limit_ms = 30000)
        {
            REQUIRE(until(tag, limit_ms));
            const size_t from = seen - tag.size();
            if (out.find("\r\n", from) == std::string::npos)
                REQUIRE(until("\r\n", limit_ms));
            const size_t to = out.find("\r\n", from);
            seen = to;
            return {out.substr(from, to - from)};
        }
        /// "memt: end" and the shell's prompt after it.
        void end()
        {
            REQUIRE(until("memt: end\r\n"));
            REQUIRE(prompt(*this));
        }
        /// MEM_INFO's line, then the program held at its "sync n" while the line is checked against the kernel's own
        /// figures: the RAM, the free pages, the longest runs no more than the free and a bank, and the caller's
        /// pages, blocks and pool pages as its ID holds them; then let go on.
        Line info(unsigned n)
        {
            const Line i = line("i: ");
            sync(n);
            CHECK(i["e"] == 0);
            CHECK(i["len"] == sizeof(struct mem_info));
            CHECK(i["tot"] == pages());
            CHECK(i["free"] == pages() - used());
            CHECK(i["big"] <= i["free"]);
            CHECK(i["big1"] <= i["big"] && i["big1"] <= MEM_BANK);
            unsigned blocks = 0, pool = 0;
            CHECK(i["held"] == held(static_cast<uint8_t>(id), &blocks, &pool));
            CHECK(i["blk"] == blocks);
            CHECK(i["pool"] == pool);
            CHECK(i["bp"] <= i["held"]);
            release(n);
            return i;
        }
    };

    /// A block's address: on a page, in none of banks 0, 1 and (P6a) 2, OODOS's, below $F00000.
    bool placed(unsigned long at)
    {
        const bool ok = (at & 0xFF) == 0 && at >= 0x030000 && at < 0xF00000;
        if (!ok)
            std::printf("  a block at %06lX\n", at);
        return ok;
    }
} // namespace

// ---- allocate, write, read back, free -------------------------------------------------------------------------------

TEST(blocks_are_allocated_where_asked_written_read_back_and_freed_by_their_owner)
{
    Mem m;
    // (P6a) MAF_INBANK names bank $10 (16), empty at the time, not the bank MEMT's variables are in ("ad"): with bank
    // 2 OODOS's, first fit puts MEMT's segments in the shell's bank and fills it, so whether a program's own bank has
    // room left is incidental to where the loader put it.
    m.start("i;sync 1;a 1 0 0;a 16 0 0;a 256 2 0;a 300 1 0;a 4 4 16;w 0;w 1;w 2;w 3;w 4;r 0;r 1;r 2;r 3;r 4;"
            "i;sync 2;st;sync 3;f 0;f 1;f 2;f 3;f 4;i;sync 4");
    const Line before = m.info(1);
    CHECK(before["blk"] == 0 && before["bp"] == 0 && before["pool"] > 0);
    const unsigned want[] = {1, 16, 256, 300, 4};
    std::vector<unsigned long> at;
    for (unsigned i = 0; i < 5; ++i)
    {
        const Line a = m.line("a: ");
        CHECK(a["e"] == 0);
        CHECK(placed(a["at"]));
        at.push_back(a["at"]);
    }
    // Within one bank unless MAF_CROSS; a bank's start for MAF_BANK; the bank asked for with MAF_INBANK.
    for (unsigned i : {0u, 1u, 2u, 4u})
        CHECK(at[i] >> 16 == (at[i] + want[i] * MEM_PAGE - 1) >> 16);
    CHECK((at[2] & 0xFFFF) == 0);
    CHECK(at[4] >> 16 == 0x10);
    // No two overlap.
    for (unsigned i = 0; i < 5; ++i)
        for (unsigned j = i + 1; j < 5; ++j)
            CHECK(at[i] + want[i] * MEM_PAGE <= at[j] || at[j] + want[j] * MEM_PAGE <= at[i]);
    for (unsigned i = 0; i < 5; ++i)
    {
        const Line r = m.line("r: ");
        CHECK(r["ok"] == 1);
        CHECK(r["pages"] == want[i]);
    }
    const Line during = m.info(2);
    unsigned total = 0;
    for (unsigned n : want)
        total += n;
    CHECK(during["free"] == before["free"] - total);
    CHECK(during["held"] == before["held"] + total);
    CHECK(during["blk"] == 5 && during["bp"] == total);
    CHECK(during["pool"] == before["pool"]);
    CHECK(m.line("st: ")["free"] == during["free"] * MEM_PAGE); // OS_STATUS's figure the same
    // Each block a run of its own, the program's ID's, marked the memory group's, with the flags it was asked with.
    m.sync(3);
    const std::vector<Run> v = m.runs();
    for (unsigned i = 0; i < 5; ++i)
    {
        const Run *r = m.run_at(v, static_cast<uint32_t>(at[i]));
        REQUIRE(r != nullptr);
        CHECK(r->owner == m.id);
        CHECK(r->pages == want[i]);
        CHECK((r->flags & MF_PROG) != 0);
        CHECK(((r->flags & MF_NOCROSS) != 0) == (i != 3));
        CHECK(((r->flags & MF_BANK) != 0) == (i == 2));
    }
    m.release(3);
    for (unsigned i = 0; i < 5; ++i)
        CHECK(m.line("f: ")["e"] == 0);
    const Line after = m.info(4); // (its blk 0: no run of the ID's marked the memory group's)
    CHECK(after["free"] == before["free"] && after["held"] == before["held"]);
    CHECK(after["blk"] == 0 && after["bp"] == 0);
    m.end();
}

// ---- running out ---------------------------------------------------------------------------------------------------

TEST(running_out_of_pages_or_of_the_allocators_table_is_refused_and_everything_comes_back)
{
    Mem m;
    const unsigned used0 = m.used();
    // Every page taken: whole banks, then the longest piece left in a bank, until nothing is left.
    m.start("i;sync 1;out;i;sync 2;a 1 0 0;a 1 1 0");
    const Line before = m.info(1);
    const Line o = m.line("out: ");
    CHECK(o["e"] == E_NOMEM);
    CHECK(o["banks"] >= 1);
    const Line full = m.info(2);
    CHECK(full["free"] == 0 && full["big"] == 0 && full["big1"] == 0);
    CHECK(full["held"] == before["held"] + before["free"]); // every free page is the program's
    CHECK(m.line("a: ")["e"] == E_NOMEM);
    CHECK(m.line("a: ")["e"] == E_NOMEM);
    m.end();
    // Its end gave every page back.
    CHECK(m.held(static_cast<uint8_t>(m.id)) == 0);
    CHECK(m.used() == used0);
    // The table of runs full: refused with E_FULL; a free makes room again.
    m.start("i;sync 1;full;i;sync 2");
    const Line b2 = m.info(1);
    CHECK(b2["free"] == before["free"]);
    const Line f = m.line("full: n=");
    CHECK(f["e"] == E_FULL);
    CHECK(f["n"] >= 1);
    CHECK(m.line("full: again")["e"] == 0);
    const Line f2 = m.info(2);
    CHECK(f2["blk"] == f["n"]);
    m.end();
    CHECK(m.held(static_cast<uint8_t>(m.id)) == 0);
    CHECK(m.used() == used0);
}

// ---- refusals ------------------------------------------------------------------------------------------------------

TEST(bad_arguments_and_blocks_not_the_callers_are_refused)
{
    Mem m;
    const std::vector<Run> kernel0 = m.runs();
    m.start("a 0 0 0;a 257 0 0;a 1 16 0;a 1 5 2;a 1 4 0;a 1 4 1;a 1 4 240;a 1 0 5;as;a 1 4 2;"
            "a 2 0 0;fo 0 256;fo 0 1;f 0;f 0;"
            "fx 0;fx 65536;fx 15728640;fx 196608;fx 131072;sync 1;fv;il 1;il 4");
    for (int i = 0; i < 9; ++i) // 0 pages; 257 in one bank; a flag not known; MAF_CROSS with MAF_INBANK; banks 0 and
        CHECK(m.line("a: ")["e"] == E_BADARG); // 1; a bank past the RAM; MAB_BANK without MAF_INBANK; a short block
    CHECK(m.line("a: ")["e"] == E_NOMEM);      // (P6a) bank 2, OODOS's buffers (FARBSS): held, so no room in it
    const Line a = m.line("a: ");
    CHECK(a["e"] == 0);
    CHECK(m.line("f: ")["e"] == E_NOTFOUND); // the middle of a block
    CHECK(m.line("f: ")["e"] == E_BADARG);   // not on a page
    CHECK(m.line("f: ")["e"] == 0);
    CHECK(m.line("f: ")["e"] == E_NOTFOUND); // freed already
    CHECK(m.line("f: ")["e"] == E_BADARG);   // bank 0
    CHECK(m.line("f: ")["e"] == E_BADARG);   // bank 1, the kernel's
    CHECK(m.line("f: ")["e"] == E_BADARG);   // past the RAM
    CHECK(m.line("f: ")["e"] == E_NOTFOUND); // (2.11) TERM.BIN's pages at 03:0000, the kernel's
    CHECK(m.line("f: ")["e"] == E_NOTFOUND); // (P6a) bank 2, the kernel's FARBSS: no block of the caller's
    // One of its own segments: its ID's, but not a block MEM_ALLOC gave.
    m.sync(1);
    uint32_t seg = 0;
    for (const Run &r : m.runs())
        if (r.owner == m.id && !(r.flags & MF_PROG))
            seg = static_cast<uint32_t>(r.start) << 8;
    REQUIRE(seg != 0);
    for (unsigned i = 0; i < 4; ++i)
        m.rig.poke_physical(m.arg + i, static_cast<uint8_t>(seg >> (8 * i)));
    m.release(1);
    CHECK(m.line("f: ")["e"] == E_NOTFOUND);
    // MEM_INFO with too little room is refused and writes nothing; with some, fills that much.
    const Line i1 = m.line("il: ");
    CHECK(i1["e"] == E_BADARG && i1["tot"] == 0xEEEE && i1["free"] == 0xEEEE);
    const Line i4 = m.line("il: ");
    CHECK(i4["e"] == 0 && i4["len"] == 4 && i4["tot"] == m.pages() && i4["free"] == 0xEEEE);
    m.end();
    // Nothing of the kernel's, or of anyone's, changed: the table as it was.
    const std::vector<Run> kernel1 = m.runs();
    CHECK(kernel1.size() == kernel0.size());
    for (size_t i = 0; i < kernel0.size() && i < kernel1.size(); ++i)
        CHECK(kernel1[i].start == kernel0[i].start && kernel1[i].pages == kernel0[i].pages &&
              kernel1[i].owner == kernel0[i].owner && kernel1[i].flags == kernel0[i].flags);
    bool fixed = false, kernel = false;
    for (const Run &r : kernel1)
    {
        fixed |= r.owner == OWN_FIXED;
        kernel |= r.owner == OWN_KERNEL;
    }
    CHECK(fixed && kernel);
}

// ---- a child ---------------------------------------------------------------------------------------------------

TEST(a_child_cant_free_its_parents_block_and_its_own_are_freed_at_its_end)
{
    Mem m;
    m.start("a 4 0 0;i;sync 1;run " + MEMT + " fx @0|a 16 0 0|a 256 2 0|i|sync 1|x 9;i;sync 2;f 0;i;sync 3");
    const unsigned parent = m.id;
    const unsigned long block = m.line("a: ")["at"];
    const Line before = m.info(1);
    // The child: its own ID, the parent's block refused.
    const Line c = m.line("memt: at ");
    const unsigned child = static_cast<unsigned>(c["id"]);
    CHECK(child != parent);
    CHECK(m.line("f: ")["e"] == E_NOTFOUND);
    CHECK(m.line("a: ")["e"] == 0);
    CHECK(m.line("a: ")["e"] == 0);
    m.sync(1);
    unsigned blocks = 0;
    CHECK(m.held(static_cast<uint8_t>(child), &blocks) >= 16 + 256);
    CHECK(blocks == 2);
    const Run *r = m.run_at(m.runs(), static_cast<uint32_t>(block));
    REQUIRE(r != nullptr);
    CHECK(r->owner == parent);
    m.rig.poke_physical(static_cast<uint32_t>(c["go"]), 1);
    const Line run = m.line("run: ");
    CHECK(run["e"] == 0 && run["code"] == 9 && run["how"] == 0);
    // The child's pages are back; the parent's block is still the parent's, and its own to free.
    CHECK(m.held(static_cast<uint8_t>(child)) == 0);
    const Line after = m.info(2);
    CHECK(after["free"] == before["free"] && after["held"] == before["held"] && after["blk"] == 1);
    CHECK(m.line("f: ")["e"] == 0);
    CHECK(m.info(3)["blk"] == 0);
    m.end();
}

// ---- the end ----------------------------------------------------------------------------------------------------

TEST(every_block_is_freed_at_the_programs_end_by_exit_by_a_fault_and_by_break)
{
    Mem m;
    // (2.13, oodos#95) Break is the USB keyboard's, the main screen's: MEMT run there, what it says read there.
    m.main_screen = m.screen_log = true;
    REQUIRE(screen_ready(m));
    const unsigned used0 = m.used();
    const std::string blocks = "a 16 0 0;a 256 2 0;a 300 1 0;a 2 4 16;sync 1;"; // (P6a: bank 16 named, as above)
    const char *ends[] = {"x 3", "brk", "spin"};
    const char *said[] = {"MEMT: exit code 3\r\n", "MEMT: ended by a fault", "MEMT: ended by Break"};
    for (unsigned k = 0; k < 3; ++k)
    {
        m.start(blocks + ends[k]);
        m.sync(1);
        unsigned b = 0, pool = 0;
        CHECK(m.held(static_cast<uint8_t>(m.id), &b, &pool) >= 16 + 256 + 300 + 2);
        CHECK(b == 4);
        CHECK(pool > 0);
        m.release(1);
        if (k == 2)
        {
            REQUIRE(m.until("spin\r\n"));
            const uint8_t code = code_bank(m, "MEMT"); // (oodos#207: until spinning in its own code)
            REQUIRE(run_until(m, [&] { return m.rig.regs816().pbr == code; }, 5000));
            REQUIRE(m.rig.usb_key(PAUSE, true));
            m.rig.usb_key(PAUSE, false);
        }
        REQUIRE(m.until(said[k]));
        REQUIRE(prompt(m));
        // Nothing of its ID's left: no run, no pool page.
        pool = 99;
        CHECK(m.held(static_cast<uint8_t>(m.id), &b, &pool) == 0);
        CHECK(b == 0 && pool == 0);
        CHECK(m.used() == used0);
    }
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
