/**
 * @file test_oo2_zip.cpp
 * @brief OODOS 2.8's ZIP and UNZIP (hw/future/shell-programs.md, sections 5 and 8, milestone 4): our DEFLATE against
 * Python's zlib on the host, and the two programs on the emulator, what they write checked by Python's zipfile.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * On the host, zip_host.py: zhost (deflate.c, inflate.c and zcore.c, the hot loops in C) against zlib, both ways, on
 * inputs empty, of a byte, incompressible, repetitive and reaching back 32 KB. On the emulator, zipcard.img: the
 * system card, with ZIPS.IMG (progs/mkzips.py) in its FAT root, mounted as Z:. Each case ends by unmounting Z: and
 * reading ZIPS.IMG off the card, where oofs's own command and zip_check.py (zipfile, the oracle) look at what ZIP and
 * UNZIP wrote: a folder with a bundle and odd names zipped and unzipped back the same, with its types, creators,
 * flags and dates; Python's archives (data descriptors, a Mac's __MACOSX, a decomposed name, code page 437, 32 KB
 * back) unzipped to what the host says they hold; unsafe paths refused; a damaged entry said; -L, -0, and the
 * question before replacing. The 100 KB text's times, and the memory free while ZIP runs, are measured and said
 * with OODOS_MEASURE=1, never checked.
 */

#include "kernel_rig.h"
#include "fs_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PY = OODOS_PYTHON, OOFS = OODOS_OOFS, SCRATCH = OODOS_SCRATCH, REF = OODOS_ZIPREF;
    const std::string IMG = SCRATCH + "/ZIPS.IMG";

    bool shows(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }
    bool hasnt(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) != std::string::npos;
        if (got)
            std::printf("  \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return !got;
    }

    /// A host command's output (stdout and stderr), and its exit status in `status`.
    std::string host(const std::string &cmd, int *status = nullptr)
    {
        std::string o;
        FILE *p = popen((cmd + " 2>&1").c_str(), "r");
        REQUIRE(p != nullptr);
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, p)) > 0)
            o.append(buf, n);
        const int s = pclose(p);
        if (status)
            *status = s;
        return o;
    }
    std::string q(const std::string &s) { return "'" + s + "'"; }

    /// zip_check.py's mode and arguments, on IMG: it said "zip_check: ok".
    bool checked(const std::string &args)
    {
        int status = 0;
        const std::string o = host(q(PY) + " -I " + q(OODOS_ZIP_CHECK) + " " + args, &status);
        std::printf("%s", o.c_str());
        return status == 0 && o.find("zip_check: ok") != std::string::npos;
    }

    struct Zip : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;

        Zip() : Zip(card_media(OODOS_ZIPCARD)) {}
        explicit Zip(std::shared_ptr<ooe::emu::MemoryMedia> card) : Boot(card), media(std::move(card))
        {
            set_clock(rig, RtcTime{2026, 12, 7, 12, 0, 0, 2});
            REQUIRE(prompt(*this));
            mount();
        }
        void mount() { REQUIRE(shows(cmd("MOUNT Z: ZIPS.IMG"), "Z: mounted")); }
        /// `line` typed at the prompt: what was said from the end of its echo to the next prompt.
        std::string cmd(const std::string &line, unsigned limit_ms = 600000)
        {
            command(*this, line);
            REQUIRE(until(line + "\r\n"));
            const size_t from = seen - 2;
            seen = from;
            REQUIRE(until("\r\n" + PROMPT, limit_ms));
            return out.substr(from + 2, seen - PROMPT.size() - from - 2);
        }
        /// `line` timed: the machine's seconds from its Return to the prompt, in `secs`.
        std::string timed(const std::string &line, double &secs)
        {
            const uint64_t c0 = rig.cycles();
            const std::string o = cmd(line);
            secs = static_cast<double>(rig.cycles() - c0) / rig.cpu_hz();
            return o;
        }
        /// Z: unmounted and ZIPS.IMG, as the card holds it, written to IMG for the host's tools; then Z: again.
        void image()
        {
            const std::string o = cmd("MOUNT Z: -D");
            if (!o.empty())
                std::printf("  MOUNT Z: -D said:\n%s\n", o.c_str());
            REQUIRE(o.empty());
            const std::vector<uint8_t> b = fat_file(media->bytes(), "ZIPS.IMG");
            host("mkdir -p " + q(SCRATCH));
            std::ofstream f(IMG, std::ios::binary);
            f.write(reinterpret_cast<const char *>(b.data()), static_cast<std::streamsize>(b.size()));
            f.close();
            REQUIRE(f.good());
            mount();
        }
        /// "Memory: N KB free", STATUS's.
        long kb_free()
        {
            const std::string o = cmd("STATUS");
            const size_t at = o.find("Memory: ");
            REQUIRE(at != std::string::npos);
            return std::strtol(o.c_str() + at + 8, nullptr, 10);
        }
    };

    /// A file on IMG, its bytes, by oofs cp.
    std::vector<uint8_t> volume_file(const std::string &path)
    {
        const std::string to = SCRATCH + "/fetched";
        host("rm -rf " + q(to));
        int status = 0;
        const std::string o = host(q(OOFS) + " " + q(IMG) + " cp " + q(path) + " " + q(to), &status);
        if (status != 0)
            std::printf("  oofs cp %s: %s\n", path.c_str(), o.c_str());
        return read_file(to);
    }
    std::string volume_info(const std::string &path) { return host(q(OOFS) + " " + q(IMG) + " info " + q(path)); }

    /// (oodos#209) The live program `name` (ZIP or UNZIP) at its work: it holds its window, the 64 KB bank it asks
    /// for (MEM_ALLOC with MAF_BANK, its only such block: a run of the allocator's table with its owner ID, MF_PROG
    /// and MF_BANK) from before its first file to its last line, and the CPU is in its own code.
    bool at_work(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_ID = 2, RUN_SIZE = 8; // kernel.inc's
        constexpr uint8_t MF_BANK = 0x02, MF_PROG = 0x04;
        const uint32_t r = program(m, name);
        if (!r || m.rig.regs816().pbr != code_bank(m, name))
            return false;
        const uint8_t id = m.rig.peek_physical(r + PR_ID);
        const auto runs = m.rig.label_long("m_runs"), n = m.rig.label_long("m_n");
        REQUIRE(runs.has_value() && n.has_value());
        for (unsigned i = 0, count = m.word(*n); i < count; ++i)
        {
            const uint32_t run = *runs + i * RUN_SIZE;
            const uint8_t flags = m.rig.peek_physical(run + 5);
            if (m.rig.peek_physical(run + 4) == id && (flags & (MF_PROG | MF_BANK)) == (MF_PROG | MF_BANK))
                return true;
        }
        return false;
    }
}

