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
 * nosys.img has no SYSTEM.OOF. Every card carries the commands that are programs (the shell 9: DIR, COPY, DELETE,
 * MOVE, RENAME, MKDIR and HELP; the shell 10: DATE, TIME, MOUNT, TYPE, INFO, SETTYPE, KILL and TREE; oodos2/cmds) in
 * /System/Commands, and the system's help, OODOS.HLP, in /System/Help. What is checked is what the shell and its
 * commands say, never an address or a size.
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
    // (the shell 8) the editing keys' HID usages, Escape, Backspace and the modifiers
    constexpr uint8_t UP = 0x52, DOWN = 0x51, RIGHT = 0x4F, LEFT = 0x50, HOME = 0x4A, END = 0x4D, INSERT = 0x49,
                      DELETE = 0x4C, PAGE_UP = 0x4B, PAGE_DOWN = 0x4E, ESCAPE = 0x29, BACKSPACE = 0x2A,
                      LEFT_CTRL = 0xE0;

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
        /// A key pressed and let go on the USB keyboard, `mod` held round it if it isn't 0; `times` over.
        void key(uint8_t usage, uint8_t mod = 0, unsigned times = 1)
        {
            while (times--)
            {
                if (mod)
                    REQUIRE(rig.usb_key(mod, true));
                REQUIRE(rig.usb_key(usage, true));
                REQUIRE(rig.usb_key(usage, false));
                if (mod)
                    REQUIRE(rig.usb_key(mod, false));
            }
        }
        /// What was said so far cleared.
        void fresh()
        {
            rig.take_output();
            out.clear();
        }
        /// `text` typed on the USB keyboard, no Return.
        void typed(const std::string &text) { REQUIRE(rig.type_usb(keys(text))); }
        /// `line` typed on the USB keyboard with Return, and the screen cleared by it: the prompt comes after the
        /// terminal's clear, not after a new line. What was said; the screen then, in `screen`.
        std::string cleared(const std::string &line)
        {
            fresh();
            REQUIRE(rig.type_usb(keys(line + "\r")));
            const bool got = rig.wait_for("\x1b[H\x1b[2J" + ROOT, ms(10000));
            out += rig.take_output();
            if (!got)
                std::printf("  no clear and prompt in:\n%s\n", out.c_str());
            REQUIRE(got);
            screen = rig.screen_text();
            return out;
        }
        /// Return on the USB keyboard, then COM1 until the prompt; the screen then, in `screen`.
        std::string enter()
        {
            REQUIRE(rig.type_usb("\r"));
            const std::string o = wait(ROOT, 30000);
            screen = rig.screen_text();
            return o;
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
    // The shell is the second process, the kernel's child; the version is 2.9 beta's, build 57; group $00's interface 5,
    // $01's 4 (CON_CLEAR, CON_MODE), $02's 2 (MAF_SHARED), $03's 2 (CP/M volumes), $04's 3 (PRF_PARK), $12's 4 (IN_WAIT), the
    // shell's 11 (8: CLS, line editing and the USB keyboard's editing keys; 9: DIR, COPY, DELETE, MKDIR and RENAME
    // programs, with MOVE, patterns and folders; 10: DATE, TIME, MOUNT, TYPE, INFO, SETTYPE and KILL programs, with
    // TREE; 11: ZIP and UNZIP).
    const std::string o = m.usb("VER");
    CHECK(m.on_screen("OODOS 2.9 beta build 57; ROM BIOS " + oodos_kit::bios() + "; the shell 11"));
    CHECK(m.on_screen("Interfaces: $00 5, $01 4, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1"));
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
    o = m.usb("MOUNT APPS: -D");
    o = m.usb("MOUNT");
    CHECK(o.find("APPS:") == std::string::npos);
    o = m.usb("MOUNT APPS: APPS.OOF -RO");
    CHECK(m.on_screen("APPS: mounted (APPS.OOF, read-only)"));
    o = m.usb("MKDIR APPS:/NEW");
    CHECK(m.on_screen("MKDIR: APPS:/NEW: write-protected or read-only"));
    // The same in lower case; a file named from the card's FAT root with a '/' is a path. A word starting with '/' is
    // never a switch (the shell 7: the '/' forms, deprecated in 2.5, removed in 2.7): "/RO" is refused and "/D" is a
    // file's path.
    o = m.usb("MOUNT APPS: -d");
    o = m.usb("MOUNT");
    CHECK(o.find("APPS:") == std::string::npos);
    o = m.usb("MOUNT APPS: /APPS.OOF /RO");
    CHECK(m.on_screen("MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)"));
    o = m.usb("MOUNT APPS: /APPS.OOF -ro");
    CHECK(m.on_screen("APPS: mounted (/APPS.OOF, read-only)"));
    o = m.usb("MKDIR APPS:/NEW2");
    CHECK(m.on_screen("MKDIR: APPS:/NEW2: write-protected or read-only"));
    o = m.usb("MOUNT APPS: /D");
    CHECK(m.on_screen("MOUNT: /D: the name is taken"));
    o = m.usb("MOUNT");
    CHECK(o.find("APPS:") != std::string::npos);
    o = m.usb("MOUNT APPS: -D");
    o = m.usb("MOUNT APPS: APPS.OOF -RO");
    CHECK(m.on_screen("APPS: mounted (APPS.OOF, read-only)"));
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
    // (the shell 9: DELETE is a program) A folder with something in it is asked about, not refused; N keeps it.
    m.rig.take_output();
    m.out.clear();
    m.rig.type("DELETE WORK\r");
    REQUIRE(m.rig.wait_for("Delete 1 file in WORK? (Y/N) ", ms(30000)));
    m.rig.type("N");
    REQUIRE(m.rig.wait_for("(Y/N) N\r\n" + ROOT, ms(30000)));
    o = m.usb("INFO WORK");
    CHECK(m.on_screen("WORK: a folder, 1 entry"));
    o = m.com1("DELETE WORK/NOTES.TXT");
    o = m.com1("DELETE WORK");
    o = m.com1("INFO WORK");
    CHECK(has(o, "INFO: WORK: not found\r\n"));
    // Everything written is durable on the card's image: the shell synced at its prompt.
    o = m.com1("ECHO done; not a comment ;but this is");
    CHECK(has(o, "done; not a comment\r\n"));
}

