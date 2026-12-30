/**
 * @file test_oo2_run.cpp
 * @brief OODOS 2.x's S7 on the emulator (hw/future/s7-loader.md): .816 programs loaded from an OOFS volume, run by
 * another program (PROC_RUN), with their command lines, their exit codes, and every byte they
 * held freed at their end, a fault's too.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card (progcard.img): the kernel, OOFS.BIN, SYSTEM.OOF and APPS.IMG, an OOFS volume that progs/mkapps.py made by
 * mkfs.oofs and oofs cp, holding ASM.816 (oocc's ca65 and ld65, whose ld65 writes it), TWO.816 (oocc's C, its ld65
 * writing it too), and the bad ones. LAUNCH.816 (progs/launch.c), which the shell runs, runs them by a
 * script written into its ln_script once it has said where that is (build 9: until then an S4 program at $020000,
 * started by a debugging kernel's ^R). So the shell is ID 2, LAUNCH 3, and what LAUNCH runs 4 on. The programs'
 * lines are their own: what they were given and what their pointers reached, never an address the allocator chose.
 * S4's programs are test_oo2_call's; the shell runs programs by name in test_oo2_shell.
 *
 * (P2, hw/future/sched.md) Each program has a kernel stack, and a parent's PROC_RUN is a start and a wait: the trace
 * ring shows the parent switched out to its child and back as the child ends; every stack's guard (the lowest word
 * of each program's stack and each kernel stack, kernel.inc's K_GUARD) is whole after each case, in every record
 * still taken (the kernel's and the shell's: the children's were checked as they left, or their exit codes would be
 * E_FAULT's); and the memory each case leaves, kernel stacks and all, is what it found.
 */

#include "kernel_rig.h"

