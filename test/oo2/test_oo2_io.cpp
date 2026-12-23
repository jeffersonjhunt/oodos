/**
 * @file test_oo2_io.cpp
 * @brief OODOS 2.x's P5 on the emulator (hw/future/sched.md, sections 2, 5 and 12): the file lock round the file
 * calls, and the SD card's transfers by their interrupts, so that a program runs while another waits on the card.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is iocard.img: the shell, and in SYSTEM:/System/Commands LAUNCH.816 (progs/launch.c), which the shell
 * runs with a script the test writes, SPIN.816, LETTER.816, STRESS.816 (P3's) and COPYT.816 (progs/copyt.c: files
 * copied, read and checked, timed, and the file stress); in its FAT root IO.IMG (progs/mkio.py), a 2 MB OOFS volume
 * the launcher mounts as IO:, with SRC1.BIN and SRC2.BIN, 320 KB each of fstest.c's pattern (seeds 1 and 2), more than
 * the sector cache holds. The shell is ID 2, LAUNCH 3, what it starts 4 on.
 *
 * The cases: two programs copying a large file each on the one volume at once, both copies right (checked by COPYT on
 * the OO-2 against the pattern), one of them seen asleep on the file lock while the other held it and one asleep on
 * the SD card, and fsck.oofs clean on the volume after it is unmounted; LETTER in the foreground beside a program
 * reading a large file in the background, its time within twice its time alone (a polled transfer holds the kernel
 * lock and the CPU for its whole length; P5's sleeps); and the kernel-lock stress with files: four COPYT stresses on
 * files of their own, two of P3's STRESS, a reader churning the cache and SPIN, all at once, every check held, nothing
 * left held, the kernel lock free and the run queue sound, and fsck clean. The seeded cases (a fixed seed; OODOS_SEED picks another)
 * choose the pauses between the starts and the clock's phase (the DS3231 pinned to a time, its milliseconds the
 * seed's). What they measure (the speed of a large read, the CPU's share, the deepest file stack and kernel stack
 * seen) is printed, never pinned (sched.md, section 12: P5's figures are reported).
 */

#include "kernel_rig.h"

