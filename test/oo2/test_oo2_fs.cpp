/**
 * @file test_oo2_fs.cpp
 * @brief OODOS 2.x's S6 on the emulator (hw/future/s6-oofs.md): OOFS.BIN loaded at boot, the volumes and the file
 * group ($03), through progs/fstest.c's scripts, each run on the OO-2 and on the host and the two compared.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The OO-2's side: the kernel booted from progcard.img (the kernel, OOFS.BIN, SYSTEM.OOF, and six OOFS volumes as
 * files in its FAT root: oofs's three golden images of format version 1, its empty one of version 0, WORK and SMALL), FSTEST.816 run by the shell; it says where its
 * fst_script and fst_log are, the test writes the script and types a key, and reads the log back when it says it is
 * done (build 9: until then FSTEST.BIN was an OO2P image at $020000, started by a debugging kernel's ^R, on a card
 * with no SYSTEM.OOF). Each script on the OO-2 starts with "umount SYSTEM", its line taken out of the log, so that
 * the volumes are the script's alone, as on the host; the shell mounts SYSTEM.OOF again at its next prompt. The host's: the same fs.c over the host's liboofs
 * (oo2_fs_host), the same fstest.c, the same images in memory. The logs must be the same line for line, and every
 * volume the script wrote the same byte for byte, and fsck.oofs must find it clean.
 *
 * The cases: the boot's line, with OOFS.BIN and without it; (DS1) its header, version 4 with its data bank, and
 * every other refused; (DS3) OOFS.BIN entered on its own direct page; the golden images read, their contents
 * checked against golden.c's pattern, and a version 0 volume refused (E_BADFS: OODOS 2.0 reads format version 1); a read-write script (folders, paths, seeks, truncation, append, rename and
 * move, attribute items, LOCKED, a full volume, the errors); a seeded sequence of the model test's operations
 * (a fixed seed; OODOS_SEED picks another); (DS2) a read into a buffer that crosses a bank refused; handles closed and volumes
 * synced at a program's end; a card change (E_CHANGED, then
 * a remount); write-protect (a read-only mount, and the card's switch); and a reset during writes, the volume as the
 * card holds it then accepted by fsck; (oodos#254) card_128mb, the card of 128 MB mkcard.py makes, booted, its free
 * clusters counted, and a file written near its end read back. Nothing incidental is pinned: the codes are os.h's, the numbers the script's.
 */

#include "kernel_rig.h"
#include "fs_rig.h"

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
    const char *const VOLUMES[] = {"CAT.IMG", "FILES.IMG", "EMPTY.IMG", "V0.IMG", "WORK.IMG", "SMALL.IMG"};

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

    /// The script on the host: the six images in memory, as on the card; the log, and each image after.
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
mount OLD V0.IMG ro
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
        CHECK(m.said(" KB at 04:0000; the file calls ($03) are on\r\n"));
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