#include <array>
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
    const std::string PROGCARD = OODOS_PROGCARD;
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8, K_PROCS = 64;
    // (P2) kernel.inc's: the record's fields, the guard, the trace ring's entries and why a switch was made.
    constexpr unsigned PR_STATE = 3, PR_STACK = 6, PR_KSTK = 52, K_TRACE_N = 64, K_TRACE_SIZE = 8;
    constexpr uint16_t K_GUARD = 0xA55A;
    constexpr uint8_t TR_WAIT = 1, TR_END = 2;
    const std::string DONE = "launch: done\r\n";

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The kit booted from progcard.img to the shell's prompt.
    struct Apps : Boot
    {
        Apps() : Boot(card_media(PROGCARD)) { REQUIRE(prompt(*this)); }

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
        /// Every program's ID but the shells' holds nothing: 3 to K_PROCS - 1 ((2.13, oodos#95) K_PROCS, the last,
        /// COM1's shell's; the main screen's is 2).
        bool none_held() const
        {
            bool ok = true;
            for (uint8_t id = 3; id < K_PROCS; ++id)
                if (const unsigned n = held(id))
                {
                    std::printf("  ID %u still holds %u pages\n", id, n);
                    ok = false;
                }
            return ok;
        }

        /// (P2) Every record taken has both its guards whole: its stack's lowest word and its kernel stack's.
        bool guards_intact() const
        {
            bool ok = true;
            for (unsigned id = 1; id <= K_PROCS; ++id)
            {
                const uint32_t r = record(*this, id);
                if (rig.peek_physical(r + PR_STATE) == 0)
                    continue;
                for (unsigned f : {PR_STACK, PR_KSTK})
                    if (const uint16_t g = word(word(r + f)); g != K_GUARD)
                    {
                        std::printf("  ID %u's %s guard at %04X is %04X\n", id,
                                    f == PR_STACK ? "stack's" : "kernel stack's", word(r + f), g);
                        ok = false;
                    }
            }
            return ok;
        }

        /// (P2) A switch as the trace ring holds it.
        struct Switch
        {
            uint8_t from, to, why, cpu;
            uint32_t tick;
        };
        /// The trace ring's entries, oldest first (those never written left out).
        std::vector<Switch> trace() const
        {
            std::vector<Switch> v;
            const uint32_t t = label("k_trace");
            const unsigned next = word(label("k_tri"));
            for (unsigned i = 0; i < K_TRACE_N; ++i)
            {
                const uint32_t e = t + ((next + i) % K_TRACE_N) * K_TRACE_SIZE;
                if (rig.peek_physical(e + 2) == 0)
                    continue;
                v.push_back({rig.peek_physical(e), rig.peek_physical(e + 1), rig.peek_physical(e + 2),
                             rig.peek_physical(e + 3), static_cast<uint32_t>(word(e + 4) | word(e + 6) << 16)});
            }
            return v;
        }

        /// ^T's memory line (the line alone: the shell redraws its prompt after it).
        std::string memory_line()
        {
            rig.take_output();
            rig.type("\x14");
            if (!rig.wait_for(" bytes free\r\n", ms(2000)))
                return "";
            const std::string o = rig.take_output();
            const size_t at = o.find("Memory: ");
            const std::string l = at == std::string::npos ? "" : o.substr(at, o.find("\r\n", at) - at);
            return l;
        }

        /// LAUNCH run by the shell, `script` written where it says, a key to go on: what was said until it ended
        /// and the shell's prompt came again.
        std::string launch(const std::string &script, unsigned limit_ms = 120000)
        {
            begin(script);
            const bool ended = until(DONE, limit_ms);
            if (!ended)
                std::printf("  the launcher didn't end; it said:\n%s\n", out.c_str());
            REQUIRE(ended);
            REQUIRE(prompt(*this));
            return out;
        }
        /// LAUNCH run, `script` written, the key typed: back as it runs.
        void begin(const std::string &script)
        {
            const auto at = start_at(*this, "LAUNCH", "launch");
            REQUIRE(at.count("script"));
            std::vector<uint8_t> s(script.begin(), script.end());
            s.push_back(0);
            REQUIRE(s.size() <= 2048);
            rig.write_physical(at.at("script"), s);
            if (main_screen)
                REQUIRE(rig.type_usb("G"));
            else
                rig.type("g");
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
                                   "run TWO.816 exit 9\n"
                                   "run PLAIN/MANY.816 many\n");
    CHECK(in_order(o, {
                          "cd: error 0",
                          // ca65 and ld65: two code segments, data on a bank of its own reached by the data bank
                          // and through 24-bit pointers in it, its counter in data, its BSS zeroed.
                          "asm: args [hello there]",
                          "asm: far 1 one",
                          "asm: far 2 two",
                          "run: code 3 how 0",
                          // C: two code segments, function pointers in data to both, its counter in data, its BSS
                          // zeroed. (DS3, d2-switch.md section 4) Its banks compared are said, not checked: oocc's
                          // o816 bank-aligns no segment smaller than a bank, so the loader places TWO's segments as
                          // the allocator chooses;
                          // ASM.816 above keeps code and data on banks of their own.
                          "two: args [exit 9]",
                          "two: id 4",
                          "two: parent 3",
                          "two: cwd APPS:/BIN",
                          "two: words alpha gamma two",
                          "two: far_add 42",
                          "two: near_twice 42",
                          "two: far_count 41",
                          "two: far_count again 42",
                          "two: bss 0",
                          "run: code 9 how 0",
                          // ASM.816 with more relocations than the loader reads at once.
                          "asm: args [many]",
                          "asm: far 1 one",
                          "asm: far 2 two",
                          "run: code 3 how 0",
                      }));
    CHECK(o.find("two: banks code/code2 ") != std::string::npos);
    CHECK(m.none_held());
    CHECK(m.guards_intact());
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
                          "two: args [nest 3]", "two: id 4", "two: parent 3", "two: depth 3",
                          "two: args [nest 2]", "two: id 5", "two: parent 4", "two: depth 2",
                          "two: args [nest 1]", "two: id 6", "two: parent 5", "two: depth 1",
                          "two: args [nest 0]", "two: id 7", "two: parent 6", "two: depth 0", "two: deepest",
                          "two: nested code 0", "two: nested code 1", "two: nested code 2",
                          "run: code 3 how 0",
                          // A bundle: its COMMAND.816.
                          "asm: args [tool]",
                          "run: code 3 how 0",
                      }));
    CHECK(m.none_held());
    CHECK(m.guards_intact());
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
                                   "run APPS:/BAD/RELOC2.816\n"
                                   "run APPS:/BAD/SHORT.816\n"
                                   "run APPS:/BAD/RESERVED.816\n"
                                   "run APPS:/BIN/NONE.816\n"
                                   "run APPS:/BIN/PLAIN\n"
                                   "run APPS:/BIN/ASM.816 " + longline + "\n"
                                   "run APPS:/BIN/ASM.816 " + longline.substr(1) + "\n");
    const unsigned E_BADARG = 2, E_NOTFOUND = 4, E_ISDIR = 16, E_BADPROG = 22;
    const std::string bad = "run: error " + std::to_string(E_BADPROG);
    CHECK(in_order(o, {bad, bad, bad, bad, bad, bad, bad,          // magic, version, a segment over a bank,
                                                                   // a relocation past its segment, one for no
                                                                   // segment after 8,192 good ones, cut short,
                                                                   // (S12f) a reserved header byte not 0
                       "run: error " + std::to_string(E_NOTFOUND), // no such file
                       "run: error " + std::to_string(E_ISDIR),    // a folder that isn't a bundle
                       "run: error " + std::to_string(E_BADARG),   // a command line over PROC_ARGMAX
                       "run: code 3 how 0"}));                     //   and one of PROC_ARGMAX runs
    CHECK(m.none_held());
    CHECK(m.guards_intact());
    CHECK(m.memory_line() == before);
}

