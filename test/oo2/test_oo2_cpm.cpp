/**
 * @file test_oo2_cpm.cpp
 * @brief OODOS 2.x's S9 on the emulator (hw/future/s9-cpm.md): CP/M images mounted by user area, through
 * progs/fstest.c's scripts and the shell's MOUNT; each script run on the OO-2 and on the host and the two compared,
 * then what the OO-2 wrote read by cpmtools.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The images are cpmtools's (cpm/make_images.sh, in Docker): one of each format oodos's diskdefs names and cpmtools's
 * apple-do, two blank ones to fill, one no format is the size of, and 1.x's test cards' CP/M images (test/sd's
 * .sparse files, oodos's own; ooe-6502's fixtures aren't used). cpmcard.img holds them in its FAT root, with the
 * shell and FSTEST.
 *
 * Each script runs on the OO-2 (FSTEST, run by the shell, as test_oo2_fs.cpp's) and on the host (the same fs.c and
 * cpm.c, oo2_fs_host, over the same images in memory): the logs must be the same line for line and every image the
 * script wrote the same byte for byte. Then cpmtools reads what the OO-2 wrote (cpm/check.py, in Docker): fsck.cpm
 * must find it clean, and cpmls and cpmcp must see the files the OO-2 listed, with the lengths and the bytes it read.
 * The clock is LOST, as in test_oo2_fs.cpp, so the OO-2 stamps nothing and its images compare with the host's; the
 * dates a script sets are its own. Nothing incidental is pinned: the codes are os.h's, the numbers the scripts'.
 */

#include "kernel_rig.h"
#include "fs_rig.h"

