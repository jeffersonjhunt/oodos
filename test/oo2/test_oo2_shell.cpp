/**
 * @file test_oo2_shell.cpp
 * @brief OODOS 2.x's S8 on the emulator (hw/future/s8-shell.md): the boot to the shell's prompt from SYSTEM.OOF, its
 * Startup, its built-ins typed on the USB keyboard (and COM1) with what they say read from the screen, programs and
 * bundles run by name, the clock set and read, a card with no system, a fault and Break, and REBOOT.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card (syscard.img, tools/mksyscard.py): the kernel a card carries, OOFS.BIN, SYSTEM.OOF and APPS.OOF (S7's
 * APPS.IMG). SYSTEM.OOF holds /System/SHELL.816, /System/Startup (progs/startup.txt: it mounts APPS.OOF as APPS: and
 * says "Startup ran") and /System/Commands with ASM.816 and the bundle TOOL.APP (ASM.816 as its COMMAND.816). ASM.816
 * says its command line ("asm: args [...]"), then ends by it: "x" and a digit that exit code, "b" BRK, "s" spins, else
 * exit code 3. TWO.816 (APPS:/BIN) says its current folder too. defcard.img is the card `make -C oodos2 card` makes;
 * nosys.img has no SYSTEM.OOF. What is checked is what the shell says, never an address or a size.
 */

#include "kernel_rig.h"
#include "kit.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string DEFCARD = OODOS_DEFCARD, NOSYS = OODOS_NOSYS;
    const std::string ROOT = "SYSTEM:/> ";
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The lines in order, each after the one before.
    bool in_order(const std::string &o, const std::vector<std::string> &lines)
    {
        size_t at = 0;
        for (const std::string &l : lines)
        {
            const size_t f = o.find(l, at);
            if (f == std::string::npos)
            {
                std::printf("  no \"%s\" (in order) in:\n%s\n", l.c_str(), o.c_str());
                return false;
            }
            at = f + l.size();
        }
        return true;
    }

    /// `text` as typed on the USB keyboard to come out as it is written: Caps Lock is on from power-up (oo-2's
    /// hw/design.md, "The USB card"), so each letter's case is swapped.
    std::string keys(std::string text)
    {
        for (char &c : text)
            if (c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 32);
            else if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + 32);
        return text;
    }

    /// The kit booted from a card to the shell's first prompt.
    struct Shell : Boot
    {
        explicit Shell(const std::string &card = CARD) : Boot(make(card))
        {
            REQUIRE(until("\r\n" + ROOT));
        }
        static std::shared_ptr<ooe::emu::MemoryMedia> make(const std::string &card)
        {
            std::vector<uint8_t> bytes = read_file(card);
            if (bytes.empty())
                std::printf("  no card at %s\n", card.c_str());
            REQUIRE(!bytes.empty());
            return std::make_shared<ooe::emu::MemoryMedia>(std::move(bytes), "card");
        }
        /// `line` typed on COM1, then COM1 until `prompt` comes again: what was said between.
        std::string com1(const std::string &line, const std::string &prompt = ROOT, unsigned limit_ms = 30000)
        {
            rig.take_output();
            out.clear();
            rig.type(line + "\r");
            return wait(prompt, limit_ms);
        }
        /// `line` typed on the USB keyboard, then COM1 until `prompt` comes again; the screen then, in `screen`.
        std::string usb(const std::string &line, const std::string &prompt = ROOT, unsigned limit_ms = 30000)
        {
            rig.take_output();
            out.clear();
            REQUIRE(rig.type_usb(keys(line + "\r")));
            const std::string o = wait(prompt, limit_ms);
            screen = rig.screen_text();
            return o;
        }
        std::string wait(const std::string &prompt, unsigned limit_ms)
        {
            const bool got = rig.wait_for("\r\n" + prompt, ms(limit_ms));
            out += rig.take_output();
            if (!got)
                std::printf("  no prompt \"%s\" in:\n%s\n", prompt.c_str(), out.c_str());
            REQUIRE(got);
            return out;
        }
        /// The screen's text holds `line` (a whole line of it).
        bool on_screen(const std::string &line) const
        {
            const bool got = ("\n" + screen).find("\n" + line + "\n") != std::string::npos;
            if (!got)
                std::printf("  no line \"%s\" on the screen:\n%s\n", line.c_str(), screen.c_str());
            return got;
        }
        void press_break()
        {
            REQUIRE(rig.usb_key(PAUSE, true));
            rig.usb_key(PAUSE, false);
        }
        std::string screen;
    };
} // namespace