TEST(a_program_replaced_runs_as_the_new_one)
{
    Apps m;
    m.mounted();
    // each path run as soon as it is made, while whatever was remembered of the one before would be
    for (const char *as : {"asm: args [x7]", "two: args [x7]", "asm: args [x7]"})
    {
        command(m, std::string("COPY APPS:/BIN/") + (as[0] == 'a' ? "ASM" : "TWO") + ".816 /P.816");
        REQUIRE(m.until(" bytes copied to "));
        REQUIRE(prompt(m));
        command(m, "/P.816 x7");
        CHECK(m.until(as));
        REQUIRE(prompt(m));
    }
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
    CHECK(m.guards_intact());
    CHECK(m.memory_line() == before);
    {
        // (2.13, oodos#95) Break is the USB keyboard's, the main screen's: the launcher run there, read there.
        m.main_screen = m.screen_log = true;
        REQUIRE(screen_ready(m));
        m.begin("run APPS:/BIN/ASM.816 s\nsay after\n");
        REQUIRE(m.until("asm: far 2 two\r\n"));
        const uint8_t code = code_bank(m, "ASM"); // (oodos#207: until spinning in its own code)
        REQUIRE(run_until(m, [&] { return m.rig.regs816().pbr == code; }, 5000));
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until(DONE));
        CHECK(in_order(m.out, {"run: code 7 how 1", "after"})); // E_BREAK, PW_BREAK: the launcher went on
        REQUIRE(prompt(m));
    }
    CHECK(m.none_held());
    CHECK(m.guards_intact());
    CHECK(m.memory_line() == before);
}

// ---- (P2) the switch --------------------------------------------------------------------------------------------