#include "host_kio.h"
#include "os.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string CPMCARD = OODOS_CPMCARD, IMAGES = OODOS_CPM_IMAGES, ROOT = OODOS_ROOT, SCRATCH = OODOS_SCRATCH;
    /// Each image's format, as cpmtools names it.
    const std::map<std::string, std::string> FORMAT = {
        {"C8M.IMG", "oodos-8m"},   {"C32M.IMG", "oodos-32m"},  {"CRAM.IMG", "oodos-ram"}, {"APPLE.DSK", "apple-do"},
        {"APPLEX.DSK", "apple-do"}, {"BLANKA.DSK", "apple-do"}, {"BLANKR.IMG", "oodos-ram"}, {"A1X.IMG", "oodos-8m"},
        {"B1X.IMG", "oodos-8m"},   {"CPM1X.DSK", "apple-do"},  {"RAM1X.IMG", "oodos-ram"}};

    using Images = std::map<std::string, std::vector<uint8_t>>;

    std::vector<uint8_t> original(const std::string &name)
    {
        std::vector<uint8_t> b = read_file(IMAGES + "/" + name);
        if (b.empty())
            std::printf("  no image %s\n", name.c_str());
        REQUIRE(!b.empty());
        return b;
    }

    /// The script on the host, over the images named (cpmimg's, or `given`): the log, and each image after.
    struct Host
    {
        std::string log;
        Images images;

        Host(const std::string &script, const std::vector<std::string> &names, const Images &given = {})
        {
            hk_reset();
            for (const std::string &n : names)
            {
                const auto it = given.find(n);
                const std::vector<uint8_t> img = it != given.end() ? it->second : original(n);
                hk_add(n.c_str(), img.data(), img.size(), 0);
            }
            hk_begin();
            std::vector<char> buf(script.begin(), script.end());
            buf.push_back(0);
            std::vector<char> out(1 << 20);
            fst_run(buf.data(), out.data(), out.size());
            hk_end();
            log = out.data();
            for (const std::string &n : names)
            {
                size_t k = 0;
                const uint8_t *d = hk_data(n.c_str(), &k);
                images[n].assign(d, d + k);
            }
        }
    };

    /// The script on both, the logs compared and the images it names compared byte for byte: the OO-2's log, and
    /// the images as the OO-2 left them on the card.
    std::string both(Fs &m, const std::string &script, const std::vector<std::string> &names, Images *after = nullptr)
    {
        const std::string oo2 = m.run(script);
        const Host h(script, names);
        CHECK(same_log(oo2, h.log));
        for (const std::string &n : names)
        {
            const std::vector<uint8_t> a = m.image(n);
            const bool same = a == h.images.at(n);
            if (!same)
                std::printf("  %s: the OO-2's and the host's differ\n", n.c_str());
            CHECK(same);
            if (after)
                (*after)[n] = a;
        }
        return oo2;
    }

    /// What cpmtools makes of a file (check.py's line).
    struct Seen
    {
        unsigned long len = 0, hash = 0;
        std::string attr, upd, cre;
    };
    /// cpmtools's report on images: each one's fsck.cpm status, and its files, "IMAGE USER NAME".
    struct Report
    {
        std::map<std::string, int> fsck;
        std::map<std::string, Seen> files;
        std::string log;
    };

    /// check.py run by cpmtools (in Docker) on the images.
    Report cpmtools(const Images &images, const std::string &tag)
    {
        const std::string dir = SCRATCH + "/" + tag, out = dir + "/out";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        std::string list, args;
        for (const auto &[name, bytes] : images)
        {
            std::ofstream(dir + "/" + name, std::ios::binary)
                .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            list += name + " " + FORMAT.at(name) + "\n";
            args += " " + dir + "/" + name;
        }
        std::ofstream(dir + "/list.txt") << list;
        const std::string cmd = "sh " + ROOT + "/tools/toolchain/build.sh cpmtools " + out + " " + ROOT +
                                "/test/oo2/cpm/check.py " + dir + "/list.txt" + args + " > " + dir + "/docker.log 2>&1";
        const int st = std::system(cmd.c_str());
        Report r;
        {
            std::ifstream f(out + "/run.log");
            r.log = std::string(std::istreambuf_iterator<char>(f), {});
        }
        if (st != 0)
        {
            std::ifstream f(dir + "/docker.log");
            std::printf("  cpmtools didn't run (%s):\n%s\n", cmd.c_str(),
                        std::string(std::istreambuf_iterator<char>(f), {}).c_str());
        }
        REQUIRE(st == 0);
        std::ifstream f(out + "/report.txt");
        std::string line;
        while (std::getline(f, line))
        {
            std::istringstream w(line);
            std::string kind, img;
            w >> kind >> img;
            auto val = [](const std::string &kv) { return kv.substr(kv.find('=') + 1); };
            if (kind == "image")
            {
                std::string fs;
                w >> fs;
                r.fsck[img] = std::atoi(val(fs).c_str());
                if (r.fsck[img] != 0)
                    std::printf("  fsck.cpm %s: exit %d; cpmtools said:\n%s\n", img.c_str(), r.fsck[img],
                                r.log.c_str());
            }
            else if (kind == "file")
            {
                std::string user, name, len, hash, attr, upd, cre;
                w >> user >> name >> len >> hash >> attr >> upd >> cre;
                Seen s;
                s.len = std::strtoul(val(len).c_str(), nullptr, 10);
                s.hash = std::strtoul(val(hash).c_str(), nullptr, 10);
                s.attr = val(attr);
                s.upd = val(upd);
                s.cre = val(cre);
                r.files[img + " " + user + " " + name] = s;
            }
        }
        return r;
    }

    /// The files fstest's "tree VOL:/" listed in the log: name, then its flags, length and hash.
    struct Listed
    {
        unsigned long flags = 0, len = 0, hash = 0;
    };
    std::map<std::string, Listed> tree_of(const std::string &log, const std::string &vol)
    {
        std::map<std::string, Listed> t;
        const std::string head = "tree " + vol + ":/:\n", pre = vol + ":/";
        size_t at = log.find(head);
        if (at == std::string::npos)
        {
            std::printf("  no \"tree %s:/\" in the log\n", vol.c_str());
            return t;
        }
        std::istringstream in(log.substr(at + head.size()));
        std::string line;
        auto field = [&](const std::string &l, const std::string &k) {
            const size_t p = l.find(" " + k + "=");
            return p == std::string::npos ? 0UL : std::strtoul(l.c_str() + p + k.size() + 2, nullptr, 10);
        };
        while (std::getline(in, line) && line.compare(0, pre.size(), pre) == 0)
        {
            const std::string name = line.substr(pre.size(), line.find(' ') - pre.size());
            t[name] = {field(line, "flags"), field(line, "len"), field(line, "hash")};
        }
        return t;
    }

    /// cpmtools sees in user `user` of `img` the files, lengths and bytes the OO-2 listed in `vol`, and no others. An
    /// empty listing agrees when cpmtools sees no files there either (a seed can leave a user empty); a missing one
    /// doesn't (tree_of says so).
    bool agree(const Report &r, const std::string &img, unsigned user, const std::string &log, const std::string &vol)
    {
        const auto t = tree_of(log, vol);
        bool ok = log.find("tree " + vol + ":/:\n") != std::string::npos;
        size_t n = 0;
        const std::string pre = img + " " + std::to_string(user) + " ";
        for (const auto &[k, s] : r.files)
            if (k.compare(0, pre.size(), pre) == 0)
            {
                ++n;
                const auto it = t.find(k.substr(pre.size()));
                if (it == t.end())
                {
                    std::printf("  cpmtools sees %s; the OO-2 didn't list it\n", k.c_str());
                    ok = false;
                }
                else if (it->second.len != s.len || it->second.hash != s.hash)
                {
                    std::printf("  %s: the OO-2 len=%lu hash=%lu, cpmtools len=%lu hash=%lu\n", k.c_str(),
                                it->second.len, it->second.hash, s.len, s.hash);
                    ok = false;
                }
            }
        if (n != t.size())
        {
            std::printf("  %s user %u: the OO-2 listed %zu files, cpmtools sees %zu\n", img.c_str(), user, t.size(), n);
            ok = false;
        }
        return ok;
    }

    /// cpmtools's word on one file.
    Seen seen(const Report &r, const std::string &key)
    {
        const auto it = r.files.find(key);
        if (it == r.files.end())
            std::printf("  cpmtools doesn't see %s\n", key.c_str());
        REQUIRE(it != r.files.end());
        return it->second;
    }

    /// fstest's hash (h = 33h + b, 16 bits) of the bytes of 1.x's pattern (make_card.sh: byte i is
    /// ((i >> 7) * 31 + i * 7 + seed) & 0xFF).
    unsigned long hash_1x(unsigned long n, unsigned seed)
    {
        uint16_t h = 0;
        for (unsigned long i = 0; i < n; ++i)
            h = static_cast<uint16_t>(h * 33u + static_cast<uint8_t>((i >> 7) * 31 + i * 7 + seed));
        return h;
    }

    /// FAT's packed date, as fstest's "dates" says it.
    unsigned long fat(unsigned y, unsigned mo, unsigned d, unsigned h, unsigned mi)
    {
        return static_cast<unsigned long>(y - 1980) << 25 | mo << 21 | d << 16 | h << 11 | mi << 5;
    }

    // The images' files as make_images.sh made them (name, length, seed), read and checked against the pattern.
    const std::string READ = R"(cpm A C8M.IMG 0
