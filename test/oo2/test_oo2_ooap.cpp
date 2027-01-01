/**
 * @file test_oo2_ooap.cpp
 * @brief (OODOS 2.14, oodos issue 13) group $15, the OO-AP: AP_INFO, AP_OPEN and AP_CLOSE with the card switched off
 * and on (the test API's set_ooap), one holder at a time and the card given back at its end, a close that leaves
 * nothing behind, a failing card refused, the boot quiet about a card it knows, and ooap's test vectors (at
 * oodos2/ooap.pin) run through the group by a holder driving the registers.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to the shell as the earlier stages' tests are (kernel_rig.h), on apcard.img; the program, progs/apt.c, is
 * APT, which says where its mailbox is and does what the test writes there. What it is told is held against what the
 * test API reads from the card itself, and against the kernel's own record of the holder (ooap.s's ap_own): no
 * figure the design doesn't fix is written in. The register path's cycles are measured and printed, not checked.
 */

#include "kernel_rig.h"

#include "os.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string APCARD = OODOS_APCARD;
    const std::string VECTORS = OODOS_OOAP_VECTORS;
    constexpr uint8_t PAUSE = 0x48;
    // The card's block (module 5) and its registers (ooap.inc's, the vendored release's; the protocol's from
    // backplane.inc).
    constexpr uint32_t OOAP = 0xF85000, STATUS = 0x02, CONTROL = 0x03, OPBUF = 0x08, TEXT = 0x40, ID = 0x7F;
    constexpr uint32_t DP_FWVER = 0x08A, DP_FWBUILD = 0x08C, DP_FEATURES = 0x098;
    constexpr uint8_t CONTROL_INIT = 0x02, CT_RUN = 0x02, MODULE = 5, OOAP_ID_V1 = 0x51; // (the machine's ID)
    // struct ap_info's fields as the 65C816 lays them out (os.inc's APB_; the host's struct isn't the same size).
    constexpr size_t APB_LEN = 0, APB_FLAGS = 2, APB_OWNER = 4, APB_ID = 6, APB_FWVER = 8, APB_FWBUILD = 10,
                     APB_FEATURES = 12, APB_REGS = 20, APB_HOST = 24, APB_SIZE = 26;
    // APT's commands (apt.c).
    enum Cmd : uint8_t
    {
        INFO = 1,
        OPEN,
        CLOSE,
        RECORDS,
        FTOA,
        TIME,
        EXIT,
        CHILD,
        PEEK,
        LOAD,
        CALL, // (2.18, oodos issue 272) the jobs and the direct mode
        CALLA,
        JOBS,
        THREADS,
        DIRECT,
        RING_TIME,
        DIRECT_TIME,
        CHILD_N,
        BACKGROUND, // (2.18, oodos issue 303) a second thread's call, and its join
        JOIN,
        IDLE_THREAD, // (2.18, oodos issue 307) a detached thread that waits, and its end
        WAKE
    };
    constexpr unsigned RECS = 160, REC = 96, ANS = 64, HEADER = 128;

    struct Ap : Boot
    {
        std::map<std::string, uint32_t> at;

        /// The kit booted with the OO-AP switched `on` (else its module empty), apcard.img in the slot.
        explicit Ap(bool on) : Boot(card_media(APCARD))
        {
            if (on)
            {
                rig.set_ooap(true);
                if (!rig.load_kit(KIT) || !rig.insert_sd(card_media(APCARD)) || !rig.add_labels(LABELS))
                {
                    std::printf("  %s\n", rig.error().c_str());
                    REQUIRE(false);
                }
            }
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
        uint8_t owner() const { return rig.peek_physical(label("ap_own")); } ///< ooap.s's: the holder's ID, 0 none
        /// The card's register, as the CPU reads it (I/O space, through the north bridge's map), no bus cycle.
        uint8_t reg(uint32_t offset) const { return rig.peek_cpu(OOAP + offset); }

        /// APT started at the prompt (or `name`, its bundle APTB): where its mailbox is.
        void start(const std::string &name = "APT")
        {
            at = start_at(*this, name, "apt");
            REQUIRE(at.count("go") && at.count("t1"));
        }
        /// APT's command `c` with `arg`, run until it has done it. @return its e
        unsigned run(uint8_t c, unsigned arg = 0, unsigned limit_ms = 60000)
        {
            rig.poke_physical(at["arg"], static_cast<uint8_t>(arg));
            rig.poke_physical(at["arg"] + 1, static_cast<uint8_t>(arg >> 8));
            rig.poke_physical(at["go"], c);
            for (unsigned t = 0; rig.peek_physical(at["go"]) && t < limit_ms; ++t)
                rig.run_for(ms(1));
            if (rig.peek_physical(at["go"]))
            {
                take();
                const auto &r = rig.regs816();
                std::printf("  APT's command %u not done: the CPU at %02X:%04X, what it said:\n%s\n", c, r.pbr, r.pc,
                            out.c_str());
            }
            REQUIRE(rig.peek_physical(at["go"]) == 0);
            return word(at["e"]);
        }
        uint32_t regs() const
        {
            const uint32_t a = at.at("regs");
            return word(a) | static_cast<uint32_t>(word(a + 2)) << 16;
        }
        /// (2.18) os_call(fn, APT's blk) with `b` as the block, its bytes read back into `b` after: APT's e.
        unsigned call(unsigned fn, std::vector<uint8_t> &b)
        {
            rig.write_physical(at["blk"], b);
            rig.poke_physical(at["fnum"], static_cast<uint8_t>(fn));
            rig.poke_physical(at["fnum"] + 1, static_cast<uint8_t>(fn >> 8));
            const unsigned e = run(CALL);
            b = rig.read_physical(at["blk"], b.size());
            return e;
        }
        /// os_call(fn, a): APT's e.
        unsigned calla(unsigned fn, unsigned a)
        {
            rig.poke_physical(at["fnum"], static_cast<uint8_t>(fn));
            rig.poke_physical(at["fnum"] + 1, static_cast<uint8_t>(fn >> 8));
            return run(CALLA, a);
        }
        uint16_t ra() const { return word(at.at("ra")); }
        uint16_t rx() const { return word(at.at("rx")); }
        /// APT's struct ap_info, as AP_INFO filled it.
        std::vector<uint8_t> info() const { return rig.read_physical(at.at("info"), APB_SIZE); }
    };

    uint16_t w16(const std::vector<uint8_t> &b, size_t at) { return static_cast<uint16_t>(b[at] | b[at + 1] << 8); }
    std::string hexs(unsigned v)
    {
        char t[8];
        std::snprintf(t, sizeof t, "%X", v);
        return t;
    }
} // namespace

// ---- the card switched off ---------------------------------------------------------------------------------------

TEST(with_no_card_open_is_enodev_and_info_says_not_fitted)
{
    Ap m(false);
    m.start();
    CHECK(m.run(INFO) == 0);
    const auto b = m.info();
    CHECK(w16(b, APB_LEN) == APB_SIZE);
    CHECK(w16(b, APB_FLAGS) == 0);
    CHECK(w16(b, APB_OWNER) == 0);
    CHECK(b[APB_ID] == m.reg(ID)); // what the empty module reads
    CHECK(b[APB_ID] != OOAP_ID_V1);
    CHECK(b[APB_FWVER] == 0 && b[APB_FWVER + 1] == 0);
    CHECK(w16(b, APB_REGS) == 0 && w16(b, APB_REGS + 2) == 0);
    CHECK(b[APB_HOST] == 0 && b[APB_HOST + 1] == 4); // the host contract this OODOS drives (oodos2/ooap.pin's)
    CHECK(m.run(OPEN, APM_ROUND | APM_SINGLE) == E_NODEV);
    CHECK(m.regs() == 0);
    CHECK(m.run(CLOSE) == E_NOTFOUND);
    CHECK(m.owner() == 0);
}

TEST(ver_lists_group_15_with_the_card_off)
{
    Ap m(false);
    command(m, "VER");
    REQUIRE(prompt(m));
    CHECK(m.said("$15 OO-AP      " + std::to_string(OS_IFACE_AP) + "\r\n")); // (2 from OODOS 2.18)
}

// ---- the card switched on ----------------------------------------------------------------------------------------

TEST(info_reports_the_card_as_it_reads)
{
    Ap m(true);
    m.start();
    CHECK(m.run(INFO) == 0);
    const auto b = m.info();
    CHECK(w16(b, APB_FLAGS) == APF_CARD);
    CHECK(w16(b, APB_OWNER) == 0);
    CHECK(b[APB_ID] == m.reg(ID));
    CHECK(b[APB_ID] == OOAP_ID_V1);
    CHECK(b[APB_FWVER] == m.reg(DP_FWVER) && b[APB_FWVER + 1] == m.reg(DP_FWVER + 1));
    CHECK(w16(b, APB_FWBUILD) == (m.reg(DP_FWBUILD) | m.reg(DP_FWBUILD + 1) << 8));
    for (unsigned i = 0; i < 8; ++i)
        CHECK(b[APB_FEATURES + i] == m.reg(DP_FEATURES + i));
    CHECK((w16(b, APB_REGS) | static_cast<uint32_t>(w16(b, APB_REGS + 2)) << 16) == OOAP);
    CHECK(b[APB_HOST] == 0 && b[APB_HOST + 1] == 4);
}

