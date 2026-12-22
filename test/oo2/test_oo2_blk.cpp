/**
 * @file test_oo2_blk.cpp
 * @brief OODOS 2.x's S5 on the emulator (hw/future/s5-block.md): the SD card's driver, the sector cache and the block
 * calls, with the kernel booted as S2's test boots it (kernel_rig.h), from a card that logs what reaches it.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * No program call reaches the block layer in S5, so progs/blkt.s stands in for S6's C: a loop that makes the call
 * the test names (`op`, `req`) through the kernel's far entries (bkf_*, whose addresses the test patches in from
 * BOOT.lbl) and leaves A and the carry for the test. It is a .816 the shell runs as BLKT, which says where its
 * variables are and its buffer, a bank of its own (build 9: until then an OO2P image at $020000, started by a
 * debugging kernel's ^R, its buffer bank $03). The card is the one with the shell and DISK.IMG beside SYSTEM.OOF
 * (CMakeLists.txt's progcard.img), in a MemoryMedia that logs each sector written and each FLUSH, in order: what the
 * card saw from the moment BLKT is ready (the boot's mount of SYSTEM.OOF and the shell's syncs are before it). Units
 * 2-4 are the test's: SYSTEM.OOF is unit 1.
 *
 * The cases: the banner's two lines; reads of the whole card against the image, in multi-sector commands, and a hit
 * not reaching the card; a buffer in DMA-only memory; a read error said (E_IO) and nothing of it cached; DATAW
 * swapped found after a card change and the driver moving bytes, the data right; a card change said (K_E_CHANGED)
 * once, the cache dropped and the new card read, and the kernel's console saying one; writes held until a barrier, which
 * puts them on the card before its FLUSH; a barrier's order (no write of a later epoch before an earlier one's);
 * the program's end flushing; eviction under pressure, of clean and dirty sectors; units (an image file mounted,
 * read and written, read-only, unmounted, a range past its end); and a seeded random run against a model
 * (a fixed seed; OODOS_SEED picks another). (P5: hw/future/sched.md, section 5) BLKT makes each call as the C does, holding the
 * kernel lock and the file lock (blkt.s's `locked`), so the driver's transfers go by their interrupts and the caller
 * sleeps; the cases above run that way, and two more show it: a transfer's caller asleep on WQ_SD, the CPU idle,
 * until its interrupts end it, and a card that doesn't answer (channel 0 stalled) still K_E_IO after 1 s, by
 * interrupts and polled alike. No figure here is incidental: the error codes are kernel.inc's, the unit numbers and
 * sizes the card's, the cache's size read from the kernel (bc_n), never pinned.
 */

#include "kernel_rig.h"

