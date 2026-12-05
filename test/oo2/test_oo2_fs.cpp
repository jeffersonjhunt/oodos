/**
 * @file test_oo2_fs.cpp
 * @brief OODOS 2.x's S6 on the emulator (hw/future/s6-oofs.md): OOFS.BIN loaded at boot, the volumes and the file
 * group ($03), through progs/fstest.c's scripts, each run on the OO-2 and on the host and the two compared.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The OO-2's side: the kernel booted from progcard.img (the kernel, OOFS.BIN, SYSTEM.OOF, and five OOFS volumes as
 * files in its FAT root: oofs's three golden images, WORK and SMALL), FSTEST.816 run by the shell; it says where its
 * fst_script and fst_log are, the test writes the script and types a key, and reads the log back when it says it is
 * done (build 9: until then FSTEST.BIN was an OO2P image at $020000, started by a debugging kernel's ^R, on a card
 * with no SYSTEM.OOF). Each script on the OO-2 starts with "umount SYSTEM", its line taken out of the log, so that
 * the volumes are the script's alone, as on the host; the shell mounts SYSTEM.OOF again at its next prompt. The host's: the same fs.c over the host's liboofs
 * (oo2_fs_host), the same fstest.c, the same images in memory. The logs must be the same line for line, and every
 * volume the script wrote the same byte for byte, and fsck.oofs must find it clean.
 *
 * The cases: the boot's line, with OOFS.BIN and without it; the golden images read, their contents
 * checked against golden.c's pattern; a read-write script (folders, paths, seeks, truncation, append, rename and
 * move, attribute items, LOCKED, a full volume, the errors); a seeded sequence of the model test's operations
 * (OODOS_SEED to repeat one); handles closed and volumes synced at a program's end; a card change (E_CHANGED, then
 * a remount); write-protect (a read-only mount, and the card's switch); and a reset during writes, the volume as the
 * card holds it then accepted by fsck. Nothing incidental is pinned: the codes are os.h's, the numbers the script's.
 */

#include "kernel_rig.h"