TEST(the_trace_ring_shows_a_parent_switched_out_to_its_child_and_back)
{
    Apps m;
    const std::string before = m.mounted();
    const std::string o = m.launch("cd APPS:/BIN\n"
                                   "run TWO.816 run /BIN/ASM.816 x7\n");
    REQUIRE(in_order(o, {"asm: args [x7]", "two: child code 7", "run: code 6 how 0"}));
    // LAUNCH is 3, TWO 4, ASM 5: each parent's PROC_RUN switches it out to its child as it waits, and each child's
    // end switches back to its parent, one after the other, on CPU 0, the tick never going back. (P5) Between them,
    // a process that waits on the SD card sleeps, the CPU idle until its transfer's interrupt: the idle context's
    // comings and goings (to or from 0) are left out.
    std::vector<Apps::Switch> tr;
    for (const auto &e : m.trace())
        if (e.from != 0 && e.to != 0)
            tr.push_back(e);
    const std::vector<std::array<uint8_t, 3>> want = {{3, 4, TR_WAIT}, {4, 5, TR_WAIT}, {5, 4, TR_END}, {4, 3, TR_END}};
    bool found = false;
    for (size_t i = 0; i + want.size() <= tr.size() && !found; ++i)
    {
        found = true;
        for (size_t j = 0; j < want.size(); ++j)
        {
            const auto &e = tr[i + j];
            found = found && e.from == want[j][0] && e.to == want[j][1] && e.why == want[j][2] && e.cpu == 0 &&
                    (j == 0 || e.tick >= tr[i + j - 1].tick);
        }
    }
    if (!found)
        for (const auto &e : tr)
            std::printf("  %u -> %u why %u cpu %u tick %u\n", e.from, e.to, e.why, e.cpu, e.tick);
    CHECK(found);
    CHECK(m.none_held());
    CHECK(m.guards_intact());
    CHECK(m.memory_line() == before);
}

// ---- (OODOS 2.14, oodos#40) a program's path and its environment --------------------------------------------------
// ENVT.816 (progs/envt.c) in SYSTEM:/Tools and in /System/Commands, and as the bundle ENVB.APP there: PROC_PATH,
// PROC_ENVGET, PROC_ENVSET and PROC_ENVLIST from C, by the script on its command line, run at COM1's shell. (Its
// steps are between '|'s, a child's between '!'s and a grandchild's between ','s: the shell takes a ';' after a space
// as a comment.)

namespace
{
    /// `line` typed at the shell, and what was said until its prompt, `pr`, came again.
    std::string at_prompt(Apps &m, const std::string &line, const std::string &pr = PROMPT)
    {
        command(m, line);
        REQUIRE(m.until(pr));
        return m.out;
    }

    /// The lines "envt: var ..." of `o`, in order: the environment PROC_ENVLIST gave.
    std::vector<std::string> vars(const std::string &o)
    {
        std::vector<std::string> v;
        for (size_t at = o.find("envt: var "); at != std::string::npos; at = o.find("envt: var ", at + 1))
            v.push_back(o.substr(at, o.find("\r\n", at) - at));
        return v;
    }
} // namespace

TEST(a_program_s_path_is_its_file_however_it_was_named)
{
    Apps m;
    // The loader records the file it opened, not the path typed or the folder searched first; a bundle is its
    // COMMAND.816; the names are the volume's, whatever case they were typed in.
    const std::string tools = "SYSTEM:/Tools> ", system = "SYSTEM:/System> ";
    at_prompt(m, "CD SYSTEM:/Tools", tools);
    CHECK(has(at_prompt(m, "ENVT |path", tools), "envt: path SYSTEM:/Tools/ENVT.816")); // a bare name, found here
    at_prompt(m, "CD SYSTEM:/System", system);
    CHECK(has(at_prompt(m, "../Tools/ENVT.816 |path", system), "envt: path SYSTEM:/Tools/ENVT.816")); // relative
    CHECK(has(at_prompt(m, "SYSTEM:../Tools/ENVT |path", system), "envt: path SYSTEM:/Tools/ENVT.816")); // the volume's
    at_prompt(m, "CD SYSTEM:/");
    CHECK(has(at_prompt(m, "system:/tools/envt.816 |path"), "envt: path SYSTEM:/Tools/ENVT.816")); // a full path
    CHECK(has(at_prompt(m, "ENVT |path"), "envt: path SYSTEM:/System/Commands/ENVT.816")); // the commands' folder
    CHECK(has(at_prompt(m, "ENVB |path"), "envt: path SYSTEM:/System/Commands/ENVB.APP/COMMAND.816")); // a bundle
    // Another process's: the main screen's shell (ID 2) and COM1's (the last, 64); none for OODOS's own (1) or an ID
    // not taken.
    const std::string o = at_prompt(m, "ENVT |path 2|path 64|path 1|path 40|path 65");
    CHECK(in_order(o, {"envt: path SYSTEM:/System/SHELL.816", "envt: path SYSTEM:/System/SHELL.816",
                       "envt: path error 4", "envt: path error 4", "envt: path error 4"}));
}