#include "sd_card.h"
#include "sd_media.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, DISK = OODOS_DISK_IMG;
    constexpr uint32_t TOPBUF = 0xFC0000;
    uint32_t BUF = 0; // BLKT's buffer, a bank of its own: where the loader put it, as it says
    constexpr size_t SECTOR = 512;
    // kernel.inc's numbers: the K_E_ codes, the request's flags, the ops (blkt.s's order).
    constexpr uint16_t K_E_BADARG = 1, K_E_NOTFOUND = 3, K_E_IO = 6, K_E_WPROT = 8, K_E_CHANGED = 9;
    constexpr uint8_t BRF_TOP = 1, BRF_RO = 2;
    constexpr uint16_t WQ_SD = 5; // (P5) kernel.inc's: asleep on the SD card
    constexpr uint32_t PR_STATE = 3, PR_WAITQ = 58;
    constexpr uint8_t PS_SLEEP = 4;
    const char *const LOCKS[] = {"k_lock", "k_cur", "fk_own", "fk_n"}; // (P5) blkt.s's `locks`, in its order
    enum Op : uint16_t
    {
        INFO,
        READ,
        WRITE,
        BARRIER,
        FLUSH,
        MOUNT,
        UNMOUNT,
        EXIT
    };
    const char *const ENTRIES[] = {"bkf_info",    "bkf_read",  "bkf_write",  "bkf_barrier",
                                   "bkf_flush",   "bkf_mount", "bkf_unmount"};

    /// A card in memory that logs, in order, each sector written ('w', its LBA and its first word) and each FLUSH.
    struct LogMedia : ooe::emu::MemoryMedia
    {
        struct Ev
        {
            char kind;
            uint64_t lba;
            uint16_t tag;
        };
        std::vector<Ev> log;
        uint64_t reads = 0;
        bool fail_writes = false; ///< each write fails ('x' logged, nothing kept): the card says a time-out, E_IO
        using MemoryMedia::MemoryMedia;
        bool read(uint64_t lba, uint8_t *out) override
        {
            ++reads;
            return MemoryMedia::read(lba, out);
        }
        bool write(uint64_t lba, const uint8_t *in) override
        {
            if (fail_writes)
            {
                log.push_back({'x', lba, static_cast<uint16_t>(in[0] | in[1] << 8)});
                return false;
            }
            log.push_back({'w', lba, static_cast<uint16_t>(in[0] | in[1] << 8)});
            return MemoryMedia::write(lba, in);
        }
        bool flush() override
        {
            log.push_back({'f', 0, 0});
            return true;
        }
        std::vector<uint8_t> sector(uint64_t lba) const
        {
            return {bytes().begin() + static_cast<std::ptrdiff_t>(lba * SECTOR),
                    bytes().begin() + static_cast<std::ptrdiff_t>((lba + 1) * SECTOR)};
        }
    };

    struct Result
    {
        bool carry;
        uint16_t a;
    };

    /// The card (with DISK.IMG) as bytes, and in a logging card: made before the kit boots it.
    struct Card
    {
        std::vector<uint8_t> image;
        std::shared_ptr<LogMedia> media;
        Card() : image(read_file(PROGCARD))
        {
            if (image.empty())
                std::printf("  no card at %s\n", PROGCARD.c_str());
            REQUIRE(!image.empty());
            media = std::make_shared<LogMedia>(image, "card");
        }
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

    /// The kit booted with the logging card to the shell's prompt, BLKT started, the calls made through it.
    struct Blk : Card, Boot
    {
        std::map<std::string, uint32_t> prog; // BLKT's variables, where it said they are

        Blk() : Card(), Boot(media) { REQUIRE(prompt(*this)); }
        uint32_t k(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        uint32_t p(const std::string &name) const
        {
            const auto a = prog.find(name);
            if (a == prog.end())
                std::printf("  BLKT didn't say where %s is\n", name.c_str());
            REQUIRE(a != prog.end());
            return a->second;
        }
        /// BLKT run by the shell; once it has said where it is, its entries patched and the card's log emptied.
        void start()
        {
            prog = start_at(*this, "BLKT", "blkt");
            BUF = p("buf");
            REQUIRE((BUF & 0xFFFF) == 0); // a bank of its own
            for (unsigned i = 0; i < 7; ++i)
            {
                const uint32_t to = k(ENTRIES[i]), at = p("entries") + 4 * i;
                rig.write_physical(at + 1, {static_cast<uint8_t>(to), static_cast<uint8_t>(to >> 8),
                                            static_cast<uint8_t>(to >> 16)});
            }
            for (unsigned i = 0; i < 4; ++i) // (P5) its calls under the kernel lock and the file lock, as the C's
            {
                const uint32_t to = k(LOCKS[i]);
                rig.write_physical(p("locks") + 4 * i, {static_cast<uint8_t>(to), static_cast<uint8_t>(to >> 8),
                                                        static_cast<uint8_t>(to >> 16), 0});
            }
            locked(true);
            // (oodos#207) Until BLKT spins in its own code, waiting for `go`, and the card is idle (not BUSY): what the
            // boot, the shell and the load did all done, not a fixed time.
            const uint8_t code = code_bank(*this, "BLKT");
            REQUIRE(run_until(*this, [&] { return rig.regs816().pbr == code && !(rig.session().peek_io(SD_STATUS) & 0x80); },
                              5000));
            // (oodos#207, a test-method change) The card's copy only once the kernel's cache holds no unwritten
            // sector: what the boot and the load left dirty (OOFS's access dates, which follow the clock) written by
            // a FLUSH first, so the copy is the card as written whatever the date.
            if (dirty() != 0)
                REQUIRE(ok(call(FLUSH, 0), "flush before the copy"));
            REQUIRE(dirty() == 0);
            media->log.clear();
            image = media->bytes(); // the card as the boot and the shell left it (SYSTEM.OOF mounted, synced)
        }
        /// (oodos#207) The cache's dirty slots (blk.s's bc_flg, BCF_DIRTY, over its bc_end / 2 slots).
        unsigned dirty() const
        {
            constexpr unsigned BCF_DIRTY = 0x02; // kernel.inc's
            const unsigned end = word(k("bc_end"));
            unsigned n = 0;
            for (unsigned x = 0; x < end; x += 2)
                n += (word(k("bc_flg") + x) & BCF_DIRTY) != 0;
            return n;
        }
        uint16_t pw(const std::string &name) const { return word(p(name)); }
        /// (P5) BLKT's calls under the locks (the C's way: the driver sleeps), or not (polled, as before P5).
        void locked(bool on) { rig.write_physical(p("locked"), {static_cast<uint8_t>(on), 0}); }
        /// The call `op` with the request (unit, flags, lba, count, buffer). `info`: the request after it.
        Result call(Op op, uint8_t unit, uint32_t lba = 0, uint16_t count = 0, uint32_t buf = BUF, uint8_t flags = 0,
                    std::vector<uint8_t> *after = nullptr)
        {
            issue(op, unit, lba, count, buf, flags);
            for (unsigned t = 0; pw("go") != 0; ++t)
            {
                if (t == 5000)
                {
                    std::printf("  op %u on unit %u didn't come back in 5 s\n", op, unit);
                    REQUIRE(false);
                }
                rig.run_for(ms(1));
            }
            if (after)
                *after = rig.read_physical(p("req"), 16, false);
            return {pw("resc") != 0, pw("res")};
        }
        /// The call's request and `go` written; BLKT makes it from here (call() waits for it).
        void issue(Op op, uint8_t unit, uint32_t lba = 0, uint16_t count = 0, uint32_t buf = BUF, uint8_t flags = 0)
        {
            std::vector<uint8_t> req(16, 0);
            req[0] = unit;
            req[1] = flags;
            for (unsigned i = 0; i < 4; ++i)
                req[2 + i] = static_cast<uint8_t>(lba >> (8 * i));
            req[6] = static_cast<uint8_t>(count);
            req[7] = static_cast<uint8_t>(count >> 8);
            for (unsigned i = 0; i < 3; ++i)
                req[8 + i] = static_cast<uint8_t>(buf >> (8 * i));
            rig.write_physical(p("req"), req);
            rig.write_physical(p("op"), {static_cast<uint8_t>(op), 0});
            rig.write_physical(p("go"), {1, 0});
        }
        bool ok(Result r, const char *what)
        {
            if (r.carry)
                std::printf("  %s: K_E_ %u\n", what, r.a);
            return !r.carry;
        }
        uint64_t commands() const { return rig.sd()->commands(); }
        /// The card's sectors [lba, lba + n) as the image has them (`image`, updated by the test as it writes).
        std::vector<uint8_t> img(uint64_t lba, size_t n) const
        {
            return {image.begin() + static_cast<std::ptrdiff_t>(lba * SECTOR),
                    image.begin() + static_cast<std::ptrdiff_t>((lba + n) * SECTOR)};
        }
        std::vector<uint8_t> buf(size_t n, uint32_t at = BUF, bool top = false) const
        {
            return rig.read_physical(at, n * SECTOR, top);
        }
        /// n sectors of data, each tagged in its first word, the rest from `g`.
        static std::vector<uint8_t> data(size_t n, uint16_t tag, std::mt19937 &g)
        {
            std::vector<uint8_t> d(n * SECTOR);
            for (size_t i = 0; i < d.size(); ++i)
                d[i] = static_cast<uint8_t>(g());
            for (size_t s = 0; s < n; ++s)
            {
                d[s * SECTOR] = static_cast<uint8_t>(tag);
                d[s * SECTOR + 1] = static_cast<uint8_t>(tag >> 8);
            }
            return d;
        }
        uint64_t sectors() const { return image.size() / SECTOR; }
        std::vector<uint8_t> on_card(uint64_t lba, size_t n) const
        {
            return {media->bytes().begin() + static_cast<std::ptrdiff_t>(lba * SECTOR),
                    media->bytes().begin() + static_cast<std::ptrdiff_t>((lba + n) * SECTOR)};
        }
        /// The card out and `next` in, its start-up (50 ms) let pass.
        void change(std::shared_ptr<LogMedia> next)
        {
            rig.eject_sd();
            rig.run_for(ms(5));
            REQUIRE(rig.insert_sd(next));
            media = std::move(next);
            started_up();
        }
        /// (oodos#207) Until the card has started up (SD_STATUS's READY) and its interrupt is served, not a time.
        void started_up()
        {
            REQUIRE(run_until(*this, [&] { return (rig.session().peek_io(SD_STATUS) & 0x40) && !rig.sd()->irq(); }, 5000));
        }
        static constexpr uint16_t SD_STATUS = 0x7001; // (backplane.inc's SD_STATUS: BUSY $80, READY $40)
    };

    /// A free region of the card for writing: its last 2,048 sectors, past every file.
    uint64_t region(const Blk &b) { return b.sectors() - 2048; }
} // namespace

// ---- the driver ----------------------------------------------------------------------------------------------------

TEST(the_banner_says_where_the_cache_is_and_what_the_sd_card_holds)
{
    Blk b;
    const std::string k = b.kernel();
    char line[160];
    const unsigned n = b.word(b.k("bc_n"));
    CHECK(n > 0);
    std::snprintf(line, sizeof line, "Cache: %u sectors (%u KB), in the RAM under the top megabyte\r\n", n, n / 2);
    CHECK(k.find(line) != std::string::npos);
    // Unit 0 the whole card; unit 1 BOOT.BIN, which the ROM mounted to load it (if it left it mounted).
    std::snprintf(line, sizeof line, "SD card: %llu sectors; units 0", static_cast<unsigned long long>(b.sectors()));
    CHECK(k.find(line) != std::string::npos);
    CHECK(k.find("; DMA by words\r\n") != std::string::npos);
    if (k.find(line) == std::string::npos)
        std::printf("%s\n", k.c_str());
}

TEST(reads_of_the_whole_card_match_its_image_in_multi_sector_commands_and_a_hit_never_reaches_the_card)
{
    Blk b;
    b.start();
    constexpr unsigned RUN = 128, TOTAL = 2048;
    const uint64_t c0 = b.commands();
    bool same = true;
    for (uint32_t lba = 0; lba < TOTAL; lba += RUN)
    {
        REQUIRE(b.ok(b.call(READ, 0, lba, RUN), "read"));
        same &= b.buf(RUN) == b.img(lba, RUN);
    }
    const uint32_t last = static_cast<uint32_t>(b.sectors() - RUN);
    REQUIRE(b.ok(b.call(READ, 0, last, RUN), "read the last"));
    same &= b.buf(RUN) == b.img(last, RUN);
    CHECK(same);
    // A command a run of 16 at most (BLK_RUN), never one a sector; misses only (TOTAL + RUN sectors).
    const uint64_t made = b.commands() - c0;
    CHECK(made >= (TOTAL + RUN) / 16 && made < (TOTAL + RUN) / 8);
    // The last read's sectors are cached: again, into DMA-only memory (BRF_TOP), and no command.
    const uint64_t c1 = b.commands();
    REQUIRE(b.ok(b.call(READ, 0, last, RUN, TOPBUF, BRF_TOP), "read into DMA-only memory"));
    CHECK(b.commands() == c1);
    CHECK(b.buf(RUN, TOPBUF, true) == b.img(last, RUN));
    // The info: the card's sectors, writable.
    std::vector<uint8_t> after;
    REQUIRE(b.ok(b.call(INFO, 0, 0, 0, BUF, 0, &after), "info"));
    const uint32_t secs = after[2] | after[3] << 8 | after[4] << 16 | static_cast<uint32_t>(after[5]) << 24;
    CHECK(secs == b.sectors() && (after[1] & BRF_RO) == 0);
    // Out of range: a unit past 7, a count of 0, sectors past the end.
    CHECK(b.call(READ, 8, 0, 1).a == K_E_BADARG);
    CHECK(b.call(READ, 0, 0, 0).a == K_E_BADARG);
    CHECK(b.call(READ, 0, secs - 1, 2).a == K_E_BADARG);
}

TEST(a_read_error_is_said_and_nothing_of_its_run_is_cached)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    const auto f = b.rig.fault_sd_read(r + 5);
    REQUIRE(f != 0);
    const Result bad = b.call(READ, 0, r, 16);
    CHECK(bad.carry && bad.a == K_E_IO);
    b.rig.clear_fault(f);
    // Not cached: each of the run's sectors comes from the card again, and right.
    const uint64_t c0 = b.commands();
    REQUIRE(b.ok(b.call(READ, 0, r, 1), "read its first"));
    CHECK(b.commands() == c0 + 1);
    REQUIRE(b.ok(b.call(READ, 0, r + 5, 1), "read the failed one"));
    CHECK(b.commands() == c0 + 2);
    CHECK(b.buf(1) == b.img(r + 5, 1));
}