#include "host_kio.h"
#include "os.h"
#include "sd_media.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string CARD3 = OODOS_PROGCARD, IMAGES = OODOS_FS_IMAGES, OOFS_SYM = OODOS_OOFS_SYM, FSCK = OODOS_FSCK,
                      SCRATCH = OODOS_SCRATCH;
    const char *const VOLUMES[] = {"CAT.IMG", "FILES.IMG", "EMPTY.IMG", "WORK.IMG", "SMALL.IMG"};
    const std::string RUNNING = "fstest: running\r\n", ENDED = "fstest: done\r\n";
    /// Before each script on the OO-2: the system volume out of the way (its line taken out of the log).
    const std::string UNSYS = "umount SYSTEM\n";

    /// A vlink symbol file ("0x00020010:_start"): each name's address.
    std::map<std::string, uint32_t> symbols(const std::string &path)
    {
        std::map<std::string, uint32_t> m;
        std::ifstream f(path);
        std::string line;
        while (std::getline(f, line))
        {
            const size_t c = line.find(':');
            if (c != std::string::npos)
                m[line.substr(c + 1)] = static_cast<uint32_t>(std::strtoul(line.substr(0, c).c_str(), nullptr, 16));
        }
        return m;
    }

    uint32_t sym(const std::map<std::string, uint32_t> &m, const std::string &name)
    {
        const auto i = m.find(name);
        if (i == m.end())
            std::printf("  no symbol %s\n", name.c_str());
        REQUIRE(i != m.end());
        return i->second;
    }

    /// A file in a card's FAT16 root (tools/mkcard.py's card: each file one run of clusters): its bytes.
    std::vector<uint8_t> fat_file(const std::vector<uint8_t> &card, const std::string &name)
    {
        auto u16 = [&](size_t at) { return static_cast<unsigned>(card[at] | card[at + 1] << 8); };
        const unsigned bps = u16(11), spc = card[13], reserved = u16(14), fats = card[16], roots = u16(17),
                       fatsz = u16(22);
        const size_t root = static_cast<size_t>(reserved + fats * fatsz) * bps;
        const size_t data = root + static_cast<size_t>(roots) * 32;
        char want[11];
        std::memset(want, ' ', sizeof want);
        const size_t dot = name.find('.');
        std::memcpy(want, name.data(), std::min<size_t>(dot, 8));
        if (dot != std::string::npos)
            std::memcpy(want + 8, name.data() + dot + 1, std::min<size_t>(name.size() - dot - 1, 3));
        for (unsigned i = 0; i < roots; ++i)
        {
            const size_t e = root + i * 32;
            if (std::memcmp(&card[e], want, 11) != 0)
                continue;
            const unsigned cluster = u16(e + 26);
            const uint32_t size = card[e + 28] | card[e + 29] << 8 | card[e + 30] << 16 | card[e + 31] << 24;
            const size_t at = data + static_cast<size_t>(cluster - 2) * spc * bps;
            return {card.begin() + static_cast<std::ptrdiff_t>(at),
                    card.begin() + static_cast<std::ptrdiff_t>(at + size)};
        }
        std::printf("  no %s on the card\n", name.c_str());
        REQUIRE(false);
        return {};
    }

    /// fsck.oofs -n on these bytes: its exit status (0 clean), its words printed if not 0.
    int fsck(const std::vector<uint8_t> &image, const std::string &tag)
    {
        std::filesystem::create_directories(SCRATCH);
        const std::string path = SCRATCH + "/" + tag + ".img", log = path + ".fsck";
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(image.data()),
                                                     static_cast<std::streamsize>(image.size()));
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

    /// The script on the host: the five images in memory, as on the card; the log, and each image after.
    struct Host
    {
        std::string log;
        std::map<std::string, std::vector<uint8_t>> images;

        /// `given` in place of the images of those names.
        explicit Host(const std::string &script, const std::map<std::string, std::vector<uint8_t>> &given = {})
        {
            hk_reset();
            for (const char *v : VOLUMES)
            {
                const auto it = given.find(v);
                const std::vector<uint8_t> img = it != given.end() ? it->second : read_file(IMAGES + "/" + v);
                REQUIRE(!img.empty());
                hk_add(v, img.data(), img.size(), 0);
            }
            hk_begin();
            std::string s = script;
            std::vector<char> buf(s.begin(), s.end());
            buf.push_back(0);
            std::vector<char> out(1 << 20);
            fst_run(buf.data(), out.data(), out.size());
            hk_end();
            log = out.data();
            for (const char *v : VOLUMES)
            {
                size_t n = 0;
                const uint8_t *d = hk_data(v, &n);
                images[v].assign(d, d + n);
            }
        }
    };

    /// The kit booted from `card` in a card in memory (its bytes the test's to read), to the shell's prompt.
    struct Fs : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;
        std::map<std::string, uint32_t> prog; // FSTEST's script, log and loglen, where it said they are
        std::string logged;                   // its log, read as it said it was done

        static std::shared_ptr<ooe::emu::MemoryMedia> make(const std::string &card)
        {
            std::vector<uint8_t> bytes = read_file(card);
            if (bytes.empty())
                std::printf("  no card at %s\n", card.c_str());
            REQUIRE(!bytes.empty());
            return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
        }
        /// `at`: the clock set to it before the boot; none, the clock LOST, so liboofs writes no dates (s-rtc.md) and
        /// the volumes compare byte for byte with the host's, which has no clock.
        explicit Fs(const std::string &card = CARD3, const RtcTime *at = nullptr) : Fs(make(card), at) {}
        explicit Fs(std::shared_ptr<ooe::emu::MemoryMedia> m, const RtcTime *at = nullptr)
            : Boot(m), media(std::move(m))
        {
            if (at)
                set_clock(rig, *at);
            else
                lose_clock(rig);
            REQUIRE(prompt(*this));
        }

        /// FSTEST run by the shell, `script` (after UNSYS) written where it says; `before_go` then (the card's switch,
        /// say), and a key: back once it says it is running.
        void start(const std::string &script, void (*before_go)(Fs &) = nullptr)
        {
            prog = start_at(*this, "FSTEST", "fstest");
            const std::string all = UNSYS + script;
            std::vector<uint8_t> s(all.begin(), all.end());
            s.push_back(0);
            REQUIRE(s.size() <= 8192);
            rig.write_physical(sym(prog, "script"), s);
            if (before_go)
                before_go(*this);
            rig.type("g");
            REQUIRE(until(RUNNING));
        }
        /// Run on until the program says it is done (limit: the machine's own time); its log read then, before the
        /// shell's prompt; then the prompt. The log.
        std::string finish(unsigned limit_ms = 600000)
        {
            const bool ended = rig.wait_for(ENDED, ms(limit_ms));
            out += rig.take_output();
            if (!ended)
                std::printf("  the program didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            logged = log();
            // The shell's prompt again, whatever its folder: with the card's switch on it can't mount SYSTEM.OOF
            // again, and says so ("(no volume)> ").
            REQUIRE(until("> ", 30000));
            return logged;
        }
        std::string run(const std::string &script, unsigned limit_ms = 600000)
        {
            start(script);
            return finish(limit_ms);
        }
        /// The log as it is now, UNSYS's line taken out.
        std::string log() const
        {
            const uint32_t n = rig.peek_physical(sym(prog, "loglen")) | rig.peek_physical(sym(prog, "loglen") + 1) << 8 |
                               rig.peek_physical(sym(prog, "loglen") + 2) << 16;
            const std::vector<uint8_t> b = rig.read_physical(sym(prog, "log"), n);
            std::string l(b.begin(), b.end());
            if (l.compare(0, 14, "umount SYSTEM:") == 0)
                l.erase(0, l.find('\n') + 1);
            return l;
        }
        std::vector<uint8_t> image(const std::string &name) const { return fat_file(media->bytes(), name); }
        /// The card out, and the same bytes back in as a new card (a card change: what the card held is kept).
        void change()
        {
            auto next = std::make_shared<ooe::emu::MemoryMedia>(media->bytes(), "card");
            rig.eject_sd();
            rig.run_for(ms(5));
            REQUIRE(rig.insert_sd(next));
            media = std::move(next);
            rig.run_for(ms(80));
        }
    };

    /// The logs the same, line for line; the first difference said.
    bool same_log(const std::string &oo2, const std::string &host)
    {
        if (oo2 == host)
            return true;
        std::istringstream a(oo2), b(host);
        std::string la, lb;
        for (unsigned n = 1;; ++n)
        {
            const bool ga = static_cast<bool>(std::getline(a, la)), gb = static_cast<bool>(std::getline(b, lb));
            if (!ga && !gb)
                break;
            if (!ga || !gb || la != lb)
            {
                std::printf("  the logs differ at line %u:\n    OO-2: %s\n    host: %s\n", n, ga ? la.c_str() : "(end)",
                            gb ? lb.c_str() : "(end)");
                break;
            }
        }
        return false;
    }

    bool has(const std::string &log, const std::string &line)
    {
        const bool got = log.find(line + "\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in the log:\n%s\n", line.c_str(), log.c_str());
        return got;
    }

    std::string e(unsigned code) { return "e=" + std::to_string(code); }

    /// The script on both, the logs compared; then the volumes it names compared and checked by fsck.
    std::string both(Fs &m, const std::string &script, const std::vector<std::string> &written,
                     const std::string &tag)
    {
        const std::string oo2 = m.run(script);
        const Host h(script);
        CHECK(same_log(oo2, h.log));
        for (const std::string &v : written)
        {
            const std::vector<uint8_t> a = m.image(v);
            CHECK(a == h.images.at(v));
            CHECK(fsck(a, tag + "-" + v) == 0);
        }
        return oo2;
    }

    // golden.c's files image: each file's name, length and seed (byte p is (7p + 13s + p / 256) mod 256).
    const std::string GOLDEN = R"(mount CAT CAT.IMG ro