// ---- the boot ------------------------------------------------------------------------------------------------------

TEST(the_kernel_mounts_system_oof_runs_startup_and_comes_to_the_prompt)
{
    Shell m;
    CHECK(in_order(m.kernel(), {TITLE, "Files: OOFS.BIN", "System: SYSTEM.OOF mounted as SYSTEM:\r\n",
                                "APPS: mounted (APPS.OOF)\r\n", "Startup ran\r\n", ROOT}));
    CHECK(m.kernel().find("OODOS: no shell") == std::string::npos);
    m.screen = m.rig.screen_text();
    CHECK(m.on_screen("Startup ran"));
    CHECK(m.screen.find("SYSTEM:/>") != std::string::npos); // (the screen's text has no trailing spaces)
    // The shell is the second process, the kernel's child; the version is 2.1's, build 19, group $00's
    // interface 4, $03's 2 (CP/M volumes), $12's 3 (Caps Lock), the shell's 3.
    const std::string o = m.usb("VER");
    CHECK(m.on_screen("OODOS 2.1 build 19; ROM BIOS " + oodos_kit::bios() + "; the shell 3"));
    CHECK(m.on_screen("Interfaces: $00 4, $01 1, $02 1, $03 2, $04 1, $10 2, $11 2, $12 3, $13 1, $14 1"));
}

TEST(the_default_card_boots_to_the_prompt_with_nothing_to_say)
{
    // The card make -C oodos2 card makes: the default Startup is comments only.
    Shell m(DEFCARD);
    const std::string k = m.kernel();
    const size_t at = k.find("System: SYSTEM.OOF mounted as SYSTEM:\r\n");
    REQUIRE(at != std::string::npos);
    CHECK(k.substr(at) == "System: SYSTEM.OOF mounted as SYSTEM:\r\n" + ROOT);
    const std::string o = m.usb("DIR SYSTEM:/System");
    CHECK(m.on_screen("Commands/"));
    CHECK(has(o, "2 files, ")); // the shell and Startup
}

TEST(no_system_oof_is_said_and_the_kernels_console_waits_for_return)
{
    Boot m(Shell::make(NOSYS));
    const std::string why = "OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error 4\r\n";
    const std::string console = "OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.\r\n";
    REQUIRE(m.until(console));
    CHECK(in_order(m.kernel(), {"Files: OOFS.BIN", why, console}));
    CHECK(m.rig.screen_text().find("OODOS: no SYSTEM.OOF on the card") != std::string::npos);
    // Return tries again; ^T still gives the status there.
    m.out.clear();
    m.rig.take_output();
    m.rig.type("\r");
    REQUIRE(m.until(console));
    CHECK(has(m.out, why));
    m.rig.type("\x14");
    REQUIRE(m.until(" bytes free\r\n"));
    CHECK(has(m.out, "Status: up "));
}

// ---- the built-ins -------------------------------------------------------------------------------------------------

TEST(dir_cd_type_and_mount_on_the_usb_keyboard)
{
    Shell m;
    // MOUNT alone: the volumes, SYSTEM: and the one Startup mounted.
    std::string o = m.usb("MOUNT");
    CHECK(has(o, "SYSTEM:   2048 KB, "));
    CHECK(has(o, "\"System\""));
    CHECK(has(o, "APPS:     512 KB, "));
    CHECK(has(o, "\"Apps\""));
    // CD and the prompt; DIR there.
    o = m.usb("CD APPS:/BIN", "APPS:/BIN> ");
    CHECK(m.screen.find("APPS:/BIN>") != std::string::npos); // (the screen's text has no trailing spaces)
    o = m.usb("DIR", "APPS:/BIN> ");
    CHECK(m.on_screen("PLAIN/"));
    CHECK(m.screen.find("TOOL/") != std::string::npos);
    CHECK(m.screen.find("bundle") != std::string::npos);
    CHECK(m.screen.find("TWO.816") != std::string::npos);
    CHECK(m.screen.find("X816") != std::string::npos);
    CHECK(has(o, "2 files, "));
    CHECK(has(o, " bytes; 2 folders"));
    o = m.usb("CD", "APPS:/BIN> ");
    CHECK(m.on_screen("APPS:/BIN"));
    o = m.usb("CD ..", "APPS:/> ");
    // A volume alone is a CD to it.
    o = m.usb("SYSTEM:", "SYSTEM:/> ");
    o = m.usb("TYPE /System/Startup");
    CHECK(m.on_screen("ECHO Startup ran"));
    CHECK(m.on_screen("MOUNT APPS: APPS.OOF   ; the second volume, an OOFS image in the card's FAT root"));
    // Unmount and mount again, read-only.
    o = m.usb("MOUNT APPS: /D");
    o = m.usb("MOUNT");
    CHECK(o.find("APPS:") == std::string::npos);
    o = m.usb("MOUNT APPS: APPS.OOF /RO");
    CHECK(m.on_screen("APPS: mounted (APPS.OOF, read-only)"));
    o = m.usb("MKDIR APPS:/NEW");
    CHECK(m.on_screen("MKDIR: APPS:/NEW: write-protected or read-only"));
    // Errors as words.
    o = m.usb("TYPE NOPE");
    CHECK(m.on_screen("TYPE: NOPE: not found"));
    o = m.usb("DIR APPS:/NOPE/MORE");
    CHECK(m.on_screen("DIR: APPS:/NOPE/MORE: not found"));
    o = m.usb("FROB");
    CHECK(m.on_screen("FROB: no such command or program"));
}