TEST(dataw_swapped_is_found_after_a_card_change_and_the_driver_moves_bytes)
{
    Blk b;
    CHECK(b.rig.peek_physical(b.k("sd_wide")) == 0x10 && b.rig.peek_physical(b.k("sd_swapped")) == 0);
    b.start();
    const auto f = b.rig.fault_sd_dataw_swapped();
    REQUIRE(f != 0);
    b.change(std::make_shared<LogMedia>(b.image, "card"));
    CHECK(b.call(READ, 0, 0, 64).a == K_E_CHANGED); // said once
    REQUIRE(b.ok(b.call(READ, 0, 0, 64), "read after the change"));
    CHECK(b.rig.peek_physical(b.k("sd_wide")) == 0 && b.rig.peek_physical(b.k("sd_swapped")) == 1);
    CHECK(b.buf(64) == b.img(0, 64));
    const uint32_t r = static_cast<uint32_t>(region(b));
    std::mt19937 g(1);
    const std::vector<uint8_t> d = Blk::data(20, 1, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 0, r, 20), "write by bytes"));
    REQUIRE(b.ok(b.call(BARRIER, 0), "barrier"));
    CHECK(b.on_card(r, 20) == d);
    b.rig.clear_fault(f);
}

TEST(a_card_change_is_said_once_the_cache_dropped_and_the_new_card_read)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    REQUIRE(b.ok(b.call(READ, 0, r, 8), "read"));
    // A write never written: lost with the card.
    std::mt19937 g(2);
    b.rig.write_physical(BUF, Blk::data(3, 7, g));
    REQUIRE(b.ok(b.call(WRITE, 0, r + 100, 3), "write"));
    const uint16_t lost = b.word(b.k("bc_lost"));
    std::vector<uint8_t> next = b.image;
    for (size_t i = 0; i < 8 * SECTOR; ++i)
        next[r * SECTOR + i] ^= 0x5A;
    b.change(std::make_shared<LogMedia>(next, "card 2"));
    CHECK(b.call(READ, 0, r, 8).a == K_E_CHANGED);
    REQUIRE(b.ok(b.call(READ, 0, r, 8), "read the new card"));
    CHECK(b.buf(8) == std::vector<uint8_t>(next.begin() + r * SECTOR, next.begin() + (r + 8) * SECTOR));
    CHECK(b.word(b.k("bc_lost")) == lost + 3);
    CHECK(b.media->log.empty()); // nothing of the old card's writes reached the new one
}