// Our DEFLATE against Python's zlib, both ways.
TEST(deflate_against_zlib)
{
    int status = 0;
    const std::string o = host(q(PY) + " -I " + q(OODOS_ZIP_HOST) + " " + q(OODOS_ZHOST) + " " + q(SCRATCH + "/host") +
                                   " " + q(OODOS_CORPUS),
                               &status);
    std::printf("%s", o.c_str());
    CHECK(status == 0);
    CHECK(shows(o, "zip_host: all passed"));
}

// A folder with a bundle and odd names, zipped and unzipped back the same.
TEST(folder_round_trip)
{
    Zip m;
    std::string o = m.cmd("ZIP Z:/OUT Z:/src"); // (named in the volume's case, SRC, in the archive)
    CHECK(shows(o, "SRC/Notes/A.TXT: 3000 bytes, deflated to "));
    CHECK(shows(o, "SRC/Notes/NOISE.BIN: 8192 bytes, stored"));
    CHECK(shows(o, "SRC/Notes/EMPTY.DAT: 0 bytes, stored"));
    CHECK(shows(o, "files, "));
    CHECK(shows(o, "bytes, zipped into Z:/OUT.ZIP ("));
    o = m.cmd("UNZIP Z:/OUT Z:/BACK");
    CHECK(shows(o, "bytes unzipped to Z:/BACK/SRC/Notes/Old/B.TXT"));
    CHECK(shows(o, "bytes unzipped to Z:/BACK/SRC/Notes/Caf\xE9 Menu.txt"));
    CHECK(shows(o, "bytes unzipped\r\n"));
    // The listing: each entry's size, packed size, date and name, and the totals.
    o = m.cmd("UNZIP Z:/OUT.ZIP -L");
    CHECK(shows(o, "      Size      Packed  Date                 Name\r\n"));
    CHECK(shows(o, "      3000  "));
    CHECK(shows(o, "SRC/TOOL.APP/COMMAND.816\r\n"));
    CHECK(shows(o, "----------  ----------\r\n"));
    CHECK(shows(o, " entries"));
    m.image();
    CHECK(checked("archive " + q(OOFS) + " " + q(IMG) + " :/OUT.ZIP :/SRC " + q(SCRATCH + "/a")));
    CHECK(checked("tree " + q(OOFS) + " " + q(IMG) + " :/SRC :/BACK/SRC " + q(SCRATCH + "/t")));
    // The bundle unzipped runs.
    command(m, "CD Z:/BACK/SRC");
    REQUIRE(m.until("Z:/BACK/SRC> "));
    command(m, "TOOL from zip");
    CHECK(m.until("asm: args [from zip]\r\n"));
    CHECK(m.until("Z:/BACK/SRC> "));
}