mount FILES FILES.IMG ro
mountown EMPTY.IMG ro
vols
tree CAT:/
tree FILES:/
ls EMPTY:
info CAT:/Documents/Apple
info CAT:/documents/APPLE
info CAT:/Games/Zebra
open 1 r FILES:/Big.bin
check 1 102400 6
close 1
open 1 r FILES:/Docs/Odd.txt
check 1 5000 5
seek 1 1000 set
check 1 4000 5
seek 1 -1 end
read 1 10
close 1
open 1 r FILES:/Fragmented
check 1 12288 7
close 1
open 1 r FILES:/Docs/block+1
check 1 1025 4
close 1
open 1 r FILES:/Docs/Cut
check 1 2500 10
close 1
open 1 r FILES:/Docs/Grown
check 1 100 9
seek 1 3000 set
check 1 100 9
close 1
open 1 r FILES:/Docs/one
check 1 1 2
close 1
alist FILES:/Docs
aget FILES:/Docs CMNT
open 2 w FILES:/Big.bin
mkdir FILES:/x
umount CAT
umount FILES
umount Golden
)";
} // namespace


// ---- (temporary) where a call goes --------------------------------------------------------------------------------
// ---- loading OOFS.BIN ------------------------------------------------------------------------------------------

TEST(the_kernel_loads_oofs_bin_or_says_it_isnt_there_and_the_file_calls_are_e_nofunc)
{
    {
        Fs m;
        CHECK(m.said("Files: OOFS.BIN, "));
        CHECK(m.said(" KB at 03:0000; the file calls ($03) are on\r\n"));
        // Its header's entries and its imports, as the kernel filled them: each a JML to the kernel's far entries.
        const auto o = symbols(OOFS_SYM);
        CHECK(m.rig.peek_physical(sym(o, "imp_read")) == 0x5C);
        CHECK(m.rig.label_long("bkf_read").has_value());
        const uint32_t to = m.rig.peek_physical(sym(o, "imp_read") + 1) |
                            m.rig.peek_physical(sym(o, "imp_read") + 2) << 8 |
                            m.rig.peek_physical(sym(o, "imp_read") + 3) << 16;
        CHECK(to == *m.rig.label_long("bkf_read"));
    }
    {
        // S2's card: BOOT.BIN alone. (Build 9: no program can run here to see E_NOFUNC, the loader being OOFS.BIN's,
        // so that check went with ^R.)
        Boot m;
        REQUIRE(m.until(IDLE));
        CHECK(m.said("Files: no OOFS.BIN on the card: no file calls\r\n"));
    }
}