TEST(a_transfer_sleeps_until_its_interrupts_end_it_the_cpu_idle_meanwhile)
{
    // (P5) A read of 128 sectors the cache doesn't hold, under the locks: looked at every 50 us, BLKT is seen asleep
    // on WQ_SD holding the file lock while the CPU idles (k_cur 0), and the data is right. Polled (BLKT without the
    // locks, as before P5) the CPU is never idle in the call: the caller spins.
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    const uint32_t cur = b.k("k_cur"), own = b.k("fk_own"), bank = b.k("k_procs") & 0xFF0000;
    auto watch = [&](uint32_t lba, unsigned &asleep, unsigned &idle) {
        asleep = idle = 0;
        b.issue(READ, 0, lba, 128);
        for (unsigned t = 0; b.pw("go") != 0; ++t)
        {
            REQUIRE(t < 100000); // 5 s
            b.rig.run_for(us(50));
            const uint32_t holder = b.word(own) | bank; // (a record's address in the kernel's bank)
            if (b.word(cur) == 0)
                ++idle;
            if (holder != bank && b.word(holder + PR_WAITQ) == WQ_SD && b.rig.peek_physical(holder + PR_STATE) == PS_SLEEP)
                ++asleep;
        }
    };
    unsigned asleep = 0, idle = 0;
    watch(r, asleep, idle);
    std::printf("  by interrupts: asleep at %u looks, idle at %u\n", asleep, idle);
    CHECK(b.pw("resc") == 0);
    CHECK(b.buf(128) == b.img(r, 128));
    CHECK(asleep > 0 && idle > 0);
    b.locked(false);
    watch(r + 256, asleep, idle);
    std::printf("  polled: asleep at %u looks, idle at %u\n", asleep, idle);
    CHECK(b.pw("resc") == 0);
    CHECK(b.buf(128) == b.img(r + 256, 128));
    CHECK(asleep == 0 && idle == 0);
}