// ZIP -0 stores; an archive or a file there is replaced only when asked.
TEST(stored_and_replace)
{
    Zip m;
    std::string o = m.cmd("ZIP Z:/ONE Z:/SRC/Notes/A.TXT -0");
    CHECK(shows(o, "A.TXT: 3000 bytes, stored"));
    CHECK(shows(o, "1 file, 3000 bytes, zipped into Z:/ONE.ZIP ("));
    command(m, "ZIP Z:/ONE Z:/BIG.TXT");
    REQUIRE(m.until("Replace Z:/ONE.ZIP? (Y/N) "));
    m.rig.type("n");
    REQUIRE(prompt(m));
    CHECK(hasnt(m.out, "zipped into"));
    o = m.cmd("UNZIP Z:/ONE -L");
    CHECK(shows(o, "A.TXT\r\n"));
    CHECK(shows(o, "1 entry"));
    o = m.cmd("ZIP Z:/ONE Z:/BIG.TXT -Y");
    CHECK(hasnt(o, "Replace"));
    CHECK(shows(o, "BIG.TXT: 100000 bytes, deflated to "));
    // UNZIP asks before replacing a file too; -Y doesn't.
    o = m.cmd("UNZIP Z:/ONE Z:/U");
    CHECK(shows(o, "100000 bytes unzipped to Z:/U/BIG.TXT"));
    command(m, "UNZIP Z:/ONE Z:/U");
    REQUIRE(m.until("Replace Z:/U/BIG.TXT? (Y/N) "));
    m.rig.type("n");
    REQUIRE(prompt(m));
    o = m.cmd("UNZIP Z:/ONE Z:/U -Y");
    CHECK(shows(o, "100000 bytes unzipped to Z:/U/BIG.TXT"));
}

// Python's archives unzipped: plain, data descriptors, a Mac's, 32 KB back.
TEST(python_archives)
{
    Zip m;
    std::string o = m.cmd("UNZIP Z:/PY/PLAIN Z:/P");
    CHECK(shows(o, "bytes unzipped to Z:/P/Docs/R\xE9sum\xE9.txt"));
    CHECK(shows(o, "bytes unzipped to Z:/P/CAF\xE9.TXT"));
    o = m.cmd("UNZIP Z:/PY/DESC Z:/D");
    CHECK(shows(o, "3 files, "));
    o = m.cmd("UNZIP Z:/PY/MAC Z:/M");
    CHECK(shows(o, "bytes unzipped to Z:/M/Folder/Caf\xE9.txt"));
    CHECK(shows(o, "bytes unzipped to Z:/M/Folder/Na\xEFve.txt")); // (UTF-8 without the flag, as ditto writes it)
    CHECK(hasnt(o, "__MACOSX"));
    o = m.cmd("UNZIP Z:/PY/FAR Z:/F");
    CHECK(shows(o, "2 files, "));
    CHECK(hasnt(o, "damaged"));
    m.image();
    for (const char *a : {"PLAIN", "DESC", "MAC", "FAR"})
    {
        const std::string to = std::string(":/") + a[0];
        CHECK(checked("ref " + q(OOFS) + " " + q(IMG) + " " + to + " " + q(REF + "/" + a) + " " + q(SCRATCH + "/r")));
    }
    // The dates the archive gave.
    CHECK(shows(volume_info(":/P/Docs/READ.ME"), "modified  2021-03-04 05:06:08"));
    CHECK(shows(volume_info(":/P/Docs"), "modified  2021-03-04 05:06:08"));
}