TEST(status_echo_and_ctrl_t)
{
    Shell m;
    std::string o = m.usb("STATUS");
    CHECK(m.screen.find("Status: up ") != std::string::npos);
    CHECK(m.on_screen("Keys: 0 lost to a full queue; programs: 1 running"));
    CHECK(m.screen.find(" KB free; bank 0's pool ") != std::string::npos);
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

TEST(the_commands_that_are_programs_are_the_systems_first_whatever_the_current_folder_holds)
{
    Shell m;
    // A DIR.816 and a RENAME.816 in the current folder (ASM.816's copies, which say "asm: args"): DIR and RENAME are
    // still the system's, found in SYSTEM:/System/Commands first; the copy runs by its own name.
    std::string o = m.com1("CD APPS:/", "APPS:/> ");
    o = m.com1("COPY SYSTEM:/System/Commands/ASM.816 DIR.816", "APPS:/> ");
    o = m.com1("COPY SYSTEM:/System/Commands/ASM.816 RENAME.816", "APPS:/> ");
    o = m.com1("dir", "APPS:/> ");
    CHECK(has(o, "DIR.816"));
    CHECK(has(o, "RENAME.816"));
    CHECK(o.find("asm: args") == std::string::npos);
    o = m.com1("MKDIR R1", "APPS:/> ");
    o = m.com1("RENAME R1 R2", "APPS:/> ");
    CHECK(o.find("asm: args") == std::string::npos);
    o = m.com1("DIR R*", "APPS:/> ");
    CHECK(has(o, "R2/"));
    CHECK(o.find("R1/") == std::string::npos);
    o = m.com1("DIR.816 x0", "APPS:/> ");
    CHECK(has(o, "asm: args [x0]\r\n"));
    // Without the system's DIR.816 the search is as for any name: the current folder's DIR.816 runs.
    o = m.com1("MOVE SYSTEM:/System/Commands/DIR.816 SYSTEM:/D.816", "APPS:/> ");
    o = m.com1("DIR x5", "APPS:/> ");
    CHECK(in_order(o, {"asm: args [x5]\r\n", "DIR: exit code 5\r\n"}));
    // And with none anywhere, it isn't found.
    o = m.com1("DELETE DIR.816", "APPS:/> ");
    o = m.com1("DIR", "APPS:/> ");
    CHECK(has(o, "DIR: no such command or program\r\n"));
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

// ---- Tab (the shell 4, build 20: hw/future/s-tab.md) --------------------------------------------------------------

namespace
{
    constexpr char BEL = '\x07';

    /// `keys` typed on COM1 with no Return, then COM1 until `upto` has come: what was said.
    std::string typed(Shell &m, const std::string &keys, const std::string &upto)
    {
        m.rig.take_output();
        m.out.clear();
        m.rig.type(keys);
        const bool got = m.rig.wait_for(upto, ms(10000));
        std::string o = m.rig.take_output();
        if (!got)
            std::printf("  no \"%s\" after typing \"%s\":\n%s\n", upto.c_str(), keys.c_str(), o.c_str());
        REQUIRE(got);
        return o;
    }
} // namespace

TEST(tab_completes_a_built_in_and_a_program_on_the_search_path)
{
    Shell m;
    // On the USB keyboard: DI is DIR alone of the built-ins (not DATE or DELETE), filled in with a space after it;
    // Return runs it.
    std::string o = m.usb("DI\t");
    CHECK(has(o, "DIR \r\n"));
    CHECK(m.on_screen("System/"));
    CHECK(has(o, " bytes; 1 folder"));
    // A program in SYSTEM:/System/Commands, offered as the search finds it: ASM.816 as ASM.
    o = m.com1("AS\tx4");
    CHECK(has(o, "ASM x4\r\n"));
    CHECK(has(o, "ASM: exit code 4\r\n"));
}

TEST(tab_completes_a_folder_with_a_slash_then_a_file_in_it_and_quotes_a_name_with_a_space)
{
    Shell m;
    std::string o = typed(m, "TYPE SYSTEM:/Sys\t", "TYPE SYSTEM:/System/");
    CHECK(o.find(BEL) == std::string::npos);
    o = m.com1("St\t");
    CHECK(has(o, "Startup \r\n"));
    CHECK(has(o, "ECHO Startup ran"));
    // A name with a space: the word quoted from its start, the quote closed after a file, as TYPE reads it back.
    m.com1("MKDIR \"My Notes\"");
    m.com1("COPY /System/Startup \"My Notes/a.txt\"");
    o = m.com1("TYPE My\ta\t");
    CHECK(has(o, "\"My Notes/a.txt\" \r\n")); // (after the Backspaces that took back "My")
    CHECK(has(o, "ECHO Startup ran"));
}

TEST(tab_fills_what_several_names_share_and_a_second_tab_lists_them)
{
    Shell m;
    m.com1("MKDIR Work");
    m.com1("COPY /System/Startup Work/Notes-one.txt");
    m.com1("COPY /System/Startup Work/Notes-two.txt");
    m.com1("MKDIR Work/Nothing");
    // The first Tab: "Notes-" is what the two files share; no BEL, as something was added.
    std::string o = typed(m, "ECHO Work/Notes\t", "Notes-");
    CHECK(o.find(BEL) == std::string::npos);
    // The second: both listed under the line, then the prompt and the line again, unchanged.
    o = typed(m, "\t", "\r\n" + ROOT + "ECHO Work/Notes-");
    CHECK(has(o, "Notes-one.txt"));
    CHECK(has(o, "Notes-two.txt"));
    CHECK(o.find("Nothing") == std::string::npos);
    // The line goes on from there.
    o = m.com1("t\t");
    CHECK(has(o, "\r\nWork/Notes-two.txt\r\n"));
    // "N" fills "No" (Nothing/, and the notes): a second Tab lists the three, the folder with its /.
    o = typed(m, "ECHO Work/N\t\t", "\r\n" + ROOT + "ECHO Work/No");
    CHECK(has(o, "Nothing/"));
    m.com1("\x15");
    // The User's Guide's example: "S" is all SHELL.816 and Startup share, so the bell; then the list.
    o = typed(m, "TYPE /System/S\t", std::string("/System/S") + BEL);
    o = typed(m, "\t", "\r\n" + ROOT + "TYPE /System/S");
    CHECK(has(o, "\r\nSHELL.816  Startup\r\n")); // (in columns: the longest name and two spaces)
    m.com1("\x15");
}

TEST(tab_with_no_match_rings_the_bell_and_leaves_the_line)
{
    Shell m;
    std::string o = typed(m, "ECHO /System/Zz\t", std::string("Zz") + BEL);
    o = m.com1("!");
    CHECK(has(o, "\r\n/System/Zz!\r\n"));
    // A first word that is nothing: BEL too.
    o = typed(m, "QQ\t", std::string("QQ") + BEL);
    o = m.com1("");
    CHECK(has(o, "QQ: no such command or program"));
}

TEST(tab_matches_in_any_case_and_fills_in_the_name_as_stored)
{
    Shell m;
    // The folder typed as typed; the name as OOFS keeps it: "system" becomes "System/", "st" "Startup".
    std::string o = m.com1("ECHO /system/st\t");
    CHECK(has(o, "\r\n/system/Startup\r\n"));
    o = m.com1("echo /sYs\t");
    CHECK(has(o, "\r\n/System/\r\n"));
}

TEST(tab_completes_a_volumes_name)
{
    Shell m;
    // A first word: the volume's name and its colon, nothing after; Return makes it the current folder.
    std::string o = m.com1("ap\t", "APPS:/> ");
    CHECK(has(o, "APPS:\r\n"));
    // A later word too, then its folders from there.
    o = m.com1("ECHO sy\tSystem", "APPS:/> ");
    CHECK(has(o, "\r\nSYSTEM:System\r\n"));
    o = m.com1("DIR APPS:BA\t", "APPS:/> ");
    CHECK(has(o, "DIR APPS:BAD/\r\n"));
    CHECK(has(o, "MAGIC.816"));
}

// ---- the line's keys (the shell 8, OODOS 2.8: hw/future/shell-programs.md, milestone 1) -------------------------

// Guards CLS and CLEAR missing, the screen left as it was, a terminal on COM1 not told, a word after them taken, and
// the screen cleared when the output goes to a file.
TEST(cls_and_clear_clear_the_screen_and_com1s_terminal_and_nothing_for_a_file)
{
    Shell m;
    std::string o = m.usb("ECHO before");
    o = m.cleared("CLS");
    CHECK(m.screen.find("before") == std::string::npos);
    CHECK(m.screen.rfind("SYSTEM:/>", 0) == 0); // the prompt at the top
    o = m.usb("ECHO again");
    o = m.cleared("CLEAR");
    CHECK(m.screen.find("again") == std::string::npos);
    o = m.usb("CLS x");
    CHECK(has(o, "CLS: takes no argument\r\n"));
    o = m.usb("ECHO kept");
    o = m.usb("CLS > CLS.TXT");
    CHECK(o.find("\x1b[2J") == std::string::npos);
    CHECK(m.on_screen("kept"));
}

// Guards ^L lost at the prompt, or the line typed so far lost with the screen.
TEST(ctrl_l_clears_the_screen_and_shows_the_line_again_at_its_top)
{
    Shell m;
    std::string o = m.usb("ECHO before");
    m.fresh();
    m.typed("ECHO ab");
    m.key(0x0F, LEFT_CTRL); // ^L
    REQUIRE(m.rig.wait_for("\x1b[H\x1b[2JSYSTEM:/> ECHO ab", ms(5000)));
    m.fresh();
    m.typed("c");
    o = m.enter();
    CHECK(has(o, "\r\nabc\r\n"));
    CHECK(m.screen.rfind("SYSTEM:/> ECHO abc\n", 0) == 0);
    CHECK(m.screen.find("before") == std::string::npos);
}

// Guards the USB keyboard's up arrow doing nothing (the card's $0B), the down arrow running a half-typed line (its
// $0A), history kept short of 10 lines or past them, the held arrow not repeating, and Page Up and Page Down.
TEST(the_usb_keyboards_arrows_step_through_ten_lines_and_down_never_runs_a_line)
{
    Shell m;
    std::string o;
    for (unsigned i = 1; i <= 11; ++i)
        o = m.com1("ECHO h" + std::to_string(i));
    // Back 10 (h2), and no further: an 11th up stays there.
    m.fresh();
    m.key(UP, 0, 11);
    o = m.enter();
    CHECK(has(o, "\r\nh2\r\n"));
    // Held, the card's repeat steps back to the oldest kept (h3, as h2 is now the newest).
    m.fresh();
    REQUIRE(m.rig.usb_key(UP, true));
    m.rig.run_for(ms(1500));
    REQUIRE(m.rig.usb_key(UP, false));
    o = m.enter();
    CHECK(has(o, "\r\nh3\r\n"));
    // Page Up: the oldest (h4); Page Down: the newest, from three back.
    m.fresh();
    m.key(PAGE_UP);
    o = m.enter();
    CHECK(has(o, "\r\nh4\r\n"));
    m.fresh();
    m.key(UP, 0, 3);
    m.key(PAGE_DOWN);
    o = m.enter();
    CHECK(has(o, "\r\nh4\r\n"));
    CHECK(o.find("\r\nh2\r\n") == std::string::npos);
    // Down past the newest: an empty line, which runs nothing.
    m.fresh();
    m.key(UP);
    m.key(DOWN);
    o = m.enter();
    CHECK(o.find("\r\nh4\r\n") == std::string::npos);
    // The down arrow at a half-typed line does nothing: the line runs only at Return.
    m.fresh();
    m.typed("ECHO x");
    m.key(DOWN);
    m.rig.run_for(ms(300));
    m.out += m.rig.take_output();
    CHECK(m.out.find("\r\nx\r\n") == std::string::npos);
    o = m.enter();
    CHECK(has(o, "\r\nx\r\n"));
}

// Guards the right arrow erasing the line (the card's $15, ^U), and the line's editing: Left, Right, Home and End
// moving, typing inserting at the cursor, Insert's overtype, Delete under the cursor, Backspace before it, Ctrl with
// Left and Right a word; and the screen showing the line as edited.
TEST(left_right_home_end_insert_delete_and_ctrl_arrows_edit_the_line)
{
    Shell m;
    m.fresh();
    m.typed("ECHO bd");
    m.key(LEFT);
    m.typed("c");
    m.key(HOME);
    m.key(RIGHT, 0, 5);
    m.typed("a");
    m.key(END);
    m.typed("e");
    m.key(RIGHT); // at the end: nothing, never the line erased
    std::string o = m.enter();
    CHECK(has(o, "\r\nabcde\r\n"));
    CHECK(m.on_screen("SYSTEM:/> ECHO abcde"));
    m.fresh();
    m.typed("ECHO xyz");
    m.key(LEFT, 0, 2);
    m.key(INSERT);
    m.typed("Q");
    o = m.enter();
    CHECK(has(o, "\r\nxQz\r\n"));
    m.fresh();
    m.typed("ECHO abc");
    m.key(LEFT, 0, 3);
    m.key(DELETE);
    o = m.enter();
    CHECK(has(o, "\r\nbc\r\n"));
    CHECK(m.on_screen("SYSTEM:/> ECHO bc"));
    m.fresh();
    m.typed("ECHO abc");
    m.key(LEFT);
    m.key(BACKSPACE);
    o = m.enter();
    CHECK(has(o, "\r\nac\r\n"));
    m.fresh();
    m.typed("ECHO one two");
    m.key(HOME);
    m.key(RIGHT, LEFT_CTRL);
    m.typed("Z");
    m.key(RIGHT, LEFT_CTRL);
    m.typed("Y");
    m.key(END);
    m.key(LEFT, LEFT_CTRL);
    m.typed("X");
    o = m.enter();
    CHECK(has(o, "\r\nZone XYtwo\r\n"));
    CHECK(m.on_screen("SYSTEM:/> ECHO Zone XYtwo"));
}

// Guards Esc swallowing the key after it (the shell before 8 waited for a '[' and dropped what came), Esc alone not
// taking back the line, a sequence leaving its tail on the line, a terminal's arrows on COM1, and LF still Return.
TEST(esc_alone_takes_back_the_line_and_a_terminals_sequences_are_read_whole)
{
    Shell m;
    m.fresh();
    m.typed("ECHO gone");
    m.key(ESCAPE);
    m.rig.run_for(ms(200));
    m.fresh();
    m.typed("ECHO kept");
    std::string o = m.enter();
    CHECK(has(o, "\r\nkept\r\n"));
    CHECK(o.find("gone\r\n") == std::string::npos);
    o = m.com1("ECHO gone\x1b" "ECHO next"); // the key right after Esc is a key of its own
    CHECK(has(o, "\r\nnext\r\n"));
    o = m.com1("ECHO a\x1b[3~\x1b[15~b"); // Delete at the end (nothing), F5 (dropped whole)
    CHECK(has(o, "\r\nab\r\n"));
    o = m.com1("ECHO ac\x1b[Db\x1b[1;5D\x1b[CZ"); // left, a word back, right
    CHECK(has(o, "\r\naZbc\r\n"));
    m.rig.take_output();
    m.out.clear();
    m.rig.type("ECHO lf\n");
    o = m.wait(ROOT, 30000);
    CHECK(has(o, "\r\nlf\r\n"));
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

// ---- the commands that are programs (the shell 9, OODOS 2.8: hw/future/shell-programs.md, milestone 2) ------------
// DIR, COPY, DELETE, MOVE (RENAME its second name) and MKDIR, programs in SYSTEM:/System/Commands. The cases above
// that use them, unchanged, are the check that their forms and output are the built-ins'; these are what they add.

namespace
{
    const std::string Q = " (Y/N) ";

    /// `line` typed on COM1, then COM1 until `upto` (a question): what was said.
    std::string asked(Shell &m, const std::string &line, const std::string &upto)
    {
        m.rig.take_output();
        m.out.clear();
        m.rig.type(line + "\r");
        const bool got = m.rig.wait_for(upto, ms(30000));
        std::string o = m.rig.take_output();
        if (!got)
            std::printf("  no \"%s\" after \"%s\":\n%s\n", upto.c_str(), line.c_str(), o.c_str());
        REQUIRE(got);
        return o;
    }

    /// The key `k` typed (no Return) as the answer to a question, then COM1 until the prompt.
    void answer(Shell &m, char k)
    {
        m.rig.type(std::string(1, k));
        const bool got = m.rig.wait_for(std::string(1, k) + "\r\n" + ROOT, ms(60000));
        if (!got)
            std::printf("  no prompt after the answer %c:\n%s\n", k, m.rig.take_output().c_str());
        REQUIRE(got);
    }

    /// The bytes COPY said it copied ("n bytes copied to ...").
    unsigned long copied(const std::string &o)
    {
        const size_t at = o.find(" bytes copied to ");
        REQUIRE(at != std::string::npos);
        size_t b = at;
        while (b > 0 && o[b - 1] >= '0' && o[b - 1] <= '9')
            b--;
        return std::stoul(o.substr(b, at - b));
    }

    /// The text from the line that starts with `name` to its end.
    std::string line_of(const std::string &o, const std::string &name)
    {
        const size_t at = ("\n" + o).find("\n" + name);
        if (at == std::string::npos)
            return "";
        return o.substr(at, o.find("\r\n", at) - at);
    }

    /// The lines of `o` before `upto`, counted.
    unsigned lines_before(const std::string &o, const std::string &upto)
    {
        const std::string head = o.substr(0, o.find(upto));
        unsigned n = 0;
        for (size_t at = head.find("\r\n"); at != std::string::npos; at = head.find("\r\n", at + 2))
            n++;
        return n;
    }
} // namespace

TEST(dir_lists_a_patterns_matches_and_sorts_widens_dates_and_walks_down_by_its_switches)
{
    Shell m;
    std::string o = m.com1("MKDIR D");
    o = m.com1("COPY /System/Startup D/B.TXT");
    const unsigned long text = copied(o);
    o = m.com1("COPY /System/Commands/ASM.816 D/A.816");
    o = m.com1("MKDIR D/Sub");
    o = m.com1("COPY /System/Startup D/Sub/C.TXT");
    // Without a switch, the built-in's lines.
    o = m.com1("DIR D");
    CHECK(in_order(o, {"A.816", "B.TXT", "Sub/\r\n", "2 files, "}));
    char b[48];
    std::snprintf(b, sizeof b, "%-32s%lu  TEXT", "B.TXT", text);
    CHECK(line_of(o, "B.TXT") == b);
    // A pattern: its matches only, and the count counts them; letters in either case, ? one character; *.* every name.
    o = m.com1("DIR D/*.TXT");
    CHECK(has(o, "B.TXT"));
    CHECK(o.find("A.816") == std::string::npos);
    CHECK(has(o, "1 file, " + std::to_string(text) + " bytes; 0 folders\r\n"));
    o = m.com1("DIR d/?.txt");
    CHECK(has(o, "1 file, "));
    o = m.com1("DIR D/*.*");
    CHECK(has(o, "2 files, "));
    CHECK(has(o, "; 1 folder\r\n"));
    o = m.com1("DIR D/*.XYZ");
    CHECK(has(o, "DIR: D/*.XYZ: not found\r\n"));
    // -O: by size (largest first, a folder last), by name, by type (folders first); in either case.
    o = m.com1("DIR D -O:S");
    CHECK(in_order(o, {"A.816", "B.TXT", "Sub/", "2 files, "}));
    o = m.com1("DIR D -o:t");
    CHECK(in_order(o, {"Sub/", "B.TXT", "A.816", "2 files, "}));
    o = m.com1("DIR D -O:N");
    CHECK(in_order(o, {"A.816", "B.TXT", "Sub/", "2 files, "}));
    // -W: names in columns, a folder's with its '/'.
    o = m.com1("DIR D -W");
    CHECK(has(o, "\r\nA.816  B.TXT  Sub/\r\n2 files, "));
    // -D: the length to column 42, then the date modified (the copy keeps Startup's, from when the card was made).
    o = m.com1("DIR D -D");
    std::snprintf(b, sizeof b, "%-32s%-10lu", "B.TXT", text);
    const std::string dated = line_of(o, "B.TXT");
    CHECK(dated.size() == 42 + 19 + 6);
    CHECK(dated.compare(0, 42, b) == 0);
    CHECK(dated.compare(42, 2, "20") == 0 && dated[46] == '-' && dated[55] == ':');
    CHECK(dated.compare(61, 6, "  TEXT") == 0);
    // -S: each folder under its path, then the count of all; with a pattern, its matches all the way down.
    o = m.com1("DIR D -S");
    CHECK(in_order(o, {"\r\nD\r\n", "A.816", "B.TXT", "Sub/", "\r\n\r\nD/Sub\r\n", "C.TXT", "\r\n\r\n3 files, "}));
    CHECK(has(o, "; 1 folder\r\n"));
    o = m.com1("DIR D/*.TXT -S");
    CHECK(in_order(o, {"\r\nD\r\n", "B.TXT", "\r\n\r\nD/Sub\r\n", "C.TXT", "2 files, "}));
    o = m.com1("DIR -X");
    CHECK(has(o, "DIR: -X? (-W, -O:N, -O:S, -O:D, -O:T, -D, -S or -P)\r\n"));
    // An entry whose name holds a '*' is itself: a pattern only when no entry has that name, never in quotes.
    o = m.com1("COPY /System/Startup D/S*");
    o = m.com1("DIR D/S*");
    CHECK(has(o, "\r\nS*  "));
    CHECK(o.find("Sub/") == std::string::npos);
    o = m.com1("DIR D/S?");
    CHECK(has(o, "1 file, "));
    o = m.com1("DIR \"D/S?\"");
    CHECK(has(o, "DIR: D/S?: not found\r\n"));
}

TEST(dir_stops_after_each_screenful_with_its_p_switch_and_ctrl_c_ends_it)
{
    Shell m;
    // A folder of ten files, then six copies of it in another: DIR -S lists 79 lines, so it stops twice.
    std::string o = m.com1("MKDIR P");
    for (int i = 0; i < 10; i++)
        o = m.com1("COPY /System/Startup P/" + std::to_string(i) + ".TXT");
    o = m.com1("MKDIR S");
    for (int i = 0; i < 6; i++)
        o = m.com1("COPY P S/P" + std::to_string(i));
    const std::string more = "-- more: a key goes on, ^C ends it --";
    o = asked(m, "DIR S -S -P", more);
    CHECK(lines_before(o, more) == 30); // the line typed, then a screenful of 29
    m.rig.type(" ");
    REQUIRE(m.rig.wait_for(more, ms(30000)));
    m.rig.type("\x03");
    REQUIRE(m.rig.wait_for("^C\r\n" + ROOT, ms(30000)));
    // Its output a file: no stop.
    o = m.com1("DIR S -S -P > LIST.TXT");
    o = m.com1("DIR LIST.TXT");
    CHECK(has(o, "LIST.TXT"));
    o = m.com1("TYPE LIST.TXT");
    CHECK(o.find(more) == std::string::npos);
    CHECK(has(o, "60 files, "));
}

TEST(help_shows_the_system_books_pages_found_by_their_words_and_stops_after_each_screenful)
{
    // (OODOS 2.8, hw/future/help-system.md, milestone 1) HELP, a program: SYSTEM:/System/Help/OODOS.HLP, the User's
    // Guide's chapters 1-4, and the bundles' books (this card's TOOL.APP has none). On the console it is typed with
    // -T, HELP as text (OODOS 2.9: without it, with a video card, HELP takes the whole screen, test_oo2_help's); a
    // word no page has says so as text either way.
    Shell m;
    const std::string more = "-- more: a key goes on, ^C ends it --";
    // Alone, on the console: the contents, a screenful, then a stop; ^C ends it.
    std::string o = asked(m, "HELP -T", more);
    CHECK(has(o, "\r\nOODOS: the commands, and the topics of the User's Guide\r\n\r\n"));
    CHECK(lines_before(o, more) == 30);
    m.rig.type("\x03");
    REQUIRE(m.rig.wait_for("^C\r\n" + ROOT, ms(30000)));
    // To a file, the whole of it, no stop: the contents, then the books.
    o = m.com1("HELP > H.TXT");
    o = m.com1("TYPE H.TXT");
    CHECK(o.find(more) == std::string::npos);
    CHECK(in_order(o, {"OODOS: the commands, and the topics of the User's Guide\r\n", "  MKDIR ",
                       "The books (HELP word looks in each; HELP book/word in one):\r\n",
                       "  OODOS     SYSTEM:/System/Help/OODOS.HLP\r\n"}));
    // A command's name, in either case: its page, the title, an empty line, the entry; a link as its words.
    o = m.com1("HELP -T mkdir");
    CHECK(has(o, "\r\nMKDIR: make a folder\r\n\r\nForms\r\n"));
    CHECK(o.find("[..") == std::string::npos);
    // (the shell 10's new command) TREE's page, more than a screenful: ^C at its stop.
    o = asked(m, "HELP -T TREE", more);
    CHECK(has(o, "\r\nTREE: the folders below a folder, drawn as a tree\r\n\r\nForms\r\n"));
    m.rig.type("\x03");
    REQUIRE(m.rig.wait_for("^C\r\n" + ROOT, ms(30000)));
    // A topic's word; book/word; a page's name in book/word.
    o = m.com1("HELP -T PATTERNS");
    CHECK(has(o, "\r\nPatterns\r\n\r\nWhere COPY, DELETE, DIR, INFO, MOVE and TYPE take a path"));
    o = m.com1("HELP -T OODOS/PATTERNS");
    CHECK(has(o, "\r\nPatterns\r\n\r\n"));
    // A page longer than a screen stops; to a file it doesn't, with -T or without.
    o = asked(m, "HELP -T DIR", more);
    CHECK(has(o, "\r\nDIR: a folder's entries\r\n"));
    m.rig.type(" ");
    REQUIRE(m.rig.wait_for("\r\n" + ROOT, ms(30000)));
    o = m.com1("HELP DIR -T > D.TXT");
    o = m.com1("TYPE D.TXT");
    CHECK(in_order(o, {"DIR: a folder's entries\r\n", "Errors\r\n", "Examples\r\n"}));
    CHECK(o.find(more) == std::string::npos);
    // A word no page has, as a word or in a title; a switch HELP hasn't.
    o = m.com1("HELP FROB");
    CHECK(has(o, "HELP: FROB: no help found (HELP alone shows every book)\r\n"));
    o = m.com1("HELP NOBOOK/DIR");
    CHECK(has(o, "HELP: NOBOOK/DIR: no help found (HELP alone shows every book)\r\n"));
    o = m.com1("HELP -X");
    CHECK(has(o, "HELP: -X? (-T)\r\n"));
    // A bundle with a book in the current folder: found there, its name its block's; a word in two books, a list.
    o = m.com1("COPY /System/Commands/TOOL.APP B.APP");
    o = m.com1("COPY /System/Help/OODOS.HLP B.APP/B.HLP");
    o = m.com1("HELP -T MKDIR");
    CHECK(in_order(o, {"MKDIR: several pages; HELP book/word for one:\r\n",
                       "  OODOS/MKDIR  MKDIR: make a folder\r\n", "  OODOS/MKDIR  MKDIR: make a folder\r\n"}));
}

TEST(copy_takes_a_folder_whole_with_its_metadata_and_a_patterns_matches_and_never_into_itself)
{
    Shell m;
    std::string o = m.com1("MKDIR F");
    o = m.com1("COPY /System/Startup F/A.TXT");
    o = m.com1("SETTYPE F/A.TXT ABCD OOD2");
    o = m.com1("MKDIR F/In");
    o = m.com1("COPY /System/Startup F/In/B.TXT");
    // A folder to another volume, made as `to`: each file's line, then the count.
    o = m.com1("COPY F APPS:/G");
    CHECK(in_order(o, {" bytes copied to APPS:/G/A.TXT\r\n", " bytes copied to APPS:/G/In/B.TXT\r\n", "2 files, "}));
    CHECK(has(o, " bytes copied\r\n"));
    // What goes with a file goes with it: its type and creator, flags and dates.
    const std::string was = m.com1("INFO F/A.TXT"), now = m.com1("INFO APPS:/G/A.TXT");
    CHECK(has(now, "type ABCD, creator OOD2\r\n"));
    CHECK(line_of(now, "  flags:") == line_of(was, "  flags:"));
    CHECK(line_of(now, "  created ") == line_of(was, "  created "));
    // Into a folder that is there: under its own name.
    o = m.com1("COPY F APPS:/G");
    CHECK(has(o, " bytes copied to APPS:/G/F/In/B.TXT\r\n"));
    // A bundle stays a bundle, and runs.
    o = m.com1("COPY /System/Commands/TOOL.APP APPS:/");
    o = m.com1("INFO APPS:/TOOL.APP");
    CHECK(has(o, "TOOL.APP: a bundle, "));
    o = m.com1("APPS:/TOOL.APP x0");
    CHECK(has(o, "asm: args [x0]\r\n"));
    // Never into itself, nor a file onto itself.
    o = m.com1("COPY F F/In");
    CHECK(has(o, "COPY: F: a folder can't be copied into itself\r\n"));
    o = m.com1("COPY F/A.TXT F");
    CHECK(has(o, "COPY: F/A.TXT: can't be copied onto itself\r\n"));
    // A pattern: every match into a folder, then the count; into what isn't a folder, refused.
    o = m.com1("MKDIR H");
    o = m.com1("COPY F/* H");
    CHECK(in_order(o, {" bytes copied to H/A.TXT\r\n", " bytes copied to H/In/B.TXT\r\n", "2 files, "}));
    o = m.com1("COPY F/*.TXT F/A.TXT");
    CHECK(has(o, "COPY: F/A.TXT: not a folder\r\n"));
    o = m.com1("COPY F/*.XYZ H");
    CHECK(has(o, "COPY: F/*.XYZ: not found\r\n"));
}

TEST(move_renames_within_a_volume_and_copies_then_deletes_across_and_rename_speaks_as_rename)
{
    Shell m;
    std::string o = m.com1("MKDIR M");
    o = m.com1("COPY /System/Startup M/A.TXT");
    o = m.com1("MKDIR M/In");
    o = m.com1("COPY /System/Startup M/In/B.TXT");
    // Within a volume, quiet: into a folder that is there, under its name; RENAME as before.
    o = m.com1("MKDIR N");
    o = m.com1("MOVE M/A.TXT N");
    CHECK(o == "MOVE M/A.TXT N\r\n" + ROOT);
    o = m.com1("RENAME N/A.TXT N/R.TXT");
    CHECK(o == "RENAME N/A.TXT N/R.TXT\r\n" + ROOT);
    o = m.com1("DIR N");
    CHECK(has(o, "R.TXT"));
    // Across volumes: copied, the source deleted, "n bytes moved to PATH"; a folder whole.
    o = m.com1("MOVE M APPS:/M2");
    CHECK(has(o, " bytes moved to APPS:/M2\r\n"));
    o = m.com1("INFO M");
    CHECK(has(o, "INFO: M: not found\r\n"));
    o = m.com1("INFO APPS:/M2/In/B.TXT");
    CHECK(has(o, "B.TXT: a file, "));
    // RENAME, which couldn't, moves across volumes too, and speaks as RENAME.
    o = m.com1("RENAME N/R.TXT APPS:/R.TXT");
    CHECK(has(o, " bytes moved to APPS:/R.TXT\r\n"));
    o = m.com1("RENAME NOPE X");
    CHECK(has(o, "RENAME: NOPE: not found\r\n"));
    o = m.com1("MOVE NOPE X");
    CHECK(has(o, "MOVE: NOPE: not found\r\n"));
    // A pattern: every match into a folder.
    o = m.com1("MOVE APPS:/*.TXT N");
    CHECK(has(o, " bytes moved to N/R.TXT\r\n"));
    // A copy that fails leaves the source; and nothing is copied from a volume it couldn't be deleted from.
    o = m.com1("MOUNT APPS: -D");
    o = m.com1("MOUNT APPS: APPS.OOF -RO");
    o = m.com1("MOVE N/R.TXT APPS:/");
    CHECK(has(o, "MOVE: APPS:/R.TXT: write-protected or read-only\r\n"));
    o = m.com1("INFO N/R.TXT");
    CHECK(has(o, "R.TXT: a file, "));
    o = m.com1("MOVE APPS:/M2 M3");
    CHECK(has(o, "MOVE: APPS:/M2: write-protected or read-only\r\n"));
    o = m.com1("INFO M3");
    CHECK(has(o, "INFO: M3: not found\r\n"));
}

TEST(delete_asks_before_a_folders_contents_or_a_patterns_matches_and_y_or_its_switch_deletes)
{
    Shell m;
    std::string o = m.com1("MKDIR X");
    o = m.com1("COPY /System/Startup X/A.TXT");
    o = m.com1("COPY /System/Startup X/B.TXT");
    o = m.com1("MKDIR X/In");
    o = m.com1("COPY /System/Startup X/In/C.TXT");
    // A pattern matching more than one entry: asked; N keeps them, Y deletes them.
    o = asked(m, "DELETE X/*.TXT", "Delete 2 files in X/?" + Q);
    answer(m, 'n');
    o = m.com1("DIR X/*.TXT");
    CHECK(has(o, "2 files, "));
    o = asked(m, "DELETE X/*.TXT", "Delete 2 files in X/?" + Q);
    answer(m, 'Y');
    o = m.com1("DIR X/*.TXT");
    CHECK(has(o, "DIR: X/*.TXT: not found\r\n"));
    // One match: no question.
    o = m.com1("COPY /System/Startup X/D.TXT");
    o = m.com1("DELETE X/*.TXT");
    CHECK(o == "DELETE X/*.TXT\r\n" + ROOT);
    // A folder with something in it: asked, all of it counted; y deletes it all.
    o = asked(m, "DELETE X", "Delete 1 file and 1 folder in X?" + Q);
    answer(m, 'y');
    o = m.com1("INFO X");
    CHECK(has(o, "INFO: X: not found\r\n"));
    // -Y doesn't ask; with its input a file DELETE doesn't take its answer from it, and refuses.
    o = m.com1("MKDIR Y");
    o = m.com1("COPY /System/Startup Y/A.TXT");
    o = m.com1("DELETE Y -Y");
    CHECK(o == "DELETE Y -Y\r\n" + ROOT);
    o = m.com1("MKDIR Z");
    o = m.com1("COPY /System/Startup Z/A.TXT");
    o = m.com1("ECHO Y > ANSWER.TXT");
    o = m.com1("DELETE Z < ANSWER.TXT");
    CHECK(has(o, "DELETE: Z: the folder isn't empty: -Y deletes it and everything in it\r\n"));
    o = m.com1("INFO Z");
    CHECK(has(o, "Z: a folder, 1 entry\r\n"));
    o = m.com1("DELETE Z -Q");
    CHECK(has(o, "DELETE: -Q? (-Y)\r\n"));
    o = m.com1("DELETE Z/*.XYZ");
    CHECK(has(o, "DELETE: Z/*.XYZ: not found\r\n"));
    // A name with a '*' in quotes is itself: only it goes.
    o = m.com1("COPY /System/Startup Z/A*");
    o = m.com1("DELETE \"Z/A*\"");
    o = m.com1("DIR Z");
    CHECK(has(o, "1 file, "));
}

// ---- (the shell 10: hw/future/shell-programs.md, milestone 3) TREE, and TYPE, INFO and KILL as programs -------------

TEST(tree_draws_the_folders_below_a_path_and_with_its_f_switch_their_files_and_sizes)
{
    Shell m;
    for (const char *c : {"MKDIR T", "MKDIR T/A", "MKDIR T/A/X", "MKDIR T/B", "MKDIR \"T/B/Y Z\"", "ECHO hi > T/A/F.TXT",
                          "ECHO hello > T/G.TXT"})
        m.com1(c);
    std::string o = m.com1("TREE T");
    CHECK(has(o, "\r\nSYSTEM:/T/\r\n+-- A/\r\n|   \\-- X/\r\n\\-- B/\r\n    \\-- Y Z/\r\n" + ROOT));
    o = m.com1("TREE T -F");
    CHECK(has(o, "\r\nSYSTEM:/T/\r\n+-- A/\r\n|   +-- F.TXT (4 bytes)\r\n|   \\-- X/\r\n+-- B/\r\n|   \\-- Y Z/\r\n"
                 "\\-- G.TXT (7 bytes)\r\n" + ROOT));
    // The current folder by default; the shell's own isn't changed by TREE's path.
    o = m.com1("CD T/B", "SYSTEM:/T/B> ");
    o = m.com1("TREE", "SYSTEM:/T/B> ");
    CHECK(has(o, "\r\nSYSTEM:/T/B/\r\n\\-- Y Z/\r\n"));
    o = m.com1("TREE SYSTEM:/T/A", "SYSTEM:/T/B> ");
    CHECK(has(o, "\r\nSYSTEM:/T/A/\r\n\\-- X/\r\n"));
    o = m.com1("CD /");
    o = m.com1("TREE T/G.TXT");
    CHECK(has(o, "TREE: T/G.TXT: not a folder\r\n"));
    o = m.com1("TREE NOPE");
    CHECK(has(o, "TREE: NOPE: not found\r\n"));
    o = m.com1("TREE -Q");
    CHECK(has(o, "TREE: -Q? (-F)\r\n"));
    // 26 levels: 25 drawn, each a level further in, and the last one's contents said and left out.
    std::string deep = "D";
    m.com1("MKDIR D");
    for (int i = 0; i < 26; i++)
        m.com1("MKDIR " + (deep += "/a"));
    o = m.com1("TREE D");
    std::string a25;
    for (int i = 0; i < 25; i++)
        a25 += i ? "/a" : "a";
    CHECK(has(o, std::string(4 * 24, ' ') + "\\-- a/\r\n"));
    CHECK(has(o, "TREE: " + a25 + ": too many levels down to draw here (TREE it alone)\r\n"));
    size_t lines = 0;
    for (size_t f = o.find("\\-- a/"); f != std::string::npos; f = o.find("\\-- a/", f + 1))
        lines++;
    CHECK(lines == 25);
}

TEST(type_and_info_take_a_pattern_and_break_ends_type_not_the_shell)
{
    Shell m;
    for (const char *c : {"ECHO one > P1.TXT", "ECHO two > P2.TXT", "MKDIR PDIR.TXT"})
        m.com1(c);
    // Each file that matches under its path; the folder it matches passed over.
    std::string o = m.com1("TYPE P*.TXT");
    CHECK(has(o, "\r\nP1.TXT\r\none\r\nP2.TXT\r\ntwo\r\n" + ROOT));
    o = m.com1("TYPE Q*.TXT");
    CHECK(has(o, "TYPE: Q*.TXT: not found\r\n"));
    o = m.com1("INFO P?.TXT");
    CHECK(in_order(o, {"P1.TXT: a file, 5 bytes; type ", "  attributes: 0 bytes\r\n", "P2.TXT: a file, 5 bytes; type ",
                       "  attributes: 0 bytes\r\n"}));
    o = m.com1("INFO PD*");
    CHECK(has(o, "PDIR.TXT: a folder, 0 entries\r\n"));
    o = m.com1("INFO Q*");
    CHECK(has(o, "INFO: Q*: not found\r\n"));
    // A file of about 6 KB, three seconds of COM1: Break while TYPE shows it ends TYPE, not the shell (a Break to the
    // shell, as when TYPE was built in, has OODOS say so and start the shell again).
    m.com1("ECHO 0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567 > B.TXT");
    for (int i = 0; i < 3; i++)
    {
        m.com1("TYPE B.TXT > C.TXT");
        m.com1("TYPE B.TXT >> C.TXT");
        m.com1("TYPE C.TXT > B.TXT");
        m.com1("TYPE C.TXT >> B.TXT");
    }
    m.fresh();
    m.rig.type("TYPE B.TXT\r");
    REQUIRE(m.rig.wait_for("0123456789", ms(10000)));
    m.rig.run_for(ms(300));
    m.press_break();
    o = m.wait(ROOT, 10000);
    CHECK(has(o, "TYPE: ended by Break\r\n"));
    CHECK(o.find("OODOS: Break") == std::string::npos);
    CHECK(o.size() < 5000); // (ended, not shown whole)
    o = m.com1("ECHO after");
    CHECK(has(o, "after\r\n"));
}

TEST(kill_as_a_program_refuses_the_shell_that_runs_it)
{
    Shell m;
    std::string o = m.com1("KILL 2");
    CHECK(has(o, "KILL: 2: an argument is out of range\r\n"));
    o = m.com1("KILL");
    CHECK(has(o, "KILL: what? (HELP says how)\r\n"));
    o = m.com1("ECHO still here");
    CHECK(has(o, "still here\r\n"));
}

TEST(the_commands_that_are_programs_need_system_and_say_so_without_it)
{
    Shell m;
    // A script, run by a second shell, that unmounts SYSTEM: and tries each; the first shell mounts it again.
    std::string o = m.com1("ECHO MOUNT SYSTEM: -D > APPS:/T.TXT");
    for (const char *c : {"DIR", "COPY A B", "DELETE A", "MOVE A B", "RENAME A B", "MKDIR A", "DATE", "TIME", "MOUNT",
                          "TYPE A", "INFO A", "SETTYPE A B", "KILL 9", "TREE", "EXIT"})
        o = m.com1(std::string("ECHO ") + c + " >> APPS:/T.TXT");
    o = m.com1("SYSTEM:/System/SHELL.816 APPS:/T.TXT");
    for (const char *c : {"DIR", "COPY", "DELETE", "MOVE", "RENAME", "MKDIR", "DATE", "TIME", "MOUNT", "TYPE", "INFO",
                          "SETTYPE", "KILL", "TREE"})
        CHECK(has(o, std::string(c) + ": no such command or program (SYSTEM: isn't mounted)\r\n"));
    CHECK(has(o, "shell: SYSTEM.OOF mounted again as SYSTEM:\r\n"));
    o = m.com1("DIR");
    CHECK(has(o, " bytes; 1 folder\r\n"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