// ---- reading ---------------------------------------------------------------------------------------------------

TEST(oofs_golden_images_read_the_same_on_the_oo2_as_on_the_host_and_their_files_hold_golden_cs_bytes)
{
    Fs m;
    const std::string log = both(m, GOLDEN, {}, "golden");
    // What golden.c put there, checked here, not only the same on both.
    CHECK(has(log, "mount CAT CAT.IMG ro: e=0 vol=0"));
    CHECK(has(log, " CAT label=Catalog flags=1 blocks=1024 free=966 bs=1024 files=18 folders=4"));
    CHECK(has(log, " Golden label=Golden flags=1 blocks=1024 free=880 bs=1024 files=0 folders=0"));
    CHECK(has(log, "info CAT:/documents/APPLE: e=0 kind=2 flags=0 len=0 attr=0 name=Apple"));
    CHECK(has(log, "info CAT:/Games/Zebra: " + e(E_NOTFOUND)));
    CHECK(has(log, "CAT:/Games/Zebra Game kind=2 flags=0 attr=0 len=0 read=0 hash=0 e=0"));
    CHECK(has(log, "check 1 102400 6: e=0 done=102400 bad=0"));
    CHECK(has(log, "check 1 4000 5: e=0 done=4000 bad=0"));
    CHECK(has(log, "read 1 10: e=0 done=1 hash=" + std::to_string((7 * 4999 + 13 * 5 + 4999 / 256) % 256)));
    CHECK(has(log, "check 1 12288 7: e=0 done=12288 bad=0"));
    CHECK(has(log, "check 1 1025 4: e=0 done=1025 bad=0"));
    CHECK(has(log, "check 1 2500 10: e=0 done=2500 bad=0"));
    CHECK(has(log, "check 1 1 2: e=0 done=1 bad=0"));
    CHECK(has(log, "FILES:/Docs/Grown kind=2 flags=0 attr=0 len=3100 read=3100 hash=36516 e=0"));
    CHECK(has(log, "alist FILES:/Docs: CMNT vlen=5 end " + e(E_NOTFOUND)));
    CHECK(has(log, "aget FILES:/Docs CMNT: e=0 vlen=5 value=hello"));
    CHECK(has(log, "open 2 w FILES:/Big.bin: " + e(E_WPROT)));
    CHECK(has(log, "mkdir FILES:/x: " + e(E_WPROT)));
    // Mounted read-only: not a byte of them changed.
    for (const char *v : {"CAT.IMG", "FILES.IMG", "EMPTY.IMG"})
        CHECK(m.image(v) == read_file(IMAGES + "/" + v));
}

// ---- writing ---------------------------------------------------------------------------------------------------