TEST(mkdir_copy_rename_info_settype_and_delete_on_com1)
{
    Shell m;
    std::string o = m.com1("MKDIR WORK");
    o = m.com1("COPY /System/Startup WORK");
    CHECK(has(o, " bytes copied to WORK/Startup\r\n"));
    o = m.com1("DIR WORK");
    CHECK(has(o, "Startup"));
    CHECK(has(o, "TEXT")); // the type went with it
    o = m.com1("RENAME WORK/Startup WORK/NOTES.TXT");
    o = m.com1("SETTYPE WORK/NOTES.TXT ABCD OOD2");
    // INFO, typed on the keyboard, read from the screen.
    o = m.usb("INFO WORK/NOTES.TXT");
    CHECK(m.screen.find("NOTES.TXT: a file, ") != std::string::npos);
    CHECK(m.screen.find("bytes; type ABCD, creator OOD2") != std::string::npos);
    CHECK(m.on_screen("  flags: none"));
    o = m.usb("INFO WORK");
    CHECK(m.on_screen("WORK: a folder, 1 entry"));
    o = m.com1("DELETE WORK");
    CHECK(has(o, "DELETE: WORK: the folder isn't empty\r\n"));
    o = m.com1("DELETE WORK/NOTES.TXT");
    o = m.com1("DELETE WORK");
    o = m.com1("INFO WORK");
    CHECK(has(o, "INFO: WORK: not found\r\n"));
    // Everything written is durable on the card's image: the shell synced at its prompt.
    o = m.com1("ECHO done; not a comment ;but this is");
    CHECK(has(o, "done; not a comment\r\n"));
}

TEST(status_help_echo_and_ctrl_t)
{
    Shell m;
    std::string o = m.usb("STATUS");
    CHECK(m.screen.find("Status: up ") != std::string::npos);
    CHECK(m.on_screen("Keys: 0 lost to a full queue; programs: 1 running"));
    CHECK(m.screen.find(" KB free; bank 0's pool ") != std::string::npos);
    o = m.usb("HELP");
    CHECK(has(o, "DIR      a folder's entries: DIR [path]\r\n"));
    CHECK(has(o, "MOUNT    the volumes; mount one: MOUNT NAME: FILE [/RO] [/U:n] [/F:format]; unmount: MOUNT NAME: /D\r\n"));
    o = m.usb("ECHO hello, world");
    CHECK(m.on_screen("hello, world"));
    // ^T while a line is being typed: the status, then the prompt and the line again.
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb(keys("ECHO ab")));
    m.rig.type("\x14");
    REQUIRE(m.rig.wait_for(" bytes free\r\nSYSTEM:/> ECHO ab", ms(5000)));
    o = m.com1("c");
    CHECK(has(o, "\r\nabc\r\n"));
}

TEST(the_line_editor_takes_back_characters_and_recalls_lines)
{
    Shell m;
    std::string o = m.com1("ECHO one");
    o = m.com1("ECHO twX\bo");
    CHECK(has(o, "\r\ntwo\r\n"));
    // ^P recalls the last line, ^P again the one before; ^U drops what is typed.
    o = m.com1("\x10\x10");
    CHECK(has(o, "\r\none\r\n"));
    o = m.com1("ECHO gone\x15" "ECHO kept");
    CHECK(has(o, "\r\nkept\r\n"));
    CHECK(o.find("gone\r\n") == std::string::npos);
}

