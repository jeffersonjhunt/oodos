/**
 * @file test_oo2_smp.cpp
 * @brief (oodos issue 252, the dual-816 CPU card's K2) OODOS on two CPUs: kit oo2/0.16 with the emulator's CPU 1 switch
 * on (and off where a case says). CPU 1 started at boot and running programs beside CPU 0's, the fallback to one CPU,
 * a fault in a program on CPU 1, the boot's plates; and (the K1 reviews' cases, oodos issue 252's comments 9442 and
 * 9517) the kernel lock and the interrupt-safe locks with two CPUs taking them.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img (logocard.img for the plates): the shells of the main screen and of COM1, and in
 * SYSTEM:/System/Commands LETTER.816 (progs/letter.c: with c it says the CPUs it ran on, the north bridge's CPUID read
 * after each letter), SPIN.816 (BRA * for ever, no call), HELLO.816 (with s it says where it spins, then spins) and
 * (oodos issue 265) DEVT.816 (progs/devt.c: its script's sync and sleep).
 * Each line is typed on COM1, and its shell's output read there. No case uses time: each waits for what the machine
 * says, or for a CPU to reach a label (the test API's break on one CPU), with a bound only so that a fault ends it.
 */

#include "kernel_rig.h"

#include <functional>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, LOGOCARD = OODOS_LOGOCARD;
    const std::string KIT_16 = OODOS_OO2_KIT_16;
    const std::string BANNER_2 = TITLE_LINE + ", 2 CPUs\r\n";
    // kernel.inc's: the per-CPU record's fields, a process record's, its states and flags, and the locks' words.
    constexpr unsigned PC_ID = 0, PC_CUR = 2, PC_RESCHED = 4, PC_BRK = 5, PC_ISTACK = 6, PC_IDLE_TOP = 26,
                       PC_LOCKV = 16, PC_LOCKB = 18, PC_ILKN = 20, PC_RQ = 22, PC_RQO = 24, PC_PROG = 14;
    constexpr unsigned PR_STATE = 3, PR_LINK = 56, PR_SFLAGS = 64, PR_SLICE = 65, PR_CPU = 66, PR_AFFIN = 67;
    constexpr uint8_t PS_RUNNING = 1, PS_READY = 3, SF_KILL = 0x01, OWN_KERNEL = 1;
    constexpr uint32_t OS_ILK = 0x00FBC0, NB_FARBANK = 2;
    constexpr unsigned ILK_SCHED = 10, K_ISTK1_PAGES = 4;
    constexpr uint8_t OS_BANK = 1;

    bool has(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// Kit oo2/0.16 booted from `card` with CPU 1's switch `cpu1`, to COM1's shell's prompt.
    struct Smp : Boot
    {
        explicit Smp(bool cpu1 = true, const std::string &card = PROGCARD) : Boot(card_media(card), KIT_16, cpu1)
        {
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
        uint8_t byte(const std::string &name, unsigned off = 0) const { return rig.peek_physical(label(name) + off); }

        uint16_t at16(uint32_t a) const { return word(a); }
        /// CPU `cpu`'s record (k_cpu for CPU 0, k_cpu1 for CPU 1: their real addresses).
        uint32_t pc(unsigned cpu) const { return label(cpu ? "k_cpu1" : "k_cpu"); }
        /// CPU `cpu`'s mark (PC_LOCKB's low byte: 1 << its number).
        uint8_t mark(unsigned cpu) const { return rig.peek_physical(pc(cpu) + PC_LOCKB); }
        uint16_t ilkn(unsigned cpu) const { return word(pc(cpu) + PC_ILKN); }
        uint16_t cur(unsigned cpu) const { return word(pc(cpu) + PC_CUR); }
        /// Its running process's record (PC_CUR, a word in bank 1), 0 for its idle context.
        uint32_t cur_rec(unsigned cpu) const { const uint16_t c = cur(cpu); return c ? (uint32_t{OS_BANK} << 16) | c : 0; }
        /// The interrupt-safe lock `n`'s words: +0 the holder, +1 the lock's byte, +2 the depth.
        static uint32_t ilk(unsigned n) { return OS_ILK + 4 * n; }
        /// Where an RTL from the top of CPU `cpu`'s stack goes (a JSL's return address, plus one).
        uint32_t rtl_to(unsigned cpu, unsigned above = 0) const
        {
            const uint32_t s = rig.regs816(cpu).s + above;
            const uint32_t a = rig.peek_physical(s + 1) | rig.peek_physical(s + 2) << 8;
            return (uint32_t{rig.peek_physical(s + 3)} << 16) | ((a + 1) & 0xFFFF);
        }
        /// Where an RTS from the top of CPU `cpu`'s stack goes, in `bank`.
        uint32_t rts_to(unsigned cpu, uint8_t bank) const
        {
            const uint32_t s = rig.regs816(cpu).s;
            const uint32_t a = rig.peek_physical(s + 1) | rig.peek_physical(s + 2) << 8;
            return (uint32_t{bank} << 16) | ((a + 1) & 0xFFFF);
        }
        /// CPU `cpu` is about to fetch at `addr` (24 bits) within `limit_ms`, and `when` holds there.
        bool at(unsigned cpu, uint32_t addr, unsigned limit_ms, const std::function<bool(const Rig &)> &when = {})
        {
            const bool got = rig.break_at_long(cpu, addr, ms(limit_ms), when);
            if (!got)
                std::printf("  CPU %u never at %06X: %s\n", cpu, addr, rig.error().c_str());
            return got;
        }
        bool at(unsigned cpu, const std::string &name, unsigned limit_ms,
                const std::function<bool(const Rig &)> &when = {})
        {
            return at(cpu, label(name), limit_ms, when);
        }
        /// The main screen's foreground (k_fgv) is a program named `name` (its record's PR_NAME).
        bool fg_is(const std::string &name) const
        {
            constexpr unsigned PR_NAME = 30;
            const uint32_t r = uint32_t{OS_BANK} << 16 | word(label("k_fgv"));
            for (unsigned i = 0; i < name.size(); ++i)
                if (rig.peek_physical(r + PR_NAME + i) != static_cast<uint8_t>(name[i]))
                    return false;
            return rig.peek_physical(r + PR_NAME + name.size()) == 0 || rig.peek_physical(r + PR_NAME + name.size()) == '.';
        }
        /// (review R259-10) Both CPUs stopped (STP) within `limit_ms`.
        bool both_stopped(unsigned limit_ms = 1000)
        {
            if (run_until(*this, [&] { return rig.stopped() && rig.session().stopped(1); }, limit_ms))
                return true;
            std::printf("  CPU 0 %s, CPU 1 %s\n", rig.stopped() ? "stopped" : "running",
                        rig.session().stopped(1) ? "stopped" : "running");
            return false;
        }
        /// The live record of the program with ID `id` (kernel_rig.h's record()).
        uint32_t rec(unsigned id) const { return record(*this, id); }
        /// The run queue of CPU `q` (k_rqh's), head first, by PR_LINK.
        std::vector<uint32_t> queue(unsigned q) const
        {
            std::vector<uint32_t> v;
            for (uint16_t r = word(label("k_rqh") + 4 * q); r && v.size() < 64; r = word((uint32_t{OS_BANK} << 16 | r) + PR_LINK))
                v.push_back(uint32_t{OS_BANK} << 16 | r);
            return v;
        }

        /// `line` typed on COM1 at the prompt, then what its shell said until the prompt came again.
        std::string com1(const std::string &line, unsigned limit_ms = 30000)
        {
            command(*this, line);
            REQUIRE(until(PROMPT, limit_ms));
            return out;
        }
    };
} // namespace

// ---- the issue's cases ---------------------------------------------------------------------------------------------

// (Q5) Two LETTERs, one in the background and one in the foreground, each saying the CPUs it ran on (a bit each, by
// the bridge's CPUID): both finish, and between them CPU 1 ran one. The boot said two CPUs, and STATUS says two
// running. Guards CPU 1 doing no work: not started, never woken by the IPI, or never taking a process.
TEST(smp_both_cpus_work)
{
    Smp m;
    CHECK(m.rig.cpu1_started());
    CHECK(has(m.out, BANNER_2));
    std::string o = m.com1("STATUS");
    CHECK(has(o, "CPUs:      2 running\r\n"));
    m.com1("LETTER A 60 c d 2000 &");
    m.out.clear();
    m.rig.type("LETTER B 60 c d 2000\r");
    REQUIRE(m.until("letter B: CPUs ", 60000)); // (B the foreground, A the background: either may end first)
    REQUIRE(m.until(PROMPT));
    m.seen = 0;
    REQUIRE(m.until("[3] LETTER: done", 60000));
    o = m.out;
    const auto cpus = [&](char l) {
        const std::string tag = std::string("letter ") + l + ": CPUs ";
        const size_t at = o.find(tag);
        return at == std::string::npos ? 0 : o[at + tag.size()] - '0';
    };
    const int a = cpus('A'), b = cpus('B');
    std::printf("  LETTER A ran on CPUs %d, LETTER B on %d (1 CPU 0, 2 CPU 1, 3 both)\n", a, b);
    CHECK(a >= 1 && a <= 3 && b >= 1 && b <= 3);
    CHECK(((a | b) & 2) != 0);
    CHECK(has(o, "letter A: done\r\n"));
    CHECK(has(o, "letter B: done\r\n"));
}

// The same card with CPU 1's switch off: CPU 1 isn't fitted (SEEN stays 0), and OODOS boots on one CPU, as on the
// bridge's revision 5: the banner and STATUS say one, and a LETTER runs on CPU 0 alone. Guards the fallback: a boot
// that hangs or counts a CPU that never came up.
TEST(smp_switch_off_boots)
{
    Smp m(false);
    CHECK(!m.rig.cpu1_fitted());
    CHECK(has(m.out, BANNER));
    std::string o = m.com1("STATUS");
    CHECK(has(o, "CPUs:      1 running\r\n"));
    o = m.com1("LETTER A 20 c");
    CHECK(has(o, "letter A: CPUs 1\r\n"));
    CHECK(m.byte("k_smp") == 0);
}

// HELLO s spins in its own code beside SPIN (so both CPUs have a program); once CPU 1 is about to run HELLO's spin,
// the spin is made a BRK there: OODOS's BRK on CPU 1 ends HELLO alone, said as ever, and never reaches the ROM's
// monitor (R59-6). SPIN still runs, both CPUs do, and the shell answers. Guards the per-CPU fault path: a program's
// fault on CPU 1 that stops the machine, or ends the wrong program.
TEST(smp_fault_on_cpu1)
{
    Smp m;
    m.com1("SPIN &");
    m.out.clear();
    m.rig.type("HELLO s\r");
    REQUIRE(m.until("hello: at "));
    REQUIRE(m.until("\r\n"));
    const auto at = addresses(m.out, "hello");
    REQUIRE(at.count(""));
    const uint32_t spin = at.at("");
    REQUIRE(m.rig.break_at_long(1, spin, ms(5000)));
    m.rig.poke_physical(spin, 0x00); // BRK, its signature byte
    m.rig.poke_physical(spin + 1, 0x00);
    REQUIRE(m.until(PROMPT));
    CHECK(has(m.out, "HELLO: ended by a fault (BRK or COP)\r\n"));
    CHECK(!m.rig.stopped());
    CHECK(!m.rig.session().stopped(1));
    CHECK(m.out.find("monitor:") == std::string::npos);
    std::string o = m.com1("JOBS");
    CHECK(has(o, "SPIN.816"));
    o = m.com1("KILL 3");
    CHECK(has(o, "SPIN: ended by Break\r\n"));
}

// With LOGO.SIX on the card the main screen's shell draws a plate for each CPU OODOS brought up, 4 pixels apart: two
// with CPU 1 on (the second plate's orange band 68 pixels right of the first's), one with it off. Guards the count the
// logo shows.
TEST(smp_logo_two_plates)
{
    constexpr uint16_t PLATE_ORANGE = 0x0E50; // (test_oo2_sixel's: the plate's orange band at (24, 8))
    constexpr unsigned W = 640, PLATE = 64 + 4;
    const auto orange = [&](Boot &m, unsigned x) {
        const uint64_t f = m.rig.session().video_frames();
        while (m.rig.session().video_frames() < f + 3)
            m.rig.run_for(ms(5));
        const uint32_t *p = m.rig.session().video_frame();
        REQUIRE(p != nullptr);
        const uint32_t c = p[8 * W + x];
        const uint32_t r = (PLATE_ORANGE >> 8) & 15, g = (PLATE_ORANGE >> 4) & 15, b = PLATE_ORANGE & 15;
        return c == (0xFF000000u | (b * 17) << 16 | (g * 17) << 8 | r * 17);
    };
    for (const bool on : {true, false})
    {
        Smp m(on, LOGOCARD);
        m.main_screen = true;
        REQUIRE(screen_ready(m));
        CHECK(orange(m, 24));
        const bool second = orange(m, 24 + PLATE);
        if (second != on)
            std::printf("  CPU 1 %s: the second plate %s\n", on ? "on" : "off", second ? "drawn" : "not drawn");
        CHECK(second == on);
    }
}

// ---- the locks with two CPUs (the K1 reviews' cases: comments 9442 and 9517) -----------------------------------------

namespace
{
    /// Where KLOCK's take ends (its REP #$20 after the mark's STA and the bit's TRB), from the address its JSL to
    /// k_lockspin (or, for a KLOCK with `held`, to k_lockwait) returns to: kernel.inc's KLOCK, byte for byte. Checked
    /// against the code there.
    uint32_t klock_end(const Smp &m, uint32_t back, bool held)
    {
        const uint32_t lda = back + (held ? 8 : 3); // past BRA * + 3 (and the PLP), or BCC, REP, JMP held (and the PLP)
        const uint32_t end = lda + 9;               // LDA K_LOCKB, STA k_lock, TRB k_lock + 1
        const bool laid = m.rig.peek_physical(lda) == 0xAD && m.rig.peek_physical(lda + 3) == 0x8D &&
                          m.rig.peek_physical(lda + 6) == 0x1C && m.rig.peek_physical(end) == 0xC2;
        if (!laid)
            std::printf("  no KLOCK's end at %06X (from %06X)\n", end, back);
        REQUIRE(laid);
        return end;
    }

    /// A CPU-bound workload from COM1: `n` SPINs in the background (IDs 3 on), and (with `letter`) a LETTER that makes a
    /// call for each letter.
    void busy(Smp &m, unsigned n, bool letter)
    {
        for (unsigned i = 0; i < n; ++i)
            m.com1("SPIN &");
        if (letter)
            m.com1("LETTER A 60000 d 20 &");
    }
} // namespace

// (RK1-7) Two LETTERs make calls on both CPUs: CPU 1 comes to the kernel lock's slow path (k_lockwait) while CPU 0
// holds it (the holder byte CPU 0's mark, CPU 1's bit set in the lock's byte by its TSB), and at that KLOCK's end it
// holds it with its own mark and no bit left in the lock's byte. Then, at another such spin, the holder byte made
// CPU 1's own (a drop it lost): FK_LOCK, naming CPU 1, said once, and both CPUs stopped. Guards the spin taking a lock
// still held or leaving a bit, and a lost drop spinning for ever.
TEST(smp_klock_spins_then_takes_and_a_lost_drop_faults)
{
    Smp m;
    m.com1("LETTER A 60000 d 20 &");
    m.com1("LETTER B 60000 d 20 &");
    const uint32_t lock = m.label("k_lock"), spin = m.label("k_lockspin");
    const auto spun = [&](const Rig &) { return m.rig.peek_physical(lock) == m.mark(0); };
    REQUIRE(m.at(1, "k_lockwait", 20000, spun));
    CHECK((m.rig.peek_physical(lock + 1) & m.mark(1)) != 0);
    // (Its KLOCK's: os_entry's, with `held`, JSLs to k_lockwait; one without, by k_lockspin.)
    const bool held = (m.rtl_to(1) >> 16) != (spin >> 16);
    REQUIRE(m.at(1, klock_end(m, held ? m.rtl_to(1) : m.rtl_to(1, 3), held), 5000));
    CHECK(m.rig.peek_physical(lock) == m.mark(1));
    const uint8_t byte = m.rig.peek_physical(lock + 1);
    if ((byte & 0x80) == 0 || (byte & m.mark(1)) != 0)
        std::printf("  the lock's byte %02X at CPU 1's take's end\n", byte);
    CHECK((byte & 0x80) != 0);
    CHECK((byte & m.mark(1)) == 0);
    // A drop lost: CPU 1's mark in the holder byte as it comes to the spin again.
    bool fault = false;
    for (unsigned tries = 0; tries < 8 && !fault; ++tries)
    {
        REQUIRE(m.at(1, "k_lockwait", 20000, spun));
        m.rig.poke_physical(lock, m.mark(1));
        fault = m.until("OODOS: the kernel lock held, by CPU 1 at ", 200);
    }
    REQUIRE(fault);
    REQUIRE(m.until("; halted\r\n"));
    CHECK(m.both_stopped());
    const size_t first = m.out.find("OODOS: the kernel lock held");
    CHECK(m.out.find("OODOS: ", first + 1) == std::string::npos); // (said once: CPU 0 stopped, saying nothing)
}

// (RK1-8) The scheduler's interrupt-safe lock with k_smp on, on CPU 0: a take from free (the holder CPU 0's mark, the
// lock's byte held with no bit left, depth 1, PC_ILKN one more); a nested take (k_iexit's ITAKE, then k_mark's ILOCK
// for a Break given to the foreground: depth 2, PC_ILKN the same); its drop (depth 1, still held); the free at a
// resume (the word clear, depth 0, PC_ILKN one less). Then on CPU 1, a free at a resume with PC_ILKN one too many (a
// lock it never dropped): FK_LOCK, "an interrupt-safe lock held at a resume", and both CPUs stopped. Guards the
// helpers doing nothing, or freeing at the wrong level.
TEST(smp_ilock_helpers_take_nest_drop_and_free)
{
    Smp m;
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    screen_mark(m);
    REQUIRE(m.rig.type_usb("SPIN\r")); // (the main screen's foreground: a Break is given to it)
    REQUIRE(screen_until(m, "spin: going"));
    REQUIRE(run_until(m, [&] { return m.fg_is("SPIN"); }, 15000));
    const uint32_t l = Smp::ilk(ILK_SCHED);
    const auto depth = [&] { return m.at16(l + 2); };
    // The take.
    REQUIRE(m.at(0, "ilt_sched", 5000, [&](const Rig &) { return m.at16(l) == 0 && depth() == 0; }));
    uint16_t n = m.ilkn(0);
    REQUIRE(m.at(0, m.rtl_to(0), 1000));
    CHECK(m.rig.peek_physical(l) == m.mark(0));
    CHECK(m.rig.peek_physical(l + 1) == 0x80);
    CHECK(depth() == 1);
    CHECK(m.ilkn(0) == n + 1);
    // The nest: a Break for the foreground, given out by CPU 0's dispatcher's exit (k_brkgo, k_mark).
    m.rig.poke_physical(m.pc(0) + PC_BRK, 0x80);
    REQUIRE(m.at(0, "ilt_sched", 5000, [&](const Rig &) { return m.rig.peek_physical(l) == m.mark(0) && depth() == 1; }));
    n = m.ilkn(0);
    REQUIRE(m.at(0, m.rtl_to(0), 1000));
    CHECK(depth() == 2);
    CHECK(m.ilkn(0) == n);
    // Its drop.
    REQUIRE(m.at(0, "ilu_sched", 1000, [&](const Rig &) { return depth() == 2; }));
    REQUIRE(m.at(0, m.rtl_to(0), 1000));
    CHECK(depth() == 1);
    CHECK(m.rig.peek_physical(l) == m.mark(0));
    CHECK(m.ilkn(0) == n);
    // The free, at the switch's resume.
    REQUIRE(m.at(0, "ilf_sched", 5000, [&](const Rig &) { return m.rig.peek_physical(l) == m.mark(0); }));
    n = m.ilkn(0);
    REQUIRE(m.at(0, m.rtl_to(0), 1000));
    CHECK(m.rig.peek_physical(l) != m.mark(0)); // (free, or CPU 1's already: a take of its can come at once)
    if (m.at16(l) == 0)
        CHECK(depth() == 0);
    CHECK(m.ilkn(0) == n - 1);
    REQUIRE(screen_until(m, "SPIN: ended by Break"));
    // A lock held at a resume on CPU 1 (a SPIN beside the shells, so CPU 1 has a process to resume).
    m.main_screen = false;
    m.com1("SPIN &");
    m.com1("SPIN &");
    REQUIRE(m.at(1, "ilf_sched", 5000));
    m.rig.poke_physical(m.pc(1) + PC_ILKN, static_cast<uint8_t>(m.ilkn(1) + 1));
    REQUIRE(m.until("OODOS: an interrupt-safe lock held at a resume at ", 2000));
    REQUIRE(m.until("; halted\r\n"));
    CHECK(m.both_stopped());
}

// (RK1-8) Five SPINs on two CPUs, one CPU's queue two deep or more (three on one CPU: oodos issue 260's k_place
// splits them, and only an idle CPU takes from the other's); then the other CPU's programs all marked to end (SF_KILL,
// its switch flag set): it ends them, finds its own queue empty, and takes from the deep one (k_rqtake at its
// PC_RQO): the head, the rest left in order, the tail as it was. Guards k_rqsteal taking the wrong end, nothing, or
// breaking the links.
TEST(smp_idle_cpu_takes_the_other_queues_head)
{
    Smp m;
    busy(m, 5, false);
    // A moment the queues hold still (a CPU resuming a process, the scheduler's lock its own), with the other CPU's
    // queue two deep or more: that CPU's programs are ended.
    unsigned x = 2;
    for (unsigned tries = 0; tries < 8 && x > 1; ++tries)
        for (const unsigned cpu : {1u, 0u})
            if (m.at(cpu, "ilf_sched", 500, [&](const Rig &) { return m.queue(1 - cpu).size() >= 2 && m.cur(cpu) != 0; }))
            {
                x = cpu;
                break;
            }
    REQUIRE(x <= 1);
    const unsigned o = 1 - x;
    std::printf("  CPU %u to idle, CPU %u's queue %zu deep\n", x, o, m.queue(o).size());
    std::vector<uint32_t> mine = m.queue(x);
    mine.push_back(m.cur_rec(x));
    for (const uint32_t r : mine)
        m.rig.poke_physical(r + PR_SFLAGS, m.rig.peek_physical(r + PR_SFLAGS) | SF_KILL);
    m.rig.poke_physical(m.pc(x) + PC_RESCHED, 1);
    const uint16_t rqo = m.word(m.pc(x) + PC_RQO);
    REQUIRE(rqo == 4 * o);
    REQUIRE(m.at(x, "k_rqtake", 5000, [&](const Rig &r) { return r.regs816(x).x == rqo && !m.queue(o).empty(); }));
    const std::vector<uint32_t> before = m.queue(o);
    const uint16_t tail = m.word(m.label("k_rqt") + rqo);
    std::printf("  CPU %u's queue: %zu deep as CPU %u takes from it\n", o, before.size(), x);
    CHECK(before.size() >= 2);
    REQUIRE(m.at(x, m.rts_to(x, OS_BANK), 1000));
    CHECK((uint32_t{OS_BANK} << 16 | m.rig.regs816(x).y) == before.front());
    const std::vector<uint32_t> after = m.queue(o);
    CHECK(after == std::vector<uint32_t>(before.begin() + 1, before.end()));
    CHECK(m.word(m.label("k_rqt") + rqo) == (after.empty() ? 0 : tail));
}

// (RK1-8) CPU 1's record at k_cpu1: its number, lock values and run queues, and its interrupt stack (4 pages) and idle
// stack (a page) from bank 0's pool, the kernel's, apart from CPU 0's; and the private page giving each CPU its own
// record at k_cpu: in a tick's handler each CPU's S is on its own interrupt stack, and CPU 1's idle context on its own
// idle stack. Guards both CPUs sharing one record, and a bad record or stacks for CPU 1.
TEST(smp_cpu1_record_stacks_and_private_page)
{
    Smp m;
    const uint32_t c0 = m.pc(0), c1 = m.pc(1);
    CHECK(m.word(c0 + PC_ID) == 0);
    CHECK(m.word(c1 + PC_ID) == 1);
    CHECK(m.word(c1 + PC_LOCKV) == 0x0082);
    CHECK(m.word(c1 + PC_LOCKB) == 0x0202);
    CHECK(m.word(c1 + PC_RQ) == 4);
    CHECK(m.word(c1 + PC_RQO) == 0);
    const unsigned ist1 = m.word(c1 + PC_ISTACK), idle1 = m.word(c1 + PC_IDLE_TOP), ist0 = m.word(c0 + PC_ISTACK);
    CHECK(ist1 != ist0);
    const uint32_t own = m.label("b0_own");
    const unsigned ist_lo = (ist1 + 1 - K_ISTK1_PAGES * 0x100) >> 8, idle_pg = idle1 >> 8;
    for (unsigned p = ist_lo; p < ist_lo + K_ISTK1_PAGES; ++p)
        CHECK(m.rig.peek_physical(own + p) == OWN_KERNEL);
    CHECK(m.rig.peek_physical(own + idle_pg) == OWN_KERNEL);
    CHECK((ist1 & 0xFF) == 0xFF);
    CHECK((idle1 & 0xFF) == 0xFF);
    CHECK(idle_pg < ist_lo || idle_pg >= ist_lo + K_ISTK1_PAGES);
    // Each CPU on its own stacks, by its own record at k_cpu.
    const auto on = [](unsigned s, unsigned top, unsigned pages) { return s <= top && s > top - pages * 0x100; };
    REQUIRE(m.at(1, "tick", 5000));
    CHECK(on(m.rig.regs816(1).s, ist1, K_ISTK1_PAGES));
    REQUIRE(m.at(0, "tick", 5000));
    CHECK(on(m.rig.regs816(0).s, ist0, 3));
    REQUIRE(m.at(1, "k_idle_loop", 5000));
    CHECK(on(m.rig.regs816(1).s, idle1, 1));
}

namespace
{
    /// (test 5) Every site in the kernel's code that looks at k_smp (ILOCK's, ITAKE's, IDROP's, IFREE's BIT k_smp, then
    /// BPL and the JSL to the helper) or takes the kernel lock (KLOCK's LDA K_LOCKV, TSB k_lock + 1): found by their
    /// bytes in banks 0-2 at the prompt; and, by the bus, the data bank each one's read used as either CPU ran it.
    struct Sites : ooe::emu::MachineObserver
    {
        ooe::emu::MachineObserver *on = nullptr; // Boot's stream, passed everything
        std::map<uint32_t, std::string> kind;    // a site's address: "BIT k_smp" or "KLOCK's TSB"
        std::map<uint32_t, std::set<unsigned>> banks; // a site run: the banks its read used
        std::map<uint32_t, std::set<unsigned>> cpus;  // and the CPUs that ran it
        uint16_t smp = 0, lockb = 0;
        uint32_t pending[2] = {0, 0}; // each CPU's site just fetched, its read to come
        void on_cycle(const ooe::emu::BusCycle &c) override
        {
            on->on_cycle(c);
            if (c.dma || c.master)
                return;
            const unsigned cpu = (c.status & ooe::emu::BusCycle::STATUS_CPU1) ? 1 : 0;
            const uint32_t a = uint32_t{c.bank} << 16 | c.addr;
            if (c.sync)
            {
                pending[cpu] = kind.count(a) ? a : 0;
                return;
            }
            if (pending[cpu] && !c.write && (c.addr == smp || c.addr == lockb))
            {
                banks[pending[cpu]].insert(c.bank);
                cpus[pending[cpu]].insert(cpu);
                pending[cpu] = 0;
            }
        }
        void attach(const ooe::emu::Decoder &bus, const std::string &cpu, ReadCpu read) override
        {
            on->attach(bus, cpu, std::move(read));
        }
        void detach() override { on->detach(); }
    };

    /// The label at or below `a` in BOOT.lbl, and how far past it: "name+off".
    std::string near(const std::string &lbl, uint32_t a)
    {
        std::ifstream f(lbl);
        std::string line, best;
        uint32_t at = 0;
        while (std::getline(f, line))
        {
            std::istringstream w(line);
            std::string al, hex, name;
            if (!(w >> al >> hex >> name) || al != "al")
                continue;
            const uint32_t v = static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
            if (v <= a && v >= at && name.size() > 1 && name[1] != '@' && name.rfind("._", 0) != 0)
            {
                at = v;
                best = name.substr(1);
            }
        }
        char b[96];
        std::snprintf(b, sizeof b, "%06X %s+%u", a, best.c_str(), a - at);
        return b;
    }
} // namespace

// (RK1-8) Every lock site with k_smp on reads k_smp (and the kernel lock's byte) through the kernel's data bank, from
// each caller the workload brings: the boot's, both shells', LETTERs on both CPUs, the file group's (DIR, TYPE), the
// sound and video calls STATUS and CLS make, KILL's and Break's. A site the workload never reached is printed, not
// failed (the pull request lists them). Guards BIT k_smp read through a wrong data bank, which skips the lock silently.
TEST(smp_every_lock_name_is_taken_from_its_callers_data_bank)
{
    Smp m;
    Sites sites;
    sites.on = m.stream.get();
    sites.smp = static_cast<uint16_t>(m.label("k_smp"));
    sites.lockb = static_cast<uint16_t>(m.label("k_lock") + 1);
    const uint8_t bit[] = {0x2C, static_cast<uint8_t>(sites.smp), static_cast<uint8_t>(sites.smp >> 8), 0x10, 0x04, 0x22};
    const uint16_t lockv = static_cast<uint16_t>(m.label("k_cpu") + PC_LOCKV);
    const uint8_t tsb[] = {0xAD, static_cast<uint8_t>(lockv), static_cast<uint8_t>(lockv >> 8),
                           0x0C, static_cast<uint8_t>(sites.lockb), static_cast<uint8_t>(sites.lockb >> 8)};
    const auto match = [&](uint32_t a, const uint8_t *b) {
        for (unsigned i = 0; i < 6; ++i)
            if (m.rig.peek_physical(a + i) != b[i])
                return false;
        return true;
    };
    for (uint32_t a = 0x00F000; a < 0x030000; ++a) // (bank 0's system area, then banks 1 and 2 whole)
    {
        if (match(a, bit))
            sites.kind[a] = "BIT k_smp";
        else if (match(a, tsb))
            sites.kind[a + 3] = "KLOCK's TSB";
    }
    REQUIRE(!sites.kind.empty());
    m.rig.set_observer(&sites);
    // The workload.
    m.com1("LETTER A 400 d 50 &");
    m.com1("LETTER B 400 d 50 &");
    for (const char *line : {"DIR", "STATUS", "TYPE /System/Startup", "ECHO hello > /T.TXT", "TYPE /T.TXT", "DELETE /T.TXT",
                             "JOBS", "SPIN &", "KILL 5", "CLS", "VER"})
        m.com1(line, 60000);
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    screen_mark(m);
    REQUIRE(m.rig.type_usb("SPIN\r"));
    REQUIRE(screen_until(m, "spin: going"));
    REQUIRE(run_until(m, [&] { return m.fg_is("SPIN"); }, 15000));
    REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break
    m.rig.run_for(ms(30));
    REQUIRE(m.rig.usb_key(0x48, false));
    REQUIRE(screen_until(m, "SPIN: ended by Break"));
    m.main_screen = false;
    REQUIRE(run_until(m, [&] { return program(m, "LETTER") == 0; }, 60000)); // (both LETTERs ended)
    m.rig.set_observer(m.stream.get());
    unsigned reached = 0, wrong = 0, both = 0;
    std::string missed;
    for (const auto &[a, k] : sites.kind)
    {
        const auto b = sites.banks.find(a);
        if (b == sites.banks.end())
        {
            missed += "    " + near(LABELS, a) + " (" + k + ")\n";
            continue;
        }
        ++reached;
        both += sites.cpus[a].size() == 2;
        if (b->second != std::set<unsigned>{OS_BANK})
        {
            ++wrong;
            std::printf("  %s (%s) read through bank(s)", near(LABELS, a).c_str(), k.c_str());
            for (const unsigned x : b->second)
                std::printf(" %02X", x);
            std::printf("\n");
        }
    }
    std::printf("  %zu sites, %u reached (%u on both CPUs); not reached:\n%s", sites.kind.size(), reached, both,
                missed.c_str());
    CHECK(reached > 0);
    CHECK(wrong == 0);
}

// (RK1b-1) A LETTER in the foreground on the main screen makes calls. As one comes to the kernel lock, the lock is
// made another's (the other CPU's mark): the LETTER's CPU spins in k_lockwait, and Break comes meanwhile. It isn't
// ended there: still alive while the lock is held. The lock given back, its take completes, and it ends by Break at
// its next safe point, with no lock held after (the kernel lock and every interrupt-safe lock free, PC_ILKN 0 on both
// CPUs) and the machine running. Then the same with the lock an interrupt-safe one (a take in ilk_take, spinning with
// interrupts off). Guards a program ended holding a lock.
TEST(smp_break_in_a_lock_helper_waits_until_no_lock_is_held)
{
    Smp m;
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    const uint32_t lock = m.label("k_lock");
    for (const bool ilock : {false, true})
    {
        screen_mark(m);
        REQUIRE(m.rig.type_usb("LETTER A 30000 d 20\r"));
        REQUIRE(run_until(m, [&] { return program(m, "LETTER") != 0; }, 15000));
        const uint32_t l = program(m, "LETTER");
        // Its CPU, as it makes a call with nothing held.
        unsigned c = 2;
        uint32_t held = 0;
        for (unsigned tries = 0; tries < 4 && c > 1; ++tries)
            for (const unsigned cpu : {0u, 1u})
            {
                if (!ilock)
                {
                    if (!m.at(cpu, "os_entry", 200, [&](const Rig &) {
                            return m.cur_rec(cpu) == l && m.at16(lock) == 0;
                        }))
                        continue;
                    m.rig.poke_physical(lock, m.mark(1 - cpu)); // the other's hold
                    m.rig.poke_physical(lock + 1, 0x80);
                    held = lock;
                }
                else
                {
                    if (!m.at(cpu, "ilk_take", 200, [&](const Rig &r) {
                            const uint32_t d = r.regs816(cpu).d;
                            return m.cur_rec(cpu) == l && m.at16(d) == 0 && m.at16(d + 2) == 0;
                        }))
                        continue;
                    held = m.rig.regs816(cpu).d;
                    m.rig.poke_physical(held, 0x03); // a holder neither CPU's mark is: both wait on it
                    m.rig.poke_physical(held + 1, 0x80);
                    m.rig.poke_physical(held + 2, 1);
                }
                c = cpu;
                break;
            }
        REQUIRE(c <= 1);
        std::printf("  %s: LETTER on CPU %u, the lock at %06X held for it\n", ilock ? "ilk_take" : "k_lockwait", c, held);
        m.rig.run_for(ms(20));
        CHECK(m.rig.regs816(c).pbr == NB_FARBANK); // (spinning in the helper, bank 2)
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break
        m.rig.run_for(ms(30));
        REQUIRE(m.rig.usb_key(0x48, false));
        m.rig.run_for(ms(50));
        CHECK(program(m, "LETTER") == l); // not ended while the lock is held
        CHECK(m.rig.regs816(c).pbr == NB_FARBANK);
        m.rig.poke_physical(held, 0); // given back
        m.rig.poke_physical(held + 1, 0);
        m.rig.poke_physical(held + 2, 0);
        REQUIRE(screen_until(m, "LETTER: ended by Break"));
        REQUIRE(settle(m));
        // No lock left held but by a CPU's own mark (a hold now is a CPU's, as it runs on).
        for (unsigned n = 0; n <= 11; ++n)
        {
            const uint32_t w = n < 11 ? Smp::ilk(n) : lock;
            const uint8_t h = m.rig.peek_physical(w);
            if (h != 0 && h != m.mark(0) && h != m.mark(1))
            {
                std::printf("  the lock at %06X: holder %02X\n", w, h);
                CHECK(false);
            }
        }
        CHECK(!m.rig.stopped());
        CHECK(!m.rig.session().stopped(1));
    }
}

// (RK1b-2) LETTER spins on CPU 0 in k_lockwait (the kernel lock held for it), with a SPIN behind it on CPU 0's queue
// and another SPIN running on CPU 1. The lock given back, it is preempted in the gap between the spin's end and its
// TSB (an interrupt there, its slice done); then CPU 1's SPIN is ended, and CPU 1, idle, takes LETTER from CPU 0's
// queue: it resumes on CPU 1 in that gap and takes the lock with CPU 1's values: CPU 1's mark, no bit of CPU 0's
// left, no FK_LOCK, and it runs on. Guards a false FK_LOCK or a stale bit after the move.
TEST(smp_klock_moved_to_the_other_cpu_mid_take)
{
    Smp m;
    busy(m, 2, true); // SPINs 3 and 4, LETTER 5
    const uint32_t lock = m.label("k_lock"), wait = m.label("k_lockwait");
    const uint32_t gap = wait + 16; // the PHP after the spin's BMI (boot.s's k_lockwait)
    REQUIRE(m.rig.peek_physical(wait + 11) == 0xAD);
    REQUIRE(m.rig.peek_physical(wait + 14) == 0x30);
    REQUIRE(m.rig.peek_physical(gap) == 0x08);
    const uint32_t l = m.rec(5);
    // (LETTER wants to be on CPU 0's queue. oodos issue 260's k_place puts it on the CPU with fewer, CPU 0's with the
    // shell running on CPU 1; if it is on CPU 1's, it is moved to CPU 0's, as if placed there, at a moment the queues
    // hold still: a CPU resuming a process.)
    const uint32_t rqh = m.label("k_rqh");
    const auto put = [&](uint32_t a, uint32_t v) {
        m.rig.poke_physical(a, static_cast<uint8_t>(v));
        m.rig.poke_physical(a + 1, static_cast<uint8_t>(v >> 8));
    };
    const auto on = [&](unsigned cpu) {
        const auto q = m.queue(cpu);
        return std::find(q.begin(), q.end(), l) != q.end();
    };
    REQUIRE(m.at(1, "ilf_sched", 20000, [&](const Rig &) {
        return m.rig.peek_physical(l + PR_STATE) == PS_READY && (on(0) || on(1));
    }));
    std::printf("  LETTER on CPU %u's queue\n", on(1) ? 1 : 0);
    if (on(1))
    {
        const auto q = m.queue(1);
        const size_t k = static_cast<size_t>(std::find(q.begin(), q.end(), l) - q.begin());
        const uint32_t next = m.word(l + PR_LINK);
        if (k == 0)
            put(rqh + 4, next);
        else
            put(q[k - 1] + PR_LINK, next);
        if (k + 1 == q.size())
            put(rqh + 4 + 2, k ? q[k - 1] & 0xFFFF : 0);
        put(l + PR_LINK, 0);
        const uint32_t t0 = m.word(rqh + 2);
        if (t0)
            put((uint32_t{OS_BANK} << 16 | t0) + PR_LINK, l & 0xFFFF);
        else
            put(rqh, l & 0xFFFF);
        put(rqh + 2, l & 0xFFFF);
        m.rig.poke_physical(l + PR_AFFIN, 0);
    }
    // LETTER on CPU 0 coming to a call with nothing held, another program behind it on CPU 0's queue, and CPU 1
    // running a SPIN with none behind it.
    REQUIRE(m.at(0, "os_entry", 30000, [&](const Rig &) {
        return m.cur_rec(0) == l && m.at16(lock) == 0 && !m.queue(0).empty() && m.cur(1) != 0 && m.queue(1).empty();
    }));
    const uint32_t other = m.cur_rec(1);
    m.rig.poke_physical(lock, 0x03); // held for it (by no CPU's mark)
    m.rig.poke_physical(lock + 1, 0x80);
    REQUIRE(m.at(0, "k_lockwait", 1000, [&](const Rig &) { return m.cur_rec(0) == l; }));
    const uint32_t back = m.rtl_to(0); // (os_entry's KLOCK, with `held`: its JSL to k_lockwait)
    REQUIRE((back >> 16) == OS_BANK);
    m.rig.run_for(ms(2));
    m.rig.poke_physical(lock, 0); // given back
    m.rig.poke_physical(lock + 1, 0);
    REQUIRE(m.at(0, gap, 1000, [&](const Rig &) { return m.cur_rec(0) == l; }));
    // Preempted in the gap: its slice done, and an interrupt (the bridge's own tick, ID $D) raised as it comes to the
    // PHP (taken before it or just after it, as the CPU's poll goes).
    m.rig.poke_physical(m.pc(0) + PC_RESCHED, 1);
    REQUIRE(m.rig.module_irq(0xD));
    REQUIRE(m.at(0, "k_iexit", 100));
    // Where it was taken (the interrupted frame, under the stack the dispatcher kept at its interrupt stack's top: D,
    // the data bank, Y, X, A, then the CPU's P, PC and bank): in the gap, its PHP done or not, before its SEI.
    const uint32_t frame = m.word(m.rig.regs816(0).s + 1);
    const uint32_t taken = uint32_t{m.rig.peek_physical(frame + 13)} << 16 | m.word(frame + 11);
    if (taken != gap && taken != gap + 1)
        std::printf("  interrupted at %06X, not in the gap at %06X\n", taken, gap);
    REQUIRE((taken == gap || taken == gap + 1));
    REQUIRE(m.at(0, "ilf_sched", 100, [&](const Rig &) { return m.cur_rec(0) != l; }));
    CHECK(m.rig.peek_physical(l + PR_STATE) == PS_READY);
    m.rig.poke_physical(m.cur_rec(0) + PR_SLICE, 250); // (CPU 0 kept on the program it took)
    // CPU 1's SPIN ended: CPU 1 idle takes LETTER.
    m.rig.poke_physical(other + PR_SFLAGS, m.rig.peek_physical(other + PR_SFLAGS) | SF_KILL);
    m.rig.poke_physical(m.pc(1) + PC_RESCHED, 1);
    REQUIRE(m.at(1, taken, 2000, [&](const Rig &) { return m.cur_rec(1) == l; }));
    CHECK(m.rig.peek_physical(l + PR_CPU) == 1);
    REQUIRE(m.at(1, klock_end(m, back, true), 100, [&](const Rig &) { return m.cur_rec(1) == l; }));
    CHECK(m.rig.peek_physical(lock) == m.mark(1));
    const uint8_t byte = m.rig.peek_physical(lock + 1);
    if (byte != 0x80)
        std::printf("  the lock's byte %02X at the take's end on CPU 1\n", byte);
    CHECK(byte == 0x80);
    // It runs on: more letters, no fault.
    m.seen = m.out.size();
    REQUIRE(m.until("AAAA", 5000));
    CHECK(m.out.find("OODOS: the kernel lock held") == std::string::npos);
    CHECK(!m.rig.stopped());
    CHECK(!m.rig.session().stopped(1));
}

// ---- (the K2 review's cases, oodos issue 252's comment 9849) ---------------------------------------------------------

// (R259-1) SPIN i, the main screen's foreground, spins on CPU 1 with interrupts off (a SPIN in the background keeps
// CPU 0 busy). Break comes to CPU 0 (NMI is CPU 0's alone), and the IPI it sends CPU 1 is masked there: CPU 0's tick
// sees it not taken, holds CPU 1 in reset, ends SPIN i, and starts CPU 1 again. SPIN i ends by Break, the prompt comes
// back, and CPU 1 runs again (its idle loop, then a LETTER on it). Guards a program on CPU 1 with interrupts off that
// can't be ended.
TEST(smp_break_ends_cpu1_program_with_interrupts_off)
{
    Smp m;
    m.com1("SPIN &"); // (ID 3)
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    screen_mark(m);
    REQUIRE(m.rig.type_usb("SPIN i\r"));
    REQUIRE(screen_until(m, "spin: going"));
    REQUIRE(run_until(m, [&] { return m.fg_is("SPIN"); }, 15000));
    const uint32_t r = uint32_t{OS_BANK} << 16 | m.word(m.label("k_fgv"));
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(r + PR_STATE) == PS_RUNNING; }, 5000));
    const unsigned cpu = m.rig.peek_physical(r + PR_CPU);
    std::printf("  SPIN i on CPU %u\n", cpu);
    REQUIRE(cpu == 1);
    REQUIRE(run_until(m, [&] { return (m.rig.regs816(1).p & 0x04) != 0 && m.rig.regs816(1).pbr >= 3; }, 5000));
    REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break
    REQUIRE(m.at(1, "cpu1_main", 5000)); // (started again, from START1)
    REQUIRE(screen_until(m, "SPIN: ended by Break"));
    REQUIRE(m.rig.usb_key(0x48, false));
    REQUIRE(screen_until(m, PROMPT));
    CHECK(m.rig.cpu1_started());
    CHECK(m.at(1, "k_idle_loop", 5000));
    CHECK(m.byte("k_c1up") == 1);
    m.main_screen = false;
    std::string o = m.com1("KILL 3");
    CHECK(has(o, "SPIN: ended by Break\r\n"));
    o = m.com1("LETTER A 40 c");
    CHECK(has(o, "letter A: CPUs "));
    CHECK(!m.rig.stopped());
    CHECK(!m.rig.session().stopped(1));
}