cpm U3 C8M.IMG 3
cpm B C32M.IMG 0
cpm Z C32M.IMG 15
cpm R CRAM.IMG 0
cpm P APPLE.DSK 0
cpm P2 APPLE.DSK 2
vols
tree A:/
tree U3:/
tree B:/
tree Z:/
tree R:/
tree P:/
tree P2:/
ls A:/
open 1 r A:/BIG.BIN
check 1 300000 4
seek 1 123456 set
check 1 50000 4
seek 1 299990 set
read 1 100
close 1
open 1 r A:/P127.BIN
check 1 127 1
close 1
open 1 r A:/P128.BIN
check 1 128 2
close 1
open 1 r A:/p129.bin
check 1 129 3
close 1
open 1 r U3:/SMALL.BIN
check 1 300 7
close 1
open 1 r B:/A.BIN
check 1 70000 8
close 1
open 1 r R:/R.BIN
check 1 5000 9
close 1
open 1 r P:/P.BIN
check 1 20000 10
seek 1 17000 set
check 1 3000 10
close 1
open 1 r P2:/S.BIN
check 1 300 11
close 1
info A:/hello.txt
info A:/SMALL.BIN
info A:/
dates A:/HELLO.TXT
fget A:/HELLO.TXT
fget A:/P129.BIN
fget A:/P127.BIN
alist A:/P129.BIN
umount A
umount U3
umount B
umount Z
umount R
umount P
umount P2
vols
)";
}

TEST(cpmtools_images_of_each_format_read_as_cpmtools_reads_them_by_user_area_on_the_oo2_and_the_host)
{
    Fs m(CPMCARD);
    const std::vector<std::string> names = {"C8M.IMG", "C32M.IMG", "CRAM.IMG", "APPLE.DSK"};
    Images after;
    const std::string log = both(m, READ, names, &after);
    for (const char *l : {"check 1 300000 4: e=0 done=300000 bad=0", "check 1 50000 4: e=0 done=50000 bad=0",
                          "check 1 127 1: e=0 done=127 bad=0", "check 1 128 2: e=0 done=128 bad=0",
                          "check 1 129 3: e=0 done=129 bad=0", "check 1 300 7: e=0 done=300 bad=0",
                          "check 1 70000 8: e=0 done=70000 bad=0", "check 1 5000 9: e=0 done=5000 bad=0",
                          "check 1 20000 10: e=0 done=20000 bad=0", "check 1 3000 10: e=0 done=3000 bad=0",
                          "check 1 300 11: e=0 done=300 bad=0"})
        CHECK(has(log, l));
    CHECK(log.find("read 1 100: e=0 done=10 ") != std::string::npos); // the exact length: 10 bytes past 299,990
    // The attributes: R/O is LOCKED, SYS SYSTEM, ARC ARCHIVED; f1'-f4' the CPMF item, there while one is set.
    const auto a = tree_of(log, "A");
    REQUIRE(a.count("HELLO.TXT") && a.count("P127.BIN") && a.count("P128.BIN") && a.count("EMPTY.DAT"));
    CHECK(a.at("HELLO.TXT").flags == FSF_LOCKED);
    CHECK(a.at("P127.BIN").flags == FSF_SYSTEM);
    CHECK(a.at("P128.BIN").flags == FSF_ARCHIVED);
    CHECK(a.at("HELLO.TXT").len == 12);
    CHECK(a.at("EMPTY.DAT").len == 0);
    CHECK(has(log, "fget A:/HELLO.TXT: e=0 bits=1"));
    CHECK(has(log, "fget A:/P129.BIN: e=0 bits=5"));
    CHECK(has(log, "fget A:/P127.BIN: " + e(E_NOTFOUND)));
    CHECK(has(log, "alist A:/P129.BIN: CPMF vlen=1 end " + e(E_NOTFOUND)));
    // A user's area holds its own files only; a name is found in any case.
    CHECK(has(log, "info A:/SMALL.BIN: " + e(E_NOTFOUND)));
    CHECK(tree_of(log, "U3").size() == 2);
    CHECK(log.find("info A:/hello.txt: e=0") != std::string::npos);
    // HELLO.TXT's update stamp, cpmcp -p's from its mtime, is its modified date.
    const size_t d = log.find("dates A:/HELLO.TXT: e=0");
    REQUIRE(d != std::string::npos);
    CHECK(log.find(" m=" + std::to_string(fat(2024, 5, 6, 7, 8)), d) < log.find('\n', d));
    // Nothing read was written: each image as cpmtools made it.
    for (const std::string &n : names)
        CHECK(after.at(n) == original(n));
    // And cpmtools sees the files the OO-2 listed, with the same lengths and bytes.
    const Report r = cpmtools(after, "read");
    for (const std::string &n : names)
        CHECK(r.fsck.at(n) == 0);
    CHECK(agree(r, "C8M.IMG", 0, log, "A"));
    CHECK(agree(r, "C8M.IMG", 3, log, "U3"));
    CHECK(agree(r, "C32M.IMG", 0, log, "B"));
    CHECK(agree(r, "C32M.IMG", 15, log, "Z"));
    CHECK(agree(r, "CRAM.IMG", 0, log, "R"));
    CHECK(agree(r, "APPLE.DSK", 0, log, "P"));
    CHECK(agree(r, "APPLE.DSK", 2, log, "P2"));
}