#include "fs_rig.h"
#include "sd_media.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string IOCARD = OODOS_IOCARD, FSCK = OODOS_FSCK, SCRATCH = OODOS_SCRATCH;
    const std::string CMD = "/System/Commands/";
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8, K_PROCS = 64;
    // kernel.inc's: the record's fields, its states, the waits, the trace ring's entries and why a switch was made.
    constexpr unsigned PR_STATE = 3, PR_STACK = 6, PR_KSTK = 52, PR_SP = 54, PR_LINK = 56, PR_WAITQ = 58;
    constexpr unsigned K_KSTK_SIZE = 0x100, K_TRACE_N = 64, K_TRACE_SIZE = 8;
    constexpr uint8_t PS_FREE = 0, PS_READY = 3, PS_SLEEP = 4;
    constexpr uint16_t K_GUARD = 0xA55A, WQ_FILE = 4, WQ_SD = 5;
    constexpr uint8_t TR_WAIT = 1;
    constexpr uint8_t PAINT = 0xC3; // the file stack painted with it, to see how deep it went
    // os.inc's.
    constexpr unsigned E_BREAK = 7;
    const std::string DONE = "launch: done\r\n";
    constexpr unsigned SRC_SIZE = 327680; // mkio.py's SIZE (CMakeLists.txt)

    unsigned seed_of()
    {
        return oodos_test::seed(20261218u);
    }

    bool said_line(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The number after `key` in its line ("trun: took 123"), or -1.
    long number_after(const std::string &o, const std::string &key, size_t from = 0)
    {
        const size_t at = o.find(key, from);
        if (at == std::string::npos)
            return -1;
        return std::strtol(o.c_str() + at + key.size(), nullptr, 10);
    }

    /// fsck.oofs -n on these bytes: its exit status (0 clean), its words printed if not 0.
    int fsck(const std::vector<uint8_t> &image, const std::string &tag)
    {
        std::filesystem::create_directories(SCRATCH);
        const std::string path = SCRATCH + "/" + tag + ".img", log = path + ".fsck";
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char *>(image.data()), static_cast<std::streamsize>(image.size()));
        const int st = std::system((FSCK + " -n " + path + " > " + log + " 2>&1").c_str());
        const int code = WIFEXITED(st) ? WEXITSTATUS(st) : 99;
        if (code)
        {
            std::ifstream f(log);
            std::printf("  fsck.oofs %s: exit %d\n%s\n", tag.c_str(), code,
                        std::string(std::istreambuf_iterator<char>(f), {}).c_str());
        }
        return code;
    }

    std::shared_ptr<ooe::emu::MemoryMedia> io_media()
    {
        std::vector<uint8_t> bytes = read_file(IOCARD);
        if (bytes.empty())
            std::printf("  no card at %s\n", IOCARD.c_str());
        REQUIRE(!bytes.empty());
        return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
    }

    /// The kit booted from iocard.img to the shell's prompt, the DS3231 pinned to a time (its milliseconds `phase`):
    /// LAUNCH's scripts run, what the processes hold and the kernel's state looked at, and what is measured kept.
    struct Io : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;
        std::set<uint8_t> waits; // the WQ_ tags a record was seen asleep on (sample())
        unsigned kdeep = 0;      // the deepest kernel stack seen at a switch (a record's PR_SP)

        explicit Io(unsigned phase = 0, std::shared_ptr<ooe::emu::MemoryMedia> m = io_media()) : Boot(m), media(m)
        {
            set_clock(rig, RtcTime{2026, 12, 7, 12, 0, 0, 2}, phase % 1000);
            REQUIRE(prompt(*this));
        }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }

        /// The pages (the allocator's and the bank 0 pool's) that ID `owner` holds.
        unsigned held(uint8_t owner) const
        {
            unsigned n = 0;
            const uint32_t runs = label("m_runs"), own = label("b0_own");
            for (unsigned i = 0, k = word(label("m_n")); i < k; ++i)
                if (rig.peek_physical(runs + i * RUN_SIZE + 4) == owner)
                    n += word(runs + i * RUN_SIZE + 2);
            for (unsigned p = 0; p < B0_PAGES; ++p)
                n += rig.peek_physical(own + p) == owner;
            return n;
        }
        /// Every ID but the kernel's and the shells' holds nothing, its record free ((2.13, oodos#95) the shells' 2,
        /// the main screen's, and K_PROCS, COM1's); every taken record's guards whole; the kernel lock free and the
        /// file lock too, and the run queue's records ready.
        bool sound() const
        {
            bool ok = true;
            for (uint8_t id = 3; id < K_PROCS; ++id)
            {
                if (const unsigned n = held(id))
                {
                    std::printf("  ID %u still holds %u pages\n", id, n);
                    ok = false;
                }
                if (state(id) != PS_FREE)
                {
                    std::printf("  ID %u's record is in state %u\n", id, state(id));
                    ok = false;
                }
            }
            for (unsigned id = 1; id <= K_PROCS; ++id)
            {
                const uint32_t r = record(*this, id);
                if (rig.peek_physical(r + PR_STATE) == PS_FREE)
                    continue;
                for (unsigned f : {PR_STACK, PR_KSTK})
                    if (const uint16_t g = word(word(r + f)); g != K_GUARD)
                    {
                        std::printf("  ID %u's guard at %04X is %04X\n", id, word(r + f), g);
                        ok = false;
                    }
            }
            // (P6c) the cards' locks and the FLOAD lock too; P5's fk_poll is gone
            for (const char *l : {"k_lock", "fk_own", "fk_n", "vd_lk", "sn_lk", "fl_own"})
                if (const uint16_t v = word(label(l)))
                {
                    std::printf("  %s is %04X\n", l, v);
                    ok = false;
                }
            const uint32_t base = label("k_procs") & 0xFF0000;
            unsigned n = 0;
            for (uint16_t r = word(label("k_rqh")); r != 0; r = word((base | r) + PR_LINK))
            {
                const uint8_t s = rig.peek_physical((base | r) + PR_STATE);
                if (s != PS_READY || ++n > K_PROCS)
                {
                    std::printf("  a record on the run queue in state %u\n", s);
                    ok = false;
                    break;
                }
            }
            return ok;
        }

        /// The trace ring's why bytes, oldest first.
        std::set<uint8_t> trace_why() const
        {
            std::set<uint8_t> v;
            const uint32_t t = label("k_trace");
            for (unsigned i = 0; i < K_TRACE_N; ++i)
                if (const uint8_t w = rig.peek_physical(t + i * K_TRACE_SIZE + 2))
                    v.insert(w);
            return v;
        }

        /// ^T's memory line.
        std::string memory_line()
        {
            rig.take_output();
            rig.type("\x14");
            if (!rig.wait_for(" bytes free\r\n", ms(2000)))
                return "";
            const std::string o = rig.take_output();
            const size_t at = o.find("Memory: ");
            return at == std::string::npos ? "" : o.substr(at, o.find("\r\n", at) - at);
        }

        /// LAUNCH run by the shell, `script` written where it says, a key to go on.
        void begin(const std::string &script)
        {
            const auto at = start_at(*this, "LAUNCH", "launch");
            REQUIRE(at.count("script"));
            std::vector<uint8_t> s(script.begin(), script.end());
            s.push_back(0);
            REQUIRE(s.size() <= 2048);
            rig.write_physical(at.at("script"), s);
            rig.type("g");
            REQUIRE(until("launch: running\r\n"));
        }
        /// Run on to the launcher's end, sampling the records each `step` us (sample()), then to the shell's prompt:
        /// what was said.
        std::string finish(unsigned limit_ms = 300000, unsigned step = 500)
        {
            for (unsigned t = 0; t < limit_ms * 1000 / step && out.find(DONE) == std::string::npos; ++t)
            {
                rig.run_for(us(step));
                out += rig.take_output();
                sample();
            }
            const bool ended = out.find(DONE) != std::string::npos;
            if (!ended)
                std::printf("  the launcher didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            REQUIRE(prompt(*this));
            return out;
        }
        /// (oodos#222) Run until `cond` holds, sampling the records each `step` us as finish() does (`limit_ms` at most).
        template <typename F> bool run_until(F cond, unsigned limit_ms, unsigned step = 50)
        {
            for (unsigned t = 0; t < limit_ms * 1000 / step; ++t)
            {
                if (cond())
                    return true;
                rig.run_for(us(step));
                out += rig.take_output();
                sample();
            }
            return cond();
        }
        std::string launch(const std::string &script, unsigned limit_ms = 300000)
        {
            begin(script);
            return finish(limit_ms);
        }
        /// A launcher that says only a line, and ^T's memory line then: what each later run must leave.
        std::string settled()
        {
            launch("say settled\n");
            const std::string m = memory_line();
            REQUIRE(!m.empty());
            return m;
        }
        /// What the records wait on now (waits), and the deepest kernel stack of one off the CPU (kdeep).
        void sample()
        {
            for (unsigned id = 2; id <= K_PROCS; ++id)
            {
                const uint32_t r = record(*this, id);
                const uint8_t s = rig.peek_physical(r + PR_STATE);
                if (s == PS_SLEEP)
                    waits.insert(static_cast<uint8_t>(word(r + PR_WAITQ)));
                if (s == PS_SLEEP || s == PS_READY)
                {
                    const unsigned lo = word(r + PR_KSTK), sp = word(r + PR_SP);
                    if (sp >= lo && sp < lo + K_KSTK_SIZE)
                        kdeep = std::max(kdeep, lo + K_KSTK_SIZE - 1 - sp);
                }
            }
        }
        /// The file stack painted (between its guard and its top: no file call is under way at the prompt), and how
        /// deep it has gone since.
        void paint_fstk()
        {
            const unsigned lo = word(label("k_fstk")), top = word(label("k_fstop"));
            rig.write_physical(lo + 2, std::vector<uint8_t>(top - lo - 2 - 64, PAINT)); // (its top 64 left alone)
        }
        unsigned fstk_depth() const
        {
            const unsigned lo = word(label("k_fstk")), top = word(label("k_fstop"));
            unsigned a = lo + 2;
            while (a < top - 64 && rig.peek_physical(a) == PAINT)
                ++a;
            return top - a;
        }
        /// IO.IMG as the card holds it now.
        std::vector<uint8_t> volume() const { return fat_file(media->bytes(), "IO.IMG"); }
    };

    std::string copyt(const std::string &args) { return CMD + "COPYT.816 " + args; }
} // namespace