TEST(a_read_write_script_gives_the_same_results_and_the_same_volumes_as_the_host_and_fsck_finds_them_clean)
{
    const std::string script = R"(mount WORK WORK.IMG
mountown SMALL.IMG
mount WORK2 WORK.IMG
mount Small EMPTY.IMG ro
vols
mkdir WORK:/Docs
mkdir WORK:/Docs
cd WORK:/Docs
open 1 rwc notes.txt
write 1 3000 7
seek 1 0 set
check 1 3000 7
seek 1 -100 end
write 1 500 7
hinfo 1
trunc 1 1000
hinfo 1
seek 1 5000 set
write 1 10 8
hinfo 1
close 1
open 1 rwcx notes.txt
open 1 ra /Docs/notes.txt
open 1 wa /Docs/notes.txt
write 1 24 7
close 1
info notes.txt
info ..
info .
info WORK:
info WORK:/
info /Docs/./notes.txt
mkdir sub
cd sub
info ../notes.txt
cd ..
mv notes.txt WORK:/moved.txt
mv WORK:/moved.txt SMALL:/moved.txt
ls WORK:/
aset WORK:/moved.txt CMNT hi-there
aset WORK:/moved.txt TYPE abc
aget WORK:/moved.txt CMNT
alist WORK:/moved.txt
adel WORK:/moved.txt CMNT
adel WORK:/moved.txt CMNT
alist WORK:/moved.txt
lock WORK:/moved.txt 1
open 2 w WORK:/moved.txt
open 2 r WORK:/moved.txt
close 2
rm WORK:/moved.txt
mv WORK:/moved.txt WORK:/x
aset WORK:/moved.txt CMNT no
hide WORK:/moved.txt 1
info WORK:/moved.txt
lock WORK:/moved.txt 0
rm WORK:/Docs
rm WORK:/Docs/sub
rm WORK:/nothere
open 3 r WORK:/no/such
open 3 r WORK:/moved.txt/x
open 3 rw WORK:/Docs
open 3 r NOVOL:/x
open 3 r WORK:/moved.txt
rm WORK:/moved.txt
umount WORK
close 3
open 3 r WORK:/moved.txt
read 3 100
write 3 10 1
trunc 3 0
close 3
close 3
rm WORK:/moved.txt
open 4 rwc SMALL:/fill
write 4 70000 3
write 4 10 3
hinfo 4
seek 4 0 set
check 4 70000 3
trunc 4 1000
write 4 1000 3
close 4
mkdir WORK:/a
mkdir WORK:/a/b
mv WORK:/a WORK:/a/b/c
mv WORK:/a/b WORK:/b
tree WORK:/
vols
sync
umount WORK
umount Small
umount EMPTY
vols
)";
    Fs m;
    const std::string log = both(m, script, {"WORK.IMG", "SMALL.IMG"}, "rw");
    CHECK(has(log, "mount WORK2 WORK.IMG: " + e(E_BUSY)));
    CHECK(has(log, "mount Small EMPTY.IMG ro: " + e(E_EXISTS)));
    CHECK(has(log, "mkdir WORK:/Docs: " + e(E_EXISTS)));
    CHECK(has(log, "check 1 3000 7: e=0 done=3000 bad=0"));
    CHECK(has(log, "seek 1 -100 end: e=0 pos=2900"));
    CHECK(has(log, "hinfo 1: e=0 kind=2 flags=0 len=3400 attr=0 name=notes.txt"));
    CHECK(has(log, "hinfo 1: e=0 kind=2 flags=0 len=5010 attr=0 name=notes.txt"));
    CHECK(has(log, "open 1 rwcx notes.txt: " + e(E_EXISTS)));
    CHECK(has(log, "open 1 ra /Docs/notes.txt: " + e(E_BADARG)));
    CHECK(has(log, "info notes.txt: e=0 kind=2 flags=0 len=5034 attr=0 name=notes.txt"));
    CHECK(has(log, "info ../notes.txt: e=0 kind=2 flags=0 len=5034 attr=0 name=notes.txt"));
    CHECK(has(log, "mv WORK:/moved.txt SMALL:/moved.txt: " + e(E_BADARG)));
    CHECK(has(log, "aget WORK:/moved.txt CMNT: e=0 vlen=8 value=hi-there"));
    CHECK(has(log, "adel WORK:/moved.txt CMNT: " + e(E_NOTFOUND)));
    CHECK(has(log, "open 2 w WORK:/moved.txt: " + e(E_WPROT)));
    CHECK(has(log, "open 2 r WORK:/moved.txt: e=0"));
    CHECK(has(log, "rm WORK:/moved.txt: " + e(E_WPROT)));
    CHECK(has(log, "aset WORK:/moved.txt CMNT no: " + e(E_WPROT)));
    CHECK(has(log, "hide WORK:/moved.txt 1: " + e(E_WPROT)));
    CHECK(has(log, "rm WORK:/Docs: " + e(E_NOTEMPTY)));
    CHECK(has(log, "rm WORK:/nothere: " + e(E_NOTFOUND)));
    CHECK(has(log, "open 3 r WORK:/no/such: " + e(E_NOTFOUND)));
    CHECK(has(log, "open 3 r WORK:/moved.txt/x: " + e(E_NOTDIR)));
    CHECK(has(log, "open 3 rw WORK:/Docs: " + e(E_ISDIR)));
    CHECK(has(log, "open 3 r NOVOL:/x: " + e(E_NOTFOUND)));
    CHECK(has(log, "rm WORK:/moved.txt: " + e(E_BUSY)));
    CHECK(has(log, "umount WORK: " + e(E_BUSY)));
    CHECK(has(log, "write 3 10 1: " + e(E_BADARG) + " done=0"));
    CHECK(has(log, "close 3: " + e(E_NOTFOUND)));
    CHECK(has(log, "write 4 70000 3: " + e(E_NOSPACE) + " done=40448"));
    CHECK(has(log, "write 4 10 3: " + e(E_NOSPACE) + " done=0"));
    CHECK(has(log, "mv WORK:/a WORK:/a/b/c: " + e(E_BADARG)));
    CHECK(has(log, "umount WORK: e=0"));
}