namespace
{
    /// A write script for volume V (FMT's image): files made, written, grown with a gap, cut, renamed and deleted,
    /// their attributes and dates set, and what a CP/M volume can't do refused.
    std::string writes(const std::string &img, bool stamps)
    {
        std::string s = "cpm V " + img + " 0\n" + R"(open 1 rwc V:/NEW.BIN
write 1 50000 21
close 1
open 1 rwc V:/ZERO.DAT
close 1
open 1 rwc V:/ONE.TXT
write 1 1 22
close 1
open 1 rwc V:/R127
write 1 127 23
close 1
open 1 rwc V:/r128.x
write 1 128 24
close 1
open 1 rwc V:/R129
write 1 129 25
close 1
open 1 rwc V:/GAP.BIN
seek 1 20000 set
write 1 100 26
seek 1 0 set
read 1 20000
close 1
open 1 rwc V:/CUT.BIN
write 1 40000 27
trunc 1 16385
seek 1 0 end
write 1 1000 27
trunc 1 30000
hinfo 1
close 1
open 1 rwa V:/ONE.TXT
write 1 300 22
close 1
open 1 rwcx V:/ONE.TXT
mv V:/ZERO.DAT V:/RENAMED.DAT
mv V:/R129 V:/R127
mv V:/R129 V:/folder/R129
mv V:/R129 V:/A-LONG-NAME.TEXT
rm V:/R128.X
mkdir V:/DIR
open 1 rwc V:/DIR/X
open 1 rwc V:/a-long-name.text
open 1 rwc V:/TWO.DOTS.X
flags V:/R129 4
flags V:/R127 33
flags V:/ONE.TXT 2
fset V:/NEW.BIN 10
fget V:/NEW.BIN
aset V:/NEW.BIN TEST hello
open 1 rw V:/R127
rm V:/R127
)";
        if (stamps)
            s += "set V:/NEW.BIN 4 0 " + std::to_string(fat(2025, 3, 4, 5, 6)) + " 0\n" + "set V:/NEW.BIN 2 " +
                 std::to_string(fat(2023, 1, 2, 3, 4)) + " 0 0\n";
        s += "set V:/NEW.BIN 8 0 0 " + std::to_string(fat(2022, 1, 1, 0, 0)) + "\nset V:/NEW.BIN 16 0 0 0\n";
        s += R"(dates V:/NEW.BIN
open 1 r V:/NEW.BIN
check 1 50000 21
close 1
open 1 r V:/CUT.BIN
check 1 16385 27
read 1 20000
close 1
tree V:/
vols
umount V
)";
        return s;
    }
}

TEST(files_written_renamed_and_deleted_on_each_format_are_the_hosts_and_cpmtools_reads_them_and_fsck_finds_them_clean)
{
    for (const auto &[img, stamps] : std::vector<std::pair<std::string, bool>>{
             {"C8M.IMG", true}, {"C32M.IMG", true}, {"CRAM.IMG", true}, {"APPLE.DSK", false}})
    {
        std::printf("  %s\n", img.c_str());
        Fs m(CPMCARD);
        Images after;
        const std::string log = both(m, writes(img, stamps), {img}, &after);
        CHECK(has(log, "check 1 50000 21: e=0 done=50000 bad=0"));
        CHECK(has(log, "check 1 16385 27: e=0 done=16385 bad=0"));
        CHECK(has(log, "mv V:/R129 V:/R127: " + e(E_EXISTS)));
        CHECK(has(log, "mv V:/R129 V:/folder/R129: " + e(E_NOTFOUND)));
        CHECK(has(log, "mv V:/R129 V:/A-LONG-NAME.TEXT: " + e(E_BADNAME)));
        CHECK(has(log, "open 1 rwcx V:/ONE.TXT: " + e(E_EXISTS)));
        CHECK(has(log, "mkdir V:/DIR: " + e(E_UNSUPP)));
        CHECK(has(log, "open 1 rwc V:/DIR/X: " + e(E_NOTFOUND)));
        CHECK(has(log, "open 1 rwc V:/a-long-name.text: " + e(E_BADNAME)));
        CHECK(has(log, "open 1 rwc V:/TWO.DOTS.X: " + e(E_BADNAME)));
        CHECK(has(log, "flags V:/ONE.TXT 2: " + e(E_UNSUPP)));
        CHECK(has(log, "aset V:/NEW.BIN TEST hello: " + e(E_UNSUPP)));
        CHECK(has(log, "fget V:/NEW.BIN: e=0 bits=10"));
        CHECK(has(log, "open 1 rw V:/R127: " + e(E_WPROT))); // R/O: LOCKED
        CHECK(has(log, "rm V:/R127: " + e(E_WPROT)));
        CHECK(has(log, "set V:/NEW.BIN 16 0 0 0: " + e(E_UNSUPP)));
        CHECK(has(log, "set V:/NEW.BIN 8 0 0 " + std::to_string(fat(2022, 1, 1, 0, 0)) + ": " + e(E_UNSUPP)));
        // The length is exact, past a record's end or not; the gap reads as zeros.
        const auto t = tree_of(log, "V");
        REQUIRE(t.count("ONE.TXT") && t.count("R127") && t.count("R129") && t.count("GAP.BIN") && t.count("CUT.BIN"));
        CHECK(t.at("ONE.TXT").len == 301);
        CHECK(t.at("R127").len == 127);
        CHECK(t.at("R129").len == 129);
        CHECK(t.at("GAP.BIN").len == 20100);
        CHECK(t.at("CUT.BIN").len == 30000);
        CHECK(t.count("RENAMED.DAT") == 1);
        CHECK(t.count("ZERO.DAT") == 0);
        CHECK(t.count("R128.X") == 0);
        CHECK(log.find("read 1 20000: e=0 done=20000 hash=0") != std::string::npos);  // GAP.BIN's zeros
        CHECK(log.find("read 1 20000: e=0 done=13615 ") != std::string::npos);       // CUT.BIN past 16,385
        // cpmtools: clean, the same files, and the attributes and dates set.
        const Report r = cpmtools(after, "write-" + img);
        CHECK(r.fsck.at(img) == 0);
        CHECK(agree(r, img, 0, log, "V"));
        CHECK(seen(r, img + " 0 R127").attr == "RA");
        CHECK(seen(r, img + " 0 R129").attr == "S");
        CHECK(seen(r, img + " 0 NEW.BIN").attr == "24");
        if (stamps)
        {
            CHECK(seen(r, img + " 0 NEW.BIN").upd == "03/04/25_05:06");
            CHECK(seen(r, img + " 0 NEW.BIN").cre == "01/02/23_03:04");
            const size_t d = log.find("dates V:/NEW.BIN: e=0");
            REQUIRE(d != std::string::npos);
            CHECK(log.substr(d, log.find('\n', d) - d) ==
                  "dates V:/NEW.BIN: e=0 c=" + std::to_string(fat(2023, 1, 2, 3, 4)) +
                      " m=" + std::to_string(fat(2025, 3, 4, 5, 6)) + " a=0");
        }
        else
            CHECK(has(log, "set V:/NEW.BIN 8 0 0 " + std::to_string(fat(2022, 1, 1, 0, 0)) + ": " + e(E_UNSUPP)));
    }
}