// (R259-5) MONITOR, then (on a new boot) REBOOT, from COM1's shell running on CPU 1 (CPU 0 kept busy by a SPIN, the
// shell's next run CPU 1's by its affinity): CPU 1 comes to k_romgo, hands the jump to CPU 0 by the IPI (k_ipireq),
// and CPU 0 holds CPU 1 in reset and enters the ROM: the monitor's prompt, or the boot again with two CPUs. Guards the
// R59-6 handover hanging, or CPU 1 running the ROM.
TEST(smp_reboot_from_cpu1_goes_by_cpu0)
{
    constexpr uint8_t IPQ_MON = 2, IPQ_COLD = 3; // kernel.inc's
    for (const bool reboot : {false, true})
    {
        Smp m;
        m.com1("SPIN &"); // (ID 3)
        const uint32_t spin = m.rec(3), shell = m.rec(64); // (COM1's shell's record: K_PROCS's)
        REQUIRE(run_until(m, [&] { return m.rig.peek_physical(spin + PR_STATE) == PS_RUNNING; }, 5000));
        std::printf("  SPIN on CPU %u\n", m.rig.peek_physical(spin + PR_CPU));
        REQUIRE(m.rig.peek_physical(spin + PR_CPU) == 0);
        m.rig.poke_physical(shell + PR_AFFIN, 1); // (asleep on its key: woken onto CPU 1's queue)
        m.out.clear();
        m.seen = 0;
        m.rig.take_output();
        m.rig.type(reboot ? "REBOOT\r" : "MONITOR\r");
        REQUIRE(m.at(1, "k_romgo", 20000));
        REQUIRE(m.at(0, "ipi_h", 5000, [&](const Rig &) { return m.byte("k_ipireq") == (reboot ? IPQ_COLD : IPQ_MON); }));
        if (!reboot)
        {
            REQUIRE(m.until(MONITOR, 15000));
            CHECK(!m.rig.cpu1_started()); // (held in reset)
        }
        else
        {
            REQUIRE(m.until(CALLED, 30000));
            CHECK(m.until(BANNER_2, 30000));
            CHECK(m.until(PROMPT, 30000));
            CHECK(m.rig.cpu1_started());
        }
    }
}