TEST(a_card_that_doesnt_answer_is_e_io_after_a_second_by_interrupts_and_polled)
{
    // (P5) Channel 0 stalled (the card's data never all moves: no terminal count, the card busy): the read gives
    // K_E_IO once 1 s passes with no sector moved, not sooner and not much later (sd.s's SD_MS, as the polled wait's
    // 1 s a sector), its caller asleep meanwhile; then, the fault cleared, the card answers again (sd_late reset it).
    Blk b;
    b.start();
    for (const bool locked : {true, false})
    {
        const uint32_t r = static_cast<uint32_t>(region(b)) + (locked ? 0 : 64); // (sectors the cache hasn't)
        b.locked(locked);
        const auto f = b.rig.fault_dma_stall(0, 256);
        REQUIRE(f != 0);
        b.issue(READ, 0, r, 4);
        unsigned took = 0;
        for (; b.pw("go") != 0; ++took)
        {
            REQUIRE(took < 5000);
            b.rig.run_for(ms(1));
        }
        b.rig.clear_fault(f);
        std::printf("  %s: K_E_ %u after %u ms\n", locked ? "by interrupts" : "polled", b.pw("res"), took);
        CHECK(b.pw("resc") != 0 && b.pw("res") == K_E_IO);
        CHECK(took >= 1000 && took < 1200);
        b.started_up(); // the card's start-up after the reset
        REQUIRE(b.ok(b.call(READ, 0, r, 4), "read after the fault"));
        CHECK(b.buf(4) == b.img(r, 4));
    }
}

TEST(the_kernels_console_says_a_card_change)
{
    Boot b; // card.img: no shell, the kernel's console
    REQUIRE(b.until(IDLE));
    b.rig.take_output();
    b.rig.eject_sd();
    CHECK(b.rig.wait_for("OODOS: the SD card was changed: its cache dropped\r\n", ms(500)));
}

// ---- the cache's writes --------------------------------------------------------------------------------------------

TEST(writes_are_held_until_a_barrier_which_puts_them_on_the_card_before_its_flush)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    std::mt19937 g(3);
    const std::vector<uint8_t> d = Blk::data(40, 1, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 0, r, 40), "write"));
    CHECK(b.media->log.empty());
    CHECK(b.on_card(r, 40) == b.img(r, 40));
    // Read back from the cache: what was written.
    REQUIRE(b.ok(b.call(READ, 0, r, 40, BUF + 0x8000), "read back"));
    CHECK(b.buf(40, BUF + 0x8000) == d);
    const uint64_t c0 = b.commands();
    REQUIRE(b.ok(b.call(BARRIER, 0), "barrier"));
    CHECK(b.on_card(r, 40) == d);
    REQUIRE(!b.media->log.empty());
    CHECK(b.media->log.back().kind == 'f');
    unsigned writes = 0;
    for (const auto &e : b.media->log)
        writes += e.kind == 'w';
    CHECK(writes == 40);
    CHECK(b.commands() - c0 < 40 / 2); // in runs, not a command a sector
    // A barrier with nothing dirty: no writes.
    b.media->log.clear();
    REQUIRE(b.ok(b.call(BARRIER, 0), "an empty barrier"));
    for (const auto &e : b.media->log)
        CHECK(e.kind == 'f');
}