TEST(the_archive_flag_is_cleared_by_a_write_and_the_files_cpmtools_made_keep_their_bytes_beside_the_oo2s)
{
    const std::string script = R"(cpm A C8M.IMG 0
open 1 rwa A:/P128.BIN
write 1 10 2
close 1
open 1 rw A:/P127.BIN
seek 1 0 end
write 1 5000 1
close 1
open 1 rw A:/BIG.BIN
trunc 1 100000
close 1
open 1 rwc A:/BIG2.BIN
write 1 300000 31
seek 1 150000 set
check 1 150000 31
close 1
rm A:/EMPTY.DAT
tree A:/
umount A
)";
    Fs m(CPMCARD);
    Images after;
    const std::string log = both(m, script, {"C8M.IMG"}, &after);
    CHECK(has(log, "check 1 150000 31: e=0 done=150000 bad=0"));
    const Report r = cpmtools(after, "keep");
    CHECK(r.fsck.at("C8M.IMG") == 0);
    CHECK(agree(r, "C8M.IMG", 0, log, "A"));
    CHECK(seen(r, "C8M.IMG 0 P128.BIN").attr == "-");     // ARC cleared by the write
    CHECK(seen(r, "C8M.IMG 0 P128.BIN").len == 138);
    CHECK(seen(r, "C8M.IMG 0 P127.BIN").len == 5127);
    CHECK(seen(r, "C8M.IMG 0 BIG.BIN").len == 100000);
    CHECK(seen(r, "C8M.IMG 0 BIG2.BIN").len == 300000);
    CHECK(seen(r, "C8M.IMG 0 HELLO.TXT").upd == "05/06/24_07:08"); // untouched: its stamps kept
    CHECK(seen(r, "C8M.IMG 3 SMALL.BIN").len == 300);              // another user's, untouched
}

TEST(two_user_areas_of_one_image_mount_at_once_and_share_its_directory_and_its_space)
{
    const std::string script = R"(cpm A C8M.IMG 0
cpm B C8M.IMG 3
cpm C C8M.IMG 3
cpm D C8M.IMG 5 oodos-ram
mount E C8M.IMG
cpm F C8M.IMG 5 oodos-8m
cpm G C8M.IMG 16
cpm A2 C8M.IMG 1
open 1 rwc A:/SHARED.TXT
write 1 1000 31
close 1
open 1 rwc B:/SHARED.TXT
write 1 2000 32
close 1
open 1 rwc F:/F5.BIN
write 1 70000 33
close 1
ls A:/
ls B:/
ls F:/
open 1 r A:/SHARED.TXT
check 1 1000 31
close 1
open 2 r B:/SHARED.TXT
check 2 2000 32
close 2
vols
open 3 r B:/SMALL.BIN
umount B
close 3
umount B
open 1 r F:/F5.BIN
check 1 70000 33
close 1
umount A
umount F
umount A2
vols
)";
    Fs m(CPMCARD);
    Images after;
    const std::string log = both(m, script, {"C8M.IMG"}, &after);
    CHECK(has(log, "cpm C C8M.IMG 3: " + e(E_BUSY)));      // a user area mounted once
    CHECK(has(log, "cpm D C8M.IMG 5 oodos-ram: " + e(E_BUSY)));
    CHECK(has(log, "mount E C8M.IMG: " + e(E_BUSY)));      // not OOFS and CP/M at once
    CHECK(has(log, "cpm G C8M.IMG 16: " + e(E_BADARG)));
    CHECK(has(log, "check 1 1000 31: e=0 done=1000 bad=0"));
    CHECK(has(log, "check 2 2000 32: e=0 done=2000 bad=0"));
    CHECK(has(log, "check 1 70000 33: e=0 done=70000 bad=0"));
    CHECK(has(log, "umount B: " + e(E_BUSY)));              // a file open on it
    // One directory, one allocation: every mount of the image says the same free space.
    const size_t v = log.find("vols:");
    REQUIRE(v != std::string::npos);
    std::istringstream in(log.substr(v));
    std::string line, free;
    unsigned mounts = 0;
    std::getline(in, line);
    while (std::getline(in, line) && line.compare(0, 4, " end") != 0)
    {
        const size_t at = line.find(" free=");
        const std::string f = line.substr(at, line.find(' ', at + 1) - at);
        if (free.empty())
            free = f;
        CHECK(f == free);
        ++mounts;
    }
    CHECK(mounts == 4);
    const Report r = cpmtools(after, "users");
    CHECK(r.fsck.at("C8M.IMG") == 0);
    CHECK(seen(r, "C8M.IMG 0 SHARED.TXT").len == 1000);
    CHECK(seen(r, "C8M.IMG 3 SHARED.TXT").len == 2000);
    CHECK(seen(r, "C8M.IMG 5 F5.BIN").len == 70000);
}