// (oodos issue 260) Five SPINs started from COM1's shell (IDs 3 to 7): each placed on the CPU with fewer processes
// ready and running (sched.s's k_start, smp.s's k_place), so each CPU runs two or three. Where each ran is read from
// its record (PR_CPU) when it is seen running; with both CPUs busy neither idles, so none is taken by the other.
// Guards placement always choosing one CPU (the shell's: before K2b one CPU ran 1 and the other 4).
TEST(smp_new_programs_spread)
{
    Smp m;
    busy(m, 5, false);
    unsigned on[2] = {0, 0};
    for (unsigned id = 3; id <= 7; ++id)
    {
        const uint32_t r = m.rec(id);
        REQUIRE(run_until(m, [&] { return m.rig.peek_physical(r + PR_STATE) == PS_RUNNING; }, 15000));
        const unsigned cpu = m.rig.peek_physical(r + PR_CPU);
        std::printf("  SPIN %u on CPU %u\n", id, cpu);
        REQUIRE(cpu < 2);
        ++on[cpu];
    }
    std::printf("  CPU 0 ran %u, CPU 1 ran %u\n", on[0], on[1]);
    CHECK(on[0] <= 3 && on[1] <= 3);
}

// (oodos issue 260, review R262-2) Three SPINs from COM1 (IDs 3 to 5: two on one CPU, one on the other), then LETTER
// on the main screen, asleep on its key (k). While it sleeps its CPU is made the busier one (its PR_AFFIN, as if it
// had last run there); the key wakes it (k_wake), and it is put on the other CPU, the one with fewer ready and
// running, which neither idles to take it. Read from its record when it is seen awake, no timing. Guards k_wake
// placing a woken process on its old CPU whatever the load.
TEST(smp_woken_program_goes_to_the_less_loaded_cpu)
{
    constexpr uint8_t PS_SLEEP = 4;
    Smp m;
    busy(m, 3, false);
    unsigned on[2] = {0, 0};
    for (unsigned id = 3; id <= 5; ++id)
    {
        const uint32_t r = m.rec(id);
        REQUIRE(run_until(m, [&] { return m.rig.peek_physical(r + PR_STATE) == PS_RUNNING; }, 15000));
        const unsigned cpu = m.rig.peek_physical(r + PR_CPU);
        REQUIRE(cpu < 2);
        ++on[cpu];
    }
    std::printf("  SPINs: %u on CPU 0, %u on CPU 1\n", on[0], on[1]);
    REQUIRE(((on[0] == 2 && on[1] == 1) || (on[0] == 1 && on[1] == 2)));
    const unsigned busier = on[0] == 2 ? 0 : 1, other = 1 - busier;
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    screen_mark(m);
    REQUIRE(m.rig.type_usb("LETTER A 3 k\r"));
    REQUIRE(run_until(m, [&] { return m.fg_is("LETTER"); }, 15000));
    const uint32_t l = m.rec(6);
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(l + PR_STATE) == PS_SLEEP; }, 15000));
    m.rig.poke_physical(l + PR_AFFIN, static_cast<uint8_t>(busier));
    REQUIRE(m.rig.type_usb("x"));
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(l + PR_STATE) != PS_SLEEP; }, 15000));
    const unsigned to = m.rig.peek_physical(l + PR_AFFIN);
    std::printf("  LETTER woken onto CPU %u (its CPU was %u, the busier)\n", to, busier);
    CHECK(to == other);
    CHECK(screen_until(m, "letter A: done"));
}