TEST(no_write_after_a_barrier_reaches_the_card_before_one_before_it)
{
    // Epoch e's sectors are tagged e. The card must see the tags in order, each epoch ended by a FLUSH, whatever
    // the cache wrote early (more sectors than it holds, so some go out as evictions).
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    const unsigned n = b.word(b.k("bc_n"));
    std::mt19937 g(4);
    for (uint16_t e = 1; e <= 3; ++e)
    {
        const unsigned total = e == 2 ? n + 64 : 50; // epoch 2 more than the cache holds
        for (unsigned s = 0; s < total; s += 64)
        {
            const unsigned c = std::min(64u, total - s);
            b.rig.write_physical(BUF, Blk::data(c, e, g));
            REQUIRE(b.ok(b.call(WRITE, 0, r + (s * 7 + e * 3) % 1900, c), "write"));
        }
        REQUIRE(b.ok(b.call(BARRIER, 0), "barrier"));
        CHECK(b.media->log.back().kind == 'f');
    }
    // Each barrier sends one FLUSH, and evictions none: so epoch e's writes come after e - 1 FLUSHes, never more.
    unsigned flushes = 0, bad = 0;
    for (const auto &ev : b.media->log)
    {
        if (ev.kind == 'f')
            ++flushes;
        else if (ev.tag != flushes + 1)
        {
            if (!bad++)
                std::printf("  a write of epoch %u after %u FLUSHes\n", ev.tag, flushes);
        }
    }
    CHECK(bad == 0);
    CHECK(flushes == 3);
}

TEST(a_programs_end_flushes_the_cache)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    std::mt19937 g(5);
    const std::vector<uint8_t> d = Blk::data(3, 9, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 0, r + 7, 3), "write"));
    CHECK(b.media->log.empty());
    b.out.clear();
    b.rig.write_physical(b.p("op"), {EXIT, 0});
    b.rig.write_physical(b.p("go"), {1, 0});
    // Its record free: the kernel has ended it (prog_end), before the shell's prompt and its sync.
    const uint32_t rec = record(b, 3);
    for (unsigned t = 0; b.rig.peek_physical(rec + 3) != 0; ++t) // PR_STATE: PS_FREE
    {
        REQUIRE(t < 5000);
        b.rig.run_for(ms(1));
    }
    CHECK(b.on_card(r + 7, 3) == d);
    REQUIRE(!b.media->log.empty());
    CHECK(b.media->log.back().kind == 'f');
}

TEST(under_pressure_the_least_recently_used_goes_first_and_a_dirty_one_is_written_as_it_goes)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    const unsigned n = b.word(b.k("bc_n"));
    REQUIRE(n + 32 <= 2048);
    for (unsigned s = 0; s < n + 16; s += 16)
        REQUIRE(b.ok(b.call(READ, 0, r + s, 16), "read"));
    uint64_t c = b.commands();
    REQUIRE(b.ok(b.call(READ, 0, r + n + 15, 1), "the newest"));
    CHECK(b.commands() == c); // a hit
    REQUIRE(b.ok(b.call(READ, 0, r, 1), "the oldest"));
    CHECK(b.commands() == c + 1); // gone: read again
    CHECK(b.buf(1) == b.img(r, 1));
    // Dirty: more sectors written than the cache holds, no barrier: the oldest go to the card on their own.
    std::mt19937 g(6);
    std::vector<uint8_t> all;
    for (unsigned s = 0; s < n + 32; s += 32)
    {
        const std::vector<uint8_t> d = Blk::data(32, 1, g);
        all.insert(all.end(), d.begin(), d.end());
        b.rig.write_physical(BUF, d);
        REQUIRE(b.ok(b.call(WRITE, 0, r + s, 32), "write"));
    }
    unsigned early = 0;
    for (const auto &e : b.media->log)
    {
        CHECK(e.kind == 'w');
        early += e.kind == 'w';
    }
    CHECK(early >= 32);
    CHECK(b.on_card(r, 32) == std::vector<uint8_t>(all.begin(), all.begin() + 32 * SECTOR));
    REQUIRE(b.ok(b.call(FLUSH, 0), "flush"));
    CHECK(b.on_card(r, n + 32) == all);
}

// ---- units ---------------------------------------------------------------------------------------------------------