TEST(date_and_time_set_the_clock_and_read_it)
{
    Shell m;
    std::string o = m.usb("DATE 2027-03-04 05:06:07");
    CHECK(m.screen.find("2027-03-04 05:06:0") != std::string::npos);
    CHECK(m.screen.find(" Thursday") != std::string::npos);
    const int64_t set = ms_of(2027, 3, 4, 5, 6, 7, 0);
    CHECK(chip_ms(m.rig) >= set && chip_ms(m.rig) < set + 5000); // the DS3231 has it
    o = m.usb("TIME 10:11");
    CHECK(m.screen.find("10:11:0") != std::string::npos);
    o = m.usb("DATE");
    CHECK(m.screen.find("2027-03-04 10:11:0") != std::string::npos);
    o = m.usb("DATE 2027-02-30");
    CHECK(m.on_screen("DATE: an argument is out of range"));
    o = m.usb("TIME 25");
    CHECK(m.on_screen("TIME: hh:mm or hh:mm:ss"));
}

TEST(a_lost_clock_is_said_by_date)
{
    // The clock stopped before the boot: DATE says so, and setting it works.
    Boot b(Shell::make(CARD));
    lose_clock(b.rig);
    REQUIRE(b.until("\r\n" + ROOT));
    b.rig.take_output();
    b.rig.type("DATE\r");
    REQUIRE(b.rig.wait_for("\r\n" + ROOT, ms(10000)));
    const std::string o = b.rig.take_output();
    CHECK(has(o, "DATE: the clock isn't set\r\n"));
    b.rig.type("DATE 2026-12-04 12:00\r");
    REQUIRE(b.rig.wait_for("\r\n" + ROOT, ms(10000)));
    CHECK(has(b.rig.take_output(), "2026-12-04 12:00:0"));
}

// ---- programs and bundles by name ----------------------------------------------------------------------------------

TEST(programs_and_bundles_run_by_name_from_the_commands_folder_and_the_current_one)
{
    Shell m;
    // From SYSTEM:/System/Commands: ASM.816 by its name without .816; the bundle TOOL.APP by TOOL.
    std::string o = m.usb("ASM x4 and more");
    CHECK(m.on_screen("asm: args [x4 and more]"));
    CHECK(m.on_screen("ASM: exit code 4"));
    o = m.usb("TOOL x0");
    CHECK(m.on_screen("asm: args [x0]"));
    CHECK(o.find("TOOL: exit code") == std::string::npos); // exit code 0: nothing said
    o = m.com1("ASM.816");
    CHECK(has(o, "asm: args []\r\n"));
    CHECK(has(o, "ASM.816: exit code 3\r\n"));
    // From the current folder: APPS:/BIN's TWO.816, run in it, and its bundle TOOL before SYSTEM's TOOL.APP.
    o = m.com1("CD APPS:/BIN", "APPS:/BIN> ");
    o = m.com1("TWO exit 0", "APPS:/BIN> ");
    CHECK(in_order(o, {"two: args [exit 0]", "two: id 3", "two: parent 2", "two: cwd APPS:/BIN"}));
    o = m.com1("TOOL from apps", "APPS:/BIN> ");
    CHECK(in_order(o, {"asm: args [from apps]\r\n", "TOOL: exit code 3\r\n"}));
    // A path is run as it is; a program that runs another.
    o = m.com1("APPS:/BIN/TWO.816 run /BIN/ASM.816 x2", "APPS:/BIN> ");
    CHECK(in_order(o, {"two: child code 2", "TWO.816: exit code 6"}));
    // What isn't a program.
    o = m.com1("/BAD/MAGIC.816", "APPS:/BIN> ");
    CHECK(has(o, "/BAD/MAGIC.816: not a program OODOS runs\r\n"));
    o = m.com1("PLAIN", "APPS:/BIN> ");
    CHECK(has(o, "PLAIN: no such command or program\r\n"));
}

TEST(a_program_that_faults_is_said_and_the_shell_goes_on)
{
    Shell m;
    std::string o = m.usb("ASM b");
    CHECK(m.on_screen("ASM: ended by a fault (BRK or COP)"));
    CHECK(o.find("OODOS: program") == std::string::npos); // the kernel says nothing for a child
    o = m.usb("ECHO still here");
    CHECK(m.on_screen("still here"));
}