// (oodos issue 265) DEVT from COM1 (ID 3), held in its own code at `sync 1` on one CPU; then DEVT sl 10 from the main
// screen (ID 4) on the other, caught as it enters TM_SLEEP's last tick (its first k_yield from tm_sleep, its deadline
// read from its kernel stack, within a tick of the mirror's time). The first DEVT is let go, and its next call, TM_MS,
// must come back (os_back) while the sleeper is still in TM_SLEEP: its CPU in tm_sleep's code (or the clock read it
// makes there), the deadline's frame still on its stack. Guards TM_SLEEP holding the kernel lock through its last
// tick, so the other CPU's call waits in k_lockwait until the sleep ends. No timing: each step waits for a CPU at a
// label, and what is checked is where the sleeper's CPU is; the milliseconds left are only said.
TEST(sleep_lets_the_other_cpu_into_the_kernel)
{
    constexpr uint16_t TM_MS = 0x1302;
    constexpr int32_t OS_TICK_MS = 10;
    Smp m;
    const auto at = start_at(m, "DEVT sync 1;ms", "devt");
    REQUIRE(at.count("go"));
    const uint32_t go = at.at("go"), p = m.rec(3), s = m.rec(4);
    REQUIRE(m.until("sync 1\r\n"));
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(p + PR_STATE) == PS_RUNNING; }, 15000));
    const unsigned b = m.rig.peek_physical(p + PR_CPU), a = 1 - b;
    REQUIRE(b < 2);
    const uint32_t from = m.label("tm_sleep"), to = m.label("tm_info"), k_ms = m.label("k_ms");
    const auto now = [&] { return uint32_t{m.at16(k_ms)} | uint32_t{m.at16(k_ms + 2)} << 16; };
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    screen_mark(m);
    REQUIRE(m.rig.type_usb("DEVT sl 10\r"));
    REQUIRE(m.at(a, "k_yield", 20000, [&](const Rig &) {
        const uint32_t back = m.rts_to(a, OS_BANK);
        return m.cur_rec(a) == s && back > from && back < to;
    }));
    const uint32_t sp = m.rig.regs816(a).s; // (k_yield's return, then tm_sleep's deadline: its low word, its high)
    const uint32_t deadline = uint32_t{m.at16(sp + 3)} | uint32_t{m.at16(sp + 5)} << 16;
    const int32_t left = static_cast<int32_t>(deadline - now());
    std::printf("  the sleeper on CPU %u, %d ms left; the other DEVT on CPU %u\n", a, left, b);
    REQUIRE(left > 0);
    REQUIRE(left <= OS_TICK_MS);
    m.rig.poke_physical(go, 1);
    REQUIRE(m.at(b, "os_entry", 5000, [&](const Rig &r) { return m.cur_rec(b) == p && r.regs816(b).x == TM_MS; }));
    REQUIRE(m.at(b, "os_back", 5000, [&](const Rig &) { return m.cur_rec(b) == p; }));
    // (review R267-1) The sleeper still in TM_SLEEP: CPU a in tm_sleep's code, or in the k_ms_read it calls there (the
    // last tick's clock), and its S still at or below the deadline's frame. Once the sleep has ended it is neither.
    const auto &r = m.rig.regs816(a);
    const uint32_t pc = uint32_t{r.pbr} << 16 | r.pc, ms_read = m.label("k_ms_read"), ms_end = m.label("k_ticks_read");
    const bool in_sleep = r.pbr == OS_BANK && pc >= from && pc < to;
    const bool in_clock = r.pbr == OS_BANK && pc >= ms_read && pc < ms_end;
    const uint32_t back = in_clock ? m.rts_to(a, OS_BANK) : 0;
    std::printf("  TM_MS on CPU %u back with CPU %u at %06X (S %04X), %d ms of the sleep left by the mirror\n", b, a, pc,
                r.s, static_cast<int32_t>(deadline - now()));
    CHECK((in_sleep || (in_clock && back > from && back < to)));
    CHECK(r.s <= sp + 2); // (the deadline's frame still on its kernel stack)
    CHECK(m.until(PROMPT));
    CHECK(screen_until(m, "sl: e="));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT_16.c_str());
    return oodos_test::run_all();
}