TEST(an_image_file_mounted_as_a_unit_is_read_and_written_where_the_file_is)
{
    Blk b;
    b.start();
    const std::vector<uint8_t> disk = read_file(DISK);
    REQUIRE(disk.size() >= 64 * SECTOR && disk.size() % SECTOR == 0);
    // Where the file is on the card: its first sector's bytes, found in the image.
    size_t at = 0;
    for (; at + SECTOR <= b.image.size(); at += SECTOR)
        if (std::memcmp(&b.image[at], disk.data(), SECTOR) == 0)
            break;
    REQUIRE(at + disk.size() <= b.image.size());
    const uint64_t first = at / SECTOR;
    const std::string name = "DISK.IMG";
    std::vector<uint8_t> path(name.begin(), name.end());
    path.push_back(0);
    b.rig.write_physical(b.p("path"), path);
    REQUIRE(b.ok(b.call(MOUNT, 2, 0, 0, b.p("path")), "mount"));
    std::vector<uint8_t> after;
    REQUIRE(b.ok(b.call(INFO, 2, 0, 0, BUF, 0, &after), "info"));
    const uint32_t secs = after[2] | after[3] << 8 | after[4] << 16 | static_cast<uint32_t>(after[5]) << 24;
    CHECK(secs == disk.size() / SECTOR && (after[1] & BRF_RO) == 0);
    REQUIRE(b.ok(b.call(READ, 2, 0, 64), "read unit 2"));
    CHECK(b.buf(64) == std::vector<uint8_t>(disk.begin(), disk.begin() + 64 * SECTOR));
    std::mt19937 g(7);
    const std::vector<uint8_t> d = Blk::data(2, 3, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 2, 3, 2), "write unit 2"));
    REQUIRE(b.ok(b.call(BARRIER, 2), "barrier unit 2"));
    CHECK(b.on_card(first + 3, 2) == d);
    CHECK(b.call(READ, 2, secs - 1, 2).a == K_E_BADARG);
    // Read-only: as unit 3.
    REQUIRE(b.ok(b.call(MOUNT, 3, 0, 0, b.p("path"), BRF_RO), "mount read-only"));
    REQUIRE(b.ok(b.call(INFO, 3, 0, 0, BUF, 0, &after), "info"));
    CHECK((after[1] & BRF_RO) != 0);
    CHECK(b.call(WRITE, 3, 0, 1).a == K_E_WPROT);
    // Unmounted: not there; a file that isn't: not found; unit 0 can't be.
    REQUIRE(b.ok(b.call(UNMOUNT, 2), "unmount"));
    CHECK(b.call(READ, 2, 0, 1).a == K_E_NOTFOUND);
    const std::string none = "NONE.IMG";
    std::vector<uint8_t> p2(none.begin(), none.end());
    p2.push_back(0);
    b.rig.write_physical(b.p("path"), p2);
    CHECK(b.call(MOUNT, 4, 0, 0, b.p("path")).a == K_E_NOTFOUND);
    CHECK(b.call(MOUNT, 0, 0, 0, b.p("path")).a == K_E_BADARG);
}

// ---- write-protect under cached writes, and an E_IO barrier (s-rtc.md's second part, S5's open point) --------------

namespace
{
    unsigned count(const LogMedia &m, char kind)
    {
        unsigned n = 0;
        for (const auto &e : m.log)
            n += e.kind == kind;
        return n;
    }
} // namespace

TEST(write_protect_under_dirty_sectors_the_barrier_says_e_wprot_once_they_are_lost_and_the_unit_unmounts)
{
    Blk b;
    b.start();
    const std::string name = "DISK.IMG";
    std::vector<uint8_t> path(name.begin(), name.end());
    path.push_back(0);
    b.rig.write_physical(b.p("path"), path);
    REQUIRE(b.ok(b.call(MOUNT, 2, 0, 0, b.p("path")), "mount"));
    std::mt19937 g(11);
    const std::vector<uint8_t> d = Blk::data(20, 5, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 2, 8, 20), "write unit 2"));
    const uint16_t lost0 = b.word(b.k("bc_lost"));
    const std::vector<uint8_t> card = b.media->bytes();
    b.media->log.clear();
    b.media->set_write_protected(true);
    // The barrier: E_WPROT, the 20 counted lost, the unit read-only, nothing to the card (not even a FLUSH).
    const Result r = b.call(BARRIER, 2);
    CHECK(r.carry && r.a == K_E_WPROT);
    CHECK(b.word(b.k("bc_lost")) == lost0 + 20);
    std::vector<uint8_t> after;
    REQUIRE(b.ok(b.call(INFO, 2, 0, 0, BUF, 0, &after), "info"));
    CHECK((after[1] & BRF_RO) != 0);
    // Said once: the next barrier has nothing to say; a write is refused as to any read-only unit; and it unmounts.
    CHECK(b.ok(b.call(BARRIER, 2), "the second barrier"));
    CHECK(b.call(WRITE, 2, 8, 1).a == K_E_WPROT);
    CHECK(b.ok(b.call(UNMOUNT, 2), "unmount"));
    CHECK(b.media->log.empty());
    CHECK(b.media->bytes() == card);
}

TEST(write_protect_met_by_an_eviction_drops_the_units_dirty_sectors_and_its_next_barrier_says_it)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    std::mt19937 g(12);
    const std::vector<uint8_t> d = Blk::data(8, 6, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 0, r, 8), "write"));
    const uint16_t lost0 = b.word(b.k("bc_lost"));
    b.media->log.clear();
    b.media->set_write_protected(true);
    // Reads of more than the cache holds take every slot, the 8 dirty ones first (the oldest): the evictions meet the
    // switch, drop them, and the reads go on, right.
    const unsigned n = b.word(b.k("bc_n")) + 16;
    bool same = true;
    for (uint32_t lba = 0; lba < n; lba += 128)
    {
        const uint16_t c = static_cast<uint16_t>(std::min<uint32_t>(128, n - lba));
        REQUIRE(b.ok(b.call(READ, 0, lba, c), "read"));
        same &= b.buf(c) == b.img(lba, c);
    }
    CHECK(same);
    CHECK(b.word(b.k("bc_lost")) == lost0 + 8);
    CHECK(count(*b.media, 'w') == 0);
    // The unit's next barrier says it, once.
    const Result first = b.call(BARRIER, 0);
    CHECK(first.carry && first.a == K_E_WPROT);
    CHECK(b.ok(b.call(BARRIER, 0), "the second barrier"));
    CHECK(b.media->log.empty());
    REQUIRE(b.ok(b.call(READ, 0, r, 8), "read the lost sectors' place"));
    CHECK(b.buf(8) == b.img(r, 8));
}