TEST(a_seeded_sequence_of_the_model_tests_operations_gives_the_same_results_and_volume_as_the_host)
{
    unsigned seed = std::random_device{}();
    if (const char *s = std::getenv("OODOS_SEED"))
        seed = static_cast<unsigned>(std::strtoul(s, nullptr, 0));
    std::printf("  seed %u (OODOS_SEED to repeat it)\n", seed);
    std::mt19937 g(seed);
    // The model test's kinds (oofs's tests/model.c, crash.c): create, mkdir, write, truncate, rename and move,
    // remove, rmdir, attribute items set and removed; over a few names in a few folders, so they collide.
    const char *const folders[] = {"WORK:/", "WORK:/d1/", "WORK:/d2/", "WORK:/d1/d3/"};
    const char *const names[] = {"a", "B", "c.txt", "Long name"};
    auto pick = [&](bool folder_only = false) {
        std::string f = folders[g() % 4];
        return folder_only ? f : f + (g() % 2 ? "f" : "F") + std::to_string(g() % 3);
    };
    (void)names;
    std::ostringstream s;
    s << "mount WORK WORK.IMG\nmkdir WORK:/d1\nmkdir WORK:/d2\nmkdir WORK:/d1/d3\n";
    for (unsigned i = 0; i < 70; ++i)
    {
        const unsigned k = g() % 100;
        const std::string p = pick();
        if (k < 30)
            s << "open 1 rwc " << p << "\nseek 1 " << g() % 6000 << " set\nwrite 1 " << g() % 5000 << " " << g() % 256
              << "\nclose 1\n";
        else if (k < 40)
            s << "open 1 rw " << p << "\ntrunc 1 " << g() % 4000 << "\nclose 1\n";
        else if (k < 50)
            s << "mv " << p << " " << pick() << "\n";
        else if (k < 60)
            s << "rm " << p << "\n";
        else if (k < 66)
            s << "mkdir " << pick() << "\n";
        else if (k < 70)
            s << "rm " << pick(true) << "\n";
        else if (k < 78)
            s << "aset " << p << " T" << g() % 3 << " v" << g() << "\n";
        else if (k < 82)
            s << "adel " << p << " T" << g() % 3 << "\n";
        else if (k < 90)
            s << "open 1 r " << p << "\nread 1 9000\nclose 1\n";
        else
            s << "lock " << p << " " << g() % 2 << "\n";
    }
    s << "tree WORK:/\nvols\numount WORK\n";
    Fs m;
    both(m, s.str(), {"WORK.IMG"}, "model");
}

TEST(a_programs_handles_are_closed_and_its_volumes_synced_when_it_ends)
{
    Fs m;
    std::string a = "mount WORK WORK.IMG\n";
    for (unsigned i = 0; i < 20; ++i)
        a += "open " + std::to_string(i % 10) + " rwc WORK:/f" + std::to_string(i) + "\nwrite " +
             std::to_string(i % 10) + " 600 " + std::to_string(i) + "\n";
    const std::string first = m.run(a); // ends with twenty handles open, none closed
    CHECK(has(first, "write 9 600 19: e=0 done=600"));
    // The next program: the volume still mounted (the system's, not the program's), all the handles free again,
    // and what the first wrote there.
    std::string b;
    for (unsigned i = 0; i < FS_HANDLES; ++i)
        b += "open 0 r WORK:/f" + std::to_string(i % 20) + "\n";
    b += "open 1 r WORK:/f19\ncheck 1 600 19\n";
    const std::string second = m.run(b);
    CHECK(second.find("open 0 r WORK:/f0: e=0") != std::string::npos);
    CHECK(has(second, "open 0 r WORK:/f11: e=0")); // the 32nd
    CHECK(has(second, "open 1 r WORK:/f19: " + e(E_FULL)));
    // A third: the second's 32 closed in turn.
    const std::string third = m.run("open 1 r WORK:/f19\ncheck 1 600 19\nclose 1\numount WORK\n");
    CHECK(has(third, "check 1 600 19: e=0 done=600 bad=0"));
    CHECK(has(third, "umount WORK: e=0"));
    CHECK(fsck(m.image("WORK.IMG"), "handles") == 0);
}

// ---- a card change, write-protect, a reset ---------------------------------------------------------------------