// (DS1, hw/future/d2-switch.md) The header's version is 6 ((2.14, oodos#40) 4 until kf_ofree and the record's 94
// bytes; (2.17, oodos#264) 5 until the record's 114), its data bank (+14, DBR for the C) a bank of its pages; the kernel loads that and nothing else. Each wrong header on the card in place of the built one's: refused, and
// said, and the boot goes on with no file calls.
TEST(oofs_bin_s_header_is_version_6_with_its_data_bank_and_the_kernel_refuses_any_other)
{
    const std::vector<uint8_t> card = read_file(CARD3);
    REQUIRE(!card.empty());
    const std::vector<uint8_t> bin = fat_file(card, "OOFS.BIN");
    REQUIRE(bin.size() >= 512);
    auto u16 = [](const uint8_t *p) { return static_cast<unsigned>(p[0] | p[1] << 8); };
    CHECK(std::memcmp(bin.data(), "OOFS", 4) == 0);
    CHECK(u16(&bin[6]) == 6);                                                // the version
    CHECK(u16(&bin[14]) >= 4 && (u16(&bin[14]) - 4) * 256 < u16(&bin[10])); // the data bank, within its pages (bank 4 up)
    // The image's first sector on the card (mkcard.py puts each file on a sector's start).
    size_t at = 0;
    while (at + 512 <= card.size() && !std::equal(bin.begin(), bin.begin() + 512, card.begin() + at))
        at += 512;
    REQUIRE(at + 512 <= card.size());

    const unsigned pages = u16(&bin[10]);
    const struct
    {
        unsigned offset, value;
        const char *what;
    } bad[] = {
        {6, 3, "a version 3 header (before the data bank)"},
        {6, 4, "a version 4 header (before kf_ofree and the record's 94 bytes)"},
        {6, 5, "a version 5 header (before the record's 114 bytes, OODOS 2.17's threads)"},
        {6, 7, "a later version"},
        {14, 3, "a data bank below the image (TERM.BIN's bank, from 2.11)"},
        {14, 4 + (pages + 255) / 256, "a data bank past its pages"},
        {14, 0x0103, "a data bank's high byte not 0"},
    };
    for (const auto &b : bad)
    {
        std::printf("  %s\n", b.what);
        std::vector<uint8_t> bytes = card;
        bytes[at + b.offset] = static_cast<uint8_t>(b.value);
        bytes[at + b.offset + 1] = static_cast<uint8_t>(b.value >> 8);
        Boot m(std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card"));
        CHECK(m.until("Files: OOFS.BIN isn't an image this kernel loads: no file calls\r\n"));
        CHECK(!m.said("the file calls ($03) are on"));
    }
}

// (DS3, hw/future/d2-switch.md; the owner's guard) OOFS.BIN is entered on its own direct page: ofs_enter sets D to
// ofs_dp, a pool page, as oocc's doc asks of an entry (DS2b). The compiled C keeps r4-r7 at D+$10-$1F across calls,
// where the kernel's page (OS_DP) holds the console's state; today's C uses only r0-r3, which the kernel's page keeps
// as scratch, so the suite's results wouldn't show D left the kernel's. A file call typed at the shell, stopped at
// fs_call's first instruction (OOFS.BIN's label): D is ofs_dp's page.
TEST(oofs_bin_is_entered_on_its_own_direct_page_not_the_kernels)
{
    Fs m;
    const uint32_t entry = sym(symbols(OOFS_SYM), "_fs_call");
    const auto dp = m.rig.label_long("ofs_dp");
    REQUIRE(dp.has_value());
    const uint16_t page = m.word(*dp), OS_DP = 0xF900; // (kernel.inc's)
    CHECK(page != 0);
    CHECK(page != OS_DP);
    command(m, "dir SYSTEM:/");
    REQUIRE(m.rig.break_at_long(entry, ms(2000)));
    const auto &r = m.rig.regs816();
    std::printf("  D %04X at fs_call, ofs_dp %04X\n", r.d, page);
    CHECK(r.d == page);
    CHECK(r.d != OS_DP);
    REQUIRE(prompt(m));
}

// ---- reading ---------------------------------------------------------------------------------------------------

TEST(oofs_golden_images_read_the_same_on_the_oo2_as_on_the_host_and_their_files_hold_golden_cs_bytes)
{
    Fs m;
    const std::string log = both(m, GOLDEN, {}, "golden");
    // What golden.c put there, checked here, not only the same on both.
    CHECK(has(log, "mount CAT CAT.IMG ro: e=0 vol=0"));
    CHECK(has(log, "mount OLD V0.IMG ro: " + e(E_BADFS))); // format version 0: OODOS 2.0 reads version 1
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
    for (const char *v : {"CAT.IMG", "FILES.IMG", "EMPTY.IMG", "V0.IMG"})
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

TEST(a_folder_whose_whole_path_would_pass_511_characters_is_refused_by_mkdir_cd_and_a_folders_rename)
{
    // (OODOS 2.16, oodos#228) WORK:/D and seven levels of 60-character names below it, each made and gone into by a
    // relative path: a current folder of 434 characters. A folder of a 76-character name there has a whole path of
    // 511, OODOS's limit; one of 77 would be 512.
    auto name = [](const std::string &head, size_t n) { return head + std::string(n - head.size(), 'x'); };
    const std::string a = name("A", 76), b = name("B", 77), c = name("C", 77), c2 = name("C", 76), f = name("F", 77);
    std::string script = "mount WORK WORK.IMG\nmkdir WORK:/D\nmkdir WORK:/R\n"
                         "open 1 wc WORK:/F.TXT\nclose 1\ncd WORK:/D\n";
    size_t at = std::string("WORK:/D").size();
    std::string last;
    for (unsigned i = 1; i <= 7; ++i)
    {
        last = name("Level" + std::to_string(i) + "_", 60);
        script += "mkdir " + last + "\ncd " + last + "\n";
        at += 1 + last.size();
    }
    REQUIRE(at + 1 + a.size() == 511);
    script += "mkdir " + a + "\nmkdir " + b + "\ncd " + a + "\ninfo .\ncd ..\n";
    // A folder renamed into a whole path past 511 is refused as MKDIR is; one of 511 is not. A file's is not checked.
    script += "mv WORK:/R " + c + "\nmv WORK:/R " + c2 + "\nmv WORK:/F.TXT " + f + "\n";
    // A folder above renamed longer is not refused for what is in it: the folder of 511 is 512 now, and CD refuses
    // it, the current folder kept.
    script += "mv WORK:/D WORK:/DD\ncd " + a + "\ninfo .\ncd WORK:/\numount WORK\n";
    Fs m;
    const std::string log = both(m, script, {"WORK.IMG"}, "deep");
    CHECK(has(log, "mkdir " + a + ": e=0"));
    CHECK(has(log, "mkdir " + b + ": " + e(E_BADNAME)));
    // The line after each cd is its "info .": the current folder, the one gone into, then the one kept.
    auto after = [&log](const std::string &line) {
        const size_t p = log.find(line), q = p == std::string::npos ? p : log.find('\n', p);
        return q == std::string::npos ? std::string() : log.substr(q + 1, log.find('\n', q + 1) - q - 1);
    };
    const std::string gone = after("cd " + a + ": e=0"), kept = after("cd " + a + ": " + e(E_BADNAME));
    CHECK(gone.rfind("info .: e=0 ", 0) == 0);
    CHECK(has(gone + "\n", "name=" + a));
    CHECK(kept.rfind("info .: e=0 ", 0) == 0);
    CHECK(has(kept + "\n", "name=" + last));
    CHECK(has(log, "mv WORK:/R " + c + ": " + e(E_BADNAME)));
    CHECK(has(log, "mv WORK:/R " + c2 + ": e=0"));
    CHECK(has(log, "mv WORK:/F.TXT " + f + ": e=0"));
    CHECK(has(log, "mv WORK:/D WORK:/DD: e=0"));
    CHECK(has(log, "umount WORK: e=0"));
}

TEST(a_seeded_sequence_of_the_model_tests_operations_gives_the_same_results_and_volume_as_the_host)
{
    const unsigned seed = oodos_test::seed(20261218u);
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

// (DS2, hw/future/d2-switch.md, section 5) A block may not cross a bank (the Programmer's Guide, frozen at 2.0): an
// FS_READ whose buffer does, 32 bytes from 16 before a bank's end in a MEM_ALLOC'd block, is refused, E_BADARG, and
// writes none of them. fs.c's crosses() is the check; a build in which it never says "crosses" (its guard missing
// under a compiler: DS1's trap) reads the 32 bytes.
TEST(a_read_into_a_buffer_that_crosses_a_bank_is_e_badarg_and_writes_nothing)
{
    Fs m;
    const std::string log = m.run("mount FILES FILES.IMG ro\nopen 1 r FILES:/Big.bin\nxread 1\ncheck 1 32 6\nclose 1\n"
                                  "umount FILES\n");
    CHECK(has(log, "xread 1: e=0 " + e(E_BADARG) + " changed=0 e=0"));
    CHECK(has(log, "check 1 32 6: e=0 done=32 bad=0")); // (the handle's position unmoved: golden.c's first 32 bytes)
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

TEST(a_card_change_is_found_by_calls_liboofs_could_answer_from_what_it_remembers)
{
    Fs m;
    m.start("mount WORK WORK.IMG\nopen 1 rwc WORK:/kept\nwrite 1 600 1\nsync\nseek 1 0 set\nread 1 10\nhinfo 1\n"
            "info WORK:/kept\nkey\ninfo WORK:/kept\nhinfo 1\nread 1 10\nclose 1\n");
    REQUIRE(m.rig.wait_for("fstest: key\r\n", ms(600000)));
    m.change();
    m.rig.type("k");
    const std::string log = m.finish();
    CHECK(has(log, "info WORK:/kept: " + e(E_CHANGED)));
    CHECK(has(log, "hinfo 1: " + e(E_CHANGED)));
    CHECK(has(log, "read 1 10: " + e(E_CHANGED) + " done=0 hash=0"));
}

TEST(a_handle_reads_what_another_wrote_or_cut_between_its_reads)
{
    Fs m;
    const std::string log = m.run("mount WORK WORK.IMG\nopen 1 rwc WORK:/two\nopen 2 r WORK:/two\n"
                                  "write 1 700 1\ncheck 2 700 1\nseek 2 0 set\ncheck 2 100 1\n"
                                  "seek 1 0 set\nwrite 1 5000 2\nseek 2 0 set\ncheck 2 4000 2\n"
                                  "trunc 1 4500\ncheck 2 1000 2\ntrunc 1 0\nread 2 10\nseek 1 0 set\n"
                                  "write 1 3000 3\nseek 2 0 set\ncheck 2 3001 3\nclose 1\nclose 2\numount WORK\n");
    for (const char *l : {"check 2 700 1: e=0 done=700 bad=0", "check 2 100 1: e=0 done=100 bad=0",
                          "check 2 4000 2: e=0 done=4000 bad=0", "check 2 1000 2: e=0 done=500 bad=0",
                          "read 2 10: e=0 done=0 hash=0", "check 2 3001 3: e=0 done=3000 bad=0", "umount WORK: e=0"})
        CHECK(has(log, l));
    CHECK(fsck(m.image("WORK.IMG"), "two") == 0);
}

// ---- (OODOS 2.16, oodos issue 254) a card of 128 MB ----------------------------------------------------------------

namespace
{
    /// What a FAT16 card's boot sector and FAT say (tools/mkcard.py's card: a superfloppy, one FAT16 volume).
    struct FatCard
    {
        uint32_t total = 0, data = 0, clusters = 0, free = 0, used = 0; // sectors; clusters; the root's files' clusters
        unsigned total16 = 0, fat_sectors = 0, spc = 0;
        bool fats_same = false, fat16 = false;
        std::map<std::string, unsigned> first; // each root file's first cluster, by its 11-byte name

        explicit FatCard(const std::vector<uint8_t> &c)
        {
            auto u16 = [&](size_t at) { return static_cast<unsigned>(c[at] | c[at + 1] << 8); };
            auto u32 = [&](size_t at) { return static_cast<uint32_t>(u16(at) | u16(at + 2) << 16); };
            REQUIRE(c.size() >= 512 && u16(11) == 512 && c[510] == 0x55 && c[511] == 0xAA);
            spc = c[13];
            total16 = u16(19);
            total = total16 ? total16 : u32(32);
            fat_sectors = u16(22);
            const unsigned reserved = u16(14), fats = c[16], roots = u16(17);
            fat16 = std::memcmp(&c[54], "FAT16   ", 8) == 0;
            const size_t fat = static_cast<size_t>(reserved) * 512, root = fat + static_cast<size_t>(fats) * fat_sectors * 512;
            data = static_cast<uint32_t>(root / 512 + roots * 32 / 512);
            REQUIRE(spc > 0 && total > data);
            clusters = (total - data) / spc;
            REQUIRE(c.size() >= static_cast<size_t>(total) * 512 && fats == 2);
            fats_same = std::equal(c.begin() + static_cast<std::ptrdiff_t>(fat),
                                   c.begin() + static_cast<std::ptrdiff_t>(fat + fat_sectors * 512),
                                   c.begin() + static_cast<std::ptrdiff_t>(fat + fat_sectors * 512));
            for (uint32_t k = 2; k < clusters + 2; ++k)
                free += u16(fat + k * 2) == 0;
            for (unsigned i = 0; i < roots; ++i)
            {
                const size_t e = root + i * 32;
                if (c[e] == 0)
                    break;
                if (c[e] == 0xE5 || c[e + 11] & 0x08) // deleted, the volume's label
                    continue;
                first[std::string(reinterpret_cast<const char *>(&c[e]), 11)] = u16(e + 26);
                used += (u32(e + 28) + spc * 512 - 1) / (spc * 512);
            }
        }
    };
} // namespace

// (oodos issue 254) The card mkcard.py makes is 128 MB, 32,768 clusters of 4 KB, still FAT16, its sectors in the boot
// sector's 32-bit field, its data area on a 4 KB boundary: it boots to the shell; the kernel says the card's sectors
// (its 32-bit count from the card's IDENTIFY, sd.s's sd_ident), the same as the boot sector's 32-bit total; the
// free clusters are what mkcard leaves (the card's less its files'), and stay so; and a file written in WORK.IMG,
// which lies past cluster 28,000 (its sectors past 65,535: PAD.BIN before it), reads back the same after a card
// change, on the OO-2 and on the host from the card's bytes. Guards a FAT16 path that assumes a small card: a 16-bit
// sector count, the FAT's size, the free count, a cluster's or a sector's number past 16 bits.
TEST(card_128mb)
{
    const std::string CARD128 = OODOS_CARD128;
    const std::vector<uint8_t> image = read_file(CARD128);
    REQUIRE(!image.empty());
    const FatCard before(image);
    CHECK(before.fat16);
    CHECK(before.spc == 8);
    CHECK(before.clusters >= 32768);
    CHECK(before.clusters <= 65524);                           // FAT16's last
    CHECK(before.total16 == 0);                                // over 65,535 sectors: the 32-bit field
    CHECK(static_cast<uint64_t>(before.total) * 512 == image.size());
    CHECK(before.fat_sectors == (before.clusters + 2 + 255) / 256); // two bytes a cluster, two entries reserved
    CHECK(before.fats_same);
    CHECK(before.data % 8 == 0);                               // the data area on a 4 KB boundary
    CHECK(before.free == before.clusters - before.used);       // what mkcard leaves: the card's clusters less the files'
    std::printf("  the card: %u sectors, %u clusters, a FAT of %u sectors, data from sector %u, %u clusters (%u KB) free\n",
                before.total, before.clusters, before.fat_sectors, before.data, before.free, before.free * 4);
    const auto work = before.first.find("WORK    IMG");
    REQUIRE(work != before.first.end());
    const uint64_t work_sector = before.data + static_cast<uint64_t>(work->second - 2) * before.spc;
    CHECK(work->second > 4200);
    CHECK(work_sector > 65535);
    std::printf("  WORK.IMG from cluster %u, sector %llu\n", work->second, static_cast<unsigned long long>(work_sector));

    Fs m(CARD128);
    std::printf("  at the shell's prompt after %llu cycles (at %u Hz)\n", static_cast<unsigned long long>(m.rig.cycles()),
                m.rig.cpu_hz());
    char line[80];
    std::snprintf(line, sizeof line, "SD card: %u sectors; units 0", before.total);
    CHECK(m.out.find(line) != std::string::npos);
    m.start("mount W WORK.IMG\nopen 1 rwc W:/far\nwrite 1 65536 3\nclose 1\numount W\nkey\nmount W WORK.IMG\n"
            "open 1 r W:/far\ncheck 1 65536 3\nclose 1\numount W\n");
    REQUIRE(m.rig.wait_for("fstest: key\r\n", ms(600000)));
    m.change(); // (what is read next comes from the card, not the cache)
    m.rig.type("k");
    const std::string log = m.finish();
    CHECK(has(log, "write 1 65536 3: e=0 done=65536"));
    CHECK(has(log, "umount W: e=0"));
    CHECK(log.find("mount W WORK.IMG: e=0 vol=") != std::string::npos);
    CHECK(has(log, "check 1 65536 3: e=0 done=65536 bad=0"));

    // The card's bytes: the FAT as mkcard left it (the card writes a file's own clusters, never the FAT), and WORK.IMG
    // where the FAT says, holding the file.
    const FatCard after(m.media->bytes());
    CHECK(after.free == before.free);
    CHECK(after.fats_same);
    const std::vector<uint8_t> w = m.image("WORK.IMG");
    CHECK(fsck(w, "card128") == 0);
    const Host h("mount WORK WORK.IMG\nopen 1 r WORK:/far\ncheck 1 65536 3\nclose 1\numount WORK\n", {{"WORK.IMG", w}});
    CHECK(has(h.log, "check 1 65536 3: e=0 done=65536 bad=0"));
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
    const unsigned seed = oodos_test::seed(20261218u);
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
        m.rig.run_for(ms(step)); // (time is the subject: seeded random instants)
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
