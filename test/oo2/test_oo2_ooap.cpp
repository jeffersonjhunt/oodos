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
        LOAD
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

        /// APT started at the prompt: where its mailbox is.
        void start()
        {
            at = start_at(*this, "APT", "apt");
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
    CHECK(b[APB_HOST] == 0 && b[APB_HOST + 1] == 1); // the host contract this OODOS drives (oodos2/ooap.pin's)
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
    CHECK(m.said("$15 OO-AP      1\r\n"));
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
    CHECK(b[APB_HOST] == 0 && b[APB_HOST + 1] == 1);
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

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