// Unsafe paths refused, the rest unzipped; a damaged entry said.
TEST(unsafe_and_damaged)
{
    Zip m;
    std::string o = m.cmd("UNZIP Z:/PY/EVIL Z:/E");
    CHECK(shows(o, "../UP.TXT: goes up out of the folder: not unzipped"));
    CHECK(shows(o, "/ROOT.TXT: starts at a volume's root: not unzipped"));
    CHECK(shows(o, "SYSTEM:X.TXT: names a volume: not unzipped"));
    CHECK(shows(o, "A/../../B.TXT: goes up out of the folder: not unzipped"));
    CHECK(shows(o, "2 files, "));
    o = m.cmd("UNZIP Z:/PY/BAD Z:/B");
    CHECK(shows(o, "BAD.TXT: damaged in the archive (its CRC or length is wrong): unzipped as it came"));
    CHECK(shows(o, ", 1 damaged"));
    o = m.cmd("DIR SYSTEM:/");
    CHECK(hasnt(o, "ROOT.TXT"));
    CHECK(hasnt(o, "X.TXT"));
    m.image();
    CHECK(checked("ref " + q(OOFS) + " " + q(IMG) + " :/E " + q(REF + "/EVIL") + " " + q(SCRATCH + "/r")));
    CHECK(volume_info(":/UP.TXT").find("kind") == std::string::npos);
    CHECK(volume_info(":/B.TXT").find("kind") == std::string::npos);
}

// 100 KB of text zipped and unzipped, measured (OODOS_MEASURE=1).
MEASURE(big_text_measured)
{
    Zip m;
    const long before = m.kb_free();
    command(m, "ZIP Z:/BIGZ Z:/BIG.TXT &");
    REQUIRE(prompt(m));
    REQUIRE(run_until(m, [&] { return at_work(m, "ZIP"); }, 60000)); // ((oodos#209) at its work)
    const long during = m.kb_free();
    REQUIRE(m.until("zipped into Z:/BIGZ.ZIP", 600000));
    double zs = 0, us = 0;
    std::string o = m.timed("ZIP Z:/BIGZ Z:/BIG.TXT -Y", zs);
    CHECK(shows(o, "zipped into Z:/BIGZ.ZIP ("));
    const long zipped = std::strtol(o.c_str() + o.find("zipped into Z:/BIGZ.ZIP (") + 25, nullptr, 10);
    double ss = 0;
    CHECK(shows(m.timed("ZIP Z:/BIGS Z:/BIG.TXT -0", ss), "BIG.TXT: 100000 bytes, stored"));
    o = m.timed("UNZIP Z:/BIGZ Z:/BIGOUT", us);
    CHECK(shows(o, "100000 bytes unzipped to Z:/BIGOUT/BIG.TXT"));
    command(m, "UNZIP Z:/BIGZ Z:/BIGOUT2 &");
    REQUIRE(prompt(m));
    REQUIRE(run_until(m, [&] { return at_work(m, "UNZIP"); }, 60000)); // ((oodos#209) at its work)
    const long unzipping = m.kb_free();
    REQUIRE(m.until("bytes unzipped\r\n", 600000));
    // Its end, after its last line: (oodos#209) its record no longer live, then JOBS until it isn't listed (an ended
    // job is listed until the shell collects it, before its next prompt), the shell's word that it ended said then.
    REQUIRE(run_until(m, [&] { return program(m, "UNZIP") == 0; }, 60000));
    bool gone = false;
    for (unsigned i = 0; i < 3 && !gone; ++i)
        gone = m.cmd("JOBS").find("UNZIP.816") == std::string::npos;
    REQUIRE(gone);
    m.image();
    const std::vector<uint8_t> a = volume_file(":/BIG.TXT"), b = volume_file(":/BIGOUT/BIG.TXT");
    CHECK(a.size() == 100000);
    CHECK(a == b);
    std::printf("  measured: 100,000 bytes zipped into %ld in %.2f s (%.1f KB/s), stored by -0 in %.2f s (%.1f KB/s), "
                "unzipped in %.2f s (%.1f KB/s); %ld KB free before, %ld KB while ZIP ran (%ld KB used), %ld KB while "
                "UNZIP ran (%ld KB used)\n",
                zipped, zs, 100000 / 1024.0 / zs, ss, 100000 / 1024.0 / ss, us, 100000 / 1024.0 / us, before, during,
                before - during, unzipping, before - unzipping);
}

int main() { return oodos_test::run_all(); }