TEST(a_full_disk_and_a_full_directory_are_e_nospace_with_what_fitted_kept_and_fsck_clean)
{
    std::string script = R"(cpm R BLANKR.IMG 0
open 1 rwc R:/FILL.BIN
write 1 200000 41
hinfo 1
close 1
open 1 rwc R:/MORE.BIN
write 1 10 1
close 1
open 1 r R:/FILL.BIN
seek 1 0 end
close 1
cpm D BLANKA.DSK 0
)";
    for (unsigned i = 0; i < 65; ++i)
        script += "open 1 rwc D:/F" + std::to_string(i) + "\nclose 1\n";
    script += R"(open 1 rw D:/F0
write 1 10000 42
close 1
open 1 rw D:/F1
write 1 20000 43
close 1
tree D:/
rm R:/FILL.BIN
open 1 rwc R:/AFTER.BIN
write 1 50000 44
close 1
tree R:/
umount R
umount D
)";
    Fs m(CPMCARD);
    Images after;
    const std::string log = both(m, script, {"BLANKR.IMG", "BLANKA.DSK"}, &after);
    // oodos-ram: 64 blocks of 2 KB, 4 the directory's: 122,880 bytes for files.
    CHECK(has(log, "write 1 200000 41: " + e(E_NOSPACE) + " done=122880"));
    CHECK(has(log, "write 1 10 1: " + e(E_NOSPACE) + " done=0"));
    // apple-do: 64 entries, no SFCBs: 64 files, the 65th refused; a file's second entry refused too, its first
    // 16 KB kept.
    CHECK(has(log, "open 1 rwc D:/F63: e=0"));
    CHECK(has(log, "open 1 rwc D:/F64: " + e(E_NOSPACE)));
    CHECK(has(log, "write 1 10000 42: e=0 done=10000"));
    CHECK(has(log, "write 1 20000 43: " + e(E_NOSPACE) + " done=16384"));
    CHECK(has(log, "write 1 50000 44: e=0 done=50000"));
    const Report r = cpmtools(after, "full");
    CHECK(r.fsck.at("BLANKR.IMG") == 0);
    CHECK(r.fsck.at("BLANKA.DSK") == 0);
    CHECK(agree(r, "BLANKA.DSK", 0, log, "D"));
    CHECK(agree(r, "BLANKR.IMG", 0, log, "R"));
    CHECK(tree_of(log, "D").size() == 64);
}

TEST(the_format_is_found_by_the_images_size_and_a_named_one_overrides_it)
{
    const std::string script = R"(cpm O ODD1X.DSK 0
cpm X APPLEX.DSK 0
cpm X APPLEX.DSK 0 apple-do
open 1 r X:/P.BIN
check 1 20000 10
close 1
vols
umount X
cpm Y C8M.IMG 0 oodos-32m
cpm Y C8M.IMG 0 nosuch
cpm Y C8M.IMG 0 OODOS-8M
umount Y
)";
    Fs m(CPMCARD);
    const std::string log = both(m, script, {"ODD1X.DSK", "APPLEX.DSK", "C8M.IMG"});
    CHECK(has(log, "cpm O ODD1X.DSK 0: " + e(E_BADFS)));     // 281 sectors: no format
    CHECK(has(log, "cpm X APPLEX.DSK 0: " + e(E_BADFS)));
    CHECK(log.find("cpm X APPLEX.DSK 0 apple-do: e=0") != std::string::npos);
    CHECK(has(log, "check 1 20000 10: e=0 done=20000 bad=0"));
    CHECK(log.find("user=0 format=apple-do") != std::string::npos);
    CHECK(has(log, "cpm Y C8M.IMG 0 oodos-32m: " + e(E_BADFS))); // the image short of the format named
    CHECK(has(log, "cpm Y C8M.IMG 0 nosuch: " + e(E_BADARG)));
    CHECK(log.find("cpm Y C8M.IMG 0 OODOS-8M: e=0") != std::string::npos);
}