TEST(open_sets_the_mode_and_returns_the_registers)
{
    Ap m(true);
    m.start();
    for (unsigned mode : {0u, APM_ROUND, APM_SINGLE, APM_ROUND | APM_SINGLE})
    {
        CHECK(m.run(OPEN, mode) == 0);
        CHECK(m.regs() == OOAP);
        CHECK(m.reg(CONTROL) == (CT_RUN | mode));
        CHECK(m.owner() != 0);
        CHECK(m.run(INFO) == 0);
        const auto b = m.info();
        CHECK(w16(b, APB_FLAGS) == (APF_CARD | APF_HELD | APF_MINE));
        CHECK(w16(b, APB_OWNER) == m.owner());
        CHECK(m.run(CLOSE) == 0);
        CHECK(m.owner() == 0);
    }
    CHECK(m.run(OPEN, 0x01) == E_BADARG); // a bit no mode has
    CHECK(m.owner() == 0);
}

TEST(a_second_open_is_busy_and_close_by_another_is_busy_and_close_by_none_is_notfound)
{
    Ap m(true);
    m.start();
    CHECK(m.run(CLOSE) == E_NOTFOUND); // nobody holds it
    CHECK(m.run(OPEN, APM_SINGLE) == 0);
    const uint8_t holder = m.owner();
    CHECK(holder != 0);
    CHECK(m.run(OPEN, APM_SINGLE) == E_BUSY); // the holder itself
    CHECK(m.reg(CONTROL) == (CT_RUN | APM_SINGLE));
    CHECK(m.run(CHILD) == 0); // a child: its open and its close refused
    CHECK(m.until("apt: o e=" + hexs(E_BUSY) + " c e=" + hexs(E_BUSY) + "\r\n")); // (APT says them in hex)
    CHECK(m.owner() == holder);
    CHECK(m.run(CLOSE) == 0);
    CHECK(m.run(CHILD) == 0); // now free: the child takes it and gives it back
    REQUIRE(m.until("apt: o e=0 c e=0\r\n"));
    CHECK(m.owner() == 0);
}

