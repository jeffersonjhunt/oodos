/**
 * @file test_oo2_run.cpp
 * @brief OODOS 2.x's S7 on the emulator (hw/future/s7-loader.md): .816 programs loaded from an OOFS volume, run by
 * another program (PROC_RUN) and by ^R (START.816), with their command lines, their exit codes, and every byte they
 * held freed at their end, a fault's too.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card (card4.img): BOOT.BIN, OOFS.BIN and APPS.IMG, an OOFS volume that progs/mkapps.py made by mkfs.oofs and
 * oofs cp, holding ASM.816 (ca65 and ld65) and TWO.816 (vbcc and vlink), each made by tools/mk816.py from its
 * linker's output, and the bad ones. LAUNCH.BIN (progs/launch.c, an S4 program at $020000, started by ^R) runs them
 * by a script written into its ln_script, as a shell would. The programs' lines are their own: what they were given
 * and what their pointers reached, never an address the allocator chose. S4's programs are test_oo2_call's.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string CARD4 = OODOS_CARD4, LAUNCH = OODOS_LAUNCH_BIN, LAUNCH_SYM = OODOS_LAUNCH_SYM;
    constexpr uint32_t BASE = 0x020000;
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8, K_PROCS = 8;
    const std::string DONE = "launch: done\r\n", ENDED = "OODOS: program 2 ended, exit code 0\r\n";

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

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The kit booted from card4.img to the idle loop.
    struct Apps : Boot
    {
        Apps() : Boot(make()) { REQUIRE(until(IDLE)); }
        static std::shared_ptr<ooe::emu::MemoryMedia> make()
        {
            std::vector<uint8_t> bytes = read_file(CARD4);
            if (bytes.empty())
                std::printf("  no card at %s\n", CARD4.c_str());
            REQUIRE(!bytes.empty());
            return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
        }

        uint32_t label(const std::string &name) const
        {
            const auto a = rig.label_long(name);
            if (!a)
                std::printf("  no label %s\n", name.c_str());
            REQUIRE(a.has_value());
            return *a;
        }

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
        /// Every program's ID (2 to K_PROCS) holds nothing.
        bool none_held() const
        {
            bool ok = true;
            for (uint8_t id = 2; id <= K_PROCS; ++id)
                if (const unsigned n = held(id))
                {
                    std::printf("  ID %u still holds %u pages\n", id, n);
                    ok = false;
                }
            return ok;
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
            return at == std::string::npos ? "" : o.substr(at);
        }

        /// LAUNCH.BIN at $020000 with `script`, started by ^R: what was said until it ended.
        std::string launch(const std::string &script, unsigned limit_ms = 120000)
        {
            const std::vector<uint8_t> img = read_file(LAUNCH);
            REQUIRE(!img.empty());
            rig.write_physical(BASE, img);
            const auto syms = symbols(LAUNCH_SYM);
            const auto at = syms.find("_ln_script");
            REQUIRE(at != syms.end());
            std::vector<uint8_t> s(script.begin(), script.end());
            s.push_back(0);
            REQUIRE(s.size() <= 2048);
            rig.write_physical(at->second, s);
            out.clear();
            rig.take_output();
            rig.type("\x12");
            const bool ended = rig.wait_for(ENDED, ms(limit_ms));
            out += rig.take_output();
            if (!ended)
                std::printf("  the launcher didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            return out;
        }
        /// APPS.IMG mounted (by a launcher that does only that), and ^T's memory line then: what each later run
        /// must leave.
        std::string mounted()
        {
            const std::string o = launch("mount APPS APPS.IMG\n");
            REQUIRE(has(o, "mount: error 0"));
            const std::string m = memory_line();
            REQUIRE(!m.empty());
            return m;
        }
    };

    /// The lines in order, each after the one before.
    bool in_order(const std::string &o, const std::vector<std::string> &lines)
    {
        size_t at = 0;
        for (const std::string &l : lines)
        {
            const size_t f = o.find(l + "\r\n", at);
            if (f == std::string::npos)
            {
                std::printf("  no line \"%s\" (in order) in:\n%s\n", l.c_str(), o.c_str());
                return false;
            }
            at = f + l.size();
        }
        return true;
    }
} // namespace

// ---- programs from a path ------------------------------------------------------------------------------------------

TEST(an_assembly_and_a_c_program_run_from_a_path_with_their_command_lines_across_banks)
{
    Apps m;
    const std::string before = m.mounted();
    const std::string o = m.launch("cd APPS:/BIN\n"
                                   "run APPS:/BIN/ASM.816 hello there\n"
                                   "run TWO.816 exit 9\n");
    CHECK(in_order(o, {
                          "cd: error 0",
                          // ca65 and ld65: two code segments, data on a bank of its own reached by the data bank
                          // and through 24-bit pointers in it, its counter in data, its BSS zeroed.
                          "asm: args [hello there]",
                          "asm: far 1 one",
                          "asm: far 2 two",
                          "run: code 3 how 0",
                          // vbcc and vlink: the same, and function pointers in data to both code segments.
                          "two: args [exit 9]",
                          "two: id 3",
                          "two: parent 2",
                          "two: cwd APPS:/BIN",
                          "two: words alpha gamma two",
                          "two: far_add 42",
                          "two: near_twice 42",
                          "two: far_count 41",
                          "two: far_count again 42",
                          "two: bss 0",
                          "two: banks code/code2 differ, code/data differ, code2/data differ",
                          "run: code 9 how 0",
                      }));
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

TEST(a_program_runs_another_and_gets_its_exit_code)
{
    Apps m;
    const std::string before = m.mounted();
    // Relative to the current volume and folder, which the child takes from its parent.
    const std::string o = m.launch("cd APPS:/BIN\n"
                                   "run TWO.816 run /BIN/ASM.816 x7\n"
                                   "run TWO.816 nest 3\n"
                                   "run APPS:/BIN/TOOL tool\n");
    CHECK(in_order(o, {
                          "two: args [run /BIN/ASM.816 x7]",
                          "asm: args [x7]",
                          "two: child code 7",
                          "two: child how 0",
                          "run: code 6 how 0",
                          // Four deep: each a new ID, its parent's ID the one that ran it.
                          "two: args [nest 3]", "two: id 3", "two: parent 2", "two: depth 3",
                          "two: args [nest 2]", "two: id 4", "two: parent 3", "two: depth 2",
                          "two: args [nest 1]", "two: id 5", "two: parent 4", "two: depth 1",
                          "two: args [nest 0]", "two: id 6", "two: parent 5", "two: depth 0", "two: deepest",
                          "two: nested code 0", "two: nested code 1", "two: nested code 2",
                          "run: code 3 how 0",
                          // A bundle: its COMMAND.816.
                          "asm: args [tool]",
                          "run: code 3 how 0",
                      }));
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

// ---- refusals --------------------------------------------------------------------------------------------------

TEST(bad_files_are_refused_with_a_code_and_take_nothing)
{
    Apps m;
    const std::string before = m.mounted();
    const std::string longline(256, 'a');
    const std::string o = m.launch("run APPS:/BAD/MAGIC.816\n"
                                   "run APPS:/BAD/VERSION.816\n"
                                   "run APPS:/BAD/BIGSEG.816\n"
                                   "run APPS:/BAD/RELOC.816\n"
                                   "run APPS:/BAD/SHORT.816\n"
                                   "run APPS:/BIN/NONE.816\n"
                                   "run APPS:/BIN/PLAIN\n"
                                   "run APPS:/BIN/ASM.816 " + longline + "\n"
                                   "run APPS:/BIN/ASM.816 " + longline.substr(1) + "\n");
    const unsigned E_BADARG = 2, E_NOTFOUND = 4, E_ISDIR = 16, E_BADPROG = 21;
    const std::string bad = "run: error " + std::to_string(E_BADPROG);
    CHECK(in_order(o, {bad, bad, bad, bad, bad,                    // magic, version, a segment over a bank,
                                                                   // a relocation past its segment, cut short
                       "run: error " + std::to_string(E_NOTFOUND), // no such file
                       "run: error " + std::to_string(E_ISDIR),    // a folder that isn't a bundle
                       "run: error " + std::to_string(E_BADARG),   // a command line over PROC_ARGMAX
                       "run: code 3 how 0"}));                     //   and one of PROC_ARGMAX runs
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

// ---- a program's end ------------------------------------------------------------------------------------------

TEST(a_fault_or_break_in_a_child_ends_it_alone_and_frees_what_it_held)
{
    Apps m;
    const std::string before = m.mounted();
    {
        const std::string o = m.launch("run APPS:/BIN/ASM.816 b\nsay after\n");
        CHECK(in_order(o, {"asm: args [b]", "run: code 8 how 2", "after"})); // E_FAULT, PW_FAULT
        CHECK(o.find("ended by BRK") == std::string::npos);                  // the parent's to say, not the kernel's
    }
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
    {
        const std::vector<uint8_t> img = read_file(LAUNCH);
        m.rig.write_physical(BASE, img);
        const auto syms = symbols(LAUNCH_SYM);
        const std::string s = "run APPS:/BIN/ASM.816 s\nsay after\n";
        std::vector<uint8_t> b(s.begin(), s.end());
        b.push_back(0);
        m.rig.write_physical(syms.at("_ln_script"), b);
        m.rig.take_output();
        m.out.clear();
        m.rig.type("\x12");
        REQUIRE(m.until("asm: far 2 two\r\n"));
        m.rig.run_for(ms(50)); // spinning in its own code
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until(ENDED));
        CHECK(in_order(m.out, {"run: code 7 how 1", "after"})); // E_BREAK, PW_BREAK: the launcher went on
    }
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

// ---- ^R -----------------------------------------------------------------------------------------------------------

TEST(ctrl_r_with_no_oo2p_image_runs_start_816_on_the_first_volume)
{
    Apps m;
    m.rig.type("\x12"); // nothing mounted
    REQUIRE(m.until("can't be run: error 4\r\n"));
    const std::string before = m.mounted();
    m.rig.write_physical(BASE, std::vector<uint8_t>(16, 0)); // no OO2P header
    m.out.clear();
    m.rig.take_output();
    m.rig.type("\x12");
    REQUIRE(m.until("OODOS: program 2 ended, exit code 3\r\n"));
    CHECK(in_order(m.out, {"asm: args []", "asm: far 1 one", "asm: far 2 two"}));
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