TEST(a_program_s_path_is_not_found_once_its_volume_is_unmounted_and_another_takes_its_place)
{
    Apps m;
    const std::string mo = at_prompt(m, "ENVT |mount APPS APPS.IMG");
    const size_t at = mo.find("envt: mount vol ");
    REQUIRE(at != std::string::npos);
    const std::string vol = mo.substr(at, mo.find(" error ", at) - at);
    REQUIRE(has(mo, vol + " error 0"));
    command(m, "COPY SYSTEM:/Tools/ENVT.816 APPS:/ENVT.816");
    REQUIRE(m.until(" bytes copied to "));
    REQUIRE(prompt(m));
    // APPS.IMG again, as AGAIN: in APPS's place (the same volume number), its files the same IDs. The record names
    // the file by its ID and its volume's generation, so the program's path is gone, not AGAIN's file of that ID.
    const std::string o = at_prompt(m, "APPS:/ENVT.816 |path|umount APPS|mount AGAIN APPS.IMG|path|"
                                       "run AGAIN:/ENVT.816 !path|umount AGAIN");
    CHECK(in_order(o, {"envt: path APPS:/ENVT.816", "envt: umount error 0", vol + " error 0", "envt: path error 4",
                       "envt: path AGAIN:/ENVT.816", "envt: run code 0 how 0", "envt: umount error 0"}));
}

TEST(a_child_gets_a_copy_of_its_parent_s_environment_and_changes_only_its_own)
{
    Apps m;
    // The parent sets X and Path; its child (PROC_RUN) sees them, sets X and Y, and starts a grandchild (PROC_START),
    // which sees the child's; back in the parent, X is its own and Y isn't set; a name is the same name in any case
    // and keeps its first case and place; and the shell, the parent's parent, has none of them: its only variable is
    // the card's PATH. (oodos#214) Each script first removes its own copy of the card's PATH, so it starts from an
    // empty environment.
    const std::string o = at_prompt(m, "ENVT |unset PATH|set X=1|set Path=a|run SYSTEM:/Tools/ENVT.816 !get X!get PATH!set X=2!"
                                       "set Y=3!start SYSTEM:/Tools/ENVT.816 ,get X,get Y|get X|get Y|set PATH=b|list");
    CHECK(in_order(o, {"envt: unset PATH error 0", "envt: set X error 0", "envt: set Path error 0",
                       "envt: get X=1", "envt: get PATH=a", "envt: set X error 0", "envt: set Y error 0",
                       "envt: get X=2", "envt: get Y=3", "envt: start code 0 how 0",
                       "envt: run code 0 how 0",
                       "envt: get X=1", "envt: get Y error 4", "envt: set PATH error 0",
                       "envt: var X=1", "envt: var Path=b", "envt: list 11"}));
    CHECK(vars(o) == std::vector<std::string>({"envt: var X=1", "envt: var Path=b"}));
    // The shell's own, listed as a child of it gets it, unchanged: the card's PATH alone (a child's PATH set in it, or
    // anything else, would show).
    CHECK(vars(at_prompt(m, "ENVT |list")) ==
          std::vector<std::string>({"envt: var PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications"}));
    CHECK(m.none_held());
}

