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
 * /System/Commands, and the system's help, OODOS.HLP, in /System/Help; syscard.img ATTR.816 too (OOShell 12: attribute
 * items and flags set on a file, for INFO). What is checked is what the shell and its commands say, never an address or
 * a size. (OOShell 12) STATUS's uptime arithmetic, oodos2/shell/uptime.c, is compiled into this test for the host too.
 * (OOShell 14, OODOS 2.10) CARDS: the cards and their firmware against the machine as the bus answers, and an unknown
 * feature bit (the kernel's read of it patched) shown by -v. (OOShell 15, OODOS 2.12) MODE: the card's screen modes,
 * and the console in another; (OODOS 2.14, oodos#168) on COM1, which has none, said so.
 */

#include "kernel_rig.h"
#include "kit.h"
#include "serial_card.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string DEFCARD = OODOS_DEFCARD, NOSYS = OODOS_NOSYS;
    const std::string REALCARD = OODOS_REALCARD; // ((2.18, oodos#291) the card make -C oodos2 card makes, itself)
    const std::string ROOT = "SYSTEM:/> ";
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI
    // (the shell 8) the editing keys' HID usages, Escape, Backspace and the modifiers
    constexpr uint8_t UP = 0x52, DOWN = 0x51, RIGHT = 0x4F, LEFT = 0x50, HOME = 0x4A, END = 0x4D, INSERT = 0x49,
                      DELETE = 0x4C, PAGE_UP = 0x4B, PAGE_DOWN = 0x4E, ESCAPE = 0x29, BACKSPACE = 0x2A,
                      LEFT_CTRL = 0xE0, LEFT_ALT = 0xE2;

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

    // Text typed on the USB keyboard (type_usb()) comes out exactly as written, whatever the card's Caps Lock is
    // (ooe-6502#66).

    /// The kit booted from a card to the shell's first prompt.
    struct Shell : Boot
    {
        /// `first`: what COM1 says last before the first prompt ((2.18) the real card's, ROOT alone: with its plate,
        /// LOGO.SIX, COM1's shell asks its far end about sixel first, and the prompt comes after the question).
        /// (2.18) On another kit, `kit`.
        explicit Shell(const std::string &card = CARD, const std::string &first = "\r\n" + ROOT,
                       const std::string &kit = KIT)
            : Boot(make(card), kit)
        {
            REQUIRE(until(first));
            // ((2.13, oodos#95) and the main screen's shell at its prompt: Startup, which mounts APPS, is its.)
            REQUIRE(screen_ready(*this));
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
            return wait_com1(prompt, limit_ms);
        }
        /// (2.13, oodos#95) The main screen's shell, the USB keyboard's: at its prompt, its output read as it is sent
        /// to the screen (`out` from the line typed on: oodos#207's stream, kernel_rig.h's TermStream).
        void to_screen()
        {
            if (main_screen)
                return;
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }
        /// `line` typed on the USB keyboard at the main screen's shell, then the screen until `prompt` comes again:
        /// what it shows from the line typed on; the screen then, in `screen`.
        std::string usb(const std::string &line, const std::string &prompt = ROOT, unsigned limit_ms = 30000)
        {
            to_screen();
            screen_mark(*this);
            marked = true;
            REQUIRE(rig.type_usb(line + "\r"));
            const std::string o = wait(prompt, limit_ms);
            REQUIRE(settle(*this)); // ((oodos#207) the output complete and the machine quiet: then the screen read)
            screen = rig.screen_text();
            return o;
        }
        /// COM1 (or, at the main screen's shell, the screen) until `prompt` comes again: what was said so far.
        std::string wait(const std::string &prompt, unsigned limit_ms)
        {
            if (main_screen)
            {
                std::string o = screen_prompt(*this, limit_ms, prompt);
                marked = false;
                REQUIRE(!o.empty());
                return o;
            }
            return wait_com1(prompt, limit_ms);
        }
        std::string wait_com1(const std::string &prompt, unsigned limit_ms)
        {
            // (2.14, oodos#182) COM1 read as a terminal shows it (kernel_rig.h's com1_text: the debug channel's
            // markers hidden), so not by the test API's wait_for, which matches its raw bytes: what comes from now on
            // into `out`, the machine run 16 ms at a time until the prompt is in it.
            const std::string want = "\r\n" + prompt;
            const size_t from = out.size();
            bool got = false;
            for (unsigned t = 0;; t += 16)
            {
                out += com1_text(rig.take_output());
                if ((got = out.find(want, from) != std::string::npos) || t >= limit_ms)
                    break;
                rig.run_for(ms(16));
            }
            if (!got)
                std::printf("  no prompt \"%s\" in:\n%s\n", prompt.c_str(), out.c_str());
            REQUIRE(got);
            return out;
        }
        /// (2.13) COM1's shell again after the main screen's.
        void to_com1()
        {
            main_screen = screen_log = false;
            rig.take_output();
            out.clear();
            seen = 0;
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
            to_screen();
            if (!marked)
                screen_mark(*this);
            marked = true;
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
        /// What was said so far cleared (at the main screen's shell: `out` from the cursor's row on).
        void fresh()
        {
            if (main_screen)
            {
                screen_mark(*this);
                marked = true;
                return;
            }
            rig.take_output();
            out.clear();
        }
        /// `text` typed on the USB keyboard (the main screen's shell's), no Return.
        void typed(const std::string &text)
        {
            to_screen();
            if (!marked)
                screen_mark(*this);
            marked = true;
            REQUIRE(rig.type_usb(text));
        }
        bool marked = false; // (the main screen's shell) `out` begun at the line being typed
        /// `line` typed on the USB keyboard with Return, its prompt sent after it, and the screen cleared by it: the
        /// prompt alone on its top row. The screen then, in `screen`.
        std::string cleared(const std::string &line)
        {
            to_screen();
            fresh();
            REQUIRE(rig.type_usb(line + "\r"));
            const std::string o = wait(ROOT, 10000);
            REQUIRE(settle(*this)); // ((oodos#207) the output complete and the machine quiet: then the screen read)
            std::string bare = ROOT;
            bare.erase(bare.find_last_not_of(' ') + 1);
            const auto rows = screen_rows(rig);
            const bool got = rows.size() == 1 && rows[0] == bare;
            if (!got)
                std::printf("  no clear and prompt on the screen:\n%s\n", console_text(rig).c_str());
            REQUIRE(got);
            screen = rig.screen_text();
            return o;
        }
        /// Return on the USB keyboard, then the screen until the prompt; the screen then, in `screen`.
        std::string enter()
        {
            to_screen();
            if (!marked)
                screen_mark(*this);
            REQUIRE(rig.type_usb("\r"));
            const std::string o = wait(ROOT, 30000);
            REQUIRE(settle(*this)); // ((oodos#207) the output complete and the machine quiet: then the screen read)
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

    /// The lines of `text` (each ended CR LF), without their ends; a blank one as "".
    std::vector<std::string> lines_of(const std::string &text)
    {
        std::vector<std::string> v;
        for (size_t at = 0, end; (end = text.find("\r\n", at)) != std::string::npos; at = end + 2)
            v.push_back(text.substr(at, end - at));
        return v;
    }

    /// `o` matches the regular expression `re` somewhere (std::regex_search).
    bool like(const std::string &o, const std::string &re)
    {
        const bool got = std::regex_search(o, std::regex(re));
        if (!got)
            std::printf("  no match for /%s/ in:\n%s\n", re.c_str(), o.c_str());
        return got;
    }

    /// The date INFO says, as a pattern: yyyy-mm-dd hh:mm:ss.
    const std::string DATE = R"(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)";

    /// FONT's count line for every card's /System/Fonts, and `more_families` and `more_fonts` beside them: the
    /// families and the .PSF files oodos2/fonts/card.txt lists ("7 families, 19 fonts; * on the card").
    std::string fonts_line(unsigned more_families = 0, unsigned more_fonts = 0)
    {
        std::ifstream f(OODOS_FONT_LIST);
        REQUIRE(f.good());
        std::set<std::string> families;
        unsigned fonts = 0;
        for (std::string l; std::getline(f, l);)
        {
            const size_t bar = l.find('|');
            if (l.empty() || l[0] == '#' || bar == std::string::npos)
                continue;
            families.insert(l.substr(0, l.find_last_not_of(' ', bar - 1) + 1));
            const size_t name = l.find_first_not_of(' ', bar + 1), end = l.find_first_of(" |", name);
            const std::string file = l.substr(name, end - name);
            fonts += file.size() > 4 && file.compare(file.size() - 4, 4, ".PSF") == 0;
        }
        return std::to_string(families.size() + more_families) + " families, " + std::to_string(fonts + more_fonts) +
               " fonts; * on the card\r\n";
    }
} // namespace

// ---- the boot ------------------------------------------------------------------------------------------------------

TEST(the_kernel_mounts_system_oof_runs_startup_and_comes_to_the_prompt)
{
    Shell m;
    CHECK(in_order(m.kernel(), {BANNER, "Files: OOFS.BIN", "System: SYSTEM.OOF mounted as SYSTEM:\r\n", ROOT}));
    CHECK(m.kernel().find("OODOS: no shell") == std::string::npos);
    // ((2.13, oodos#95) Startup is the main screen's shell's: what it says, on the screen, not on COM1.)
    REQUIRE(screen_ready(m));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    m.screen = m.rig.screen_text();
    CHECK(in_order(m.screen, {"APPS: mounted (APPS.OOF)\n", "Startup ran\n"}));
    CHECK(m.kernel().find("Startup ran") == std::string::npos);
    CHECK(m.on_screen("Startup ran"));
    CHECK(m.screen.find("SYSTEM:/>") != std::string::npos); // (the screen's text has no trailing spaces)
    // (VER's lines: ver_and_info_say_the_same_bytes_on_the_screen_on_com1_and_into_a_file.)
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
    CHECK(has(o, "3 files, ")); // the shell, Startup and (OOShell 21) Environment
}

TEST(no_system_oof_is_said_and_the_kernels_console_waits_for_return)
{
    Boot m(Shell::make(NOSYS));
    const std::string why = "OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error 4\r\n";
    const std::string console = "OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.\r\n";
    REQUIRE(m.until(console));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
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
    CHECK(has(o, "SYSTEM:   16384 KB, "));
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
    CHECK(m.on_screen("NOTES.TXT:"));
    CHECK(m.on_screen("  Kind:        file"));
    CHECK(m.on_screen("  Type:        ABCD"));
    CHECK(m.on_screen("  Creator:     OOD2"));
    CHECK(m.on_screen("  Flags:       none"));
    o = m.usb("INFO WORK");
    CHECK(m.on_screen("WORK:"));
    CHECK(m.on_screen("  Entries:     1"));
    // (the shell 9: DELETE is a program) A folder with something in it is asked about, not refused; N keeps it.
    m.rig.take_output();
    m.out.clear();
    m.rig.type("DELETE WORK\r");
    REQUIRE(m.rig.wait_for("Delete 1 file in WORK? (Y/N) ", ms(30000)));
    m.rig.type("N");
    REQUIRE(m.rig.wait_for("(Y/N) N\r\n" + ROOT, ms(30000)));
    o = m.usb("INFO WORK");
    CHECK(m.on_screen("  Entries:     1"));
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
    // (OOShell 12: hw/future/command-output.md) The values at column 11; the uptime as h:mm (just after the boot, 0:00),
    // -v's with its seconds; checked by form, as the figures move. ((2.13, oodos#95) Two running: the shells of the
    // main screen and of COM1.)
    const std::string plain = "Status:    up \\d+:\\d\\d\r\n"
                              "Programs:  2 running\r\n"
                              "CPUs:      1 running\r\n"
                              "Memory:    \\d+ KB free; bank 0's pool \\d+ bytes free\r\n",
                      verbose = "Status:    up \\d+:\\d\\d:\\d\\d\r\n"
                                "Programs:  2 running\r\n"
                                "CPUs:      1 running\r\n"
                                "Memory:    \\d+ KB free; bank 0's pool \\d+ bytes free\r\n"
                                "\r\n"
                                "IRQs:      \\d+ spurious, \\d+ unclaimed\r\n"
                                "Keys:      0 lost to a full queue\r\n";
    Shell m;
    std::string o = m.usb("STATUS");
    CHECK(like(o, "STATUS\r\n" + plain + "\x1b\\[6n" + ROOT + "$")); // ((oodos#207) ASK: the screen asked where its cursor is)
    CHECK(m.on_screen("Programs:  2 running"));
    o = m.usb("STATUS -v");
    CHECK(like(o, "STATUS -v\r\n" + verbose + "\x1b\\[6n" + ROOT + "$"));
    CHECK(m.on_screen("Keys:      0 lost to a full queue"));
    // On COM1, and into a file, the same lines.
    o = m.com1("STATUS -V");
    CHECK(like(o, "STATUS -V\r\n" + verbose + ROOT + "$"));
    o = m.com1("STATUS -v > S.TXT");
    CHECK(o == "STATUS -v > S.TXT\r\n" + ROOT);
    o = m.com1("TYPE S.TXT");
    CHECK(like(o, "TYPE S.TXT\r\n" + verbose + ROOT + "$"));
    o = m.usb("ECHO hello, world");
    CHECK(m.on_screen("hello, world"));
    // ^T while a line is being typed: STATUS's three lines, then the prompt and the line again ((2.13) the main
    // screen's: ^T and the line on its USB keyboard).
    m.typed("ECHO ab");
    m.key(0x17, LEFT_CTRL); // (T's usage)
    const std::regex again("ECHO ab\r\n" + plain + "SYSTEM:/> ECHO ab$");
    bool shown = false;
    for (unsigned t = 0; t < 5000 && !shown; t += 16)
    {
        m.rig.run_for(ms(16));
        m.take();
        shown = std::regex_search(m.out, again);
    }
    CHECK(like(m.out, "ECHO ab\r\n" + plain + "SYSTEM:/> ECHO ab$"));
    o = m.usb("c");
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
    // ((2.13, oodos#95) COM1's shell is ID 64, the last record's.)
    CHECK(in_order(o, {"two: args [exit 0]", "two: id 3", "two: parent 64", "two: cwd APPS:/BIN"}));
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

// (OODOS 2.18, oodos#291) The card make -C oodos2 card makes, itself (CMakeLists.txt's oo2_realcard): EDIT.APP and
// BASIC.APP are in SYSTEM:/Applications, no longer in /System/Commands, and the default PATH, as the card's
// Environment sets it, finds each by its name: WHICH says where, and each, typed at the main screen's shell, starts on
// its second screen (ESC [ ? 1049 h), waits for a key, and ends by its key (EDIT Alt+F4, Basic Alt+X) back at the
// prompt. Guards EDIT or BASIC not found by name once they left /System/Commands, through the default PATH (a string
// in mksyscard.py), or put somewhere else by the card's rule.
TEST(shell_runs_an_application_by_name)
{
    Shell m(REALCARD, ROOT);
    CHECK(has(m.com1("SET PATH"), "\r\nPATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications\r\n"));
    CHECK(has(m.com1("WHICH EDIT"), "\r\nSYSTEM:/Applications/EDIT.APP\r\n"));
    CHECK(has(m.com1("WHICH BASIC"), "\r\nSYSTEM:/Applications/BASIC.APP\r\n"));
    constexpr uint8_t F4 = 0x3D, X = 0x1B;
    m.to_screen();
    for (const auto &[name, key, title] :
         {std::make_tuple("EDIT", F4, "Edit 1.0"), std::make_tuple("BASIC", X, "Basic 2.0")})
    {
        screen_mark(m);
        REQUIRE(m.rig.type_usb(std::string(name) + "\r"));
        REQUIRE(screen_until(m, "\x1b[?1049h", 60000));
        REQUIRE(settle(m, 60000)); // (up, waiting for a key)
        CHECK(has(m.rig.screen_text(), title));
        REQUIRE(m.rig.usb_key(LEFT_ALT, true));
        REQUIRE(m.rig.usb_key(key, true));
        REQUIRE(m.rig.usb_key(key, false));
        REQUIRE(m.rig.usb_key(LEFT_ALT, false));
        REQUIRE(run_until(m, [&] { return line_and_prompt(m.scr, ROOT); }, 30000));
    }
}

TEST(path_s_order_alone_decides_and_a_name_in_the_current_folder_runs_before_the_systems)
{
    Shell m;
    // (OOShell 22, oodos#214: the owner's decision 3, 2026-12-22, the commands-first rule of 2026-12-12 dropped) A
    // DIR.816 in the current folder (ASM.816's copy, which says "asm: args"): with the card's PATH, ".;SYSTEM:/System/
    // Commands", it runs for DIR, as any name in the current folder does.
    std::string o = m.com1("CD APPS:/", "APPS:/> ");
    o = m.com1("COPY SYSTEM:/System/Commands/ASM.816 DIR.816", "APPS:/> ");
    o = m.com1("DIR x5", "APPS:/> ");
    CHECK(in_order(o, {"asm: args [x5]\r\n", "DIR: exit code 5\r\n"}));
    CHECK(has(m.com1("WHICH DIR", "APPS:/> "), "\r\nAPPS:/DIR.816\r\n"));
    // The same name in two entries: the earlier runs. The system's first: its DIR lists the copy, which doesn't run.
    o = m.com1("SET PATH=SYSTEM:/System/Commands;.", "APPS:/> ");
    o = m.com1("dir", "APPS:/> ");
    CHECK(has(o, "DIR.816"));
    CHECK(o.find("asm: args") == std::string::npos);
    CHECK(has(m.com1("WHICH DIR", "APPS:/> "), "\r\nSYSTEM:/System/Commands/DIR.816\r\n"));
    // The copy still runs by its path.
    o = m.com1("./DIR x0", "APPS:/> ");
    CHECK(has(o, "asm: args [x0]\r\n"));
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
    // ((2.13, oodos#95) the main screen's: Break is its USB keyboard's, and so are the keys typed ahead.)
    m.typed("ASM s\r");
    REQUIRE(screen_until(m, "asm: far 2 two", 10000));
    m.typed("ECHO typed ahead\r");
    REQUIRE(keys_sent(m)); // ((oodos#207) the keys typed ahead all read before Break)
    const uint8_t code = code_bank(m, "ASM"); // ((oodos#207) spinning in its own code when Break comes)
    REQUIRE(run_until(m, [&] { return m.rig.regs816().pbr == code; }, 5000));
    m.press_break();
    std::string o = m.wait(ROOT, 10000);
    CHECK(has(o, "ASM: ended by Break\r\n"));
    REQUIRE(settle(m)); // (the keys read, nothing left to run: the line typed ahead would have run by now)
    CHECK(m.out.find("typed ahead\r\n") == std::string::npos);
    o = m.usb("ECHO after");
    CHECK(m.on_screen("after"));
}

TEST(break_at_the_prompt_starts_the_shell_again_and_twice_leaves_to_the_monitor)
{
    Shell m;
    // ((2.13, oodos#95) the main screen's shell: Break is its USB keyboard's.)
    std::string o = m.usb("CD APPS:/BIN", "APPS:/BIN> ");
    m.fresh();
    m.press_break();
    // The shell ended by Break: said by the kernel, and the shell again, in the folder it was in, without Startup.
    o = m.wait("APPS:/BIN> ", 10000);
    CHECK(has(o, "OODOS: Break (another within a second: the ROM's monitor)\r\n"));
    CHECK(o.find("Startup ran") == std::string::npos);
    m.rig.run_for(ms(1500));
    m.rig.take_output();
    m.press_break();
    m.rig.run_for(ms(200));
    m.press_break();
    std::string c1; // (COM1's: the kernel's words, which go to both terminals, and the monitor's)
    for (unsigned t = 0; t < 15000 && c1.find(MONITOR) == std::string::npos; t += 16)
    {
        m.rig.run_for(ms(16));
        c1 += m.rig.take_output();
    }
    REQUIRE(has(c1, MONITOR));
    CHECK(has(c1, "OODOS: Break twice: to the ROM's monitor\r\n"));
}

TEST(exit_starts_the_shell_again_and_monitor_leaves)
{
    Shell m;
    // ((2.13, oodos#95) the main screen's shell: the one whose folder the kernel keeps for the next.)
    std::string o = m.usb("CD APPS:/", "APPS:/> ");
    o = m.usb("EXIT", "APPS:/> ");
    CHECK(o.find("Startup ran") == std::string::npos);
    CHECK(o.find("OODOS:") == std::string::npos);
    // A shell run by name is a program like another: EXIT ends it, back to the one that ran it.
    o = m.usb("SYSTEM:/System/SHELL.816", "APPS:/> ");
    o = m.usb("STATUS", "APPS:/> ");
    CHECK(has(o, "Programs:  3 running\r\n")); // ((2.13) with COM1's shell)
    o = m.usb("EXIT 5", "APPS:/> ");
    CHECK(has(o, "SYSTEM:/System/SHELL.816: exit code 5\r\n"));
    // COM1's EXIT: its shell again at once (the kernel's message to both terminals, none).
    m.to_com1();
    o = m.com1("EXIT", "APPS:/> ");
    CHECK(o.find("OODOS:") == std::string::npos);
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb("MONITOR\r"));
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
    // On the USB keyboard: DI is DIR alone of the built-ins (not DATE or DELETE), filled in with a space after it
    // (the cursor after the space); Return runs it. ((oodos#207) The screen is sent "DI" as typed, then "R ".)
    m.typed("DI\t");
    REQUIRE(screen_until(m, "DIR "));
    REQUIRE(settle(m));
    const auto col = m.rig.label_long("sc_col");
    REQUIRE(col.has_value());
    CHECK(m.rig.peek_physical(0xF900 + (*col & 0xFF)) == (ROOT + "DIR ").size());
    std::string o = m.enter();
    CHECK(o.rfind("DIR \r\n", 0) == 0);
    CHECK(m.on_screen("System/"));
    CHECK(has(o, " bytes; 2 folders"));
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
    // ((oodos#207) The prompt and the line sent again, then the screen: (2.13, oodos#95) the main screen's, the line
    // alone on it, at its top.)
    REQUIRE(screen_until(m, "ECHO abSYSTEM:/> ECHO ab", 5000)); // (the clear itself is no byte of the stream)
    REQUIRE(settle(m));
    const auto rows = screen_rows(m.rig);
    CHECK(rows.size() == 1);
    REQUIRE(!rows.empty());
    CHECK(rows[0] == "SYSTEM:/> ECHO ab");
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
    for (unsigned i = 1; i <= 11; ++i) // ((2.13, oodos#95) at the main screen's shell: the history is each shell's)
        o = m.usb("ECHO h" + std::to_string(i));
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
    REQUIRE(settle(m)); // ((oodos#207) the key read, the shell waiting again)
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

// Guards the line's editing across the screen's last column (oodos#108): since a character written there leaves the
// cursor on it (oodos#91), Backspace back over the row's end took back the wrong cell, and a move back from the next
// row landed a column short. The line's two rows read from the screen, as edited.
TEST(the_line_editor_edits_across_the_last_column)
{
    Shell m;
    const std::string as(64, 'a');
    m.fresh();
    m.typed("ECHO " + as + "abcd"); // "SYSTEM:/> ECHO " and 65 a's fill the row; b, c and d on the next
    m.key(BACKSPACE, 0, 4);         // back over the row's end: the last a taken back too
    m.typed("XY");                  // X in the last column, Y on the next row
    m.key(LEFT, 0, 2);              // back on to X, in the last column
    m.typed("Z");                   // inserted: Z there, X and Y on the next row
    std::string o = m.enter();
    CHECK(has(o, "\r\n" + as + "ZXY\r\n"));
    CHECK(m.on_screen(ROOT + "ECHO " + as + "Z"));
    CHECK(m.on_screen("XY"));
}

// Guards Esc swallowing the key after it (the shell before 8 waited for a '[' and dropped what came), Esc alone not
// taking back the line, a sequence leaving its tail on the line, a terminal's arrows on COM1, and LF still Return.
// Guards Up and Down with Ctrl or Alt held stepping through the history as plain Up and Down (oodos#27: with a
// modifier they do nothing), and plain Up no longer recalling once they're dropped.
TEST(up_and_down_with_ctrl_or_alt_leave_the_line_and_the_history_alone)
{
    Shell m;
    m.fresh();
    m.typed("ECHO old");
    std::string o = m.enter();
    CHECK(has(o, "\r\nold\r\n"));
    m.fresh();
    m.typed("ECHO new");
    m.key(UP, LEFT_CTRL);
    m.key(UP, LEFT_ALT);
    m.key(DOWN, LEFT_CTRL);
    m.key(DOWN, LEFT_ALT);
    o = m.enter();
    CHECK(has(o, "\r\nnew\r\n"));
    m.fresh();
    m.key(UP);
    o = m.enter();
    CHECK(has(o, "\r\nnew\r\n")); // plain Up: the last line, as before
}

TEST(esc_alone_takes_back_the_line_and_a_terminals_sequences_are_read_whole)
{
    Shell m;
    m.fresh();
    m.typed("ECHO gone");
    m.key(ESCAPE);
    REQUIRE(settle(m, 15000, true)); // ((oodos#207) Esc read and its wait for a sequence run out: taken alone)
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
    m.to_com1();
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
    screen_mark(m); // ((oodos#207) the screen's output from here)
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb("REBOOT\r"));
    // The kernel's last line, then the ROM from its start: its boot record called again, the kernel's banner, the
    // Startup, the prompt.
    REQUIRE(m.until("OODOS: to the ROM's cold boot\r\n"));
    m.wait_com1(ROOT, 60000); // ((2.14, oodos#182) COM1 as a terminal shows it)
    CHECK(in_order(m.out, {"OODOS: to the ROM's cold boot\r\n", CALLED, BANNER, "System: SYSTEM.OOF mounted as SYSTEM:\r\n",
                           ROOT}));
    // ((2.13, oodos#95) Startup, the main screen's shell's, on the screen.)
    REQUIRE(screen_ready(m));
    CHECK(has(m.scr, "\r\nStartup ran\r\n"));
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
    // Alone, on the console (oodos#45): the contents, its title and straight on, the topics by chapter in two
    // columns, the commands' names in five (oodos#169: four ran past COM1's 24 rows); then the books on one line. One
    // screen: no stop.
    std::string o = m.com1("HELP -T");
    CHECK(o.find(more) == std::string::npos);
    CHECK(has(o, "\r\nOODOS: the topics and commands of the User's Guide\r\nTopics\r\n  1. Starting\r\n"));
    CHECK(has(o, "\r\n     Jobs" + std::string(32, ' ') + "Errors\r\n"));
    CHECK(has(o, "\r\nCommands (HELP name shows one)\r\n  BENCH        "));
    CHECK(has(o, "\r\n\r\nBooks: OODOS (HELP word looks in each; HELP book/word in one)\r\n"));
    CHECK(o.find("[..") == std::string::npos);
    // To a file, the whole of it, no stop: the contents, then the books.
    o = m.com1("HELP > H.TXT");
    o = m.com1("TYPE H.TXT");
    CHECK(o.find(more) == std::string::npos);
    CHECK(in_order(o, {"OODOS: the topics and commands of the User's Guide\r\n", "  MKDIR ",
                       "Books: OODOS (HELP word looks in each; HELP book/word in one)\r\n"}));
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
    o = m.com1("HELP -T prompt");
    CHECK(has(o, "\r\nThe prompt\r\n\r\nThe prompt is the current folder"));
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
    CHECK(has(now, "  Type:        ABCD\r\n  Creator:     OOD2\r\n"));
    for (const char *l : {"  Flags:", "  Created:", "  Modified:"})
    {
        CHECK(!line_of(now, l).empty());
        CHECK(line_of(now, l) == line_of(was, l));
    }
    // Into a folder that is there: under its own name.
    o = m.com1("COPY F APPS:/G");
    CHECK(has(o, " bytes copied to APPS:/G/F/In/B.TXT\r\n"));
    // A bundle stays a bundle, and runs.
    o = m.com1("COPY /System/Commands/TOOL.APP APPS:/");
    o = m.com1("INFO APPS:/TOOL.APP");
    CHECK(has(o, "TOOL.APP:\r\n  Kind:        bundle\r\n"));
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
    CHECK(has(o, "B.TXT:\r\n  Kind:        file\r\n"));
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
    CHECK(has(o, "R.TXT:\r\n  Kind:        file\r\n"));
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
    CHECK(has(o, "Z:\r\n  Kind:        folder\r\n  Entries:     1\r\n"));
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
    CHECK(in_order(o, {"P1.TXT:\r\n  Kind:        file\r\n  Size:        5 bytes\r\n", "\r\n\r\n",
                       "P2.TXT:\r\n  Kind:        file\r\n  Size:        5 bytes\r\n"}));
    o = m.com1("INFO PD*");
    CHECK(has(o, "PDIR.TXT:\r\n  Kind:        folder\r\n  Entries:     0\r\n"));
    o = m.com1("INFO Q*");
    CHECK(has(o, "INFO: Q*: not found\r\n"));
    // A file of about 92 KB: Break while TYPE shows it ends TYPE, not the shell (a Break to the shell, as when TYPE
    // was built in, has OODOS say so and start the shell again). ((2.13, oodos#95) on the main screen, whose Break the
    // USB keyboard's is, and which shows it faster than COM1 did the 6 KB it was.)
    m.com1("ECHO 0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567 > B.TXT");
    for (int i = 0; i < 5; i++)
    {
        m.com1("TYPE B.TXT > C.TXT");
        m.com1("TYPE B.TXT >> C.TXT");
        m.com1("TYPE C.TXT > B.TXT");
        m.com1("TYPE C.TXT >> B.TXT");
    }
    m.typed("TYPE B.TXT\r");
    REQUIRE(screen_until(m, "0123456789", 10000)); // ((oodos#207) TYPE showing it: Break now)
    m.press_break();
    o = m.wait(ROOT, 10000);
    CHECK(has(o, "TYPE: ended by Break\r\n"));
    CHECK(o.find("OODOS: Break") == std::string::npos);
    CHECK(o.size() < 90000); // (ended, not shown whole)
    o = m.usb("ECHO after");
    CHECK(has(o, "after\r\n"));
}

TEST(kill_as_a_program_refuses_the_shell_that_runs_it)
{
    Shell m;
    // ((2.13, oodos#95) each shell's: the main screen's ID 2, COM1's ID 64.)
    std::string o = m.com1("KILL 64");
    CHECK(has(o, "KILL: 64: an argument is out of range\r\n"));
    o = m.usb("KILL 2");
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
                          "TYPE A", "INFO A", "SETTYPE A B", "KILL 9", "TREE", "FONT", "CARDS", "EXIT"})
        o = m.com1(std::string("ECHO ") + c + " >> APPS:/T.TXT");
    o = m.com1("SYSTEM:/System/SHELL.816 APPS:/T.TXT");
    for (const char *c : {"DIR", "COPY", "DELETE", "MOVE", "RENAME", "MKDIR", "DATE", "TIME", "MOUNT", "TYPE", "INFO",
                          "SETTYPE", "KILL", "TREE", "FONT", "CARDS"})
        CHECK(has(o, std::string(c) + ": no such command or program (SYSTEM: isn't mounted)\r\n"));
    CHECK(has(o, "shell: SYSTEM.OOF mounted again as SYSTEM:\r\n"));
    o = m.com1("DIR");
    CHECK(has(o, " bytes; 2 folders\r\n"));
}

// ---- (OOShell 12, OODOS 2.9: hw/future/font-manager.md, milestones 1 and 2) FONT: the fonts in /System/Fonts listed

TEST(font_lists_each_family_its_sizes_and_its_licence)
{
    Shell m;
    // Every card's /System/Fonts (oodos2/fonts/card.txt, as oodos2/Makefile's card): in name order, the sizes from
    // each file's header, the licence from ABOUT.TXT's "Licence:" line; (milestone 2) the console's font marked, and a
    // * after a size the video card holds (at boot the built-in alone, OO Term 8x16); (milestone 4) within 79
    // columns, a family's sizes that don't fit going on over the next line.
    std::string o = m.com1("FONT");
    CHECK(has(o, "\r\nFamily    Sizes                                              Licence\r\n"
                 "Cozette   8x13                                               MIT\r\n"
                 "Fixed     4x6  5x7  5x8  6x9  6x10  6x12  6x13  7x13  7x14   Public domain\r\n"
                 "          8x13\r\n"
                 "Gohufont  6x11  8x14                                         WTFPL\r\n"
                 "OO Term   6x12  8x14  8x16 (console)*                        OFL-1.1 (Terminus)\r\n"
                 "Spleen    8x16                                               BSD-2-Clause\r\n"
                 "Unifont   8x16                                               OFL-1.1\r\n"
                 "VGA       8x16                                               CC-BY-SA-4.0\r\n" +
                     fonts_line() + ROOT));
    // A family of our own: a copy of a font under another size's name is listed by its header's size; a file that
    // isn't a font is said, and left out; with no ABOUT.TXT and no licence's file beside it, "none given" (oodos#71: it
    // was a blank); letters in either case in name order.
    for (const char *c : {"MKDIR \"/System/Fonts/aa Mine\"",
                          "COPY /System/Fonts/Spleen/8x16.PSF \"/System/Fonts/aa Mine/4x4.PSF\"",
                          "COPY /System/Startup \"/System/Fonts/aa Mine/8x8.PSF\""})
        m.com1(c);
    o = m.com1("FONT");
    CHECK(has(o, "FONT: SYSTEM:/System/Fonts/aa Mine/8x8.PSF: not a PSF2 font\r\n"));
    CHECK(has(o, "\r\naa Mine   8x16                                               none given\r\nCozette   8x13 "));
    CHECK(has(o, fonts_line(1, 1)));
    // (milestone 2) A family not installed, and a switch FONT hasn't, are said.
    o = m.com1("FONT Nope");
    CHECK(has(o, "FONT: Nope 8x16: not installed (FONT lists the fonts)\r\n"));
    o = m.com1("FONT -X");
    CHECK(has(o, "FONT: -X? (-L, -P, -C, -I or -R)\r\n"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}

// ---- (OOShell 12: hw/future/command-output.md) VER's, INFO's and STATUS's lines --------------------------------------

TEST(info_says_a_label_and_a_value_a_line_for_a_file_a_folder_a_bundle_a_root_and_a_patterns_matches)
{
    Shell m;
    for (const char *c : {"MKDIR WORK", "COPY /System/Startup WORK/NOTICE.TXT", "COPY /System/Startup WORK/LETTER.TXT",
                          "SETTYPE WORK/LETTER.TXT TEXT OOED"})
        m.com1(c);
    std::string o = m.com1("ATTR WORK/LETTER.TXT");
    REQUIRE(has(o, "attr: done\r\n"));
    o = m.com1("ATTR +WORK/X.TXT");
    REQUIRE(has(o, "attr: done\r\n"));
    // A file: its name, then each label at two spaces and its value at column 15; no Attributes line, as it has none.
    const std::string notice = "NOTICE.TXT:\r\n"
                               "  Kind:        file\r\n"
                               "  Size:        \\d+ bytes\r\n"
                               "  Type:        TEXT\r\n"
                               "  Creator:     none\r\n"
                               "  Flags:       none\r\n"
                               "  Created:     " + DATE + "\r\n"
                               "  Modified:    " + DATE + "\r\n";
    o = m.com1("INFO WORK/NOTICE.TXT");
    CHECK(like(o, "^INFO WORK/NOTICE.TXT\r\n" + notice + ROOT + "$"));
    // A file with attribute items: one a line, in the stream's order, OOFS's name for a tag of its own, an
    // application's tag with none, the sizes right-aligned; flags with commas.
    const std::string letter = "LETTER.TXT:\r\n"
                               "  Kind:        file\r\n"
                               "  Size:        \\d+ bytes\r\n"
                               "  Type:        TEXT\r\n"
                               "  Creator:     OOED\r\n"
                               "  Flags:       locked, archived\r\n"
                               "  Created:     " + DATE + "\r\n"
                               "  Modified:    " + DATE + "\r\n"
                               "  Attributes:  BKUP  backup date   4 bytes\r\n"
                               "               CMNT  comment      31 bytes\r\n"
                               "               edit                6 bytes\r\n";
    o = m.com1("INFO WORK/LETTER.TXT");
    CHECK(like(o, "^INFO WORK/LETTER.TXT\r\n" + letter + ROOT + "$"));
    const std::string x = "X.TXT:\r\n"
                          "  Kind:        file\r\n"
                          "  Size:        1 byte\r\n"
                          "  Type:        TEXT\r\n"
                          "  Creator:     none\r\n"
                          "  Flags:       none\r\n"
                          "  Created:     " + DATE + "\r\n"
                          "  Modified:    " + DATE + "\r\n";
    // A pattern: each match's block in the folder's order, a blank line between, none after the last.
    o = m.com1("INFO WORK/*.TXT");
    CHECK(like(o, "^INFO WORK/\\*.TXT\r\n" + letter + "\r\n" + notice + "\r\n" + x + ROOT + "$"));
    // A folder: its entries, no size, type or creator.
    o = m.com1("INFO WORK");
    CHECK(like(o, "^INFO WORK\r\n"
                  "WORK:\r\n"
                  "  Kind:        folder\r\n"
                  "  Entries:     3\r\n"
                  "  Flags:       none\r\n"
                  "  Created:     " + DATE + "\r\n"
                  "  Modified:    " + DATE + "\r\n" + ROOT + "$"));
    // A bundle: its type and creator too.
    o = m.com1("INFO /System/Commands/TOOL.APP");
    CHECK(like(o, "^INFO /System/Commands/TOOL.APP\r\n"
                  "TOOL.APP:\r\n"
                  "  Kind:        bundle\r\n"
                  "  Entries:     1\r\n"
                  "  Type:        none\r\n"
                  "  Creator:     none\r\n"
                  "  Flags:       bundle\r\n"
                  "  Created:     " + DATE + "\r\n"
                  "  Modified:    " + DATE + "\r\n" + ROOT + "$"));
    // A volume's root: named as the volume, whichever way it was asked for.
    for (const char *root : {"/", "APPS:/"})
    {
        o = m.com1(std::string("INFO ") + root);
        const std::string vol = root[0] == '/' ? "SYSTEM:/" : "APPS:/";
        CHECK(like(o, std::string("^INFO ") + root + "\r\n" + vol + "\r\n  Kind:        folder\r\n  Entries:     \\d+\r\n"));
    }
    // Errors as they were.
    o = m.com1("INFO WORK/NONE.TXT");
    CHECK(has(o, "INFO: WORK/NONE.TXT: not found\r\n"));
}

TEST(ver_and_info_say_the_same_bytes_on_the_screen_on_com1_and_into_a_file)
{
    Shell m;
    m.com1("COPY /System/Startup NOTICE.TXT");
    m.com1("ATTR NOTICE.TXT");
    // VER: typed on COM1, on the USB keyboard (the screen's lines), and redirected, the file then typed. (2.14, the
    // owner, oodos#198) Checked as INFO is: COM1's lines are what the screen and the file say; the interface versions
    // they list are test_oo2_call's, against os.inc, not pinned here. Only its shape: the title first, the interfaces.
    std::string o = m.com1("VER");
    const std::string ver = o.substr(o.find("\r\n") + 2, o.size() - o.find("\r\n") - 2 - ROOT.size());
    CHECK(o == "VER\r\n" + ver + ROOT);
    CHECK(ver.compare(0, TITLE.size(), TITLE) == 0);
    CHECK(has(ver, "Interfaces:\r\n"));
    o = m.usb("VER");
    for (const std::string &l : lines_of(ver))
        CHECK(m.on_screen(l));
    o = m.com1("VER > V.TXT");
    CHECK(o == "VER > V.TXT\r\n" + ROOT);
    o = m.com1("TYPE V.TXT");
    CHECK(o == "TYPE V.TXT\r\n" + ver + ROOT);
    // INFO of a file with attributes: COM1's bytes, the screen's lines and the file's bytes the same.
    const std::string com1 = m.com1("INFO NOTICE.TXT");
    const std::string said = com1.substr(com1.find("\r\n") + 2, com1.size() - com1.find("\r\n") - 2 - ROOT.size());
    CHECK(like(said, "^NOTICE.TXT:\r\n  Kind:        file\r\n(.*\r\n)*               edit                6 bytes\r\n$"));
    o = m.usb("INFO NOTICE.TXT");
    for (const std::string &l : lines_of(said))
        CHECK(m.on_screen(l));
    o = m.com1("INFO NOTICE.TXT > I.TXT");
    CHECK(o == "INFO NOTICE.TXT > I.TXT\r\n" + ROOT);
    o = m.com1("TYPE I.TXT");
    CHECK(o == "TYPE I.TXT\r\n" + said + ROOT);
    // Every line within 79 columns, and nothing in them but printable ASCII.
    for (const std::string &l : lines_of(ver + said))
    {
        CHECK(l.size() < 80);
        for (char c : l)
            CHECK((c >= 0x20 && c <= 0x7E));
    }
}

// ---- (OOShell 12) STATUS's uptime on the host: oodos2/shell/uptime.c, given cmd.h's output here ---------------------

namespace
{
    std::string said_up; // what uptime.c said
}

extern "C"
{
    void sh_uptime(uint32_t ms, uint32_t ticks, unsigned tick_ms, int secs);
    void outc(int c) { said_up += static_cast<char>(c); }
    void out(const char *s) { said_up += s; }
    void outu(unsigned long n) { said_up += std::to_string(n); }
    void outu2(unsigned n)
    {
        said_up += static_cast<char>('0' + n / 10 % 10);
        said_up += static_cast<char>('0' + n % 10);
    }
}

namespace
{
    /// The uptime STATUS says when the machine has been up `real` ms, its ticks of 10 ms starting 5 s after the
    /// milliseconds (as the kernel's do, about), both 32 bits; with secs, -v's.
    std::string uptime(uint64_t real, bool secs)
    {
        said_up.clear();
        const uint64_t ticks = real > 5000 ? (real - 5000) / 10 : 0;
        sh_uptime(static_cast<uint32_t>(real), static_cast<uint32_t>(ticks), 10, secs ? 1 : 0);
        return said_up;
    }
} // namespace

TEST(the_uptime_reads_as_hours_and_minutes_then_days_and_past_the_milliseconds_wrap)
{
    constexpr uint64_t S = 1000, MIN = 60 * S, H = 60 * MIN, DAY = 24 * H, WRAP = uint64_t(1) << 32;
    CHECK(uptime(0, false) == "0:00");
    CHECK(uptime(0, true) == "0:00:00");
    CHECK(uptime(59 * MIN + 59 * S, false) == "0:59");
    CHECK(uptime(59 * MIN + 59 * S, true) == "0:59:59");
    CHECK(uptime(H, false) == "1:00");
    CHECK(uptime(DAY - 1, true) == "23:59:59");
    CHECK(uptime(DAY, false) == "1 day, 0:00");
    CHECK(uptime(DAY + 13 * H + 14 * MIN + 7 * S, false) == "1 day, 13:14");
    CHECK(uptime(DAY + 13 * H + 14 * MIN + 7 * S, true) == "1 day, 13:14:07");
    CHECK(uptime(2 * DAY, false) == "2 days, 0:00");
    CHECK(uptime(12 * DAY + 4 * H + 5 * MIN, false) == "12 days, 4:05");
    // The milliseconds' last before they wrap, then the first after, by the ticks: 49 days, 17:02:47.296 is 2^32 ms.
    CHECK(uptime(WRAP - 1, true) == "49 days, 17:02:47");
    CHECK(uptime(WRAP + 704, true) == "49 days, 17:02:48");
    CHECK(uptime(50 * DAY, true) == "50 days, 0:00:00");
    // Nine wraps, the ticks near their own end (497 days): each wrap's 0.296 s added back.
    CHECK(uptime(9 * WRAP, true) == "447 days, 9:25:05");
    // Just after the boot, the ticks behind the milliseconds: the milliseconds' figure.
    said_up.clear();
    sh_uptime(6332, 120, 10, 1);
    CHECK(said_up == "0:00:06");
}

// ---- (OOShell 14, OODOS 2.10: oodos issue 32) CARDS: the cards, their boards and their firmware ----------------------

namespace
{
    /// A card as the bus answers for it, and what CARDS should say of it: oo-2's hw/design.md's reading ("A card's
    /// firmware version and features"), the CPU card's own blocks (8 and D) having no firmware, and the SD card's
    /// version from its IDENTIFY sector (the kernel's copy, sd_id) while it has no version registers.
    struct BusCard
    {
        unsigned module = 0, id = 0, board = 0;
        std::string name, fw = "none", features;
        std::vector<std::string> detail; // -v's lines
    };

    std::string hex(unsigned v, int digits)
    {
        char b[16];
        std::snprintf(b, sizeof b, "%0*X", digits, v);
        return b;
    }

    std::vector<BusCard> bus_cards(const Shell &m)
    {
        static const char *const names[16] = {nullptr, nullptr, nullptr, nullptr, nullptr, "OO-AP", "Serial", "SD",
                                               "DMA",   "Video", "Sound", "USB",   "Disk II", "North bridge", "Console",
                                               nullptr};
        std::vector<BusCard> v;
        const auto sd_id = m.rig.label_long("sd_id");
        REQUIRE(sd_id.has_value());
        for (unsigned mod = 0; mod < 15; ++mod)
        {
            const uint32_t blk = IO + mod * BLOCK;
            auto at = [&](unsigned off) { return unsigned(m.rig.peek_cpu(blk + off)); };
            const unsigned id = at(0x7F);
            if (id == 0xFF)
                continue;
            BusCard c;
            c.module = mod;
            c.id = id;
            c.board = id & 15;
            REQUIRE(names[id >> 4] != nullptr); // (the emulator's cards are all types CARDS names)
            c.name = names[id >> 4];
            std::string label = "$" + hex(mod, 1) + " " + c.name + ":";
            label += std::string(label.size() < 11 ? 11 - label.size() : 1, ' ');
            const std::string indent(11, ' ');
            if (at(0x80) == 'D' && at(0x81) == 'P')
            {
                c.fw = std::to_string(at(0x8A)) + "." + std::to_string(at(0x8B));
                const unsigned mem = at(0x90) | at(0x91) << 8;
                const std::string mb = std::to_string(mem * 64 / 1024) + " MB"; // (8 MB on the video and sound cards)
                c.features = mb + ", protocol " + std::to_string(at(0x82));
                c.detail.push_back(label + "ID $" + hex(id, 2) + ", firmware " + c.fw + " build " +
                                   std::to_string(at(0x8C) | at(0x8D) << 8) + ", protocol " + std::to_string(at(0x82)) +
                                   ", " + mb);
                std::string f = indent + "features $";
                for (unsigned i = 0; i < 8; i += 2)
                    f += (i ? " " : "") + hex(at(0x98 + i + 1), 2) + hex(at(0x98 + i), 2);
                c.detail.push_back(f);
            }
            else if (mod == 8 || mod == 0xD)
                ; // the CPU card's DMA controller and north bridge: no firmware
            else if (at(0x7C) != 0xFF)
            {
                c.fw = std::to_string(at(0x7C)) + "." + std::to_string(at(0x7D));
                const unsigned feat = at(0x7E);
                std::string bits;
                for (unsigned b = 0; b < 8; ++b)
                    if (feat & 1u << b)
                    {
                        const bool caps = (id >> 4) == 0xB && b == 0;
                        bits += (bits.empty() ? "" : ", ") + std::string("bit ") + std::to_string(b) +
                                (caps ? " Caps Lock" : "");
                        if (caps)
                            c.features = "Caps Lock";
                    }
                c.detail.push_back(label + "ID $" + hex(id, 2) + ", firmware " + c.fw + ", features $" + hex(feat, 2) +
                                   (bits.empty() ? "" : " (" + bits + ")"));
            }
            else if ((id >> 4) == 7 && mod == 7)
            {
                c.fw = std::to_string(m.rig.peek_physical(*sd_id + 6)) + "." +
                       std::to_string(m.rig.peek_physical(*sd_id + 7));
                c.detail.push_back(label + "firmware " + c.fw + " (from its IDENTIFY sector; version registers come");
                c.detail.push_back(indent + "with its next firmware)");
            }
            v.push_back(c);
        }
        return v;
    }

    /// CARDS's lines for `cards` (with -v, the details too), its header first and its count last.
    std::string cards_said(const std::vector<BusCard> &cards, bool v)
    {
        auto pad = [](std::string s, size_t w) {
            s.resize(std::max(s.size(), w), ' ');
            return s;
        };
        std::string o = "Module  Card          Board  Firmware  Features\r\n";
        for (const BusCard &c : cards)
            o += "  $" + hex(c.module, 1) + "    " + pad(c.name, 14) + pad(std::to_string(c.board), 7) +
                 (c.features.empty() ? c.fw : pad(c.fw, 10) + c.features) + "\r\n";
        if (v)
            for (const BusCard &c : cards)
                for (const std::string &l : c.detail)
                    o += l + "\r\n";
        return o + std::to_string(cards.size()) + (cards.size() == 1 ? " card" : " cards") + "\r\n";
    }
} // namespace

TEST(cards_lists_each_card_its_board_and_firmware_and_v_its_id_build_and_feature_bits)
{
    Shell m;
    const std::vector<BusCard> cards = bus_cards(m);
    // The machine's cards, as the approved screens have them: the serial card, the SD card, the CPU card's DMA
    // controller and north bridge (no firmware), the video and sound cards (protocol cards), the USB card, the Disk II
    // and the Console card.
    REQUIRE(cards.size() == 9);
    std::string o = m.com1("CARDS");
    CHECK(o == "CARDS\r\n" + cards_said(cards, false) + ROOT);
    // What the emulator's cards report, said as the machine's: the SD card's firmware 0.2 (its IDENTIFY sector), the
    // DMA controller's and the north bridge's revisions, the video card's firmware (1.0 without `fw=`) and memory (8
    // MB without `mem=`) as the kit's machine file gives them (oodos issue 314), and the USB card's 1.1 with Caps Lock
    // (kits oo2/0.11-0.13) or 1.2 with no feature (kit oo2/0.14 on).
    CHECK(has(o, "  $7    SD            2      0.2\r\n"));
    CHECK(has(o, "  $8    DMA           " + oodos_kit::machine_key("dma", "rev", "?") + "      none\r\n"));
    CHECK(has(o, "  $9    Video         3      " + oodos_kit::machine_key("dpvideo", "fw", "1.0") + "       " +
                     oodos_kit::machine_key("dpvideo", "mem", "8") + " MB, protocol 1\r\n"));
    CHECK(has(o, "  $D    North bridge  " + oodos_kit::machine_key("northbridge", "rev", "5") + "      none\r\n"));
    if (oodos_kit::usb_fw() == 0x0101)
        CHECK(has(o, "  $B    USB           2      1.1       Caps Lock\r\n"));
    else if (oodos_kit::usb_fw() == 0x0102)
        CHECK(has(o, "  $B    USB           2      1.2\r\n"));
    // -v, in either case; on the screen too, and into a file the same bytes.
    o = m.com1("CARDS -v");
    CHECK(o == "CARDS -v\r\n" + cards_said(cards, true) + ROOT);
    CHECK(has(o, "$7 SD:     firmware 0.2 (from its IDENTIFY sector; version registers come\r\n"
                 "           with its next firmware)\r\n"));
    o = m.usb("CARDS -V");
    for (const std::string &l : lines_of(cards_said(cards, true)))
        CHECK(m.on_screen(l));
    o = m.com1("CARDS -v > C.TXT");
    CHECK(o == "CARDS -v > C.TXT\r\n" + ROOT);
    o = m.com1("TYPE C.TXT");
    CHECK(o == "TYPE C.TXT\r\n" + cards_said(cards, true) + ROOT);
    // Every line within 79 columns, printable ASCII.
    for (const std::string &l : lines_of(cards_said(cards, true)))
    {
        CHECK(l.size() < 80);
        for (char c : l)
            CHECK((c >= 0x20 && c <= 0x7E));
    }
    // A word it doesn't take.
    o = m.com1("CARDS -x");
    CHECK(o == "CARDS -x\r\nCARDS: -x? (-v)\r\n" + ROOT);
}

TEST(a_feature_bit_oodos_doesnt_know_is_shown_by_cards_v_as_a_bit)
{
    // The USB card's IO_FWFEAT read patched in the kernel's OS_CARDS (cd_fwfeat's `lda f:IO_BASE + IO_FWFEAT,x` made
    // `lda #$41` and two NOPs): bit 0, Caps Lock, and bit 6, which no firmware has yet. CARDS names Caps Lock alone in
    // its line; -v shows both bits. The version is the kit's card's (1.1, or 1.2 from kit oo2/0.14).
    if (!oodos_kit::usb_fw_at_least(1, 1, "the USB card's feature bits"))
        return;
    const std::string fw = std::to_string(oodos_kit::usb_fw() >> 8) + "." + std::to_string(oodos_kit::usb_fw() & 0xFF);
    Shell m;
    const auto at = m.rig.label_long("cd_fwfeat");
    REQUIRE(at.has_value());
    REQUIRE(m.rig.peek_physical(*at) == 0xBF); // lda long,X
    m.rig.poke_physical(*at, 0xA9);           // lda #$41 (A 8 bits)
    m.rig.poke_physical(*at + 1, 0x41);
    m.rig.poke_physical(*at + 2, 0xEA);
    m.rig.poke_physical(*at + 3, 0xEA);
    std::string o = m.com1("CARDS");
    CHECK(has(o, "  $B    USB           2      " + fw + "       Caps Lock\r\n"));
    o = m.com1("CARDS -v");
    CHECK(has(o, "$B USB:    ID $B2, firmware " + fw + ", features $41 (bit 0 Caps Lock, bit 6)\r\n"));
}

// ---- (OOShell 15, OODOS 2.12, oodos#121) MODE: the console in another screen mode ------------------------------------

// The done-when, from Startup as the owner asked (2026-12-17): a Startup holding a mode the card hasn't, then
// MODE 800x600, then a line after; the boot says the bad one in a line and goes on, and comes up at 100 x 37 in the
// built-in 8x16, the shell using the whole width (a line of 100 on one row). MODE lists the card's 640x480 and
// 800x600, the console's marked; MODE 0 brings back 80 x 30, a long line cut off; MODE with 800x600's number goes
// back. Guards the size left at 80 x 30, the card's mode or the layer's registers left behind, the shell's width not
// following, and a Startup stopped by MODE.
TEST(mode_from_startup_puts_the_console_in_800x600_and_mode_0_brings_back_80x30)
{
    Shell m;
    ooe::emu::DpCard *card = m.rig.dp_card(9);
    REQUIRE(card != nullptr);
    auto reg = [&](unsigned r) { return unsigned{card->peek(r)} | unsigned{card->peek(r + 1)} << 8; };
    auto frames = [&] {
        const uint64_t f = m.rig.session().video_frames();
        while (m.rig.session().video_frames() < f + 3)
            m.rig.run_for(ms(5));
    };
    // Layer 0's text as it shows, a string a row (its MAP surface at its columns and rows, from its top row).
    auto screen = [&] {
        const unsigned c = card->peek(0x1C), r = card->peek(0x1D), h = card->peek(0x1B);
        const std::vector<uint8_t> map = card->handle_read(static_cast<uint16_t>(reg(0x11)), 0, size_t{c} * 2 * r);
        REQUIRE(map.size() == size_t{c} * 2 * r);
        const unsigned top = (reg(0x17) & 0x3FF) / h;
        std::vector<std::string> v;
        for (unsigned y = 0; y < r; ++y)
        {
            std::string t;
            for (unsigned x = 0; x < c; ++x)
                t += static_cast<char>(map[((top + y) % r) * c * 2 + x * 2]);
            v.push_back(t);
        }
        return v;
    };
    m.com1("ECHO MODE 1x1 > /System/Startup");
    m.com1("ECHO MODE 800x600 >> /System/Startup");
    m.com1("ECHO ECHO after >> /System/Startup");
    screen_mark(m); // ((oodos#207) the screen's output from here)
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb("REBOOT\r"));
    REQUIRE(m.until("OODOS: to the ROM's cold boot\r\n"));
    m.wait(ROOT, 60000);
    // ((2.13, oodos#95) Startup is the main screen's shell's, and MODE the main screen's: read and typed there.)
    REQUIRE(screen_ready(m, 60000));
    CHECK(in_order(m.scr, {"MODE: 1x1: not one of the card's modes (MODE lists them)\r\n", "after\r\n"}));
    frames();
    CHECK(m.rig.session().video_width() == 800);
    CHECK(m.rig.session().video_height() == 600);
    CHECK(card->peek(0x1C) == 100);
    CHECK(card->peek(0x1D) == 37);
    const std::string wide(85, 'w'); // "SYSTEM:/> ECHO " and 85: the command's 100 columns, one row; then the 85
    m.usb("ECHO " + wide);
    frames();
    std::vector<std::string> rows = screen();
    REQUIRE(rows.size() == 37);
    CHECK(std::find(rows.begin(), rows.end(), ROOT + "ECHO " + wide) != rows.end());
    CHECK(std::find(rows.begin(), rows.end(), wide + std::string(15, ' ')) != rows.end());

    std::string o = m.usb("MODE");
    CHECK(has(o, "\r\nMode  Screen     Refresh\r\n0     640x480    "));
    const size_t big = o.find("     800x600    ");
    REQUIRE(big != std::string::npos);
    const size_t at = o.rfind("\r\n", big) + 2;
    const std::string n = o.substr(at, big - at);
    CHECK(reg(0x46) == std::stoul(n)); // SCREEN: 800x600's entry
    CHECK(has(o, " Hz  (console)\r\n2 modes; the console 100 x 37\r\n"));

    // (oodos#123) MODE 0 keeps every row it has room for, cut off at 80, the top one too, the prompt on the row after
    // MODE 0's line: guards the rows copied from one too far down, which lost a row and left a blank one, or an old
    // one, at the prompt.
    frames();
    const std::vector<std::string> before = screen();
    auto last_prompt = [&](const std::vector<std::string> &v) {
        size_t i = v.size();
        while (i > 0 && v[i - 1].compare(0, ROOT.size(), ROOT) != 0)
            --i;
        return i; // the prompt's row + 1, 0 for none
    };
    const size_t was = last_prompt(before);
    REQUIRE(was > 0);
    o = m.usb("MODE 0");
    CHECK(o.find("MODE: 0") == std::string::npos); // (nothing said of it; the screen's rows before it re-laid)
    frames();
    CHECK(reg(0x46) == 0);
    CHECK(m.rig.session().video_width() == 640);
    CHECK(card->peek(0x1C) == 80);
    CHECK(card->peek(0x1D) == 30);
    rows = screen();
    REQUIRE(rows.size() == 30);
    CHECK(std::find(rows.begin(), rows.end(), std::string(80, 'w')) != rows.end()); // the 85 cut off at 80
    const size_t now = last_prompt(rows);
    REQUIRE(now > 1);
    CHECK(rows[now - 1] == ROOT + std::string(80 - ROOT.size(), ' '));
    const std::string mode0 = ROOT + "MODE 0";
    CHECK(rows[now - 2] == mode0 + std::string(80 - mode0.size(), ' '));
    for (size_t j = 1; j + 1 < now && j < was; ++j)
        CHECK(rows[now - 2 - j] == before[was - 1 - j].substr(0, 80));

    o = m.usb("MODE " + n);
    CHECK(o.find("MODE: " + n) == std::string::npos);
    CHECK(reg(0x46) == std::stoul(n));
}

// (OODOS 2.14, oodos#168) COM1's terminal has no screen modes and no font of the card's: MODE there, in any form, and
// FONT with a family say so, not the general words for E_UNSUPP ("the volume can't do that").
TEST(mode_and_font_on_com1_say_com1s_terminal_has_no_screen_modes_or_fonts)
{
    Shell m;
    std::string o = m.com1("MODE");
    CHECK(has(o, "MODE: COM1's terminal has no screen modes\r\n"));
    o = m.com1("MODE 800x600");
    CHECK(has(o, "MODE: COM1's terminal has no screen modes\r\n"));
    o = m.com1("FONT VGA");
    CHECK(has(o, "FONT: COM1's terminal has no screen fonts\r\n"));
    CHECK(o.find("can't do that") == std::string::npos);
}

// ---- (OOShell 21, OODOS 2.16, oodos#212) SET and SYSTEM:/System/Environment ----------------------------------------
// envcard.img: progs/environment.txt as /System/Environment (HOME, Mixed_Case and LATER, with a bad name on line 4 and
// a line with no '=' on line 5 between them), progs/envstart.txt as /System/Startup (SET HOME), and ENVT.816
// (progs/envt.c, test_oo2_run's) in /System/Commands, which reads and sets its own environment by its command line.

namespace
{
    const std::string ENVCARD = OODOS_ENVCARD;
    const std::string ENVF = "shell: SYSTEM:/System/Environment: line ";
    const std::string BAD4 = ENVF + "4: BAD-NAME: a name is letters, digits and _, at most 31, not starting with a digit\r\n";
    const std::string BAD5 = ENVF + "5: not NAME=VALUE\r\n";
    const std::string V_HOME = "HOME=SYSTEM:/Tools\r\n", MIXED = "Mixed_Case=as it was typed\r\n",
                      LATER = "LATER=read after the lines that are wrong\r\n";

    /// What a command said: its lines after the line typed (the echo), up to the prompt.
    std::vector<std::string> said(const std::string &o)
    {
        std::vector<std::string> v = lines_of(o);
        if (!v.empty())
            v.erase(v.begin());
        return v;
    }
} // namespace

TEST(set_lists_says_sets_and_removes_variables_and_its_list_can_go_to_a_file)
{
    Shell m(ENVCARD);
    // SET alone: every variable, in the order set; the file's lines that are wrong set nothing.
    std::string o = m.com1("SET");
    CHECK(said(o) == std::vector<std::string>({"HOME=SYSTEM:/Tools", "Mixed_Case=as it was typed",
                                               "LATER=read after the lines that are wrong",
                                               "PATH=.;SYSTEM:/System/Commands"}));
    // SET NAME=VALUE: the value as typed, the spaces at the line's end dropped; SET NAME in any case says it as first
    // set; set again in another case, it keeps its name and its place.
    o = m.com1("SET Two=one  two  ");
    CHECK(said(o).empty());
    CHECK(has(m.com1("SET two"), "\r\nTwo=one  two\r\n"));
    CHECK(has(m.com1("SET mixed_case"), "\r\n" + MIXED));
    m.com1("SET TWO=2");
    CHECK(said(m.com1("SET")) == std::vector<std::string>({"HOME=SYSTEM:/Tools", "Mixed_Case=as it was typed",
                                                           "LATER=read after the lines that are wrong",
                                                           "PATH=.;SYSTEM:/System/Commands", "Two=2"}));
    // A ';' after a space starts a comment, as on any line; one within a word is the value's.
    m.com1("SET P=a;b ;the rest a comment");
    CHECK(has(m.com1("SET P"), "\r\nP=a;b\r\n"));
    // SET NAME= removes it; then SET NAME says so. Not a name: said, and nothing set.
    CHECK(said(m.com1("SET TWO=")).empty());
    CHECK(has(m.com1("SET Two"), "SET: Two: not set\r\n"));
    CHECK(has(m.com1("SET 1X=y"), "SET: 1X: a name is letters, digits and _, at most 31, not starting with a digit\r\n"));
    CHECK(has(m.com1("SET 1X"), "SET: 1X: a name is letters, digits and _"));
    // Redirected, as any built-in: the list in the file, nothing on the terminal.
    o = m.com1("SET > SYSTEM:/VARS.TXT");
    CHECK(o.find("HOME=") == std::string::npos);
    o = m.com1("TYPE SYSTEM:/VARS.TXT");
    CHECK(in_order(o, {V_HOME, MIXED, LATER, "P=a;b\r\n"}));
    CHECK(o.find("Two=") == std::string::npos);
}

TEST(a_program_gets_the_shells_variables_and_its_own_changes_never_reach_the_shell)
{
    Shell m(ENVCARD);
    m.com1("SET X=1");
    // ENVT (PROC_ENVGET, PROC_ENVSET) sees the file's and the prompt's, and sets X and Y in its own copy.
    const std::string o = m.com1("ENVT |get HOME|get X|set X=9|set Y=2|get X|get Y");
    CHECK(in_order(o, {"envt: get HOME=SYSTEM:/Tools", "envt: get X=1", "envt: set X error 0", "envt: set Y error 0",
                       "envt: get X=9", "envt: get Y=2"}));
    // Back at the shell: X as the shell set it, and no Y.
    CHECK(has(m.com1("SET X"), "\r\nX=1\r\n"));
    CHECK(has(m.com1("SET Y"), "SET: Y: not set\r\n"));
}

TEST(every_shell_the_kernel_starts_reads_the_environment_file_and_a_shell_a_program_runs_inherits)
{
    Shell m(ENVCARD);
    // COM1's shell at boot: the two wrong lines said, with their numbers, and the rest read (LATER, after them).
    CHECK(in_order(m.out, {BAD4, BAD5, ROOT}));
    std::string o = m.com1("SET LATER");
    CHECK(has(o, "\r\n" + LATER));
    // The main screen's: the same, before Startup, whose SET HOME sees the file's.
    CHECK(in_order(m.scr, {BAD4, BAD5, V_HOME, ROOT}));
    // Run again after EXIT, each reads it again: the file's value back, the one set at the prompt gone with its shell.
    o = m.usb("SET HOME=changed");
    o = m.usb("EXIT");
    CHECK(in_order(o, {BAD4, BAD5}));
    o = m.usb("SET HOME");
    CHECK(has(o, V_HOME));
    m.to_com1();
    m.com1("SET HOME=changed");
    o = m.com1("EXIT");
    CHECK(in_order(o, {BAD4, BAD5}));
    CHECK(has(m.com1("SET HOME"), "\r\n" + V_HOME));
    // A shell a program runs (here, the shell itself, by name) gets its parent's environment and doesn't read the
    // file: HOME as its parent set it, nothing said.
    m.com1("SET HOME=mine");
    o = m.com1("SYSTEM:/System/SHELL.816");
    CHECK(o.find(ENVF) == std::string::npos);
    CHECK(has(m.com1("SET HOME"), "\r\nHOME=mine\r\n"));
    o = m.com1("EXIT");
    CHECK(o.find(ENVF) == std::string::npos);
}

TEST(set_past_env_max_says_the_environment_is_full_and_changes_nothing)
{
    Shell m(ENVCARD);
    // Variables of 200 characters set until one doesn't fit in ENV_MAX: that one said, and the list as it was before.
    std::string before, name, o;
    bool full = false;
    for (unsigned i = 0; i < 40 && !full; ++i)
    {
        before = m.com1("SET");
        name = std::string("V") + static_cast<char>('A' + i / 26) + static_cast<char>('A' + i % 26);
        o = m.com1("SET " + name + "=" + std::string(200, static_cast<char>('a' + i % 26)));
        full = o.find("SET: " + name + ": the environment is full\r\n") != std::string::npos;
        if (!full)
            CHECK(said(o).empty());
    }
    REQUIRE(full);
    CHECK(said(m.com1("SET")) == said(before));
    CHECK(has(m.com1("SET " + name), "SET: " + name + ": not set\r\n"));
    // Room made, it fits.
    CHECK(said(m.com1("SET VAA=")).empty());
    CHECK(said(m.com1("SET " + name + "=fits")).empty());
    CHECK(has(m.com1("SET " + name), "\r\n" + name + "=fits\r\n"));
}

// ---- (OOShell 22, OODOS 2.16, oodos#214) PATH alone finds programs; WHICH ------------------------------------------
// The design: the oocs wiki's "oodos-path", the owner's decisions of 2026-12-22. Every card mksyscard.py makes sets
// PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications in its /System/Environment ((OODOS 2.18, oodos#291) the
// applications' folder added, which every card has); these change it with SET, and see what runs by WHICH and by
// what a program says (ASM.816's copies say "asm: args", TWO.816's "two: args" and "two: cwd").

TEST(the_cards_path_finds_names_as_before_which_says_what_runs_and_with_path_empty_only_a_path_runs)
{
    Shell m;
    CHECK(has(m.com1("SET PATH"), "\r\nPATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications\r\n"));
    // WHICH: a built-in; a volume's name alone; a program in full, its name as the volume keeps it; a bundle as the
    // bundle; none, as the shell says it; alone, PATH's entries, "." with the folder it names now.
    CHECK(has(m.com1("WHICH ECHO"), "\r\nECHO: built in\r\n"));
    CHECK(has(m.com1("which dir"), "\r\nSYSTEM:/System/Commands/DIR.816\r\n"));
    CHECK(has(m.com1("WHICH TOOL"), "\r\nSYSTEM:/System/Commands/TOOL.APP\r\n"));
    CHECK(has(m.com1("WHICH APPS:"), "\r\nAPPS:: a change of volume\r\n")); // (as the shell takes "APPS:" alone)
    CHECK(has(m.com1("WHICH FROB"), "\r\nFROB: no such command or program\r\n"));
    CHECK(said(m.com1("WHICH")) ==
          std::vector<std::string>({". is SYSTEM:/", "SYSTEM:/System/Commands", "SYSTEM:/Applications"}));
    CHECK(has(m.com1("WHICH A B"), "WHICH: one name, or none\r\n"));
    // Redirected, as any built-in.
    std::string o = m.com1("WHICH DIR > W.TXT");
    CHECK(o.find("DIR.816") == std::string::npos);
    CHECK(has(m.com1("TYPE W.TXT"), "SYSTEM:/System/Commands/DIR.816\r\n"));
    // PATH not set: no folder is looked in, the miss says why; a path still runs; the built-ins work, and SET puts it
    // back. An entry list with only empty entries is empty too.
    CHECK(said(m.com1("SET PATH=")).empty());
    CHECK(has(m.com1("DIR"), "DIR: no such command or program (PATH is empty)\r\n"));
    CHECK(has(m.com1("WHICH DIR"), "DIR: no such command or program (PATH is empty)\r\n"));
    CHECK(said(m.com1("WHICH")) == std::vector<std::string>({"PATH is empty"}));
    CHECK(has(m.com1("SYSTEM:/System/Commands/DIR"), " bytes; 2 folders\r\n"));
    m.com1("SET PATH=;;");
    CHECK(has(m.com1("ASM"), "ASM: no such command or program (PATH is empty)\r\n"));
    m.com1("SET PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications");
    CHECK(has(m.com1("DIR"), " bytes; 2 folders\r\n"));
}

TEST(path_s_entries_are_looked_in_in_order_and_a_relative_one_is_read_from_the_current_folder_each_time)
{
    Shell m;
    // Two full entries, run from a folder that is neither: FOO.816 in the second, the bundle TOOL in the first.
    m.com1("MKDIR SYSTEM:/B");
    m.com1("COPY SYSTEM:/System/Commands/ASM.816 SYSTEM:/B/FOO.816");
    m.com1("SET PATH=APPS:/BIN;SYSTEM:/B");
    std::string o = m.com1("FOO x1");
    CHECK(in_order(o, {"asm: args [x1]\r\n", "FOO: exit code 1\r\n"}));
    o = m.com1("TOOL x2");
    CHECK(in_order(o, {"asm: args [x2]\r\n", "TOOL: exit code 2\r\n"}));
    CHECK(has(m.com1("WHICH TOOL"), "\r\nAPPS:/BIN/TOOL\r\n"));
    CHECK(has(m.com1("WHICH FOO"), "\r\nSYSTEM:/B/FOO.816\r\n"));
    CHECK(has(m.com1("DIR"), "DIR: no such command or program\r\n")); // (the system's commands aren't on it)
    // BIN, relative: from APPS:/ it is APPS:/BIN; from APPS:/BIN, which has no BIN, nothing.
    m.com1("SET PATH=BIN;SYSTEM:/System/Commands");
    o = m.com1("CD APPS:/", "APPS:/> ");
    o = m.com1("TWO exit 0", "APPS:/> ");
    CHECK(in_order(o, {"two: args [exit 0]", "two: cwd APPS:/\r\n"}));
    CHECK(has(m.com1("WHICH TWO", "APPS:/> "), "\r\nAPPS:/BIN/TWO.816\r\n"));
    o = m.com1("CD BIN", "APPS:/BIN> ");
    CHECK(has(m.com1("TWO", "APPS:/BIN> "), "TWO: no such command or program\r\n"));
    // From APPS:/BIN/PLAIN: .. and ../../BIN; /BIN from the current volume's root; APPS:BIN from APPS:'s root, from
    // SYSTEM:. WHICH says each in full.
    o = m.com1("CD PLAIN", "APPS:/BIN/PLAIN> ");
    m.com1("SET PATH=..", "APPS:/BIN/PLAIN> ");
    o = m.com1("TWO exit 0", "APPS:/BIN/PLAIN> ");
    CHECK(in_order(o, {"two: args [exit 0]", "two: cwd APPS:/BIN/PLAIN\r\n"}));
    CHECK(has(m.com1("WHICH TWO", "APPS:/BIN/PLAIN> "), "\r\nAPPS:/BIN/TWO.816\r\n"));
    m.com1("SET PATH=../../BIN", "APPS:/BIN/PLAIN> ");
    CHECK(has(m.com1("WHICH TWO", "APPS:/BIN/PLAIN> "), "\r\nAPPS:/BIN/TWO.816\r\n"));
    CHECK(said(m.com1("WHICH", "APPS:/BIN/PLAIN> ")) == std::vector<std::string>({"../../BIN is APPS:/BIN"}));
    m.com1("SET PATH=/BIN", "APPS:/BIN/PLAIN> ");
    CHECK(has(m.com1("WHICH TWO", "APPS:/BIN/PLAIN> "), "\r\nAPPS:/BIN/TWO.816\r\n"));
    m.com1("CD SYSTEM:/");
    CHECK(has(m.com1("TWO"), "TWO: no such command or program\r\n"));
    m.com1("SET PATH=APPS:BIN");
    o = m.com1("TWO exit 0");
    CHECK(in_order(o, {"two: args [exit 0]", "two: cwd SYSTEM:/\r\n"}));
    // Entries that can't be used are passed over, quietly, and the next tried: an empty one, a volume not mounted, a
    // folder that isn't there, a file; WHICH alone says each, and why.
    m.com1("SET PATH=;NOPE:/X;SYSTEM:/NONE;SYSTEM:/System/Startup;BIN;;SYSTEM:/B");
    o = m.com1("FOO x3");
    CHECK(in_order(o, {"asm: args [x3]\r\n", "FOO: exit code 3\r\n"}));
    REQUIRE(!said(o).empty());
    CHECK(said(o)[0] == "asm: args [x3]"); // (nothing said of the entries passed over)
    CHECK(said(m.com1("WHICH")) ==
          std::vector<std::string>({"(empty)", "NOPE:/X (not found)", "SYSTEM:/NONE (not found)",
                                    "SYSTEM:/System/Startup (not a folder)", "BIN is SYSTEM:/BIN (not found)", "(empty)",
                                    "SYSTEM:/B"}));
}

TEST(an_entry_as_long_as_a_path_may_be_is_followed_and_one_too_long_for_the_name_is_passed_over_never_cut_short)
{
    // PATH is SYSTEM:/B by way of /../B 97 times (494 characters), then SYSTEM:/C: longer than a command line (or a
    // line of the Environment file) can hold, so ENVT builds it (its "add") and runs a shell, which gets it. A path
    // built from it may be as long as OODOS's own, 511 characters (cmd.h's PATH_BUF), so the search, WHICH, Tab and
    // HELP follow it. With the 22-character name it would be 517: cut short at 511 it would be the entry and the name's
    // first 16, which is a program here (ASM.816's copy, says "asm: args"). It is passed over, and SYSTEM:/C's whole
    // name (ENVT.816's copy, says its path) runs.
    Shell m(ENVCARD);
    std::string entry = "SYSTEM:/B";
    for (unsigned i = 0; i < 97; ++i)
        entry += "/../B";
    REQUIRE(entry.size() == 494);
    const std::string name = "LONGPROGRAMNAMEFORPATH", cut = entry + "/" + name.substr(0, 16);
    REQUIRE(cut.size() == 511);
    m.com1("MKDIR SYSTEM:/B");
    m.com1("MKDIR SYSTEM:/C");
    m.com1("COPY SYSTEM:/System/Commands/ASM.816 SYSTEM:/B/" + name.substr(0, 16));
    m.com1("COPY SYSTEM:/System/Commands/ASM.816 SYSTEM:/B/SHORTONE.816");
    m.com1("COPY SYSTEM:/System/Commands/ENVT.816 SYSTEM:/C/" + name + ".816");
    m.com1("COPY /System/Commands/TOOL.APP SYSTEM:/B/B.APP");
    m.com1("COPY /System/Help/OODOS.HLP SYSTEM:/B/B.APP/B.HLP");
    m.com1("ENVT |set PATH=SYSTEM:/B|add PATH 96 /../B|add PATH 1 /../B;SYSTEM:/C|run SYSTEM:/System/SHELL.816");
    REQUIRE(has(m.com1("SET PATH"), "\r\nPATH=" + entry + ";SYSTEM:/C\r\n"));
    CHECK(has(m.com1("SYSTEM:/B/" + name.substr(0, 16)), "asm: args []\r\n")); // (what the cut path names)
    std::string o = m.com1(name + " |path");
    CHECK(has(o, "envt: path SYSTEM:/C/" + name + ".816\r\n"));
    CHECK(o.find("asm: args") == std::string::npos);
    CHECK(has(m.com1("WHICH " + name), "\r\nSYSTEM:/C/" + name + ".816\r\n"));
    // A name that fits after the long entry (a path of 507) runs from it; WHICH says it, and the entry, in full.
    o = m.com1("SHORTONE x1");
    CHECK(in_order(o, {"asm: args [x1]\r\n", "SHORTONE: exit code 1\r\n"}));
    CHECK(has(m.com1("WHICH SHORTONE"), "\r\nSYSTEM:/B/SHORTONE.816\r\n"));
    CHECK(said(m.com1("WHICH")) == std::vector<std::string>({entry + " is SYSTEM:/B", "SYSTEM:/C"}));
    // Tab offers it; HELP (by its path: the system's commands aren't on PATH) reads a bundle's book there (a path of
    // 507): MKDIR's page in two books.
    o = m.com1("SHORTO\tx2");
    CHECK(has(o, "SHORTONE x2\r\n"));
    CHECK(has(o, "asm: args [x2]\r\n"));
    o = m.com1("SYSTEM:/System/Commands/HELP -T MKDIR");
    CHECK(has(o, "MKDIR: several pages; HELP book/word for one:\r\n"));
    const std::string pick = "  OODOS/MKDIR  MKDIR: make a folder\r\n"; // (B.HLP is OODOS.HLP's copy)
    const size_t first = o.find(pick);
    REQUIRE(first != std::string::npos);
    CHECK(o.find(pick, first + 1) != std::string::npos);
    CHECK(has(m.com1("EXIT"), "envt: run code 0 how 0\r\n")); // (back to ENVT, then the shell)
}

TEST(tab_and_help_follow_path_and_help_reads_an_entry_written_twice_once)
{
    Shell m;
    // Tab: a program in a PATH folder, here APPS:/BIN's TWO.816, offered as TWO from SYSTEM:/.
    m.com1("SET PATH=APPS:/BIN;SYSTEM:/System/Commands");
    std::string o = m.com1("TW\texit 0");
    CHECK(has(o, "TWO exit 0\r\n"));
    CHECK(has(o, "two: args [exit 0]\r\n"));
    // HELP: a bundle with a book (TOOL.APP's copy with OODOS.HLP as its B.HLP) in SYSTEM:/H, which the default PATH
    // doesn't name from SYSTEM:/: MKDIR is the system's book's alone, its page.
    m.com1("SET PATH=.;SYSTEM:/System/Commands");
    m.com1("MKDIR SYSTEM:/H");
    m.com1("COPY /System/Commands/TOOL.APP SYSTEM:/H/B.APP");
    m.com1("COPY /System/Help/OODOS.HLP SYSTEM:/H/B.APP/B.HLP");
    const std::string one = "\r\nMKDIR: make a folder\r\n\r\nForms\r\n", pick = "  OODOS/MKDIR  MKDIR: make a folder\r\n";
    const auto picks = [&](const std::string &s) {
        unsigned n = 0;
        for (size_t at = s.find(pick); at != std::string::npos; at = s.find(pick, at + 1))
            ++n;
        return n;
    };
    CHECK(has(m.com1("HELP -T MKDIR"), one));
    // On PATH, its book is found too: two pages to pick from. Written twice, and as "." from inside it: read once.
    m.com1("SET PATH=SYSTEM:/H;SYSTEM:/System/Commands");
    o = m.com1("HELP -T MKDIR");
    CHECK(has(o, "MKDIR: several pages; HELP book/word for one:\r\n"));
    CHECK(picks(o) == 2);
    m.com1("SET PATH=SYSTEM:/H;SYSTEM:/System/Commands;SYSTEM:/H");
    CHECK(picks(m.com1("HELP -T MKDIR")) == 2);
    m.com1("CD SYSTEM:/H", "SYSTEM:/H> ");
    m.com1("SET PATH=SYSTEM:/H;.;SYSTEM:/System/Commands", "SYSTEM:/H> ");
    CHECK(picks(m.com1("HELP -T MKDIR", "SYSTEM:/H> ")) == 2);
}

TEST(a_card_with_no_environment_file_says_path_is_empty_and_set_path_puts_it_right)
{
    Shell m;
    m.com1("DELETE /System/Environment");
    screen_mark(m); // ((oodos#207) the screen's output from here)
    m.rig.take_output();
    m.out.clear();
    REQUIRE(m.rig.type_usb("REBOOT\r"));
    REQUIRE(m.until("OODOS: to the ROM's cold boot\r\n"));
    m.wait_com1(ROOT, 60000);
    // Each shell OODOS starts says it once, before Startup, and goes on: COM1's; the main screen's, whose Startup's
    // MOUNT, a program, then isn't found, and its ECHO, a built-in, runs.
    const std::string none = "shell: SYSTEM:/System/Environment: not found, so PATH is empty\r\n";
    CHECK(in_order(m.out, {BANNER, none, ROOT}));
    REQUIRE(screen_ready(m));
    CHECK(in_order(m.scr, {none, "MOUNT: no such command or program (PATH is empty)\r\n", "Startup ran\r\n"}));
    // Once each time a shell starts: at boot; COM1's again after EXIT, and after a Break at its prompt (its shell
    // ended and started again); the main screen's after EXIT.
    const auto times = [&](const std::string &o) {
        unsigned n = 0;
        for (size_t at = o.find(none); at != std::string::npos; at = o.find(none, at + 1))
            ++n;
        return n;
    };
    CHECK(times(m.out) == 1);
    CHECK(times(m.scr) == 1);
    CHECK(times(m.com1("EXIT")) == 1);
    m.rig.take_output();
    m.out.clear();
    auto *serial = dynamic_cast<ooe::emu::SerialCard *>(m.rig.session().device("serial"));
    REQUIRE(serial != nullptr);
    REQUIRE(serial->com(0).receive(0, ooe::emu::UartChannel::LSR_BI)); // (a Break on COM1's line)
    CHECK(times(m.wait_com1(ROOT, 30000)) == 1);
    CHECK(times(m.usb("EXIT")) == 1);
    m.to_com1();
    // Only paths and the built-ins run, until SET PATH.
    CHECK(has(m.com1("DIR"), "DIR: no such command or program (PATH is empty)\r\n"));
    CHECK(has(m.com1("SYSTEM:/System/Commands/DIR"), " bytes; 2 folders\r\n"));
    m.com1("SET PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications");
    CHECK(has(m.com1("DIR"), " bytes; 2 folders\r\n"));
}

TEST(a_program_found_by_a_relative_entry_has_its_full_path)
{
    Shell m(ENVCARD);
    // ENVT (PROC_PATH) copied to SYSTEM:/W/BIN, found by PATH's BIN from SYSTEM:/W and by ../BIN from SYSTEM:/W/S.
    m.com1("MKDIR SYSTEM:/W");
    m.com1("MKDIR SYSTEM:/W/BIN");
    m.com1("MKDIR SYSTEM:/W/S");
    m.com1("COPY SYSTEM:/System/Commands/ENVT.816 SYSTEM:/W/BIN/ENVT.816");
    m.com1("CD SYSTEM:/W", "SYSTEM:/W> ");
    m.com1("SET PATH=BIN", "SYSTEM:/W> ");
    CHECK(has(m.com1("ENVT |path", "SYSTEM:/W> "), "envt: path SYSTEM:/W/BIN/ENVT.816\r\n"));
    m.com1("CD S", "SYSTEM:/W/S> ");
    m.com1("SET PATH=../BIN", "SYSTEM:/W/S> ");
    CHECK(has(m.com1("ENVT |path", "SYSTEM:/W/S> "), "envt: path SYSTEM:/W/BIN/ENVT.816\r\n"));
}

// ---- (OODOS 2.16, oodos#224) the command programs' paths up to OODOS's 511 characters; the Environment file's lines as
// long as a variable ----------------------------------------------------------------------------------------------------

namespace
{
    /// The 60-character name of level i (1 on) of a deep folder, `fill` after its number.
    std::string level(unsigned i, char fill = 'x')
    {
        const std::string n = "Level" + std::to_string(i) + "_";
        return n + std::string(60 - n.size(), fill);
    }

    /// SYSTEM:/`top` and `levels` levels below it gone into a level at a time from SYSTEM:/, each made first if `make`
    /// (so no line is long): the current folder's path then, which the prompt says.
    std::string dig(Shell &m, const std::string &top, unsigned levels, bool make = true, char fill = 'x')
    {
        std::string at = "SYSTEM:/" + top;
        if (make)
            m.com1("MKDIR " + at);
        m.com1("CD " + at, at + "> ");
        for (unsigned i = 1; i <= levels; ++i)
        {
            const std::string up = at;
            at += "/" + level(i, fill);
            if (make)
                m.com1("MKDIR " + level(i, fill), up + "> ");
            m.com1("CD " + level(i, fill), at + "> ");
        }
        return at;
    }
} // namespace

TEST(the_file_commands_work_in_a_folder_whose_path_passes_255_characters)
{
    Shell m;
    // SYSTEM:/T and five levels of 60-character names: a path of 314 characters, longer than a command line, gone into
    // a level at a time. The shell keeps it as its current folder and says it whole. MKDIR makes a folder there.
    const std::string deep = dig(m, "T", 5), P = deep + "> ", rel = deep.substr(8);
    REQUIRE(deep.size() > 255);
    m.com1("MKDIR SUB", P);
    m.com1("ECHO deep text > A.TXT", P);
    CHECK(has(m.com1("CD", P), "\r\n" + deep + "\r\n"));
    // DIR -S: each folder under its path, down to the deepest, with its file; TREE draws it all, its file too.
    m.com1("CD /");
    std::string o = m.com1("DIR T -S");
    CHECK(in_order(o, {"\r\n" + rel + "\r\n", "A.TXT", "SUB/", "\r\n1 file, 11 bytes; 6 folders\r\n"}));
    CHECK(o.find("refuse") == std::string::npos);
    o = m.com1("TREE T -F");
    CHECK(has(o, "A.TXT (11 bytes)\r\n"));
    CHECK(o.find("refuse") == std::string::npos);
    // COPY: the folder whole, out of the deep one and into another as deep; MOVE it to APPS: (copied, then deleted).
    o = m.com1("COPY T SYSTEM:/U");
    CHECK(has(o, "11 bytes copied to SYSTEM:/U/" + rel.substr(2) + "/A.TXT\r\n"));
    CHECK(has(o, "\r\n1 file, 11 bytes copied\r\n"));
    o = m.com1("MOVE SYSTEM:/U APPS:/U");
    CHECK(has(o, "11 bytes moved to APPS:/U\r\n"));
    CHECK(has(m.com1("INFO SYSTEM:/U"), "INFO: SYSTEM:/U: not found\r\n"));
    CHECK(has(m.com1("TREE APPS:/U -F"), "A.TXT (11 bytes)\r\n"));
    // DELETE counts all of it (the five levels and SUB), and deletes it all.
    o = asked(m, "DELETE APPS:/U", "Delete 1 file and 6 folders in APPS:/U?" + Q);
    answer(m, 'n');
    o = m.com1("DELETE APPS:/U -Y");
    CHECK(o == "DELETE APPS:/U -Y\r\n" + ROOT);
    CHECK(has(m.com1("INFO APPS:/U"), "INFO: APPS:/U: not found\r\n"));
    // ZIP names the deep file in the archive by its whole path; UNZIP puts it back as deep elsewhere.
    o = m.com1("ZIP SYSTEM:/T.ZIP T");
    CHECK(has(o, rel + "/A.TXT: 11 bytes, "));
    o = m.com1("UNZIP SYSTEM:/T.ZIP SYSTEM:/V");
    CHECK(has(o, "11 bytes unzipped to SYSTEM:/V/" + rel + "/A.TXT\r\n"));
    // In the deep folder, what reads the current folder's path: DIR -S with no folder (its heading the whole path),
    // DELETE's question for a pattern, INFO /, MOVE to another volume; then MOVE and DELETE by pattern.
    dig(m, "T", 5, false);
    m.com1("ECHO two > B.TXT", P);
    o = m.com1("DIR -S", P);
    CHECK(in_order(o, {"\r\n" + deep + "\r\n", "A.TXT", "B.TXT", "\r\n2 files, "}));
    asked(m, "DELETE *.TXT", "Delete 2 files in " + deep + "?" + Q);
    m.rig.type("n");
    m.wait_com1(P, 60000);
    CHECK(has(m.com1("INFO /", P), "\r\nSYSTEM:/"));
    CHECK(has(m.com1("MOVE A.TXT APPS:/", P), "11 bytes moved to APPS:/A.TXT\r\n"));
    o = m.com1("MOVE *.TXT SUB", P);
    CHECK(o == "MOVE *.TXT SUB\r\n" + P);
    CHECK(has(m.com1("DIR SUB", P), "B.TXT"));
    o = m.com1("DELETE SUB/*.TXT", P);
    CHECK(o == "DELETE SUB/*.TXT\r\n" + P);
    CHECK(has(m.com1("DIR SUB", P), "0 files, "));
    // DEBUG's file is a path the debug channel takes to 255 characters (DBG_PATH_MAX): refused, the setting kept.
    o = m.com1("DEBUG FILE LOG.TXT", P);
    CHECK(has(o, "DEBUG: LOG.TXT: a name the rules refuse\r\n"));
    CHECK(has(m.com1("DEBUG", P), "Debug lines go to COM1"));
    CHECK(has(m.com1("INFO LOG.TXT", P), "INFO: LOG.TXT: not found\r\n"));
}

TEST(a_path_that_would_pass_511_characters_is_refused_never_cut_short)
{
    Shell m;
    // A file of a 100-character name six levels below SYSTEM:/S (a path of 476), copied from there into
    // SYSTEM:/<100 characters>'s six levels (474): its copy's path would be 575. Cut short at 511 it would be the
    // name's first 36 characters there, a trap file: refused by name, and the trap is as it was.
    const std::string name = "Name_" + std::string(95, 'n'), top = "Top_" + std::string(96, 't');
    const std::string src = dig(m, "S", 6);
    REQUIRE(src.size() + 1 + name.size() <= 511);
    m.com1("ECHO source > " + name, src + "> ");
    m.com1("CD /");
    const std::string dst = dig(m, top, 6), trap = name.substr(0, 511 - dst.size() - 1);
    REQUIRE((dst + "/" + name).substr(0, 511) == dst + "/" + trap);
    m.com1("ECHO trap > " + trap, dst + "> ");
    // (oodos#228) A folder past 511 characters can't be made there: the kernel refuses it, and MKDIR says why.
    CHECK(has(m.com1("MKDIR " + level(7), dst + "> "),
              "MKDIR: " + level(7) + ": the folder's path would be longer than 511 characters\r\n"));
    // The same with a '/' after the name, and through a folder in front, from the folder above.
    CHECK(has(m.com1("MKDIR " + level(7) + "/", dst + "> "),
              "MKDIR: " + level(7) + "/: the folder's path would be longer than 511 characters\r\n"));
    const std::string above = dst.substr(0, dst.size() - 1 - level(6).size());
    m.com1("CD ..", above + "> ");
    CHECK(has(m.com1("MKDIR " + level(6) + "/" + level(7), above + "> "),
              "MKDIR: " + level(6) + "/" + level(7) + ": the folder's path would be longer than 511 characters\r\n"));
    // One made where it fits, its top then renamed to the long name, is past 511 (a rename doesn't walk what is in
    // the folder): CD refuses it and says why; the current folder stays.
    m.com1("CD /");
    m.com1("MOVE SYSTEM:/" + top + " SYSTEM:/X");
    dig(m, "X", 6, false);
    m.com1("MKDIR " + level(7), "SYSTEM:/X" + dst.substr(8 + top.size()) + "> ");
    m.com1("CD /");
    m.com1("MOVE SYSTEM:/X SYSTEM:/" + top);
    dig(m, top, 6, false);
    CHECK(has(m.com1("CD " + level(7), dst + "> "),
              "CD: " + level(7) + ": the folder's path would be longer than 511 characters\r\n"));
    m.com1("CD /");
    std::string o = m.com1("COPY SYSTEM:/S/" + level(1) + " SYSTEM:/" + top);
    CHECK(has(o, "COPY: " + name + ": a name the rules refuse\r\n"));
    CHECK(o.find("bytes copied") == std::string::npos);
    dig(m, top, 6, false);
    o = m.com1("TYPE " + trap, dst + "> ");
    CHECK(has(o, "\r\ntrap\r\n"));
    CHECK(o.find("source") == std::string::npos);
    CHECK(has(m.com1("DIR", dst + "> "), "\r\n1 file, "));
    // DELETE's count says the folder past 511 whose contents it can't count, then asks.
    m.com1("CD /");
    std::string q = asked(m, "DELETE SYSTEM:/" + top, "Delete 1 file and 7 folders in SYSTEM:/" + top + "?" + Q);
    CHECK(has(q, "DELETE: " + level(7) + ": its path would be longer than 511 characters: what is in it isn't counted\r\n"));
    answer(m, 'n');
    dig(m, top, 6, false);
    // The folder at the top renamed 40 characters longer from in there: the current folder, now past 511, is kept and
    // the prompt says why; CD / goes on as ever.
    const std::string longer = "(the current folder's path is longer than 511 characters)> ";
    m.com1("MOVE /" + top + " /" + top + std::string(40, 'l'), longer);
    CHECK(has(m.com1("CD", longer), "CD: "));
    m.com1("CD /");
}

TEST(zip_and_unzip_keep_a_deep_name_of_accented_letters_and_one_of_511_characters)
{
    Shell m;
    // Five levels of names that are mostly e acute: in UTF-8, as ZIP writes them, the file's name in the archive is
    // 577 bytes (312 characters); UNZIP reads it back, the whole of it.
    const std::string deep = dig(m, "A", 5, true, '\xE9'), rel = deep.substr(8);
    m.com1("ECHO e > F.TXT", deep + "> ");
    m.com1("CD /");
    std::string o = m.com1("ZIP SYSTEM:/A.ZIP A");
    CHECK(has(o, rel + "/F.TXT: 3 bytes, "));
    o = m.com1("UNZIP SYSTEM:/A.ZIP SYSTEM:/B");
    CHECK(has(o, "3 bytes unzipped to SYSTEM:/B/" + rel + "/F.TXT\r\n"));
    CHECK(o.find("refuse") == std::string::npos);
    // From SYSTEM:/, Z and eight levels (489 characters), then a file and a folder of 21: in the archive the file's
    // name is 511 characters, kept; the folder's would be 512 with its '/', refused. UNZIP into APPS:'s root, from
    // there, takes the 511.
    const std::string z = dig(m, "Z", 8), name21 = "F" + std::string(16, 'f') + ".TXT", rel21 = z.substr(8) + "/" + name21;
    REQUIRE(rel21.size() == 511);
    m.com1("ECHO z > " + name21, z + "> ");
    // (oodos#228) MKDIR won't make the folder there, past 511: it is made with the first level renamed short, which is
    // then renamed back (a rename doesn't walk what is in the folder).
    m.com1("CD /");
    m.com1("MOVE SYSTEM:/Z/" + level(1) + " SYSTEM:/Z/L");
    std::string at = "SYSTEM:/Z/L";
    m.com1("CD " + at, at + "> ");
    for (unsigned i = 2; i <= 8; ++i)
    {
        at += "/" + level(i);
        m.com1("CD " + level(i), at + "> ");
    }
    m.com1("MKDIR D" + std::string(20, 'd'), at + "> ");
    m.com1("CD /");
    m.com1("MOVE SYSTEM:/Z/L SYSTEM:/Z/" + level(1));
    o = m.com1("ZIP SYSTEM:/Z.ZIP Z");
    CHECK(has(o, rel21 + ": 3 bytes, "));
    CHECK(has(o, "ZIP: D" + std::string(20, 'd') + ": a name the rules refuse\r\n"));
    m.com1("CD APPS:/", "APPS:/> ");
    o = m.com1("UNZIP SYSTEM:/Z.ZIP", "APPS:/> ");
    CHECK(has(o, "3 bytes unzipped to " + rel21 + "\r\n"));
    CHECK(o.find("refuse") == std::string::npos);
}

TEST(an_environment_file_line_may_be_as_long_as_a_variable_and_one_longer_is_said_by_its_number)
{
    Shell m(ENVCARD);
    // ENVT builds PATH, 303 characters (SYSTEM:/System/Commands by way of /../System 28 times), and a 31-character name
    // with 511 characters, and runs a shell with them, which writes the Environment file: line 1 PATH (308 characters),
    // line 2 ENVT's "get" of the long variable (553: longer than any variable), line 3 the variable (543: as long as
    // one can be).
    const std::string name = "A_NAME_OF_THIRTY_ONE_CHARACTERS", value(511, 'v');
    REQUIRE(name.size() == 31);
    std::string path = "SYSTEM:/System";
    for (unsigned i = 0; i < 28; ++i)
        path += "/../System";
    path += "/Commands";
    REQUIRE(path.size() == 303);
    const std::string F = "SYSTEM:/System/Environment";
    m.com1("ENVT |set PATH=SYSTEM:/System|add PATH 28 /../System|add PATH 1 /Commands|big " + name +
           " 511 v|run SYSTEM:/System/SHELL.816");
    m.com1("SET PATH > " + F);
    m.com1("ENVT |get " + name + " >> " + F);
    m.com1("SET " + name + " >> " + F);
    std::string o = m.com1("TYPE " + F);
    CHECK(said(o) == std::vector<std::string>({"PATH=" + path, "envt: get " + name + "=" + value, name + "=" + value}));
    CHECK(has(m.com1("EXIT"), "envt: run code 0 how 0\r\n"));
    // COM1's shell run again reads it: line 2 said by its number, too long, and lines 1 and 3 read.
    o = m.com1("EXIT");
    CHECK(has(o, ENVF + "2: too long\r\n"));
    CHECK(o.find(ENVF + "1:") == std::string::npos);
    CHECK(o.find(ENVF + "3:") == std::string::npos);
    CHECK(has(m.com1("SET " + name), "\r\n" + name + "=" + value + "\r\n"));
    // PATH, as long as it is, is the one the shell searches.
    CHECK(has(m.com1("SET PATH"), "\r\nPATH=" + path + "\r\n"));
    CHECK(said(m.com1("WHICH")) == std::vector<std::string>({path + " is SYSTEM:/System/Commands"}));
    CHECK(has(m.com1("WHICH DIR"), "\r\nSYSTEM:/System/Commands/DIR.816\r\n"));
    CHECK(has(m.com1("DIR"), " bytes; "));
}

// (OODOS 2.18, oocc 1.17.0's -muldiv) The system card's own compiler, assembler and linker build a C program with
// -muldiv, the way the User's Guide's chapter 4 says (muldiv.lib before oodos.lib), and it runs on kit oo2/0.17, whose
// NorthBridge (revision 7) has the multiply and divide unit. The card is the system card with MD.C in /Documents
// (CMakeLists.txt's muldivcard.img, progs/mdcard.c); its numbers come from the command line, so nothing is folded by
// the compiler, and each answer is worked out here: C's, and for a divisor of 0 oocc's own (a quotient of all ones,
// made negative with a negative dividend, and the dividend as the remainder: oocc's doc/guide/cc65.md). Guards
// /System/Library without muldiv.lib, or CC65, CA65 or LD65 on the card at an oocc without -muldiv, and a
// multiply or divide on the unit that gives a wrong answer.
TEST(a_muldiv_program_built_on_the_card_runs_on_kit_0_17)
{
    Shell m(OODOS_MULDIVCARD, ROOT, OODOS_OO2_KIT_17);
    const std::string DOCS = "SYSTEM:/Documents> ";
    m.com1("CD Documents", DOCS);
    constexpr unsigned BUILD_MS = 1200000; // (the machine's own milliseconds, not the host's)
    // Each step says nothing, and the shell says no exit code, when it works.
    for (const std::string step : {"CC65 -t oodos -O -muldiv -o MD.S MD.C", "CA65 -t oodos -o MD.O MD.S",
                                   "LD65 -t oodos -o MD.816 MD.O muldiv.lib oodos.lib"})
    {
        const std::string o = m.com1(step, DOCS, BUILD_MS);
        CHECK(o.find("exit code") == std::string::npos);
        std::printf("  %s:\n%s\n", step.c_str(), o.c_str());
    }
    const int32_t a = -123456789, b = 4321;
    const uint32_t ua = static_cast<uint32_t>(a), ub = static_cast<uint32_t>(b);
    const int16_t ia = static_cast<int16_t>(a), ib = static_cast<int16_t>(b);
    const std::string o = m.com1("MD " + std::to_string(a) + " " + std::to_string(b) + " 0", DOCS, BUILD_MS);
    const auto line = [](const std::string &what, const std::string &value)
    { return "md: " + what + " " + value + "\r\n"; };
    const uint16_t imul = static_cast<uint16_t>(static_cast<uint16_t>(ia) * static_cast<uint16_t>(ib));
    CHECK(in_order(o, {"md: muldiv\r\n",
                       line("mul", std::to_string(static_cast<int32_t>(ua * ub))),
                       line("div", std::to_string(a / b)),
                       line("mod", std::to_string(a % b)),
                       line("umul", std::to_string(ua * ub)),
                       line("udiv", std::to_string(ua / ub)),
                       line("umod", std::to_string(ua % ub)),
                       line("imul", std::to_string(static_cast<int16_t>(imul))),
                       line("idiv", std::to_string(ia / ib)),
                       line("imod", std::to_string(ia % ib)),
                       line("div0", std::to_string(a < 0 ? 1 : -1)),
                       line("mod0", std::to_string(a)),
                       line("udiv0", std::to_string(UINT32_MAX)),
                       line("umod0", std::to_string(ua))}));
}