TEST(a_card_change_gives_e_changed_until_the_handle_is_closed_and_the_volume_mounts_again)
{
    Fs m;
    m.start("mount WORK WORK.IMG\nopen 1 rwc WORK:/kept\nwrite 1 3000 1\nsync\nkey\nwrite 1 100 1\nread 1 10\n"
            "close 1\nvols\nopen 1 r WORK:/kept\nmount WORK WORK.IMG\nopen 1 r WORK:/kept\ncheck 1 3000 1\nclose 1\n"
            "umount WORK\n");
    REQUIRE(m.rig.wait_for("fstest: key\r\n", ms(600000)));
    m.change();
    m.rig.type("k");
    const std::string log = m.finish();
    CHECK(has(log, "write 1 100 1: " + e(E_CHANGED) + " done=0"));
    CHECK(has(log, "read 1 10: " + e(E_CHANGED) + " done=0 hash=0"));
    CHECK(has(log, "close 1: e=0"));
    CHECK(has(log, "vols:\n end " + e(E_NOTFOUND)));
    CHECK(has(log, "open 1 r WORK:/kept: " + e(E_NOTFOUND)));
    CHECK(has(log, "mount WORK WORK.IMG: e=0 vol=0"));
    CHECK(has(log, "check 1 3000 1: e=0 done=3000 bad=0"));
    CHECK(has(log, "umount WORK: e=0"));
    CHECK(fsck(m.image("WORK.IMG"), "changed") == 0);
}

TEST(write_protect_a_read_only_mount_and_the_cards_switch_refuse_writes_with_e_wprot)
{
    // The switch on once the shell is up (with it on at power-up, SYSTEM.OOF can't be mounted read-write: no shell).
    Fs m;
    m.start("mount WORK WORK.IMG\nmount WORK WORK.IMG ro\nopen 1 rwc WORK:/x\nmkdir WORK:/d\nls WORK:/\numount WORK\n",
            [](Fs &f) { f.media->set_write_protected(true); });
    const std::string log = m.finish();
    CHECK(has(log, "mount WORK WORK.IMG: " + e(E_WPROT)));
    CHECK(has(log, "mount WORK WORK.IMG ro: e=0 vol=0"));
    CHECK(has(log, "open 1 rwc WORK:/x: " + e(E_WPROT)));
    CHECK(has(log, "mkdir WORK:/d: " + e(E_WPROT)));
    CHECK(has(log, "umount WORK: e=0"));
    CHECK(m.image("WORK.IMG") == read_file(IMAGES + "/WORK.IMG"));
}

TEST(the_cards_switch_turned_on_under_cached_writes_loses_them_once_and_the_volume_still_unmounts)
{
    // s-rtc.md's second part (S5's open point): writes cached, then the switch on. The barrier that meets it (here
    // FS_SYNC's) drops them (E_WPROT), the unit goes read-only, and FS_UNMOUNT, which can't write, drops the volume
    // (E_WPROT) instead of failing for ever. Nothing reaches the card after the switch, and what was there is a volume fsck
    // accepts once liboofs on the host has mounted it (its intent log replayed) and unmounted it.
    Fs m;
    m.start("mount WORK WORK.IMG\nopen 1 rwc WORK:/kept\nwrite 1 3000 1\nclose 1\nsync\nkey\nmkdir WORK:/after\n"
            "sync\numount WORK\numount WORK\nvols\n");
    REQUIRE(m.rig.wait_for("fstest: key\r\n", ms(600000)));
    const std::vector<uint8_t> before = m.image("WORK.IMG");
    const auto lost0 = m.word(*m.rig.label_long("bc_lost"));
    m.media->set_write_protected(true);
    m.rig.type("k");
    const std::string log = m.finish();
    CHECK(has(log, "mkdir WORK:/after: e=0")); // (cached: OOFS's transaction waits for a barrier)
    CHECK(has(log, "sync: " + e(E_WPROT)));    // the barrier: the cached writes lost
    CHECK(has(log, "umount WORK: " + e(E_WPROT)));
    CHECK(has(log, "umount WORK: " + e(E_NOTFOUND)));
    CHECK(has(log, "vols:\n end " + e(E_NOTFOUND)));
    CHECK(m.word(*m.rig.label_long("bc_lost")) > lost0);
    CHECK(m.image("WORK.IMG") == before);
    const Host h("mount WORK WORK.IMG\nopen 1 r WORK:/kept\ncheck 1 3000 1\nclose 1\numount WORK\n",
                 {{"WORK.IMG", before}});
    CHECK(has(h.log, "check 1 3000 1: e=0 done=3000 bad=0"));
    CHECK(fsck(h.images.at("WORK.IMG"), "wprot-late") == 0);
}

// ---- dates (s-rtc.md) ----------------------------------------------------------------------------------------------