TEST(one_x_test_cards_images_read_with_their_files_bytes_and_written_as_cpmtools_reads_them)
{
    const std::string script = R"(cpm A A1X.IMG 0
cpm A3 A1X.IMG 3
cpm B B1X.IMG 0
cpm C CPM1X.DSK 0
cpm C2 CPM1X.DSK 2
cpm R RAM1X.IMG 0
vols
tree A:/
tree A3:/
tree C:/
tree C2:/
ls B:/
ls R:/
open 1 rwc B:/FROM2.TXT
write 1 3000 51
close 1
open 1 rwc C:/NEW.BIN
write 1 5000 52
close 1
rm C:/README.TXT
mv C2:/SMALL.BIN C2:/SMALL2.BIN
open 1 rwc A3:/ADDED.BIN
write 1 40000 53
close 1
open 1 rwc R:/RAM.TXT
write 1 700 54
close 1
tree B:/
tree C:/
tree C2:/
tree A3:/
tree R:/
umount A
umount A3
umount B
umount C
umount C2
umount R
)";
    Fs m(CPMCARD);
    const std::vector<std::string> names = {"A1X.IMG", "B1X.IMG", "CPM1X.DSK", "RAM1X.IMG"};
    Images after;
    const std::string log = both(m, script, names, &after);
    // 1.x's files, by 1.x's pattern (make_card.sh): their bytes as 1.x's tests wrote them.
    const auto a = tree_of(log, "A"), a3 = tree_of(log, "A3");
    REQUIRE(a.count("PATTERN.BIN") && a3.count("SMALL.BIN"));
    CHECK(a.at("PATTERN.BIN").len == 36864);
    CHECK(a.at("PATTERN.BIN").hash == hash_1x(36864, 1));
    CHECK(a3.at("SMALL.BIN").len == 384);
    CHECK(a3.at("SMALL.BIN").hash == hash_1x(384, 3));
    CHECK(a.count("OODOS.SYS") == 1);
    CHECK(a.at("HELLO.COM").flags == FSF_SYSTEM);
    const size_t c = log.find("tree C:/:\n");
    REQUIRE(c != std::string::npos);
    CHECK(log.find("C:/PATTERN.BIN kind=2 flags=0 attr=0 len=20000 read=20000 hash=" +
                   std::to_string(hash_1x(20000, 5))) != std::string::npos);
    CHECK(log.find("C2:/SMALL.BIN kind=2 flags=0 attr=0 len=300 read=300 hash=" + std::to_string(hash_1x(300, 7))) !=
          std::string::npos);
    // The originals as cpmtools reads them, and what the OO-2 wrote.
    const Report before = cpmtools({{"A1X.IMG", original("A1X.IMG")}}, "one-x-before");
    CHECK(agree(before, "A1X.IMG", 0, log, "A"));
    const Report r = cpmtools(after, "one-x");
    for (const std::string &n : names)
        CHECK(r.fsck.at(n) == 0);
    // ("tree X:/" twice in the log: tree_of reads the first, so these are the second, after the writes.)
    const std::string tail = log.substr(log.find("rm C:/README.TXT"));
    CHECK(tree_of(tail, "C2").count("SMALL2.BIN") == 1);
    CHECK(tree_of(tail, "C").count("README.TXT") == 0);
    CHECK(agree(r, "B1X.IMG", 0, tail, "B"));
    CHECK(agree(r, "CPM1X.DSK", 0, tail, "C"));
    CHECK(agree(r, "CPM1X.DSK", 2, tail, "C2"));
    CHECK(agree(r, "A1X.IMG", 3, tail, "A3"));
    CHECK(agree(r, "RAM1X.IMG", 0, tail, "R"));
}

TEST(a_seeded_sequence_of_writes_on_two_users_and_two_formats_gives_the_hosts_images_and_fsck_finds_them_clean)
{
    unsigned seed = std::random_device{}();
    if (const char *s = std::getenv("OODOS_SEED"))
        seed = static_cast<unsigned>(std::strtoul(s, nullptr, 10));
    std::printf("  seed %u (OODOS_SEED to repeat it)\n", seed);
    std::mt19937 g(seed);
    auto r = [&](unsigned n) { return static_cast<unsigned>(g() % n); };
    const char *const vols[] = {"A:/", "B:/", "P:/"};
    const char *const names[] = {"ONE", "TWO.BIN", "THREE.TXT", "FOUR.X"};
    std::ostringstream s;
    s << "cpm A C8M.IMG 0\ncpm B C8M.IMG 7\ncpm P APPLE.DSK 0\n";
    for (unsigned i = 0; i < 60; ++i)
    {
        const std::string f = std::string(vols[r(3)]) + names[r(4)];
        switch (r(6))
        {
        case 0:
        case 1:
            s << "open 1 rwc " << f << "\nseek 1 " << r(40000) << " set\nwrite 1 " << 1 + r(30000) << " " << r(50)
              << "\nclose 1\n";
            break;
        case 2:
            s << "open 1 rw " << f << "\ntrunc 1 " << r(50000) << "\nclose 1\n";
            break;
        case 3:
            s << "rm " << f << "\n";
            break;
        case 4:
            s << "mv " << f << " " << f.substr(0, 3) << names[r(4)] << "\n";
            break;
        default:
            s << "open 1 r " << f << "\nseek 1 " << r(30000) << " set\nread 1 " << r(20000) << "\nclose 1\n";
            break;
        }
    }
    s << "tree A:/\ntree B:/\ntree P:/\numount A\numount B\numount P\n";
    Fs m(CPMCARD);
    Images after;
    const std::string log = both(m, s.str(), {"C8M.IMG", "APPLE.DSK"}, &after);
    const Report rep = cpmtools(after, "model");
    CHECK(rep.fsck.at("C8M.IMG") == 0);
    CHECK(rep.fsck.at("APPLE.DSK") == 0);
    CHECK(agree(rep, "C8M.IMG", 0, log, "A"));
    CHECK(agree(rep, "C8M.IMG", 7, log, "B"));
    CHECK(agree(rep, "APPLE.DSK", 0, log, "P"));
}