// ---- Break, EXIT and MONITOR ---------------------------------------------------------------------------------------

TEST(break_in_a_program_ends_it_and_throws_away_the_keys_typed_ahead)
{
    Shell m;
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb(keys("ASM s\r")));
    REQUIRE(m.rig.wait_for("asm: far 2 two\r\n", ms(10000))); // spinning in its own code
    m.rig.type("ECHO typed ahead\r");
    m.rig.run_for(ms(100));
    m.press_break();
    std::string o = m.wait(ROOT, 10000);
    CHECK(has(o, "ASM: ended by Break\r\n"));
    m.rig.run_for(ms(300));
    o += m.rig.take_output();
    CHECK(o.find("typed ahead\r\n") == std::string::npos);
    o = m.usb("ECHO after");
    CHECK(m.on_screen("after"));
}

TEST(break_at_the_prompt_starts_the_shell_again_and_twice_leaves_to_the_monitor)
{
    Shell m;
    std::string o = m.com1("CD APPS:/BIN", "APPS:/BIN> ");
    m.rig.take_output();
    m.out.clear();
    m.press_break();
    // The shell ended by Break: said by the kernel, and the shell again, in the folder it was in, without Startup.
    o = m.wait("APPS:/BIN> ", 10000);
    CHECK(has(o, "OODOS: Break (another within a second: the ROM's monitor)\r\n"));
    CHECK(o.find("Startup ran") == std::string::npos);
    m.rig.run_for(ms(1500));
    m.rig.take_output();
    m.out.clear();
    m.press_break();
    m.rig.run_for(ms(200));
    m.press_break();
    REQUIRE(m.until(MONITOR));
    CHECK(has(m.out, "OODOS: Break twice: to the ROM's monitor\r\n"));
}

TEST(exit_starts_the_shell_again_and_monitor_leaves)
{
    Shell m;
    std::string o = m.com1("CD APPS:/", "APPS:/> ");
    o = m.com1("EXIT", "APPS:/> ");
    CHECK(o.find("Startup ran") == std::string::npos);
    CHECK(o.find("OODOS:") == std::string::npos);
    // A shell run by name is a program like another: EXIT ends it, back to the one that ran it.
    o = m.com1("SYSTEM:/System/SHELL.816", "APPS:/> ");
    o = m.com1("STATUS", "APPS:/> ");
    CHECK(has(o, "programs: 2 running"));
    o = m.com1("EXIT 5", "APPS:/> ");
    CHECK(has(o, "SYSTEM:/System/SHELL.816: exit code 5\r\n"));
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb(keys("MONITOR\r")));
    REQUIRE(m.until(MONITOR));
    CHECK(has(m.out, "OODOS: to the ROM's monitor\r\n"));
}

// ---- REBOOT (build 9) ----------------------------------------------------------------------------------------------

TEST(reboot_writes_the_volumes_and_comes_back_through_the_roms_cold_boot)
{
    Shell m;
    // Something written just before: REBOOT's sync and unmount must put it on the card.
    std::string o = m.com1("MKDIR KEEP");
    o = m.com1("COPY /System/Startup KEEP/KEPT.TXT");
    CHECK(has(o, " bytes copied to KEEP/KEPT.TXT\r\n"));
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb(keys("REBOOT\r")));
    // The kernel's last line, then the ROM from its start: its boot record called again, the kernel's banner, the
    // Startup, the prompt.
    REQUIRE(m.until("OODOS: to the ROM's cold boot\r\n"));
    const bool back = m.rig.wait_for("\r\n" + ROOT, ms(60000));
    m.out += m.rig.take_output();
    if (!back)
        std::printf("  no prompt after REBOOT:\n%s\n", m.out.c_str());
    REQUIRE(back);
    CHECK(in_order(m.out, {"OODOS: to the ROM's cold boot\r\n", CALLED, TITLE, "System: SYSTEM.OOF mounted as SYSTEM:\r\n",
                           "Startup ran\r\n", ROOT}));
    // What was written is there.
    o = m.com1("DIR KEEP");
    CHECK(has(o, "KEPT.TXT"));
    o = m.com1("TYPE KEEP/KEPT.TXT");
    CHECK(has(o, "ECHO Startup ran"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