TEST(the_environment_s_limits_are_kept_and_a_failed_set_changes_nothing)
{
    Apps m;
    // ENV_MAX (4,096 bytes, names, '=', values and 0s): V00 to V18, 205 bytes each (3,895), fit and V19 is E_FULL;
    // then Z with 198 characters fills it to its last byte, and one byte more is E_FULL again. What was set stays.
    // (oodos#214) Each script first removes its own copy of the card's PATH, so it starts from an empty environment.
    const std::string o = at_prompt(m, "ENVT |unset PATH|fill|list|big Z 198 z|big Y 1 y|list|get Z|unset V00|big Y 1 y|get Y");
    const size_t first = o.find("envt: list "), second = o.find("envt: list ", first + 1);
    REQUIRE(second != std::string::npos);
    CHECK(in_order(o, {"envt: unset PATH error 0", "envt: fill 19 error 5", "envt: list 3895", "envt: big Z error 0", "envt: big Y error 5",
                       "envt: list 4096", "envt: get Z=" + std::string(198, 'z'), "envt: unset V00 error 0",
                       "envt: big Y error 0", "envt: get Y=y"}));
    std::vector<std::string> before = vars(o.substr(0, first)), after = vars(o.substr(first, second - first));
    CHECK(before.size() == 19);
    for (unsigned i = 0; i < before.size(); ++i)
    {
        char name[8];
        std::snprintf(name, sizeof name, "V%02u=", i);
        CHECK(before[i] == "envt: var " + std::string(name) + std::string(200, static_cast<char>('a' + i)));
    }
    before.push_back("envt: var Z=" + std::string(198, 'z'));
    CHECK(after == before);
    // ENV_NAME_MAX (31) and ENV_VALUE_MAX (511), and what isn't a name.
    const std::string n31 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123", n32 = n31 + "4";
    const std::string b = at_prompt(m, "ENVT |unset PATH|big " + n31 + " 1 a|big " + n32 + " 1 a|set 1X=a|set A-B=a|set =a|"
                                       "big L 511 l|big M 512 m|get M|get NOPE|unset NOPE|list");
    CHECK(in_order(b, {"envt: unset PATH error 0", "envt: big " + n31 + " error 0", "envt: big " + n32 + " error 2", "envt: set 1X error 2",
                       "envt: set A-B error 2", "envt: set  error 2", "envt: big L error 0", "envt: big M error 2",
                       "envt: get M error 4", "envt: get NOPE error 4", "envt: unset NOPE error 0"}));
    CHECK(vars(b) == std::vector<std::string>({"envt: var " + n31 + "=a", "envt: var L=" + std::string(511, 'l')}));
    // (the review's R215-3) A buffer that just fits and one a byte short, for a value (PROC_ENVGET: 'abc' and its 0,
    // 4 bytes) and for the whole (PROC_ENVLIST: "A=abc", "E=" and their 0s, then a 0: 10 bytes); short is E_BADARG
    // and nothing is written past it. An empty value is set and listed; a value of 0 removes the variable.
    const std::string c = at_prompt(m, "ENVT |unset PATH|set A=abc|set E=|getn A 4|getn A 3|getn E 1|listn 10|listn 9|list|"
                                       "unset E|get E|list");
    CHECK(in_order(c, {"envt: unset PATH error 0", "envt: set A error 0", "envt: set E error 0", "envt: getn A error 0 len 3 past ok",
                       "envt: getn A error 2 len 0 past ok", "envt: getn E error 0 len 0 past ok",
                       "envt: listn error 0 len 9 past ok", "envt: listn error 2 len 0 past ok",
                       "envt: var A=abc", "envt: var E=", "envt: list 9", "envt: unset E error 0",
                       "envt: get E error 4", "envt: var A=abc", "envt: list 6"}));
}

TEST(an_environment_s_pages_are_all_given_back_as_it_grows_shrinks_and_ends)
{
    Apps m;
    const std::string before = m.memory_line();
    REQUIRE(!before.empty());
    // Grown past a page and back, removed, set again, given to a child that does the same; run three times. What the
    // memory says after is what it said before (compared, not a figure), and no program's ID holds a page.
    for (int i = 0; i < 3; ++i)
    {
        const std::string o = at_prompt(m, "ENVT |churn 10|big A 500 a|big B 500 b|"
                                           "run SYSTEM:/Tools/ENVT.816 !churn 5!big C 500 c|churn 5");
        CHECK(in_order(o, {"envt: churn error 0", "envt: big A error 0", "envt: big B error 0",
                           "envt: churn error 0", "envt: big C error 0", "envt: run code 0 how 0",
                           "envt: churn error 0"}));
    }
    CHECK(m.none_held());
    CHECK(m.memory_line() == before);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