TEST(the_shell_mounts_a_cpm_image_by_user_and_format_lists_it_and_refuses_what_it_cant_do)
{
    Fs m(CPMCARD);
    auto line = [&](const std::string &l) {
        command(m, l);
        REQUIRE(prompt(m));
        return m.out;
    };
    auto says = [&](const std::string &o, const std::string &text) {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    };
    CHECK(says(line("MOUNT A: C8M.IMG"), "A: mounted (C8M.IMG, CP/M user 0, oodos-8m)"));
    CHECK(says(line("MOUNT B: C8M.IMG -U:3"), "B: mounted (C8M.IMG, CP/M user 3, oodos-8m)"));
    CHECK(says(line("MOUNT C: APPLEX.DSK -F:apple-do -RO"),
               "C: mounted (APPLEX.DSK, CP/M user 0, apple-do, read-only)"));
    CHECK(says(line("MOUNT X: A1X.IMG"), "X: mounted (A1X.IMG, CP/M user 0, oodos-8m)"));
    std::string o = line("MOUNT");
    CHECK(says(o, "; CP/M user 3, oodos-8m"));
    CHECK(says(o, "; CP/M user 0, apple-do; read-only"));
    CHECK(says(o, "\"EIGHTM\""));
    CHECK(says(line("DIR A:"), "HELLO.TXT"));
    CHECK(says(line("TYPE A:/HELLO.TXT"), "hello world"));
    CHECK(says(line("DIR B:"), "U3.TXT"));
    // Tab on a CP/M volume (the shell 4): its names as the directory holds them, in capitals, matched in any case.
    CHECK(says(line("TYPE A:/hel\t"), "HELLO.TXT \r\nhello world"));
    CHECK(says(line("MKDIR A:/SUB"), "the volume can't do that"));
    line("COPY SYSTEM:/System/Startup A:/STARTUP.TXT");
    CHECK(says(line("TYPE A:/STARTUP.TXT"), "Startup"));
    // No program runs from a CP/M volume (D4): 1.x's are 8080 code, and a .816 copied there is a file to copy back.
    line("COPY SYSTEM:/System/Commands/FSTEST.816 A:/FSTEST.816");
    CHECK(says(line("A:/FSTEST.816"), "A:/FSTEST.816: the volume can't do that"));
    CHECK(says(line("MOUNT D: ODD1X.DSK"), "MOUNT: ODD1X.DSK: not an OOFS or CP/M volume OODOS reads"));
    CHECK(says(line("MOUNT D: CRAM.IMG -U:16"), "MOUNT: -U:16? (a user area is 0-15)"));
    CHECK(says(line("MOUNT D: CRAM.IMG -F:nosuch"), "MOUNT: CRAM.IMG: an argument is out of range"));
    CHECK(says(line("MOUNT D: CRAM.IMG -X"), "MOUNT: -X? (-RO, -U:n, -F:format, or -D alone)"));
    CHECK(says(line("MOUNT E: C8M.IMG -U:3"), "MOUNT: C8M.IMG: in use"));
    line("MOUNT B: -D");
    o = line("MOUNT");
    CHECK(o.find("B:") == std::string::npos);
    CHECK(says(o, "A:"));
    line("MOUNT A: -D");
    line("MOUNT C: -D");
    line("MOUNT X: -D");
    // What the shell wrote, cpmtools reads.
    const Report r = cpmtools({{"C8M.IMG", m.image("C8M.IMG")}}, "shell");
    CHECK(r.fsck.at("C8M.IMG") == 0);
    CHECK(r.files.count("C8M.IMG 0 STARTUP.TXT") == 1);
}

// The switches in either case; and a word starting with '/' is never one, as a path starts so: the '/' forms, deprecated
// in 2.5, are removed in 2.7 (the shell 7; the owner, 2026-12-10: hw/future/freeze-2.0.md, Deprecations). A "/RO" after
// the file is an unknown word, and "/D" in the file's place is a file's path: to mount as a name that is mounted, "the
// name is taken", and the volume stays.
TEST(the_shell_mounts_by_the_dash_switches_in_either_case_and_a_word_starting_with_a_slash_is_never_a_switch)
{
    Fs m(CPMCARD);
    auto line = [&](const std::string &l) {
        command(m, l);
        REQUIRE(prompt(m));
        return m.out;
    };
    auto says = [&](const std::string &o, const std::string &text) {
        const bool got = o.find(text) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return got;
    };
    CHECK(says(line("MOUNT C: APPLEX.DSK -f:apple-do -ro"),
               "C: mounted (APPLEX.DSK, CP/M user 0, apple-do, read-only)"));
    CHECK(says(line("MKDIR C:/SUB"), "the volume can't do that"));
    CHECK(says(line("MOUNT B: C8M.IMG -u:3"), "B: mounted (C8M.IMG, CP/M user 3, oodos-8m)"));
    CHECK(says(line("DIR B:"), "U3.TXT"));
    // The '/' forms: each refused, nothing mounted or unmounted.
    CHECK(says(line("MOUNT X: A1X.IMG -u:0 /RO"), "MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)"));
    CHECK(says(line("MOUNT X: A1X.IMG /U:3"), "MOUNT: /U:3? (-RO, -U:n, -F:format, or -D alone)"));
    CHECK(says(line("MOUNT X: A1X.IMG /F:oodos-8m"), "MOUNT: /F:oodos-8m? (-RO, -U:n, -F:format, or -D alone)"));
    CHECK(says(line("MOUNT B: /D"), "MOUNT: /D: the name is taken")); // (a file to mount as B:, which is)
    CHECK(says(line("MOUNT Y: /D"), "MOUNT: /D: not found"));
    std::string o = line("MOUNT");
    CHECK(o.find("X:") == std::string::npos);
    CHECK(says(o, "B:"));
    line("MOUNT B: -D");
    line("MOUNT C: -d");
    o = line("MOUNT");
    CHECK(o.find("B:") == std::string::npos);
    CHECK(o.find("C:") == std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