namespace
{
    /// A FAT packed date (oofs's spec/format.md: year - 1980, month, day, hour, minute, seconds / 2) in ms since
    /// 2000-01-01.
    int64_t fat_ms(uint32_t d)
    {
        return ms_of(1980 + (d >> 25), (d >> 21) & 15, (d >> 16) & 31, (d >> 11) & 31, (d >> 5) & 63, (d & 31) * 2,
                     0);
    }
    /// A log line's value for `key` ("c=123"), 0 if it hasn't one.
    uint32_t value(const std::string &line, const std::string &key)
    {
        const size_t at = line.find(" " + key + "=");
        return at == std::string::npos ? 0 : static_cast<uint32_t>(std::stoul(line.substr(at + key.size() + 2)));
    }
    std::string line_of(const std::string &log, const std::string &start)
    {
        const size_t at = log.find(start);
        return at == std::string::npos ? "" : log.substr(at, log.find('\n', at) - at);
    }
} // namespace

TEST(a_file_written_gets_the_real_time_clocks_date_which_liboofs_on_the_host_reads_back_from_the_image)
{
    const RtcTime at{2026, 12, 4, 13, 45, 20, 6};
    Fs m(CARD3, &at);
    CHECK(m.said("Clock: 2026-12-04 13:4"));
    const int64_t from = ms_of(2026, 12, 4, 13, 45, 20, 0);
    const std::string log = m.run("mount WORK WORK.IMG\nopen 1 rwc WORK:/dated\nwrite 1 1000 3\nclose 1\n"
                                  "mkdir WORK:/Folder\ndates WORK:/dated\ndates WORK:/Folder\numount WORK\n");
    const int64_t to = chip_ms(m.rig);
    const std::string file = line_of(log, "dates WORK:/dated: e=0"), folder = line_of(log, "dates WORK:/Folder: e=0");
    REQUIRE(!file.empty() && !folder.empty());
    // Each date the clock's when it was written: after the set (FAT keeps even seconds) and before now.
    for (const std::string &l : {file, folder})
        for (const char *k : {"c", "m"})
        {
            const uint32_t d = value(l, k);
            const bool in = d != 0 && fat_ms(d) >= from - 2000 && fat_ms(d) <= to;
            if (!in)
                std::printf("  %s: %s=%u is %lld ms after the set, now %lld\n", l.c_str(), k, d,
                            static_cast<long long>(fat_ms(d) - from), static_cast<long long>(to - from));
            CHECK(in);
        }
    // The image the OO-2 wrote, read by liboofs on the host: the same dates; and fsck finds it clean.
    const std::vector<uint8_t> img = m.image("WORK.IMG");
    const Host h("mount WORK WORK.IMG ro\ndates WORK:/dated\ndates WORK:/Folder\numount WORK\n", {{"WORK.IMG", img}});
    CHECK(has(h.log, file));
    CHECK(has(h.log, folder));
    CHECK(fsck(img, "dated") == 0);
}

TEST(a_reset_during_writes_leaves_a_volume_fsck_accepts)
{
    unsigned seed = std::random_device{}();
    if (const char *s = std::getenv("OODOS_SEED"))
        seed = static_cast<unsigned>(std::strtoul(s, nullptr, 0));
    std::printf("  seed %u (OODOS_SEED to repeat it)\n", seed);
    std::mt19937 g(seed);
    Fs m;
    std::string script = "mount WORK WORK.IMG\nmkdir WORK:/d\n";
    for (unsigned i = 0; i < 12; ++i)
        script += "open 1 rwc WORK:/d/f" + std::to_string(i) + "\nwrite 1 " + std::to_string(2000 + 700 * i) + " " +
                  std::to_string(i) + "\nclose 1\nmv WORK:/d/f" + std::to_string(i) + " WORK:/g" +
                  std::to_string(i) + "\n" + (i % 3 == 2 ? "rm WORK:/g" + std::to_string(i - 1) + "\n" : "");
    script += "umount WORK\n";
    m.start(script);
    // The card as it is at a few moments in the run: what a reset (or the power going) then would leave. Not
    // cleanly unmounted, so fsck would say so: liboofs on the host mounts it (replaying its intent log, as the next
    // mount on the OO-2 would) and unmounts it, and fsck checks what that leaves.
    unsigned taken = 0, at = 0;
    while (taken < 6)
    {
        const unsigned step = 50 + g() % 400;
        m.rig.run_for(ms(step));
        at += step;
        const std::vector<uint8_t> img = m.image("WORK.IMG");
        const std::string said = m.rig.take_output();
        m.out += said;
        const bool done = said.find(ENDED) != std::string::npos;
        const Host h("mount WORK WORK.IMG\numount WORK\n", {{"WORK.IMG", img}});
        CHECK(has(h.log, "mount WORK WORK.IMG: e=0 vol=0"));
        CHECK(has(h.log, "umount WORK: e=0"));
        CHECK(fsck(h.images.at("WORK.IMG"), "reset-" + std::to_string(at)) == 0);
        ++taken;
        if (done)
            break;
    }
    std::printf("  %u moments, the last at %u ms\n", taken, at);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