TEST(an_e_io_barrier_leaves_its_sectors_owed_and_the_next_write_retries_them_first)
{
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    std::mt19937 g(13);
    const std::vector<uint8_t> d = Blk::data(10, 7, g);
    b.rig.write_physical(BUF, d);
    REQUIRE(b.ok(b.call(WRITE, 0, r, 10), "write"));
    const uint16_t lost0 = b.word(b.k("bc_lost"));
    b.media->fail_writes = true;
    const Result bad = b.call(BARRIER, 0);
    CHECK(bad.carry && bad.a == K_E_IO);
    // Not dropped: nothing lost, the unit still writable, the unit owed.
    CHECK(b.word(b.k("bc_lost")) == lost0);
    std::vector<uint8_t> after;
    REQUIRE(b.ok(b.call(INFO, 0, 0, 0, BUF, 0, &after), "info"));
    CHECK((after[1] & BRF_RO) == 0);
    CHECK(b.rig.peek_physical(b.k("bc_owed")) & 1);
    // The card works again: the next write retries the barrier first (the 10, then a FLUSH), and stays cached itself.
    b.media->fail_writes = false;
    b.media->log.clear();
    const std::vector<uint8_t> one = Blk::data(1, 8, g);
    b.rig.write_physical(BUF, one);
    REQUIRE(b.ok(b.call(WRITE, 0, r + 100, 1), "the next write"));
    CHECK(count(*b.media, 'w') == 10 && count(*b.media, 'x') == 0);
    REQUIRE(!b.media->log.empty());
    CHECK(b.media->log.back().kind == 'f');
    CHECK(b.on_card(r, 10) == d);
    CHECK(b.on_card(r + 100, 1) == b.img(r + 100, 1));
    CHECK((b.rig.peek_physical(b.k("bc_owed")) & 1) == 0);
}

// ---- a seeded random run against a model ---------------------------------------------------------------------------

TEST(a_random_run_of_reads_writes_and_barriers_agrees_with_a_model)
{
    const unsigned seed = oodos_test::seed(20261218u);
    std::mt19937 g(seed);
    Blk b;
    b.start();
    const uint32_t r = static_cast<uint32_t>(region(b));
    constexpr unsigned SPAN = 2048, OPS = 300;
    std::vector<uint8_t> model(b.image.begin() + r * SECTOR, b.image.begin() + (r + SPAN) * SECTOR);
    uint16_t epoch = 1;
    unsigned reads = 0, writes = 0, barriers = 0, wrong = 0;
    for (unsigned i = 0; i < OPS && !wrong; ++i)
    {
        const unsigned kind = g() % 100;
        const unsigned count = 1 + g() % 24;
        const uint32_t lba = g() % (SPAN - count);
        if (kind < 45)
        {
            const std::vector<uint8_t> d = Blk::data(count, epoch, g);
            b.rig.write_physical(BUF, d);
            REQUIRE(b.ok(b.call(WRITE, 0, r + lba, count), "write"));
            std::copy(d.begin(), d.end(), model.begin() + lba * SECTOR);
            ++writes;
        }
        else if (kind < 88)
        {
            REQUIRE(b.ok(b.call(READ, 0, r + lba, count), "read"));
            if (b.buf(count) != std::vector<uint8_t>(model.begin() + lba * SECTOR,
                                                     model.begin() + (lba + count) * SECTOR))
            {
                std::printf("  op %u: read %u+%u differs from the model\n", i, lba, count);
                ++wrong;
            }
            ++reads;
        }
        else
        {
            REQUIRE(b.ok(b.call(kind < 96 ? BARRIER : FLUSH, 0), "barrier"));
            if (b.on_card(r, SPAN) != model)
            {
                std::printf("  op %u: the card differs from the model after a barrier\n", i);
                ++wrong;
            }
            ++epoch;
            ++barriers;
        }
    }
    REQUIRE(b.ok(b.call(BARRIER, 0), "the last barrier"));
    CHECK(b.on_card(r, SPAN) == model);
    // The card saw the epochs in order.
    uint16_t last = 0;
    for (const auto &e : b.media->log)
        if (e.kind == 'w')
        {
            wrong += e.tag < last;
            last = e.tag;
        }
    std::printf("  %u reads, %u writes, %u barriers\n", reads, writes, barriers);
    CHECK(wrong == 0);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