// ---- two copiers on one volume -----------------------------------------------------------------------------------

TEST(two_programs_copying_large_files_on_one_volume_get_the_right_bytes_and_fsck_finds_it_clean)
{
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    const unsigned phase = g() % 1000, pause = g() % 20;
    std::printf("  clock phase %u ms, %u ms between the starts\n", phase, pause);
    Io m(phase);
    const std::string before = m.settled();
    m.paint_fstk();
    const std::string o = m.launch("mount IO IO.IMG\n"
                                   "start " + copyt("copy IO:/SRC1.BIN IO:/DST1.BIN") + "\n"
                                   "sleep " + std::to_string(pause) + "\n"
                                   "start " + copyt("copy IO:/SRC2.BIN IO:/DST2.BIN") + "\n"
                                   "wait 4\nwait 5\n"
                                   "run " + copyt("check IO:/DST1.BIN 1") + "\n"
                                   "run " + copyt("check IO:/DST2.BIN 2") + "\n"
                                   "run " + copyt("check IO:/SRC1.BIN 1") + "\n"
                                   "umount IO\n");
    CHECK(said_line(o, "mount: error 0"));
    CHECK(said_line(o, "wait: id 4 code 0"));
    CHECK(said_line(o, "wait: id 5 code 0"));
    // Both copies whole and right, each 320 KB, and the sources untouched.
    const std::string whole = "copyt: copy " + std::to_string(SRC_SIZE) + " bytes ";
    const size_t c1 = o.find(whole), c2 = o.find(whole, c1 + 1);
    CHECK(c1 != std::string::npos && c2 != std::string::npos);
    const std::string checked = "copyt: check " + std::to_string(SRC_SIZE) + " bytes ";
    size_t n = 0;
    for (size_t at = o.find(checked); at != std::string::npos; at = o.find(checked, at + 1))
        ++n;
    CHECK(n == 3);
    CHECK(o.find("copyt: bad") == std::string::npos && o.find("copyt: failed") == std::string::npos);
    CHECK(said_line(o, "umount: error 0"));
    std::printf("  copies: %ld ms and %ld ms\n", number_after(o, whole), number_after(o, whole, c1 + 1));
    // While they ran: one asleep on the file lock while the other held it, and one asleep on the SD card.
    CHECK(m.waits.count(WQ_FILE) == 1);
    CHECK(m.waits.count(WQ_SD) == 1);
    std::printf("  deepest: file stack %u bytes, a kernel stack %u bytes (at a switch)\n", m.fstk_depth(), m.kdeep);
    CHECK(fsck(m.volume(), "copies-" + std::to_string(seed)) == 0);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- the foreground beside a reader ------------------------------------------------------------------------------

TEST(a_foreground_program_keeps_its_share_while_a_background_program_reads_a_large_file)
{
    // LETTER timed alone, then beside COPYT reading SRC1.BIN over and over in the background (started first, still
    // reading when LETTER ends). The foreground has two ticks to a background program's one (sched.md, section 4),
    // so beside a program that only computed it would take 1.5 times as long; beside the reader it takes less,
    // since the reader gives the CPU away while the card moves its data. A polled transfer (before P5) holds the
    // kernel lock, and so the CPU, for the whole of each card command, and the foreground takes longer than that.
    // The reader's speed alone printed too.
    Io m;
    const std::string before = m.settled();
    const std::string letter = "trun " + CMD + "LETTER.816 C 300\n";
    // ((oodos#222) The second LETTER once the reader is under way, asleep on the card for a read of its: the launcher
    // waits at its sync for the test, which sees that, where it slept 20 ms.)
    m.begin("mount IO IO.IMG\n"
            "run " + copyt("read IO:/SRC2.BIN 1") + "\n" +
            letter + "start " + copyt("read IO:/SRC1.BIN 12") + "\nsync 1\n" + letter + "wait 4\numount IO\n");
    REQUIRE(m.run_until(
        [&] {
            return addresses(m.out, "launch").count("go") && m.state(4) == PS_SLEEP &&
                   m.word(record(m, 4) + PR_WAITQ) == WQ_SD;
        },
        120000));
    m.rig.poke_physical(addresses(m.out, "launch").at("go"), 1);
    const std::string o = m.finish();
    const size_t second = o.find("start: id 4");
    REQUIRE(second != std::string::npos);
    const long alone = number_after(o, "trun: took "),
               beside = number_after(o, "trun: took ", second);
    const long rd = number_after(o, "copyt: read " + std::to_string(SRC_SIZE) + " bytes ");
    std::printf("  a read of %u bytes alone: %ld ms (%ld KB/s)\n", SRC_SIZE, rd, rd > 0 ? SRC_SIZE / rd : -1);
    std::printf("  LETTER C: %ld ms alone, %ld ms beside the reader\n", alone, beside);
    CHECK(alone > 0);
    CHECK(beside > 0 && 2 * beside < 3 * alone);
    // The reader was still reading when LETTER ended: its end after LETTER's.
    const size_t lend = o.find("trun: took ", second);
    CHECK(o.find("copyt: read " + std::to_string(12ul * SRC_SIZE) + " bytes ", lend) != std::string::npos);
    CHECK(said_line(o, "wait: id 4 code 0"));
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

// ---- the kernel-lock stress with files ---------------------------------------------------------------------------

TEST(the_kernel_lock_stress_with_files_holds_every_check_and_leaves_a_clean_volume)
{
    const unsigned seed = seed_of();
    std::mt19937 g(seed);
    const unsigned phase = g() % 1000;
    std::printf("  clock phase %u ms\n", phase);
    Io m(phase);
    const std::string before = m.settled();
    m.paint_fstk();
    // IDs: COPYT stresses 4-7, P3's STRESS 8-9, the reader 10, SPIN 11.
    std::string script = "mount IO IO.IMG\n";
    for (unsigned i = 1; i <= 4; ++i)
        script += "start " + copyt("stress " + std::to_string(i) + " " + std::to_string(g() % 100000u)) + "\nsleep " +
                  std::to_string(g() % 5) + "\n"; // (a seeded stagger between the starts: the time is the point)
    for (unsigned i = 5; i <= 6; ++i)
        script += "start " + CMD + "STRESS.816 " + std::to_string(i) + " " + std::to_string(g() % 100000u) + "\n";
    script += "start " + copyt("read IO:/SRC2.BIN 3") + "\nstart " + CMD + "SPIN.816\n";
    for (unsigned id = 4; id <= 10; ++id)
        script += "wait " + std::to_string(id) + "\n";
    script += "kill 11\nwait 11\n"
              "run " + copyt("check IO:/SRC1.BIN 1") + "\n"
              "umount IO\n";
    const std::string o = m.launch(script);
    for (unsigned i = 1; i <= 4; ++i)
    {
        CHECK(said_line(o, "wait: id " + std::to_string(3 + i) + " code 0"));
        const std::string ok = "copyt stress " + std::to_string(i) + ": ok, ";
        CHECK(o.find(ok) != std::string::npos);
        std::printf("  copyt stress %u: %ld calls\n", i, number_after(o, ok));
    }
    for (unsigned i = 5; i <= 6; ++i)
    {
        CHECK(said_line(o, "wait: id " + std::to_string(3 + i) + " code 0"));
        CHECK(o.find("stress " + std::to_string(i) + ": ok, ") != std::string::npos);
    }
    CHECK(said_line(o, "wait: id 10 code 0"));
    CHECK(said_line(o, "wait: id 11 code " + std::to_string(E_BREAK)));
    CHECK(o.find(": bad ") == std::string::npos);
    CHECK(o.find("copyt: check " + std::to_string(SRC_SIZE) + " bytes ") != std::string::npos);
    CHECK(o.find("fault") == std::string::npos && o.find("ended by") == std::string::npos);
    CHECK(said_line(o, "umount: error 0"));
    // The waits seen: the file lock's and the card's; the switches, the tick's and the waits'.
    CHECK(m.waits.count(WQ_FILE) == 1);
    CHECK(m.waits.count(WQ_SD) == 1);
    const auto why = m.trace_why();
    CHECK(why.count(TR_WAIT) == 1);
    std::printf("  deepest: file stack %u bytes, a kernel stack %u bytes (at a switch)\n", m.fstk_depth(), m.kdeep);
    // The stresses' files deleted, and the volume clean.
    CHECK(fsck(m.volume(), "stress-" + std::to_string(seed)) == 0);
    CHECK(m.sound());
    CHECK(m.memory_line() == before);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