TEST(close_resets_and_clears_the_unit)
{
    Ap m(true);
    m.start();
    CHECK(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    CHECK(m.run(LOAD) == 0); // R0-R7, OPBUF and TEXT given values
    bool any = false;
    for (unsigned i = 0; i < 8; ++i)
        any = any || m.reg(OPBUF + i);
    CHECK(any);
    CHECK(m.run(CLOSE) == 0);
    CHECK(m.reg(CONTROL) == CONTROL_INIT);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(m.reg(OPBUF + i) == 0);
    for (unsigned i = 0; i < 32; ++i)
        CHECK(m.reg(TEXT + i) == 0);
    CHECK(m.run(PEEK) == 0); // R0-R7 read through the registers, nobody holding the card
    for (unsigned i = 0; i < 64; ++i)
        CHECK(m.rig.peek_physical(m.at["ans"] + i) == 0);
    CHECK(m.run(OPEN, 0) == 0); // and it opens again
    CHECK(m.run(CLOSE) == 0);
}

TEST(a_program_that_ends_holding_it_gives_it_back)
{
    Ap m(true);
    m.start();
    CHECK(m.run(OPEN, APM_SINGLE) == 0);
    CHECK(m.run(LOAD) == 0);
    CHECK(m.owner() != 0);
    m.rig.poke_physical(m.at["arg"], 5);
    m.rig.poke_physical(m.at["arg"] + 1, 0);
    m.rig.poke_physical(m.at["go"], EXIT);
    REQUIRE(m.until("APT: exit code 5\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.owner() == 0);
    CHECK(m.reg(CONTROL) == CONTROL_INIT);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(m.reg(OPBUF + i) == 0);
    m.start(); // the next program takes it
    CHECK(m.run(OPEN, 0) == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(break_during_a_command_gives_it_back)
{
    Ap m(true);
    // Break is the USB keyboard's, the main screen's: APT run there, what it says read there.
    m.main_screen = m.screen_log = true;
    REQUIRE(screen_ready(m));
    m.start();
    CHECK(m.run(OPEN, APM_SINGLE) == 0);
    m.rig.poke_physical(m.at["go"], FTOA);
    REQUIRE(m.until("apt: ftoa\r\n"));
    // (oodos#207) Until the command is under way on the card (BUSY), not a fixed time.
    REQUIRE(run_until(m, [&] { return (m.reg(STATUS) & 0x80) != 0; }, 5000));
    CHECK(m.owner() != 0);
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("APT: ended by Break"));
    REQUIRE(prompt(m));
    CHECK(m.owner() == 0);
    CHECK(m.reg(CONTROL) == CONTROL_INIT);
    CHECK((m.reg(STATUS) & 0x80) == 0); // not BUSY
    m.start();
    CHECK(m.run(OPEN, 0) == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(a_failing_card_is_refused)
{
    {
        // The firmware never up (UCODE clear, READY never set): E_IO.
        Ap m(true);
        m.start();
        const auto f = m.rig.fault_dp_never_ready(MODULE);
        REQUIRE(f);
        CHECK(m.run(OPEN, APM_SINGLE) == E_IO);
        CHECK(m.owner() == 0);
        m.rig.clear_fault(f);
    }
    {
        // DP_FWVER's major not the one this OODOS drives: E_NODEV, and INFO says it isn't driven.
        Ap m(true);
        m.start();
        const auto f = m.rig.fault_dp_register(MODULE, DP_FWVER, 0x00, 0x7F);
        REQUIRE(f);
        CHECK(m.run(OPEN, APM_SINGLE) == E_NODEV);
        CHECK(m.owner() == 0);
        CHECK(m.run(INFO) == 0);
        CHECK((w16(m.info(), APB_FLAGS) & APF_CARD) == 0);
        m.rig.clear_fault(f);
        CHECK(m.run(OPEN, APM_SINGLE) == 0); // the fault gone, the card taken
        CHECK(m.run(CLOSE) == 0);
    }
}

TEST(the_boot_names_no_newer_card_with_the_ooap_fitted)
{
    Ap m(true);
    const std::string k = m.kernel();
    CHECK(!k.empty());
    CHECK(k.find("need a later OODOS") == std::string::npos);
    CHECK(k.find(": this OODOS drives revision ") == std::string::npos);
    CHECK(k.find(" protocol version ") == std::string::npos);
}

// ---- ooap's vectors through the group ------------------------------------------------------------------------------

namespace
{
    constexpr uint8_t MBF40 = 0, FTOA_OP = 0x30;

    unsigned size_of(uint8_t format)
    {
        constexpr unsigned n[8] = {5, 4, 1, 2, 4, 4, 4, 8};
        return format < 8 ? n[format] : 0;
    }

    /// An MBF40 or MBF32 value as a whole number counting the values of its format in order (ulps apart).
    int64_t ordinal(const uint8_t *b, uint8_t format)
    {
        const unsigned n = format == MBF40 ? 5 : 4;
        const uint8_t exp = b[n - 1];
        if (!exp)
            return 0;
        const bool neg = b[n - 2] & 0x80;
        uint64_t m = 0;
        for (unsigned i = 0; i + 1 < n; ++i)
            m |= uint64_t{b[i]} << (8 * i);
        m &= (uint64_t{1} << (8 * (n - 1) - 1)) - 1;
        const int64_t k = static_cast<int64_t>(uint64_t{exp} << (8 * (n - 1) - 1) | m);
        return neg ? -k : k;
    }

    std::string hex(const uint8_t *b, unsigned n)
    {
        std::string s;
        char t[3];
        for (unsigned i = 0; i < n; ++i)
        {
            std::snprintf(t, sizeof t, "%02x", b[i]);
            s += t;
        }
        return s;
    }

    /// A record's answer against the record (ooap's contracts/vectors.md): bit for bit, or within its ulps.
    bool right(const uint8_t *r, const uint8_t *a)
    {
        const unsigned n = size_of(r[38]);
        bool ok = a[48] == r[36] && !std::memcmp(a + 8, r + 28, 8);
        if (r[0] == FTOA_OP)
            ok = ok && !std::memcmp(a + 16, r + 48, 32);
        else if (r[37])
        {
            const int64_t d = ordinal(a, r[38]) - ordinal(r + 20, r[38]);
            ok = ok && n && (d < 0 ? -d : d) <= r[37];
        }
        else
            ok = ok && n && !std::memcmp(a, r + 20, n);
        return ok;
    }
} // namespace

TEST(ooap_vectors_through_the_group)
{
    Ap m(true);
    m.start();
    size_t ran = 0, wrong = 0, files = 0;
    for (const char *set : {"basic", "edge", "bound"})
    {
        std::vector<std::filesystem::path> paths;
        for (const auto &e : std::filesystem::directory_iterator(VECTORS + "/" + set))
            paths.push_back(e.path());
        std::sort(paths.begin(), paths.end());
        for (const auto &path : paths)
        {
            std::ifstream in(path, std::ios::binary);
            const std::vector<uint8_t> f((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const bool ok = f.size() > HEADER && !std::memcmp(f.data(), "OOAPVEC", 8) && f[10] == HEADER &&
                            f[12] == REC &&
                            f.size() == HEADER + (f[20] | size_t{f[21]} << 8 | size_t{f[22]} << 16) * REC;
            CHECK(ok);
            if (!ok)
                continue;
            ++files;
            std::vector<const uint8_t *> recs;
            for (size_t at = HEADER; at < f.size(); at += REC)
                if (!f[at + 1]) // (a job's: the second half's)
                    recs.push_back(&f[at]);
            for (size_t i = 0; i < recs.size(); i += RECS)
            {
                const unsigned k = static_cast<unsigned>(std::min<size_t>(RECS, recs.size() - i));
                std::vector<uint8_t> batch;
                for (unsigned j = 0; j < k; ++j)
                    batch.insert(batch.end(), recs[i + j], recs[i + j] + REC);
                m.rig.write_physical(m.at["rec"], batch);
                m.rig.poke_physical(m.at["n"], static_cast<uint8_t>(k));
                m.rig.poke_physical(m.at["n"] + 1, static_cast<uint8_t>(k >> 8));
                CHECK(m.run(RECORDS, 0, 600000) == 0);
                const std::vector<uint8_t> ans = m.rig.read_physical(m.at["ans"], size_t{k} * ANS);
                for (unsigned j = 0; j < k; ++j, ++ran)
                    if (!right(recs[i + j], &ans[j * ANS]) && wrong++ < 20)
                    {
                        const uint8_t *r = recs[i + j], *a = &ans[j * ANS];
                        std::printf("  %s/%s #%zu: op %02x mode %02x A %s B %s: got %s %s ERRCODE %02x, want %s %s "
                                    "%02x\n",
                                    set, path.filename().string().c_str(), i + j, r[0], r[2], hex(r + 4, 8).c_str(),
                                    hex(r + 12, 8).c_str(), hex(a, 8).c_str(), hex(a + 8, 8).c_str(), a[48],
                                    hex(r + 20, 8).c_str(), hex(r + 28, 8).c_str(), r[36]);
                    }
            }
        }
    }
    std::printf("  %zu files, %zu records through the group, %zu wrong\n", files, ran, wrong);
    CHECK(files > 0 && ran > 0);
    CHECK(wrong == 0);
    CHECK(m.run(CLOSE) == 0);
}

// ---- (OODOS 2.18, oodos issue 272) the jobs and the direct mode ----------------------------------------------------
//
// Each test runs APT holding the card (or not, where that is the point) and checks what the card itself holds, through
// the test API (its handles' bytes, its handle count), or what a program sees, against the host contract (ooap's
// contracts/host.md at oodos2/ooap.pin's release) and its vectors. The blocks are os.inc's layouts, built here.

namespace
{
    const std::string EXAMPLE_MC = OODOS_OOAP_EXAMPLE; // ooap's example overlay: $81 IADD, D = A + B (INT32)
    const std::string LEVEL = OODOS_OOAP_LEVEL;         // a level's data for AP_FLOAD
    constexpr uint8_t BADOP = 0x0F; // a job operation the card doesn't have (none at $08-$0F)
    constexpr uint8_t VADD = 0x10, VSUB = 0x11, VMUL = 0x12, VDIV = 0x13, IADD = 0x81, FMT_INT32 = 4;
    constexpr uint8_t W4 = 0x15;                        // JOB's WIDTHS: four bytes for A, B and D
    constexpr unsigned J_A = 12, J_B = 22, J_D = 32;    // JOB's operands
    constexpr uint8_t E_OVF = 0x40, E_DZ = 0x42, E_BADJOB = 0x44, E_NOUCODE = 0x45, DP_E_DATA = 6, UR_CRC = 5;
    constexpr uint32_t DWIN = 0x30, DIN = 0x60, DWPTR = 0x64, DRPTR = 0x66, DOP = 0x68, DRUN = 0x6C, DSTAT = 0x6D,
                       DERR = 0x6E, VL = 0x6F;

    std::vector<uint8_t> file_bytes(const std::string &path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }
    void put16(std::vector<uint8_t> &b, size_t at, unsigned v)
    {
        b[at] = static_cast<uint8_t>(v);
        b[at + 1] = static_cast<uint8_t>(v >> 8);
    }
    void put32(std::vector<uint8_t> &b, size_t at, uint32_t v)
    {
        put16(b, at, v & 0xFFFF);
        put16(b, at + 2, v >> 16);
    }
    uint32_t w32(const std::vector<uint8_t> &b, size_t at) { return w16(b, at) | uint32_t{w16(b, at + 2)} << 16; }
    std::vector<uint8_t> words(const std::vector<uint32_t> &v)
    {
        std::vector<uint8_t> b(v.size() * 4);
        for (size_t i = 0; i < v.size(); ++i)
            put32(b, 4 * i, v[i]);
        return b;
    }

    /// A JOB record: `op` on `count` elements of `fmt`, widths `widths`, each operand {handle, first, stride 1}.
    std::vector<uint8_t> jobrec(uint8_t op, unsigned count, unsigned ha, unsigned a, unsigned hb, unsigned b,
                                unsigned hd, unsigned d, uint8_t widths = W4, uint8_t fmt = FMT_INT32)
    {
        std::vector<uint8_t> j(AP_JOBLEN, 0);
        j[0] = op;
        j[2] = widths;
        j[3] = fmt;
        put16(j, 4, count);
        const unsigned at[3] = {J_A, J_B, J_D}, h[3] = {ha, hb, hd}, first[3] = {a, b, d};
        for (unsigned k = 0; k < 3; ++k)
        {
            put16(j, at[k], h[k]);
            put16(j, at[k] + 2, first[k]);
            j[at[k] + 5] = 1; // stride 1
        }
        return j;
    }

    /// AP_ALLOC of `bytes`: APT's e; `h` the handle.
    unsigned alloc(Ap &m, uint32_t bytes, unsigned &h)
    {
        std::vector<uint8_t> b(8, 0);
        put16(b, 0, 8);
        put32(b, 2, bytes);
        const unsigned e = m.call(AP_ALLOC, b);
        h = e ? 0 : m.ra();
        return e;
    }
    /// An APX_ block: `len` bytes of handle `h` at `offset`, the caller's memory at `buf`.
    std::vector<uint8_t> xblock(unsigned h, uint32_t buf, uint32_t offset, uint32_t len)
    {
        std::vector<uint8_t> b(16, 0);
        put16(b, 0, 16);
        put16(b, 2, h);
        put32(b, 4, buf);
        put32(b, 8, offset);
        put32(b, 12, len);
        return b;
    }
    unsigned xfer(Ap &m, unsigned fn, unsigned h, uint32_t buf, uint32_t offset, uint32_t len)
    {
        auto b = xblock(h, buf, offset, len);
        return m.call(fn, b);
    }
    struct Res
    {
        unsigned e, a, status, done, first, index;
    };
    /// AP_JOB of `rec` with `flags`: its error, A and the block's results.
    Res job(Ap &m, const std::vector<uint8_t> &rec, unsigned flags = 0)
    {
        std::vector<uint8_t> b(60, 0);
        put16(b, 0, 60);
        put16(b, 2, flags);
        std::copy(rec.begin(), rec.end(), b.begin() + 16);
        const unsigned e = m.call(AP_JOB, b);
        return {e, m.ra(), w16(b, 4), w16(b, 6), w16(b, 8), w16(b, 10)};
    }
    /// AP_BATCH of the records at APT's rec + `recs`, with `in` and `out` (APX_ blocks, or empty: none).
    Res batch(Ap &m, unsigned n, uint32_t recs, const std::vector<uint8_t> &in, const std::vector<uint8_t> &out,
              unsigned flags = 0)
    {
        std::vector<uint8_t> b(52, 0);
        put16(b, 0, 52);
        put16(b, 2, flags);
        put16(b, 12, n);
        put32(b, 16, recs);
        if (!in.empty())
            std::copy(in.begin(), in.end(), b.begin() + 20);
        if (!out.empty())
            std::copy(out.begin(), out.end(), b.begin() + 36);
        const unsigned e = m.call(AP_BATCH, b);
        return {e, m.ra(), w16(b, 4), w16(b, 6), w16(b, 8), w16(b, 10)};
    }
    /// FS_OPEN of `path` for reading, the path at APT's blk + 16: e; `fh` the handle.
    unsigned open_file(Ap &m, const std::string &path, unsigned &fh)
    {
        std::vector<uint8_t> b(16 + path.size() + 1, 0);
        put16(b, 0, 8);
        put16(b, 2, 0x0001); // FSO_READ
        put32(b, 4, m.at["blk"] + 16);
        std::copy(path.begin(), path.end(), b.begin() + 16);
        const unsigned e = m.call(FS_OPEN, b);
        fh = e ? 0 : m.ra();
        return e;
    }
    /// An APU_ block (AP_UCLOAD's, AP_UCFLOAD's).
    std::vector<uint8_t> ublock(unsigned flags, uint32_t data, uint32_t length)
    {
        std::vector<uint8_t> b(16, 0);
        put16(b, 0, 16);
        put16(b, 2, flags);
        put32(b, 4, data);
        put32(b, 8, length);
        return b;
    }
    /// The overlay from memory: the file's bytes into APT's rec, then AP_UCLOAD. @return APT's e; `b` the block after
    unsigned ucload(Ap &m, const std::vector<uint8_t> &mc, std::vector<uint8_t> &b)
    {
        m.rig.write_physical(m.at["rec"], mc);
        b = ublock(0, m.at["rec"], static_cast<uint32_t>(mc.size()));
        return m.call(AP_UCLOAD, b);
    }

    /// A direct-mode script for APT's command 15 (4 bytes a step).
    struct Script
    {
        std::vector<uint8_t> s;
        Script &w(uint32_t off, uint8_t v)
        {
            s.insert(s.end(), {'w', static_cast<uint8_t>(off), v, 0});
            return *this;
        }
        Script &r(uint32_t off)
        {
            s.insert(s.end(), {'r', static_cast<uint8_t>(off), 0, 0});
            return *this;
        }
        Script &poll()
        {
            s.insert(s.end(), {'p', 0, 0, 0});
            return *this;
        }
        /// DIN's writes of `bytes` into register `v` from its byte 0.
        Script &load(unsigned v, const std::vector<uint8_t> &bytes)
        {
            w(DWPTR, 0).w(DWPTR + 1, static_cast<uint8_t>(v));
            for (uint8_t x : bytes)
                w(DIN, x);
            return *this;
        }
        /// Register `v`'s bytes 0-15 read through the window.
        Script &window(unsigned v)
        {
            w(DRPTR, 0).w(DRPTR + 1, static_cast<uint8_t>(v));
            for (unsigned i = 0; i < 16; ++i)
                r(DWIN + i);
            return *this;
        }
    };
    /// The script run by APT (AP_DIRECT, then the steps): e; `got` the bytes it read.
    unsigned direct(Ap &m, const Script &sc, std::vector<uint8_t> &got)
    {
        std::vector<uint8_t> s = sc.s;
        s.insert(s.end(), {0, 0, 0, 0});
        m.rig.write_physical(m.at["rec"], s);
        const unsigned e = m.run(DIRECT);
        got = m.rig.read_physical(m.at["ans"], m.ra());
        return e;
    }
    int32_t fixed_mul(int32_t a, int32_t b) { return static_cast<int32_t>((int64_t{a} * b) >> 16); } // id's FixedMul

    /// The kernel's record of a batch (ooap.s's ap_pend: 0 none) and of the holder's handles (ap_hm).
    uint8_t pending(const Ap &m) { return m.rig.peek_physical(m.label("ap_pend")); }

    // (2.18, oodos issue 303) the protocol's registers a test holds a transfer still by, and the video card's module.
    constexpr uint32_t DP_CTRL = 0x0A0, DP_CMDHEAD = 0x0B0;
    constexpr uint8_t DP_CTRL_DRQ = 0x01, VIDEO_MODULE = 9;

    /// MEM_ALLOC of `pages` in one bank: APT's e; `addr` the block's address.
    unsigned mem_alloc(Ap &m, unsigned pages, uint32_t &addr)
    {
        std::vector<uint8_t> b(8, 0);
        put16(b, 0, 8);
        put16(b, 4, pages);
        const unsigned e = m.call(MEM_ALLOC, b);
        addr = e ? 0 : m.ra() | uint32_t{m.rx()} << 16;
        return e;
    }
    /// MEM_FREE of the block at `addr`: APT's e.
    unsigned mem_free(Ap &m, uint32_t addr)
    {
        m.rig.poke_physical(m.at["ay"], static_cast<uint8_t>(addr >> 16));
        m.rig.poke_physical(m.at["ay"] + 1, 0);
        return m.calla(MEM_FREE, addr & 0xFFFF);
    }

    /// `fn` by APT's second thread, from the block `blk`, its DMA held still through the test API (the card's DRQ
    /// cleared as soon as the kernel has set it: no byte moves after) once APT's main thread is free again.
    void call_held(Ap &m, ooe::emu::DpCard *card, unsigned fn, const std::vector<uint8_t> &blk)
    {
        m.rig.write_physical(m.at["bblk"], blk);
        m.rig.poke_physical(m.at["fnum"], static_cast<uint8_t>(fn));
        m.rig.poke_physical(m.at["fnum"] + 1, static_cast<uint8_t>(fn >> 8));
        m.rig.poke_physical(m.at["go"], BACKGROUND);
        REQUIRE(m.rig.run_until([&](const Rig &) { return (card->peek(DP_CTRL) & DP_CTRL_DRQ) != 0; }, ms(10000),
                                us(1)));
        card->write(DP_CTRL, 0); // the DMA held still: the card asks for no byte
        REQUIRE(run_until(m, [&] { return m.rig.peek_physical(m.at["go"]) == 0; }, 5000));
        REQUIRE(m.word(m.at["e"]) == 0);
        REQUIRE(m.word(m.at["bd"]) == 0);
    }
    /// call_held's transfer let go and waited for: its error.
    unsigned let_go(Ap &m, ooe::emu::DpCard *card)
    {
        REQUIRE(m.word(m.at["bd"]) == 0); // (still under way: its wait for the piece didn't run out)
        card->write(DP_CTRL, DP_CTRL_DRQ);
        REQUIRE(run_until(m, [&] { return m.word(m.at["bd"]) != 0; }, 30000));
        return m.word(m.at["be"]);
    }

    /// `fn` by APT's second thread, from the block `blk`, whose memory (at `buf_at` in it) is a block of `pages` it
    /// allocates first, held still (call_held) while the main thread frees the block, allocates as many pages again
    /// and fills them with a mark; then let go. Whatever the transfer still had to move must go where it was asked,
    /// not into the new block, and the block freed under it must be freed once it ends.
    void freed_under_dma(Ap &m, uint8_t module, unsigned fn, std::vector<uint8_t> blk, size_t buf_at, unsigned pages)
    {
        ooe::emu::DpCard *card = m.rig.dp_card(module);
        REQUIRE(card != nullptr);
        const unsigned used = m.word(m.label("m_used"));
        const uint32_t bytes = pages * 256u;
        uint32_t buf = 0, again = 0;
        REQUIRE(mem_alloc(m, pages, buf) == 0);
        put32(blk, buf_at, buf);
        call_held(m, card, fn, blk);
        CHECK(mem_free(m, buf) == 0); // done, as far as the program can tell
        REQUIRE(mem_alloc(m, pages, again) == 0);
        if (again < buf + bytes && buf < again + bytes)
            std::printf("  the block freed under the DMA at %06X given again at %06X\n", buf, again);
        CHECK((again >= buf + bytes || buf >= again + bytes));
        const std::vector<uint8_t> mark(bytes, 0x5A);
        m.rig.write_physical(again, mark);
        CHECK(let_go(m, card) == 0);
        CHECK(m.rig.read_physical(again, bytes) == mark);
        CHECK(m.run(JOIN) == 0);
        CHECK(mem_free(m, again) == 0);
        CHECK(m.word(m.label("m_used")) == used); // the block held back freed when its transfer ended
    }

    // (2.18, oodos issue 307) the sound card's module, and SND_LOAD's block (os.inc's SNL_), a sample's arguments
    // after it in APT's block (sndt.c's: signed, 8,000 Hz, no loop).
    constexpr uint8_t SOUND_MODULE = 0xA;
    constexpr size_t SNL_SIZE = 26, SNL_DATA = 10, SNL_LENGTH = 14, SNL_ARGS_AT = 32, SAMPLE_ARGS = 18;
    /// SND_LOAD of a sample, `len` bytes at `data`, its block as APT's `blk_at` (blk or bblk) holds it.
    std::vector<uint8_t> sample_block(uint32_t blk_at, uint32_t data, uint32_t len)
    {
        std::vector<uint8_t> b(64, 0);
        put16(b, 0, SNL_SIZE);
        put16(b, 2, SOP_SAMPLE_LOAD);
        put16(b, 4, SAMPLE_ARGS);
        put32(b, 6, blk_at + SNL_ARGS_AT);
        put32(b, SNL_DATA, data);
        put32(b, SNL_LENGTH, len);
        b[SNL_ARGS_AT + 6] = 1;
        put16(b, SNL_ARGS_AT + 8, 8000);
        return b;
    }
    /// MEM_INFO's MIB_POOL for APT: the pool's pages it holds.
    unsigned pool_pages(Ap &m)
    {
        std::vector<uint8_t> b(18, 0);
        put16(b, 0, 18);
        REQUIRE(m.call(MEM_INFO, b) == 0);
        return w16(b, 16);
    }
    /// The pool's run holding bank 0 page `p` (b0_len on its first page): its first page, `n` its pages.
    unsigned pool_run(const Ap &m, unsigned p, unsigned &n)
    {
        const uint32_t len = m.label("b0_len");
        for (unsigned s = p + 1; s-- > 0;)
        {
            n = m.rig.peek_physical(len + s);
            if (n)
                return s + n > p ? s : (n = 0, 0);
        }
        n = 0;
        return 0;
    }

    bool no_handles(const Ap &m)
    {
        const auto hm = m.rig.read_physical(m.label("ap_hm"), 32);
        return std::all_of(hm.begin(), hm.end(), [](uint8_t x) { return x == 0; });
    }
} // namespace

TEST(ap_job_vectors)
{
    // The failure it guards: a job through AP_JOB answering otherwise than ooap's job vectors say (the record or a
    // handle's bytes not reaching the card as they are, the REPLY's status or counts not passed on).
    Ap m(true);
    m.start();
    std::vector<std::filesystem::path> paths;
    for (const auto &e : std::filesystem::directory_iterator(VECTORS + "/job"))
        paths.push_back(e.path());
    std::sort(paths.begin(), paths.end());
    size_t files = 0, ran = 0, wrong = 0;
    constexpr size_t REC_ROOM = RECS * REC, ANS_ROOM = RECS * ANS;
    for (const auto &path : paths)
    {
        const auto f = file_bytes(path.string());
        const bool ok = f.size() > HEADER && !std::memcmp(f.data(), "OOAPVEC", 8) && f[10] == HEADER &&
                        f[12] == 0 && f[13] == 0;
        CHECK(ok);
        if (!ok)
            continue;
        ++files;
        std::vector<size_t> recs; // each record's place in f
        for (size_t at = HEADER; at + 152 <= f.size();)
        {
            const size_t len = w16(f, at + 4) | size_t{w16(f, at + 6)} << 16;
            REQUIRE(len >= 152 && at + len <= f.size());
            recs.push_back(at);
            at += len;
        }
        auto ans_len = [&](size_t at) {
            size_t n = 48, q = at + 152;
            for (unsigned k = 0; k < f[at + 137]; ++k)
            {
                const size_t slots = w16(f, q + 2);
                n += 8 * slots;
                q += 8 + 16 * slots;
            }
            return n;
        };
        for (size_t i = 0; i < recs.size();)
        {
            std::vector<uint8_t> pack;
            size_t room = 0, k = 0;
            while (i + k < recs.size())
            {
                const size_t at = recs[i + k], len = w16(f, at + 4) | size_t{w16(f, at + 6)} << 16;
                if (pack.size() + len > REC_ROOM || room + ans_len(at) > ANS_ROOM)
                    break;
                pack.insert(pack.end(), f.begin() + at, f.begin() + at + len);
                room += ans_len(at);
                ++k;
            }
            REQUIRE(k > 0);
            m.rig.write_physical(m.at["rec"], pack);
            m.rig.poke_physical(m.at["n"], static_cast<uint8_t>(k));
            m.rig.poke_physical(m.at["n"] + 1, static_cast<uint8_t>(k >> 8));
            CHECK(m.run(JOBS, 0, 600000) == 0);
            const auto ans = m.rig.read_physical(m.at["ans"], room);
            size_t a = 0;
            for (size_t j = 0; j < k; ++j, ++ran)
            {
                const size_t at = recs[i + j];
                bool right = w16(ans, a) == f[at + 136] && w16(ans, a + 2) == w16(f, at + 138) &&
                             w16(ans, a + 4) == w16(f, at + 140) && w16(ans, a + 6) == 0 &&
                             std::equal(ans.begin() + a + 8, ans.begin() + a + 48, f.begin() + at + 96);
                size_t q = at + 152, o = a + 48;
                for (unsigned h = 0; h < f[at + 137]; ++h)
                {
                    const size_t slots = w16(f, q + 2), n = 8 * slots;
                    right = right && std::equal(ans.begin() + o, ans.begin() + o + n, f.begin() + q + 8 + n);
                    o += n;
                    q += 8 + 2 * n;
                }
                if (!right && wrong++ < 20)
                    std::printf("  %s #%zu: op %02x mode %02x: got status %02x done %u first %04x e %u, want %02x %u "
                                "%04x\n",
                                path.filename().string().c_str(), i + j, f[at], f[at + 2], w16(ans, a), w16(ans, a + 2),
                                w16(ans, a + 4), w16(ans, a + 6), f[at + 136], w16(f, at + 138), w16(f, at + 140));
                a += ans_len(at);
            }
            i += k;
        }
    }
    std::printf("  %zu files, %zu job records through AP_JOB, %zu wrong\n", files, ran, wrong);
    CHECK(files > 0 && ran > 0);
    CHECK(wrong == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_write_read_roundtrip)
{
    // The failure it guards: AP_WRITE's or AP_READ's bytes not arriving whole and at the offset asked, on either
    // side: the DMA's direction, its pieces, the command's offset or length; (oodos issue 303, R302-5) and a
    // transfer of more than one 64 KB piece, from memory off a bank's start, its pieces crossing banks.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 9000, h) == 0);
    std::vector<uint8_t> pat(8000);
    for (size_t i = 0; i < pat.size(); ++i)
        pat[i] = static_cast<uint8_t>(i * 7 + (i >> 8) + 1);
    m.rig.write_physical(m.at["rec"], pat);
    CHECK(xfer(m, AP_WRITE, h, m.at["rec"], 100, 8000) == 0);
    CHECK(m.rig.dp_read(MODULE, h, 100, 8000) == pat);
    const auto before = m.rig.dp_read(MODULE, h, 0, 100);
    CHECK(before.size() == 100 && std::all_of(before.begin(), before.end(), [](uint8_t x) { return x == 0; }));
    m.rig.write_physical(m.at["ans"], std::vector<uint8_t>(8000, 0));
    CHECK(xfer(m, AP_READ, h, m.at["ans"], 100, 8000) == 0);
    CHECK(m.rig.read_physical(m.at["ans"], 8000) == pat);
    // 200,000 bytes (four pieces) from $123 into a block of 800 pages that may cross banks, to offset 7 of a handle.
    constexpr uint32_t BIG = 200000;
    unsigned g = 0;
    REQUIRE(alloc(m, BIG + 64, g) == 0);
    std::vector<uint8_t> mb(8, 0);
    put16(mb, 0, 8);
    put16(mb, 2, MAF_CROSS);
    put16(mb, 4, 800);
    REQUIRE(m.call(MEM_ALLOC, mb) == 0);
    const uint32_t buf = (m.ra() | uint32_t{m.rx()} << 16) + 0x123;
    REQUIRE((buf & 0xFFFF) != 0 && (buf >> 16) != ((buf + BIG - 1) >> 16));
    std::vector<uint8_t> big(BIG);
    for (size_t i = 0; i < big.size(); ++i)
        big[i] = static_cast<uint8_t>(i * 13 + (i >> 9) + (i >> 16) * 101 + 3);
    m.rig.write_physical(buf, big);
    CHECK(xfer(m, AP_WRITE, g, buf, 7, BIG) == 0);
    CHECK(m.rig.dp_read(MODULE, g, 7, BIG) == big);
    m.rig.write_physical(buf, std::vector<uint8_t>(BIG, 0));
    CHECK(xfer(m, AP_READ, g, buf, 7, BIG) == 0);
    CHECK(m.rig.read_physical(buf, BIG) == big);
    CHECK(m.run(CLOSE) == 0);
}

TEST(dma_buffer_not_freed)
{
    // The failure it guards (the review of pull request 302, R302-2): a buffer freed by another thread of the program
    // while the card's or the video card's DMA copies into it (AP_READ, VID_READ), then given to another and
    // overwritten by what the transfer still had to move; (oodos issue 307, R306-1) and the memory a sound object is
    // loaded from (SND_LOAD) freed so mid-load and given to another, whose bytes the load then reads. Each call by
    // APT's second thread, its DMA held still through the test API while the main thread frees the buffer and
    // allocates again (freed_under_dma). APT on the main screen's terminal, whose display it may take (COM1's is
    // refused it: E_UNSUPP).
    Ap m(true);
    m.main_screen = m.screen_log = true;
    REQUIRE(screen_ready(m));
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    constexpr unsigned PAGES = 64; // 16 KB
    unsigned h = 0;
    REQUIRE(alloc(m, PAGES * 256, h) == 0); // (its bytes 0)
    freed_under_dma(m, MODULE, AP_READ, xblock(h, 0, 0, PAGES * 256), 4, PAGES);
    CHECK(m.run(CLOSE) == 0);
    // VID_READ: a 128 x 128 I8 surface, cleared, into the buffer.
    const unsigned vo = m.calla(VID_OPEN, 0);
    if (vo)
        std::printf("  VID_OPEN: %u\n", vo);
    REQUIRE(vo == 0);
    std::vector<uint8_t> v(16, 0);
    put16(v, 0, 16);
    put16(v, 2, 128);
    put16(v, 4, 128);
    put16(v, 6, VFMT_I8);
    put16(v, 8, VSF_CLEAR);
    REQUIRE(m.call(VID_ALLOC, v) == 0);
    const unsigned surf = m.ra();
    std::vector<uint8_t> r(18, 0);
    put16(r, 0, 18);
    put16(r, 2, surf);
    put16(r, 10, 128);
    put16(r, 12, 128);
    freed_under_dma(m, VIDEO_MODULE, VID_READ, r, 14, PAGES);
    CHECK(m.calla(VID_CLOSE, 0) == 0);
    // (oodos issue 307) SND_LOAD from memory: a sample of the buffer's bytes, into a sound object.
    REQUIRE(m.calla(SND_OPEN, 0) == 0);
    freed_under_dma(m, SOUND_MODULE, SND_LOAD, sample_block(m.at["bblk"], 0, PAGES * 256), SNL_DATA, PAGES);
    CHECK(m.calla(SND_CLOSE, 0) == 0);
}

TEST(snd_load_refuses_others_memory)
{
    // The failure it guards (oodos issue 307, R306-1): a program loading the kernel's memory, or another program's,
    // into a sound object, and so reading it back by the card. Refused before the card is sent the load (its ring's
    // head as it was); a load of the program's own memory goes through.
    Ap m(true);
    m.start();
    ooe::emu::DpCard *card = m.rig.dp_card(SOUND_MODULE);
    REQUIRE(card != nullptr);
    auto head = [&] { return unsigned{card->peek(DP_CMDHEAD)} | unsigned{card->peek(DP_CMDHEAD + 1)} << 8; };
    REQUIRE(m.calla(SND_OPEN, 0) == 0);
    uint32_t own = 0;
    REQUIRE(mem_alloc(m, 1, own) == 0);
    auto b = sample_block(m.at["blk"], own, 256);
    REQUIRE(m.call(SND_LOAD, b) == 0); // its own
    CHECK(m.calla(SND_FREE, m.ra()) == 0);
    // Another program's: the shell's, a run of the page allocator neither APT's nor the kernel's.
    const uint32_t t = m.label("m_runs");
    uint8_t me = 0;
    uint32_t other = 0;
    for (unsigned i = 0, n = m.word(m.label("m_n")); i < n; ++i)
        if (m.word(t + i * 8) == own >> 8)
            me = m.rig.peek_physical(t + i * 8 + 4);
    REQUIRE(me != 0);
    for (unsigned i = 0, n = m.word(m.label("m_n")); i < n && !other; ++i)
    {
        const uint32_t r = t + i * 8;
        const uint8_t o = m.rig.peek_physical(r + 4);
        if (o != me && o != 1 && o != 0xFF && m.word(r) < 0xF000)
            other = uint32_t{m.word(r)} << 8;
    }
    REQUIRE(other != 0);
    for (uint32_t at : {0x010800u, other})
    {
        const unsigned before = head();
        b = sample_block(m.at["blk"], at, 256);
        CHECK(m.call(SND_LOAD, b) == E_BADARG);
        CHECK(head() == before);
    }
    // (2.18, oodos issue 309) The check's ends: a load ending at the last byte of the caller's run passes, one a byte
    // longer is refused before the card is sent it; the caller's own stack, a page of the bank 0 pool, passes.
    uint32_t end = 0;
    for (unsigned i = 0, n = m.word(m.label("m_n")); i < n && !end; ++i)
    {
        const uint32_t r = t + i * 8;
        const unsigned s0 = m.word(r), c = m.word(r + 2);
        if (s0 <= own >> 8 && own >> 8 < s0 + c)
            end = (s0 + c) << 8;
    }
    REQUIRE(end != 0);
    b = sample_block(m.at["blk"], end - 256, 256);
    CHECK(m.call(SND_LOAD, b) == 0);
    CHECK(m.calla(SND_FREE, m.ra()) == 0);
    {
        const unsigned before = head();
        b = sample_block(m.at["blk"], end - 256, 257);
        CHECK(m.call(SND_LOAD, b) == E_BADARG);
        CHECK(head() == before);
    }
    constexpr unsigned PR_ID = 2, PR_STACK = 6; // kernel.inc's
    const uint32_t apt = program(m, "APT");
    REQUIRE(apt != 0);
    const uint32_t stack = m.word(apt + PR_STACK);
    REQUIRE(m.rig.peek_physical(m.label("b0_own") + (stack >> 8)) == m.rig.peek_physical(apt + PR_ID)); // the pool's
    b = sample_block(m.at["blk"], stack, 256);
    CHECK(m.call(SND_LOAD, b) == 0);
    CHECK(m.calla(SND_FREE, m.ra()) == 0);
    CHECK(m.calla(SND_CLOSE, 0) == 0);
}

TEST(thread_stack_held_under_dma)
{
    // The failure it guards (oodos issue 307, R306-4 and R306-2): a thread's stack, freed when the thread ends while
    // another thread's AP_WRITE reads it, handed out again (here to the next thread's stack) before the transfer has
    // ended; and MEM_INFO's pool figure counting the stack held back as the program's. A detached thread
    // (IDLE_THREAD) says where its stack is; APT's second thread's AP_WRITE of that stack's pages is held still
    // through the test API while it ends, another starts, and the pool figure is read; then let go.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    ooe::emu::DpCard *card = m.rig.dp_card(MODULE);
    REQUIRE(card != nullptr);
    unsigned h = 0;
    REQUIRE(alloc(m, 16384, h) == 0);
    auto local = [&](unsigned i) {
        return m.word(m.at["ts"] + 4 * i) | uint32_t{m.word(m.at["ts"] + 4 * i + 2)} << 16;
    };
    REQUIRE(m.run(IDLE_THREAD, 0) == 0);
    REQUIRE(run_until(m, [&] { return local(0) != 0; }, 5000));
    REQUIRE(local(0) < 0x10000); // (in bank 0's pool)
    unsigned n = 0;
    const unsigned s = pool_run(m, local(0) >> 8, n);
    REQUIRE(n != 0);
    REQUIRE(n * 256 <= 16384);
    const uint32_t own = m.label("b0_own"), hold = m.label("b0_hold");
    auto held = [&](unsigned p) { return (m.rig.peek_physical(hold + p / 8) >> (p % 8) & 1) != 0; };
    call_held(m, card, AP_WRITE, xblock(h, s * 256, 0, n * 256));
    REQUIRE(m.run(WAKE, 0) == 0);
    REQUIRE(run_until(m, [&] { return held(s) || m.rig.peek_physical(own + s) == 0; }, 5000)); // its end
    const unsigned during = pool_pages(m);
    REQUIRE(m.run(IDLE_THREAD, 1) == 0);
    REQUIRE(run_until(m, [&] { return local(1) != 0; }, 5000));
    const unsigned q = local(1) >> 8;
    if (q >= s && q < s + n)
        std::printf("  the stack at pages %02X-%02X held under the DMA given again (page %02X)\n", s, s + n - 1, q);
    CHECK((q < s || q >= s + n));
    CHECK(let_go(m, card) == 0);
    for (unsigned p = s; p < s + n; ++p)
        CHECK(m.rig.peek_physical(own + p) == 0); // freed when the transfer ended
    REQUIRE(m.run(WAKE, 1) == 0);
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(own + q) == 0; }, 5000)); // the second's end
    CHECK(pool_pages(m) == during); // the stack held back was not counted as APT's
    CHECK(m.run(JOIN) == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_length_wrap_refused)
{
    // The failure it guards (R302-3): a length near 4 GB passing the memory check without any page being checked, its
    // end wrapping in 32 bits to before its start. Refused by the memory check, before any command reaches the card
    // (its ring's head as it was), though the card would refuse such a length too.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 64, h) == 0);
    ooe::emu::DpCard *card = m.rig.dp_card(MODULE);
    REQUIRE(card != nullptr);
    auto head = [&] { return unsigned{card->peek(DP_CMDHEAD)} | unsigned{card->peek(DP_CMDHEAD + 1)} << 8; };
    for (uint32_t len : {0xFFFFFFFFu, 0xFFFFFF00u})
    {
        const unsigned before = head();
        CHECK(xfer(m, AP_READ, h, 0x010800, 0, len) == E_BADARG); // into the kernel's bank 1, never the program's
        CHECK(head() == before);
    }
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_job_status_passed_on)
{
    // The failure it guards: a job's REPLY (an exception's status with its counts, or a refusal) not reaching the
    // program as the card gave it, through AP_JOB and through a batch's first failure and its index.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 64, h) == 0);
    m.rig.write_physical(m.at["rec"], words({6, 4, 2, 8, 3, 0, 1, 0}));
    REQUIRE(xfer(m, AP_WRITE, h, m.at["rec"], 0, 32) == 0);
    // VDIV, INT32: 6/3, 4/0, 2/1, 8/0: a divide by 0 at element 1 (the contract's "Integer arithmetic").
    const Res dz = job(m, jobrec(VDIV, 4, h, 0, h, 4, h, 8));
    CHECK(dz.e == 0 && dz.a == 0);
    CHECK(dz.status == E_DZ && dz.done == 4 && dz.first == 1 && dz.index == 0);
    CHECK(m.rig.dp_read(MODULE, h, 32, 16) == words({2, 0x7FFFFFFF, 2, 0x7FFFFFFF}));
    // An operation the card doesn't have: refused, nothing done.
    const Res bad = job(m, jobrec(BADOP, 4, h, 0, h, 4, h, 8));
    CHECK(bad.e == 0 && bad.status == E_BADJOB && bad.done == 0);
    // A batch: the first failure's, by its record's index (the second record's), not the last's.
    std::vector<uint8_t> recs = jobrec(VADD, 4, h, 0, h, 4, h, 12);
    const auto r1 = jobrec(BADOP, 4, h, 0, h, 4, h, 8), r2 = jobrec(VADD, 4, h, 0, h, 4, h, 12);
    recs.insert(recs.end(), r1.begin(), r1.end());
    recs.insert(recs.end(), r2.begin(), r2.end());
    m.rig.write_physical(m.at["rec"], recs);
    const Res b = batch(m, 3, m.at["rec"], {}, {});
    CHECK(b.e == 0 && b.status == E_BADJOB && b.index == 1 && b.done == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_job_batch_order)
{
    // The failure it guards: a batch's write, its jobs and its read not done in order (each job seeing the one
    // before, the read after the last), waited for or polled.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 64, h) == 0);
    // Words 0-3 A, 4-7 B, 8-11 C, 12-15 D: C = A + B; D = C * B; C = D - A.
    const std::vector<int32_t> A = {3, -5, 100, 7}, B = {2, 9, -3, 11};
    std::vector<uint32_t> in;
    for (int32_t x : A)
        in.push_back(static_cast<uint32_t>(x));
    for (int32_t x : B)
        in.push_back(static_cast<uint32_t>(x));
    std::vector<uint32_t> want(16);
    for (unsigned i = 0; i < 4; ++i)
    {
        want[i] = static_cast<uint32_t>(A[i]);
        want[4 + i] = static_cast<uint32_t>(B[i]);
        const int32_t c = A[i] + B[i], d = c * B[i];
        want[12 + i] = static_cast<uint32_t>(d);
        want[8 + i] = static_cast<uint32_t>(d - A[i]);
    }
    std::vector<uint8_t> recs = jobrec(VADD, 4, h, 0, h, 4, h, 8);
    for (const auto &r : {jobrec(VMUL, 4, h, 8, h, 4, h, 12), jobrec(VSUB, 4, h, 12, h, 0, h, 8)})
        recs.insert(recs.end(), r.begin(), r.end());
    const uint32_t src = m.at["rec"] + 1024, dst = m.at["ans"];
    for (unsigned flags : {0u, unsigned{APJF_NOWAIT}})
    {
        m.rig.write_physical(m.at["rec"], recs);
        m.rig.write_physical(src, words(in));
        m.rig.write_physical(dst, std::vector<uint8_t>(64, 0xEE));
        Res r = batch(m, 3, m.at["rec"], xblock(h, src, 0, 32), xblock(h, dst, 0, 64), flags);
        CHECK(r.e == 0 && r.a == 0);
        for (unsigned t = 0; flags && t < 100; ++t)
        {
            r = batch(m, 0, 0, {}, {}, APJF_POLL);
            if (r.e || r.a == 0)
                break;
        }
        CHECK(r.e == 0 && r.a == 0 && r.status == 0 && r.index == 2 && r.done == 4);
        CHECK(m.rig.read_physical(dst, 64) == words(want));
        CHECK(batch(m, 0, 0, {}, {}, APJF_POLL).e == E_NOJOB); // (nothing left to poll)
    }
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_ucfload_overlay_runs)
{
    // The failure it guards: an overlay loaded by AP_UCFLOAD from a file inside the program's bundle not being the
    // file the card checks, so its operation doesn't run, or doesn't run as the overlay says.
    Ap m(true);
    m.start("APTB");
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned fh = 0, h = 0;
    REQUIRE(open_file(m, "SYSTEM:/System/Commands/APTB.APP/EXAMPLE.MC", fh) == 0);
    auto u = ublock(0, fh, 0);
    CHECK(m.call(AP_UCFLOAD, u) == 0);
    CHECK(u[12] == 0 && u[13] == 0 && w32(u, 8) == file_bytes(EXAMPLE_MC).size());
    REQUIRE(alloc(m, 72, h) == 0);
    // IADD on INT32 in slots (8 bytes an element): A at 0-2, B at 3-5, D at 6-8.
    std::vector<uint8_t> v(48, 0);
    const int32_t A[3] = {5, -7, 100000}, B[3] = {10, 3, -1};
    for (unsigned i = 0; i < 3; ++i)
    {
        put32(v, 8 * i, static_cast<uint32_t>(A[i]));
        put32(v, 24 + 8 * i, static_cast<uint32_t>(B[i]));
    }
    m.rig.write_physical(m.at["rec"], v);
    REQUIRE(xfer(m, AP_WRITE, h, m.at["rec"], 0, 48) == 0);
    const Res r = job(m, jobrec(IADD, 3, h, 0, h, 3, h, 6, 0));
    CHECK(r.e == 0 && r.status == 0 && r.done == 3);
    const auto d = m.rig.dp_read(MODULE, h, 48, 24);
    for (unsigned i = 0; i < 3 && d.size() == 24; ++i)
        CHECK(static_cast<int32_t>(w32(d, 8 * i)) == A[i] + B[i]);
    CHECK(m.calla(FS_CLOSE, fh) == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_ucload_bad_file_reason)
{
    // The failure it guards: a refused overlay's status and reason (the card's XFERDONE: E_DATA, CRC) not passed on
    // to the program as they are, or a good one from memory refused.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    auto mc = file_bytes(EXAMPLE_MC);
    REQUIRE(mc.size() > 100);
    std::vector<uint8_t> u;
    CHECK(ucload(m, mc, u) == 0);
    CHECK(u[12] == 0 && u[13] == 0 && w32(u, 8) == mc.size());
    mc[mc.size() / 2] ^= 0x10; // a word of its code: the CRC no longer holds
    CHECK(ucload(m, mc, u) == E_BADARG);
    CHECK(u[12] == DP_E_DATA && u[13] == UR_CRC);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_close_leaves_nothing)
{
    // The failure it guards: AP_CLOSE leaving the last holder's handles or overlay on the card for the next.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h1 = 0, h2 = 0;
    REQUIRE(alloc(m, 4096, h1) == 0);
    REQUIRE(alloc(m, 72, h2) == 0);
    m.rig.write_physical(m.at["rec"], std::vector<uint8_t>(4096, 0x5A));
    REQUIRE(xfer(m, AP_WRITE, h1, m.at["rec"], 0, 4096) == 0);
    std::vector<uint8_t> u;
    REQUIRE(ucload(m, file_bytes(EXAMPLE_MC), u) == 0);
    REQUIRE(m.rig.dp_card(MODULE)->handles() == 2);
    CHECK(m.run(CLOSE) == 0);
    CHECK(m.rig.dp_card(MODULE)->handles() == 0);
    CHECK(no_handles(m));
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 72, h) == 0);
    const auto z = m.rig.dp_read(MODULE, h, 0, 72);
    CHECK(z.size() == 72 && std::all_of(z.begin(), z.end(), [](uint8_t x) { return x == 0; }));
    CHECK(job(m, jobrec(IADD, 3, h, 0, h, 3, h, 6, 0)).status == E_NOUCODE); // (no overlay)
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_end_mid_batch)
{
    // The failure it guards: a holder that ends with a batch under way (an overlay's job running, its read after
    // still to do) leaving the card, or OODOS's record of the batch, to the next holder. The card is held from
    // answering through the test API from before the batch is sent (its CONTROL's RUN cleared on the model, as in
    // ap_timeout_resyncs), so the batch is still under way when the program ends, whatever the time; the end puts
    // the card back as OODOS starts it. (A program ends only at a call's return, so never in the middle of a DMA.)
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    std::vector<uint8_t> u;
    REQUIRE(ucload(m, file_bytes(EXAMPLE_MC), u) == 0);
    unsigned h = 0;
    // The overlay's IADD (a built-in job runs at once on the model; an overlay's takes the card's microcycles) on
    // 40000 slots each way: most of the card's 1 MB.
    constexpr unsigned N = 40000;
    REQUIRE(alloc(m, 3u * N * 8, h) == 0);
    std::vector<uint8_t> recs = jobrec(IADD, N, h, 0, h, N, h, 2 * N, 0);
    recs.insert(recs.end(), recs.begin(), recs.end());
    m.rig.write_physical(m.at["rec"], recs);
    m.rig.dp_card(MODULE)->write(CONTROL, 0x00); // RUN clear: the card holds its answers
    const Res r = batch(m, 2, m.at["rec"], {}, xblock(h, m.at["ans"], 0, 64), APJF_NOWAIT);
    REQUIRE(r.e == 0);
    REQUIRE(batch(m, 0, 0, {}, {}, APJF_POLL).a == 1); // (still under way when it ends)
    REQUIRE(pending(m) != 0);
    m.rig.poke_physical(m.at["arg"], 0);
    m.rig.poke_physical(m.at["arg"] + 1, 0);
    m.rig.poke_physical(m.at["go"], EXIT);
    REQUIRE(prompt(m));
    CHECK(m.owner() == 0);
    CHECK(pending(m) == 0);
    CHECK(no_handles(m));
    CHECK(m.rig.dp_card(MODULE)->handles() == 0);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    CHECK(batch(m, 0, 0, {}, {}, APJF_POLL).e == E_NOJOB); // nothing of the last one's to poll
    unsigned g = 0;
    REQUIRE(alloc(m, 64, g) == 0);
    m.rig.write_physical(m.at["rec"], words({1, 2, 3, 4, 10, 20, 30, 40}));
    REQUIRE(xfer(m, AP_WRITE, g, m.at["rec"], 0, 32) == 0);
    const Res j = job(m, jobrec(VADD, 4, g, 0, g, 4, g, 8));
    CHECK(j.e == 0 && j.status == 0 && j.done == 4);
    m.rig.write_physical(m.at["ans"], std::vector<uint8_t>(16, 0));
    CHECK(xfer(m, AP_READ, g, m.at["ans"], 32, 16) == 0);
    CHECK(m.rig.read_physical(m.at["ans"], 16) == words({11, 22, 33, 44}));
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_calls_need_holder)
{
    // The failure it guards: a program that doesn't hold the card reaching its memory, its ring or its direct
    // registers through AP_ALLOC to AP_DIRECT.
    Ap m(true);
    m.start();
    for (unsigned fn = AP_ALLOC; fn <= AP_DIRECT; ++fn)
    {
        std::vector<uint8_t> b(64, 0);
        put16(b, 0, 64);
        const unsigned e = fn == AP_FREE || fn == AP_DIRECT ? m.calla(fn, 0) : m.call(fn, b);
        if (e != E_NOTFOUND)
            std::printf("  $%04X with no holder: %u\n", fn, e);
        CHECK(e == E_NOTFOUND);
    }
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    CHECK(m.run(CHILD_N) == 0);
    std::string want = "apt: n";
    for (unsigned fn = AP_ALLOC; fn <= AP_DIRECT; ++fn)
        want += " " + hexs(E_BUSY);
    CHECK(m.until(want + "\r\n", 5000));
    CHECK(m.rig.dp_card(MODULE)->handles() == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_threads_one_ring)
{
    // The failure it guards: two threads of the holder interleaving their commands in the one ring, or each other's
    // transfers and results (the calls' variables are one set), so a round's bytes come back wrong.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    std::vector<uint8_t> u;
    REQUIRE(ucload(m, file_bytes(EXAMPLE_MC), u) == 0); // (the rounds' job an overlay's: one that takes time)
    CHECK(m.run(THREADS, 40, 600000) == 0);
    CHECK(m.ra() == 0);
    CHECK(m.rig.dp_card(MODULE)->handles() == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_direct_vmul_fixed)
{
    // The failure it guards: a program holding the card failing to get VMUL-on-FIXED's exact answer through the
    // direct path AP_DIRECT gives it.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    const int32_t a[4] = {0x00018000, -0x00020000, 0x00644000, 0x00000003}; // 1.5, -2, 100.25, 3/65536
    const int32_t b[4] = {0x00024000, 0x00008000, -0x00030000, 0x7FFF0000}; // 2.25, 0.5, -3, 32767
    std::vector<uint32_t> av, bv;
    for (unsigned i = 0; i < 4; ++i)
    {
        av.push_back(static_cast<uint32_t>(a[i]));
        bv.push_back(static_cast<uint32_t>(b[i]));
    }
    Script s;
    s.w(VL, 4).load(0, words(av)).load(1, words(bv));
    s.w(DOP, VMUL).w(DOP + 1, 0x22).w(DOP + 2, 0x20).w(DOP + 3, 0x01).poll(); // V2 = V0 * V1, W32 FIXED
    s.r(DSTAT).r(DERR).window(2);
    std::vector<uint8_t> got;
    CHECK(direct(m, s, got) == 0);
    REQUIRE(got.size() == 18);
    CHECK((got[0] & 0xA0) == 0 && got[1] == 0); // not BUSY, no ERR; DERR 0
    for (unsigned i = 0; i < 4; ++i)
        CHECK(static_cast<int32_t>(w32(got, 2 + 4 * i)) == fixed_mul(a[i], b[i]));
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_fload_level)
{
    // The failure it guards: a file loaded by AP_FLOAD differing from the file (in pieces through OODOS's file
    // layer and the card's transfer), or put elsewhere than the offset asked.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    const auto level = file_bytes(LEVEL);
    REQUIRE(level.size() > 4096 * 2);
    unsigned fh = 0, h = 0;
    REQUIRE(open_file(m, "SYSTEM:/Ooap/LEVEL.BIN", fh) == 0);
    REQUIRE(alloc(m, static_cast<uint32_t>(level.size() + 64), h) == 0);
    std::vector<uint8_t> b(16, 0);
    put16(b, 0, 16);
    put16(b, 2, h);
    put16(b, 4, fh);
    put32(b, 8, 16);
    CHECK(m.call(AP_FLOAD, b) == 0);
    CHECK(w32(b, 12) == level.size());
    CHECK(m.rig.dp_read(MODULE, h, 16, level.size()) == level);
    CHECK(m.calla(FS_CLOSE, fh) == 0);
    CHECK(m.run(CLOSE) == 0);
}

TEST(ap_close_clears_direct)
{
    // The failure it guards: a next holder seeing the last holder's vector registers, programs or direct status.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    // Program 5: V2 = V0 + V1 (one DOP step, W32); its input V0, its output V2.
    std::vector<uint8_t> def = {5, 0, 2, 0, 1, VADD, 0x02, 0x20, 0x01};
    m.rig.write_physical(m.at["ans"], def);
    std::vector<uint8_t> p(14, 0);
    put16(p, 0, 14);
    put32(p, 6, m.at["ans"]);
    put16(p, 10, static_cast<unsigned>(def.size()));
    CHECK(m.call(AP_PROG, p) == 0);
    CHECK(w16(p, 12) == 0);
    std::vector<uint8_t> ones(16, 0x11), got;
    Script s;
    s.load(0, ones).load(1, ones).w(DRUN, 5).poll().window(2).w(DRUN, 30).poll().r(DERR);
    CHECK(direct(m, s, got) == 0);
    REQUIRE(got.size() == 17);
    CHECK(got[0] == 0x22 && got[16] == E_BADJOB); // (it ran; then a program not defined)
    CHECK(m.run(CLOSE) == 0);
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    Script t;
    t.r(DSTAT).r(DERR).window(0).window(1).window(2).w(DRUN, 5).poll().r(DERR);
    CHECK(direct(m, t, got) == 0);
    REQUIRE(got.size() == 51);
    CHECK(got[0] == 0 && got[1] == 0);
    CHECK(std::all_of(got.begin() + 2, got.begin() + 50, [](uint8_t x) { return x == 0; }));
    CHECK(got[50] == E_BADJOB); // program 5 is gone
    CHECK(m.run(CLOSE) == 0);
}

// ---- the register path, measured (OODOS_MEASURE=1: printed, never a guard) -------------------------------------

MEASURE(the_register_path_measured)
{
    Ap m(true);
    m.start();
    CHECK(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    const uint8_t two[4] = {0x00, 0x00, 0x00, 0x82}; // 2.0, MBF32
    for (unsigned i = 0; i < 4; ++i)
        m.rig.poke_physical(m.at["b"] + i, two[i]);
    struct
    {
        const char *name;
        uint8_t cmd;
    } ops[] = {{"FADD", 0x08}, {"FMUL", 0x0A}, {"FDIV", 0x0B}};
    for (const auto &op : ops)
    {
        m.rig.poke_physical(m.at["arg"], op.cmd);
        m.rig.poke_physical(m.at["arg"] + 1, 0);
        m.rig.poke_physical(m.at["go"], TIME);
        REQUIRE(m.rig.break_at_long(m.at["t0"], ms(1000)));
        const uint64_t c0 = m.rig.cycles();
        REQUIRE(m.rig.break_at_long(m.at["t1"], ms(1000)));
        const uint64_t c1 = m.rig.cycles();
        for (unsigned t = 0; m.rig.peek_physical(m.at["go"]) && t < 1000; ++t)
            m.rig.run_for(ms(1));
        CHECK(m.word(m.at["e"]) == 0);
        std::printf("  %s by registers (4 bytes into OPBUF, CMD, BUSY waited for): %llu CPU cycles at %u Hz\n",
                    op.name, static_cast<unsigned long long>(c1 - c0), m.rig.cpu_hz());
    }
    CHECK(m.run(CLOSE) == 0);
}


TEST(ap_timeout_resyncs)
{
    // The failure it guards: a timed-out batch's late answers counted as the next batch's (the review of pull request
    // 302, R302-1). The card is held from answering through the test API (its CONTROL's RUN cleared on the model,
    // dp_card(): the overlay's job halted between microcycles, no REPLY), so the next call's wait for it runs out (the
    // kernel's 10 s, the emulated machine's); then let go, so a card OODOS
    // didn't put back in step would finish the old job and answer it as the new one's.
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    std::vector<uint8_t> u;
    REQUIRE(ucload(m, file_bytes(EXAMPLE_MC), u) == 0);
    constexpr unsigned N = 40000;
    unsigned h = 0, g = 0;
    REQUIRE(alloc(m, 3u * N * 8, h) == 0);
    REQUIRE(alloc(m, 64, g) == 0);
    m.rig.write_physical(m.at["rec"], words({1, 2, 3, 4, 10, 20, 30, 40}));
    REQUIRE(xfer(m, AP_WRITE, g, m.at["rec"], 0, 32) == 0);
    m.rig.write_physical(m.at["rec"], jobrec(IADD, N, h, 0, h, N, h, 2 * N, 0));
    REQUIRE(batch(m, 1, m.at["rec"], {}, {}, APJF_NOWAIT).e == 0);
    m.rig.dp_card(MODULE)->write(CONTROL, 0x00); // RUN clear: the card holds its answer
    REQUIRE(pending(m) & 0x80);
    // A waited VADD on g: its call first waits for the batch, which doesn't answer.
    std::vector<uint8_t> b(60, 0);
    put16(b, 0, 60);
    const auto rec = jobrec(VADD, 4, g, 0, g, 4, g, 8);
    std::copy(rec.begin(), rec.end(), b.begin() + 16);
    m.rig.write_physical(m.at["blk"], b);
    m.rig.poke_physical(m.at["fnum"], AP_JOB & 0xFF);
    m.rig.poke_physical(m.at["fnum"] + 1, AP_JOB >> 8);
    m.rig.poke_physical(m.at["go"], CALL);
    REQUIRE(run_until(m, [&] { return (pending(m) & 0x80) == 0; }, 30000)); // (its wait ran out)
    m.rig.dp_card(MODULE)->write(CONTROL, 0x02); // let go: RUN again
    REQUIRE(run_until(m, [&] { return m.rig.peek_physical(m.at["go"]) == 0; }, 30000));
    b = m.rig.read_physical(m.at["blk"], 60);
    CHECK(m.word(m.at["e"]) == 0);
    CHECK(w16(b, 4) == 0 && w16(b, 6) == 4); // the VADD's own answer: 4 elements, not the old job's
    m.rig.write_physical(m.at["ans"], std::vector<uint8_t>(16, 0));
    CHECK(xfer(m, AP_READ, g, m.at["ans"], 32, 16) == 0);
    CHECK(m.rig.read_physical(m.at["ans"], 16) == words({11, 22, 33, 44}));
    CHECK(batch(m, 0, 0, {}, {}, APJF_POLL).e == E_NOJOB);
    CHECK(m.run(CLOSE) == 0);
}

// (2.18, oodos issue 272) A small job each way: a VADD of 16 INT32 elements by AP_JOB through the ring (the system
// call alone), and the same as one SIMD instruction on the direct registers (DOP written, BUSY waited for). Printed,
// never a guard.
MEASURE(a_small_job_each_way_measured)
{
    Ap m(true);
    m.start();
    REQUIRE(m.run(OPEN, APM_ROUND | APM_SINGLE) == 0);
    unsigned h = 0;
    REQUIRE(alloc(m, 192, h) == 0);
    std::vector<uint8_t> b(60, 0);
    put16(b, 0, 60);
    const auto rec = jobrec(VADD, 16, h, 0, h, 16, h, 32);
    std::copy(rec.begin(), rec.end(), b.begin() + 16);
    m.rig.write_physical(m.at["blk"], b);
    const uint8_t dop[4] = {VADD, 0x02, 0x20, 0x01}; // V2 = V0 + V1, 16 lanes of 32 bits (VL 16 after AP_CLOSE's reset)
    for (unsigned i = 0; i < 4; ++i)
        m.rig.poke_physical(m.at["b"] + i, dop[i]);
    std::vector<uint8_t> got;
    REQUIRE(direct(m, Script{}, got) == 0); // (AP_DIRECT: the registers the holder's)
    struct
    {
        const char *what;
        Cmd cmd;
        const char *t0, *t1;
    } runs[] = {{"through the ring (AP_JOB, the call alone)", RING_TIME, "t2", "t3"},
                {"on the direct registers (DOP written, BUSY waited for)", DIRECT_TIME, "t4", "t5"}};
    for (const auto &r : runs)
        for (unsigned twice = 0; twice < 2; ++twice)
        {
            m.rig.poke_physical(m.at["go"], r.cmd);
            REQUIRE(m.rig.break_at_long(m.at[r.t0], ms(1000)));
            const uint64_t c0 = m.rig.cycles();
            REQUIRE(m.rig.break_at_long(m.at[r.t1], ms(1000)));
            const uint64_t c1 = m.rig.cycles();
            for (unsigned t = 0; m.rig.peek_physical(m.at["go"]) && t < 1000; ++t)
                m.rig.run_for(ms(1));
            CHECK(m.word(m.at["e"]) == 0);
            std::printf("  a VADD of 16 INT32 %s: %llu CPU cycles at %u Hz (%.1f us)\n", r.what,
                        static_cast<unsigned long long>(c1 - c0), m.rig.cpu_hz(),
                        1e6 * static_cast<double>(c1 - c0) / m.rig.cpu_hz());
        }
    CHECK(m.run(CLOSE) == 0);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
