/**
 * @file test_oo2_call.cpp
 * @brief OODOS 2.x's S4 on the emulator (hw/future/s4-oscall.md): OS_CALL, group 0, the console group and a program
 * started, ended and its memory freed, with the kernel booted from the card with the shell (kernel_rig.h).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The programs are .816s on SYSTEM.OOF that the shell runs by name, typed on COM1 at its prompt (build 9: until then
 * OO2P images at $020000, started by a debugging kernel's ^R): progs/ctest.c (oocc, through
 * oodos2/include/os.h's wrappers) as CTEST and progs/hello.s (ca65, through OS_CALL itself) as HELLO, whose command
 * line makes it spin ("s") or run BRK ("b") instead, saying where first, or (P2) overrun its stack ("o", "p").
 *
 * The cases: the C program's output on COM1 and the screen (its versions, (OODOS 2.10) the cards OS_CARDS gives, a
 * card each module answers for, and its block's room and entry size, three numbers with no function and their
 * E_NOFUNC, a call through a pointer with its direct page where the kernel put it, a string of control characters,
 * the status with no key, two keys typed on COM1), its exit code, (2.11) tabs echoed by ECHO on the screen, (2.11) the
 * escape codes TERMT writes, the screen's cells as a VT220 or xterm shows them, the caller's state kept in its record while it
 * waits in a call, and everything its ID held freed after; the assembly program's, which ends by RTL; Break ending a
 * program in its own code and in a call's wait; BRK ending one. No figure here is incidental: the exit codes, E_
 * codes, versions and block lengths are the interface's (os.inc), the process ID the shell's child's (3), the memory
 * compared with itself before the run. (S4's refusal of ^R with no OO2P image, or a header it doesn't run, went with
 * ^R: S7's test has the loader's refusals.)
 *
 * (P2, hw/future/sched.md's question 18) The stack guard: HELLO pushes down over its stack's lowest word, the guard
 * the loader wrote there, and no further. Returning, it is ended as a fault as it leaves; running a child by
 * PROC_RUN, it is ended as a fault at the switch to the child, which never runs and is freed. Either way the page under
 * its stack, the direct page beside it, is as it was. And a kernel stack's guard is checked on each call's return:
 * changed while HELLO waits in CON_IN, the call's return ends it as a fault before it runs another instruction.
 */

#include "kernel_rig.h"
#include "kit.h"

#include "os.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    // kernel.inc's and os.inc's layouts and numbers.
    constexpr unsigned PR_ID = 2, PR_STATE = 3, PR_DP = 10, PR_SAVES = 12, PR_SAVED = 14, PR_SAVEB = 16, PR_EXIT = 18,
                       PR_STACK = 6, PR_STKSZ = 8, PR_DBR = 51, PR_KSTK = 52;
    constexpr unsigned RUN_SIZE = 8, B0_PAGES = 0xF8;
    constexpr uint8_t PID = 3; // the shell's child: the kernel is 1, the shell 2
    constexpr uint16_t K_GUARD = 0xA55A, FK_GUARD = 7; // (P2) kernel.inc's guard word, and the fault kind it gives

    uint32_t label(const Boot &m, const std::string &name)
    {
        const auto a = m.rig.label_long(name);
        if (!a)
            std::printf("  no label %s\n", name.c_str());
        REQUIRE(a.has_value());
        return *a;
    }

    /// What ID `owner` holds: the page allocator's pages and the bank 0 pool's.
    struct Held
    {
        unsigned pages = 0, pool = 0;
    };
    Held held(const Boot &m, uint8_t owner)
    {
        Held h;
        const uint32_t runs = label(m, "m_runs"), own = label(m, "b0_own");
        for (unsigned i = 0, n = m.word(label(m, "m_n")); i < n; ++i)
        {
            const uint32_t r = runs + i * RUN_SIZE;
            if (m.rig.peek_physical(r + 4) != owner)
                continue;
            h.pages += m.word(r + 2);
        }
        for (unsigned p = 0; p < B0_PAGES; ++p)
            h.pool += m.rig.peek_physical(own + p) == owner;
        return h;
    }

    /// ^T's memory line, as the shell says it (the line alone: it redraws its prompt after it).
    std::string memory_line(Boot &m)
    {
        m.rig.take_output();
        m.rig.type("\x14");
        if (!m.rig.wait_for(" bytes free\r\n", ms(2000)))
            return "";
        const std::string o = m.rig.take_output();
        const size_t at = o.find("Memory: ");
        const std::string l = at == std::string::npos ? "" : o.substr(at, o.find("\r\n", at) - at);
        return l;
    }

    /// The kit booted from the card with the shell, to its prompt.
    struct Run : Boot
    {
        /// (2.13, oodos#95) `screen`: the programs run on the main screen's terminal, typed on the USB keyboard,
        /// what they say read from the screen (Boot's screen_log): what needs the screen, or Break, the USB
        /// keyboard's.
        explicit Run(bool screen = false) : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            if (screen)
            {
                main_screen = screen_log = true;
                REQUIRE(screen_ready(*this));
            }
        }
        uint32_t rec() const { return record(*this, PID); }
        /// `line` typed at the prompt, then COM1 until `text`.
        bool start(const std::string &line, const std::string &text)
        {
            command(*this, line);
            return until(text);
        }
    };

    /// ctest.c's line of OS_VERSION's group table: every group to OS_GROUPS, os.h's versions where there is a group
    /// (OOFS.BIN up: the files' and the processes' too), 0 for the numbers no group has yet.
    std::string groups_line()
    {
        std::string g = "groups:";
        for (unsigned i = 0; i < OS_GROUPS; ++i)
        {
            unsigned v = 0;
            switch (i)
            {
            case 0x00: v = OS_IFACE_SYS; break;
            case 0x01: v = OS_IFACE_CON; break;
            case 0x02: v = OS_IFACE_MEM; break;
            case 0x03: v = OS_IFACE_FS; break;
            case 0x04: v = OS_IFACE_PROC; break;
            case 0x05: v = OS_IFACE_FNT; break; // (OODOS 2.9, the font manager)
            case 0x06: v = OS_IFACE_DBG; break; // (OODOS 2.14, the debug channel)
            case 0x10: v = OS_IFACE_VID; break;
            case 0x11: v = OS_IFACE_SND; break;
            case 0x12: v = OS_IFACE_IN; break;
            case 0x13: v = OS_IFACE_TM; break;
            case 0x14: v = OS_IFACE_SIO; break;
            case 0x15: v = OS_IFACE_AP; break; // (OODOS 2.14, oodos issue 13: the OO-AP, card or none)
            default: break;
            }
            g += " " + std::to_string(i) + "=" + std::to_string(v);
        }
        return g + "\r\n";
    }

    /// (OODOS 2.10) ctest.c's OS_CARDS lines: a card for each module whose ID byte isn't $FF (the ROM's table), in
    /// module order, each entry os.inc's CDE_SIZE; then the blocks it tries: room for less than the header (E_BADARG),
    /// for the header alone, for one entry and all but a byte of the next (the next byte left as it was, $A5), with
    /// 8-byte entries asked for (each the whole entry's first 8 bytes), and with 200 (the whole entry's size back).
    std::vector<std::string> cards_lines(const Boot &m)
    {
        static_assert(sizeof(os_card) == 56, "os.h's struct os_card: os.inc's CDE_SIZE");
        std::string ids = "cards:";
        unsigned n = 0;
        for (unsigned mod = 0; mod < 15; ++mod)
        {
            const uint8_t id = m.rig.peek_cpu(IO + mod * BLOCK + 0x7F);
            if (id == 0xFF)
                continue;
            ids += " " + std::to_string(mod) + "/" + std::to_string(id);
            ++n;
        }
        const std::string ns = std::to_string(n);
        return {"cards: " + ns + " there, " + ns + " filled, entry 56, length " + std::to_string(4 + 56 * n) + "\r\n",
                ids + "\r\n",
                "cards, room 3: error " + std::to_string(E_BADARG) + "\r\n",
                "cards, room 4: error 0, filled 0, length 4, entry 56\r\n",
                "cards, room for 1 and part: error 0, filled 1, length 60, the byte after 165\r\n",
                "cards, entry 8: error 0, filled " + ns + ", length " + std::to_string(4 + 8 * n) +
                    ", entry 8, as the whole's 1\r\n",
                "cards, entry 200: error 0, entry 56\r\n"};
    }
    /// (oodos#207) Run until the CPU is in program bank `bank` (a program spinning in its own code), 50 us at a time,
    /// 1 s at most: out of its last call and any handler.
    void own_code(Boot &m, unsigned bank)
    {
        for (unsigned i = 0; i < 20000 && m.rig.regs816().pbr != bank; ++i)
            m.rig.run_for(us(50));
    }
    /// (oodos#207) Run until the video card has begun a new frame: its registers latched at the vertical blank.
    bool vblank(Boot &m)
    {
        const uint64_t f = m.rig.session().video_frames();
        for (unsigned i = 0; i < 1000 && m.rig.session().video_frames() <= f; ++i)
            m.rig.run_for(ms(1));
        return m.rig.session().video_frames() > f;
    }
} // namespace

// ---- a program in C --------------------------------------------------------------------------------------------

TEST(a_c_program_runs_through_the_call_and_the_console_and_its_memory_is_freed_when_it_ends)
{
    Run m;
    const std::string before = memory_line(m);
    REQUIRE(!before.empty());
    REQUIRE(m.start("CTEST", "type two keys: "));

    // What it said so far: the versions (OODOS's, the ROM's and the record's, from the banner's), the block's
    // length, a 4-byte block filled to 4, (2.10) the cards and OS_CARDS's blocks, three numbers with no function, the
    // call through a pointer, (DS2c) a nested conditional's long and pointer.
    std::vector<std::string> want = {
        "Hello from C\r\n",
        TITLE_LINE + ", ROM " + oodos_kit::bios() + ", boot record 1\r\n",
        groups_line(), // (os.h's: OOFS.BIN is up, and the video and sound cards)
        "block filled: " + std::to_string(14 + 2 * OS_GROUPS) + "\r\n",
        "a 4-byte block: error 0, filled 4, " + VERSION + ", build left 65535\r\n",
        "function $7F00: error 1\r\n",
        "function $0042: error 1\r\n",
        "function $01FF: error 1\r\n",
        "through a pointer: 42\r\n",
        "nested ?:, a long's high word: 4660\r\n", // (DS2c: d2-switch.md's ask 6, $1234)
        "nested ?:, the pointer chosen: 1\r\n",
        "controls: A\tB\aC\bD\r\n", // COM1 is sent every byte as it is
        "status, no key: 0\r\n",
    };
    const std::vector<std::string> cards = cards_lines(m);
    want.insert(want.begin() + 5, cards.begin(), cards.end()); // (after the 4-byte block's line)
    size_t at = 0;
    for (const std::string &w : want)
    {
        const size_t f = m.out.find(w, at);
        if (f == std::string::npos)
            std::printf("  no \"%s\" in order in:\n%s\n", w.c_str(), m.out.c_str());
        CHECK(f != std::string::npos);
        if (f != std::string::npos)
            at = f + w.size();
    }

    // Waiting in CON_IN: the program's record holds its S, D and data bank, as os_entry kept them; (P3) it sleeps on
    // the key queue, and its ID holds its pages (its command line's page among them, beyond bank 0), its direct page
    // and its stack.
    const uint32_t rec = m.rec();
    CHECK(m.rig.peek_physical(rec + PR_ID) == PID);
    CHECK(m.rig.peek_physical(rec + PR_STATE) == 4);
    const uint16_t dp = m.word(rec + PR_DP), stk = m.word(rec + PR_STACK), stksz = m.word(rec + PR_STKSZ);
    CHECK(m.word(rec + PR_SAVED) == dp);
    CHECK(m.rig.peek_physical(rec + PR_SAVEB) == m.rig.peek_physical(rec + PR_DBR)); // its data bank, as it started
    const uint16_t s = m.word(rec + PR_SAVES);
    CHECK(s >= stk && s < stk + stksz);
    CHECK(dp != 0); // a page of its own: the call through a pointer read its pseudo-registers through D
    const Held during = held(m, PID);
    CHECK(during.pages > 0);                      // (its segments: the loader's to size)
    CHECK(during.pool == 1u + stksz / 256);       // its direct page and its stack (P3: the command line not in bank 0)

    // Two keys on COM1: the first taken by CON_IN, the second seen by CON_STATUS, then taken.
    m.rig.type("kz");
    REQUIRE(m.until("CTEST: exit code 42\r\n")); // the shell says it: its child
    CHECK(m.said("type two keys: got k then z\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.scr.find("CTEST: exit code 42") == std::string::npos); // ((2.13) COM1's terminal's alone; oodos#207: never sent to the screen)
    CHECK(m.word(rec + PR_EXIT) == 42);
    CHECK(m.rig.peek_physical(rec + PR_STATE) == 0);
    CHECK(m.rig.peek_physical(record(m, 2) + PR_STATE) == 4); // the shell again, (P3) asleep in CON_IN
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    CHECK(memory_line(m) == before); // all of it back
    CHECK(!m.rig.stopped());
    CHECK(m.rig.regs816().pbr == 0x01); // the shell waits for a key in CON_IN: the kernel's code

    // The screen: (2.13, oodos#95) CTEST run there too, on the main screen's terminal, its lines the same; (2.11,
    // oodos#89) the tab on to column 16, BEL nothing, and backspace moved back. Its keys the USB keyboard's.
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    command(m, "CTEST");
    REQUIRE(screen_until(m, "type two keys:")); // (its lines before it complete)
    REQUIRE(settle(m)); // ((oodos#207) CTEST waiting for its keys: then the screen's cells read)
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("\nHello from C\n") != std::string::npos);
    CHECK(screen.find("\nthrough a pointer: 42\n") != std::string::npos);
    CHECK(screen.find("\ncontrols: A     BD\n") != std::string::npos);
    REQUIRE(m.rig.type_usb("kz"));
    REQUIRE(screen_until(m, "CTEST: exit code 42"));
    CHECK(m.scr.find("type two keys: got k then z\r\n") != std::string::npos); // (oodos#207: as sent to the screen)
    CHECK(!m.said("Hello from C")); // none of it on COM1
}

TEST(a_printed_tab_moves_the_screens_cursor_to_the_next_multiple_of_8_and_stops_at_the_last_column)
{
    // (2.11, oodos#89) ECHO.816 (progs/echo.c) writes each key typed on COM1 back by CON_OUT. On the screen a tab moves
    // the cursor on to the next multiple of 8, the cells it passes kept as they are (CR back to "abcd"'s start, then
    // a tab over it), from a column on a multiple (24, to 32) as from one between; within 8 of the end it stops at
    // the last column, and a second tab there stays: the next character goes in the last column, the one after it on
    // the next line. (2.13, oodos#95) Run on the main screen's terminal, the keys its USB keyboard's; none of it
    // reaches COM1, a terminal of its own (to 2.12 COM1 was sent the tabs as they are).
    Run m(true);
    REQUIRE(m.start("/System/Commands/ECHO.816", "echo: ready\r\n")); // (ECHO alone is the shell's)
    const std::string keys = "abcd\r\tb\tcdefghij\tk\t\t\t\t\tlmn\t\tZn";
    REQUIRE(m.rig.type_usb(keys + "."));
    REQUIRE(m.until("echo: done\r\n"));
    CHECK(m.com1.find("echo:") == std::string::npos);
    const std::string row = "abcd" + std::string(4, ' ') + "b" + std::string(7, ' ') + "cdefghij" +
                            std::string(8, ' ') + "k" + std::string(39, ' ') + "lmn" + std::string(4, ' ') + "Z";
    REQUIRE(row.size() == 80);
    const std::string screen = m.rig.screen_text();
    if (screen.find("\n" + row + "\nn\necho: done\n") == std::string::npos)
        std::printf("  no tabbed row in:\n%s\n", screen.c_str());
    CHECK(screen.find("\n" + row + "\nn\necho: done\n") != std::string::npos);
    REQUIRE(prompt(m));
}

// (2.13, oodos#95) Group 3: the screen answers ESC [ 6 n, ESC [ 5 n, ESC [ c and ESC [ 18 t among the foreground's
// keys, whole, as a terminal sends them back; TERMT 4 (progs/termt.c) reads each to its last byte and says it. Its
// last words, "no end", have no line's end: the shell asks where the cursor is (ESC [ 6 n) and starts its prompt on
// the next row.
TEST(the_screen_answers_the_escape_codes_that_ask_and_the_prompt_starts_a_row_of_its_own)
{
    Run m;
    REQUIRE(screen_ready(m));
    usb_command(m, "/System/Commands/TERMT.816 4");
    const std::string o = screen_prompt(m);
    // (oodos#207: read as the screen is sent it, the questions TERMT writes before each line among them, and the
    // shell's ESC [ 6 n after "no end", whose answer puts the prompt on a row of its own.)
    CHECK(o.find("termt: 6n ^[[4;8R\r\n"
                 "\x1b[5ntermt: 5n ^[[0n\r\n"
                 "\x1b[ctermt: c ^[[?62;4;22c\r\n"
                 "\x1b[18ttermt: 18t ^[[8;30;80t\r\n"
                 "termt: done\r\n"
                 "no end" +
                 ASK + "\r\n" + PROMPT) != std::string::npos);
    if (o.find("no end" + ASK + "\r\nSYSTEM") == std::string::npos)
        std::printf("  sent to the screen:\n%s\n", o.c_str());
}

TEST(the_escape_codes_move_the_cursor_erase_and_set_the_colours_as_a_vt220_or_xterm_does)
{
    // (2.11, oodos#91) TERMT.816 (progs/termt.c) writes group 1's escape codes, each to a place of its own; the cells
    // (character, and attribute: the foreground low, the background high, in the palette's PC order, ANSI's 1 red
    // being its 4 and ANSI's 4 blue its 1) are what a VT220 or xterm shows there: erased cells in the background set,
    // the cursor's moves held at the edges, a character in the last column leaving the cursor there for the next.
    // (2.13, oodos#95) Run on the main screen's terminal, whose cells they are; COM1, a terminal of its own, is sent
    // none of it (to 2.12 it was sent the codes as they are). Then, the program ended with colours set, its cursor hidden and a sequence
    // unfinished, the shell's prompt is plain and its cursor shown. (2.12, oodos#94) TERMT 2, group 2's on a cleared
    // screen: characters put in, taken out and erased; the scrolling region, ESC D and ESC M at its edges, rows put in
    // and taken out inside it and not outside; the second screen, the first as it was after it; and a region and the
    // second screen left set at the end, which the console resets.
    Run m(true);
    REQUIRE(m.start("/System/Commands/TERMT.816", "termt: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.com1.find("termt") == std::string::npos);

    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr uint16_t K_H_TEXT = 0x42; // kernel.inc's
    constexpr unsigned ROWS = 30, COLS = 80;
    ooe::emu::DpCard *card = m.rig.dp_card(VIDEO_MODULE);
    REQUIRE(card != nullptr);
    unsigned top = m.rig.peek_physical(0xF900 + label(m, "sc_top")); // the surface's row at the screen's top
    std::vector<uint8_t> text = card->handle_read(K_H_TEXT, 0, ROWS * COLS * 2);
    REQUIRE(text.size() == ROWS * COLS * 2);
    auto at = [&](unsigned y, unsigned x) { return ((top + y) % ROWS * COLS + x) * 2; };
    auto row = [&](unsigned y) {
        std::string s;
        for (unsigned x = 0; x < COLS; ++x)
            s += static_cast<char>(text[at(y, x)]);
        return s;
    };
    bool shown = false;
    auto dump = [&] {
        if (shown)
            return;
        shown = true;
        for (unsigned y = 0; y < ROWS; ++y)
        {
            std::printf("  %2u |", y);
            for (unsigned x = 0; x < COLS; ++x)
                std::printf("%c", text[at(y, x)] >= 0x20 && text[at(y, x)] < 0x7F ? text[at(y, x)] : '.');
            std::printf("|\n");
        }
    };
    // Cells x0 to x1 of row y: the character c and the attribute a.
    auto cells = [&](unsigned y, unsigned x0, unsigned x1, char c, uint8_t a) {
        for (unsigned x = x0; x <= x1; ++x)
            if (text[at(y, x)] != static_cast<uint8_t>(c) || text[at(y, x) + 1] != a)
            {
                std::printf("  cell (%u, %u): '%c' %02X, not '%c' %02X\n", y, x, text[at(y, x)], text[at(y, x) + 1], c,
                            a);
                dump();
                return false;
            }
        return true;
    };
    auto says = [&](unsigned y, unsigned x, const std::string &s, uint8_t a) {
        for (unsigned i = 0; i < s.size(); ++i)
            if (!cells(y, x + i, x + i, s[i], a))
                return false;
        return true;
    };
    constexpr uint8_t PLAIN = 0x07;

    // Erase all, the cursor kept; erase to the cursor on cyan (3), the rest of row 1 kept.
    CHECK(says(4, 39, "k", PLAIN));
    CHECK(cells(0, 1, 78, ' ', 0x37));
    CHECK(cells(1, 0, 2, ' ', 0x37));
    CHECK(says(1, 3, "X", PLAIN));
    // The moves, and the edges: Z held to the last column, Y back at the first column of the same row.
    CHECK(says(2, 4, "A", PLAIN));
    CHECK(says(4, 5, "B", PLAIN));
    CHECK(says(4, 8, "DC", PLAIN));
    CHECK(says(3, 9, "E", PLAIN));
    CHECK(says(3, 19, "F", PLAIN));
    CHECK(says(6, 20, "G", PLAIN));
    CHECK(says(0, 79, "Z", PLAIN));
    CHECK(says(0, 0, "Y", PLAIN));
    CHECK(cells(1, 4, 79, ' ', PLAIN)); // (Y not on the row after Z's)
    // The colours: red; bright; on blue; swapped; reset; bright green on bright yellow; the defaults; yellow, 256
    // colours read past; on magenta, direct colour read past; reset.
    const std::string sgr = "Rrbvnxdqwz";
    const uint8_t want[] = {0x04, 0x0C, 0x1C, 0xC1, PLAIN, 0xEA, PLAIN, 0x06, 0x56, PLAIN};
    for (unsigned i = 0; i < sgr.size(); ++i)
        CHECK(cells(9, i, i, sgr[i], want[i]));
    // Erase in the line: on green (2) to its end, and from its start; all of it on red (4).
    CHECK(says(11, 0, "abc", PLAIN));
    CHECK(cells(11, 3, 79, ' ', 0x27));
    CHECK(cells(12, 0, 4, ' ', 0x27));
    CHECK(says(12, 5, "pqrst", PLAIN));
    CHECK(cells(13, 0, 79, ' ', 0x47));
    // Save and restore: the place and the colours (magenta, 5).
    CHECK(says(15, 29, "SU", 0x05));
    CHECK(says(7, 0, "t", PLAIN));
    // Erase to the screen's end on blue (1), under what came after.
    CHECK(says(16, 0, "keep ", PLAIN));
    CHECK(cells(16, 5, 79, ' ', 0x17));
    CHECK(cells(17, 0, 79, ' ', 0x17));
    // The last column: a full row, then "next" on the next, no blank row between; past it, on at the next row.
    std::string digits;
    for (unsigned i = 0; i < COLS; ++i)
        digits += static_cast<char>('0' + i % 10);
    CHECK(says(18, 0, digits, PLAIN));
    CHECK(says(19, 0, "next", PLAIN));
    CHECK(cells(19, 4, 79, ' ', 0x17));
    CHECK(says(21, 75, "abcde", PLAIN));
    CHECK(says(22, 0, "fgh", PLAIN));
    CHECK(says(24, 0, "termt: done", PLAIN));
    // The program's end: its colours and its unfinished sequence gone, the prompt plain, its cursor shown (the cell
    // after it, blue behind from the erase, swapped).
    unsigned y = 25;
    while (y < ROWS && row(y).find(PROMPT) == std::string::npos)
        ++y;
    if (y == ROWS)
        dump();
    REQUIRE(y < ROWS);
    const unsigned x = static_cast<unsigned>(row(y).find(PROMPT));
    CHECK(says(y, x, PROMPT, PLAIN));
    const unsigned cx = x + static_cast<unsigned>(PROMPT.size());
    const auto h_cur = m.rig.label_long("h_cur");
    REQUIRE(h_cur.has_value());
    if (m.rig.peek_physical(*h_cur) & 0x80)
    {
        // (2.13, oodos#125) The card draws the cursor: shown there, the cell in its own colours (0x71 unswapped).
        CHECK(cells(y, cx, cx, ' ', 0x17));
        CHECK((card->peek(0x70) & 1) == 1);                         // CURCTL: shown
        CHECK((card->peek(0x74) | card->peek(0x75) << 8) == cx);    // CURX
        CHECK((card->peek(0x76) | card->peek(0x77) << 8) == (top + y) % ROWS); // CURY, the surface's row
    }
    else
        CHECK(cells(y, cx, cx, ' ', 0x71));

    // Group 2.
    REQUIRE(m.start("/System/Commands/TERMT.816 2", "termt: done\r\n"));
    REQUIRE(prompt(m));
    REQUIRE(settle(m)); // ((oodos#207) then the card read)
    CHECK((card->peek(0x11) | card->peek(0x12) << 8) == K_H_TEXT); // (the first screen shown again)
    top = m.rig.peek_physical(0xF900 + label(m, "sc_top"));
    text = card->handle_read(K_H_TEXT, 0, ROWS * COLS * 2);
    REQUIRE(text.size() == ROWS * COLS * 2);
    shown = false;
    CHECK(says(0, 0, "a   cdegh", PLAIN));
    CHECK(cells(0, 9, 79, ' ', PLAIN));
    CHECK(says(2, 0, "r2", PLAIN));
    CHECK(says(3, 0, "i ", PLAIN));
    CHECK(cells(4, 0, 79, ' ', PLAIN));
    CHECK(says(5, 0, "r5", PLAIN));
    CHECK(says(6, 0, "r6", PLAIN));
    CHECK(says(7, 0, "r7", PLAIN));
    CHECK(says(9, 0, "first! ", PLAIN));
    CHECK(says(24, 0, "termt: done", PLAIN));
    y = 25;
    while (y < ROWS && row(y).find(PROMPT) == std::string::npos)
        ++y;
    if (y == ROWS)
        dump();
    CHECK(y < ROWS);
}

// Guards CON_PTRSHAPE (2.13, oodos#140): a program's own arrow loaded as the pointer the card draws, its pixels, size
// and hotspot as the program gave them, and the card's own arrow back when the program asks for it (width 0); at the
// program's end the pointer hidden. TERMT 3 (progs/termt.c) shows the pointer, loads an I8 4 x 4 and waits for a key.
TEST(a_program_loads_its_own_arrow_for_the_cards_pointer_and_gets_the_cards_back)
{
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr uint16_t K_H_PUSER = 0x4E; // kernel.inc's
    Run m(true); // ((2.13) the main screen's terminal: COM1's refuses CON_PTRSHAPE)
    ooe::emu::DpCard *card = m.rig.dp_card(VIDEO_MODULE);
    REQUIRE(card != nullptr);
    REQUIRE(card->peek(0x98 + 2) & 0x20); // DP_FEATURES byte 2: VIDEO_F_POINTER
    auto img = [&] { return static_cast<unsigned>(card->peek(0x38) | card->peek(0x39) << 8); };
    REQUIRE(m.start("/System/Commands/TERMT.816 3", "termt: shape 0\r\n"));
    REQUIRE(vblank(m)); // (the registers latch at the next vertical blank; the test reads what was written)
    CHECK((card->peek(0x30) & 1) == 1);                             // PTRCTL: shown
    CHECK((card->peek(0x32) | card->peek(0x33) << 8) == 100);       // PTRX
    CHECK(img() == K_H_PUSER);                                      // PTRIMG: the program's
    CHECK(card->peek(0x36) == 1);                                   // PTRHOTX
    CHECK(card->peek(0x37) == 2);                                   // PTRHOTY
    const std::vector<uint8_t> px = card->handle_read(K_H_PUSER, 0, 16);
    REQUIRE(px.size() == 16);
    for (unsigned i = 0; i < 16; ++i)
        CHECK(px[i] == i + 1);
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("termt: arrow 0\r\n"));
    REQUIRE(vblank(m));
    CHECK(img() == 0); // the card's own arrow
    CHECK((card->peek(0x30) & 1) == 1);
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(prompt(m));
    REQUIRE(settle(m)); // ((oodos#207) then the card read)
    CHECK((card->peek(0x30) & 1) == 0); // hidden at the program's end
}

TEST(com1_gets_its_own_programs_text_and_none_of_the_screens)
{
    // (2.13, oodos#95; it was oodos#132's "COM1 gets the first screen's text and not a program's drawing on the
    // second") COM1 is a terminal of its own: a program there writes to it alone, and a program on the main screen
    // never reaches it, its first screen or its second. TERMT 2 run on the main screen writes "first" on row 9, then
    // "second" on the second screen, then "!" on the first; HELLO run on COM1 says its lines there.
    Run m;
    REQUIRE(m.start("HELLO", "HELLO: exit code 3\r\n"));
    CHECK(m.said("Hello from assembly\r\n"));
    REQUIRE(prompt(m));
    m.main_screen = m.screen_log = true;
    REQUIRE(screen_ready(m));
    CHECK(m.scr.find("Hello from assembly") == std::string::npos); // (oodos#207: never sent to the screen)
    REQUIRE(m.start("/System/Commands/TERMT.816 2", "termt: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.com1.find("first") == std::string::npos);
    CHECK(m.com1.find("termt") == std::string::npos);
    CHECK(m.com1.find("1049") == std::string::npos);
}

// ---- a program in assembly -----------------------------------------------------------------------------------

TEST(an_assembly_program_calls_os_call_itself_and_ends_by_rtl_with_its_exit_code)
{
    Run m;
    REQUIRE(m.start("HELLO", "HELLO: exit code 3\r\n"));
    char version[8]; // OS_VERSION's A as the program prints it: the major and minor bytes in hex, "02.0E" for 2.14
    std::snprintf(version, sizeof version, "%02X.%02X", OODOS_OS_MAJOR, OODOS_OS_MINOR);
    CHECK(m.said("Hello from assembly\r\nOS_VERSION: " + std::string(version) + "\r\nfunction $7F00: E_NOFUNC\r\n"));
    CHECK(!m.said("unexpected"));
    REQUIRE(prompt(m));
    CHECK(m.word(m.rec() + PR_EXIT) == 3);
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    // And again: the same program, the same ID, the same end.
    REQUIRE(m.start("HELLO", "HELLO: exit code 3\r\n"));
    CHECK(m.said("Hello from assembly\r\n"));
}

// ---- how else a program ends -----------------------------------------------------------------------------------

TEST(break_ends_a_program_in_its_own_code_and_in_a_calls_wait)
{
    // ((2.13, oodos#95) Break is the USB keyboard's: the programs run on the main screen's terminal.)
    {
        Run m(true);
        const auto at = start_at(m, "HELLO s", "hello"); // spin
        own_code(m, at.at("") >> 16); // ((oodos#207) out of its line's call and the tick's handler)
        CHECK(m.rig.regs816().pbr == at.at("") >> 16); // spinning in its own code
        REQUIRE(m.rig.usb_key(0x48, true)); // Pause/Break: the USB card's NMI
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until("HELLO: ended by Break\r\n"));
        CHECK(m.word(m.rec() + PR_EXIT) == E_BREAK);
        const Held after = held(m, PID);
        CHECK(after.pages == 0 && after.pool == 0);
        REQUIRE(prompt(m)); // the shell again
        REQUIRE(m.rig.type_usb("on\r"));
        REQUIRE(m.until("on\r\n"));
    }
    {
        Run m(true);
        REQUIRE(m.start("CTEST", "type two keys:"));
        REQUIRE(m.rig.usb_key(0x48, true)); // in CON_IN's wait: the kernel's code, so noted, then acted on there
        m.rig.usb_key(0x48, false);
        REQUIRE(m.until("CTEST: ended by Break\r\n"));
        CHECK(m.word(m.rec() + PR_EXIT) == E_BREAK);
        CHECK(!m.said("got "));
        const Held after = held(m, PID);
        CHECK(after.pages == 0 && after.pool == 0);
        CHECK(!m.rig.stopped());
    }
}

TEST(brk_ends_the_program_that_ran_it)
{
    Run m;
    const auto at = start_at(m, "HELLO b", "hello"); // BRK, at the address it says
    REQUIRE(m.until("HELLO: ended by a fault (BRK or COP)\r\n")); // the shell's to say, its child's end
    CHECK(m.word(m.rec() + PR_EXIT) == E_FAULT);
    // The kernel took it for a BRK, at the instruction the program said.
    CHECK(m.word(label(m, "k_tkind")) == 0); // FK_BRK
    CHECK((static_cast<uint32_t>(m.rig.peek_physical(label(m, "k_tpbr"))) << 16 | m.word(label(m, "k_tpc"))) ==
          at.at(""));
    REQUIRE(prompt(m));
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    CHECK(!m.rig.stopped());
}

// ---- (P2) the stack guard ----------------------------------------------------------------------------------------

TEST(a_program_that_overruns_its_stack_is_ended_as_a_fault_and_the_page_under_it_is_unchanged)
{
    for (const std::string mode : {"o", "p"}) // returning; running a child (the switch finds it)
    {
        Run m;
        const std::string before = memory_line(m);
        REQUIRE(!before.empty());
        start_at(m, "HELLO " + mode, "hello"); // waiting for a key in CON_IN
        const uint32_t rec = m.rec();
        const uint16_t stk = m.word(rec + PR_STACK);
        CHECK(m.word(stk) == K_GUARD); // the loader's, in its stack's lowest word
        const uint16_t under = static_cast<uint16_t>(stk - 0x100);
        CHECK(m.word(rec + PR_DP) == under); // the page under its stack: the direct page beside it (first fit)
        std::vector<uint8_t> page(0x100);
        for (unsigned i = 0; i < 0x100; ++i)
            page[i] = m.rig.peek_physical(under + i);

        m.rig.type("k");
        REQUIRE(m.until("HELLO: ended by a fault (BRK or COP)\r\n")); // the shell's to say: PW_FAULT
        CHECK(m.word(rec + PR_EXIT) == E_FAULT);
        CHECK(m.word(label(m, "k_tkind")) == FK_GUARD);
        CHECK(m.word(stk) != K_GUARD); // the overrun reached the guard,
        bool same = true;              //   and nothing under it
        for (unsigned i = 0; i < 0x100; ++i)
            same = same && m.rig.peek_physical(under + i) == page[i];
        CHECK(same);
        CHECK(!m.said("Hello from assembly")); // "p": its child never ran,
        CHECK(!m.said("hello: child code"));   //   nor came back
        REQUIRE(prompt(m));
        for (uint8_t id : {PID, static_cast<uint8_t>(PID + 1)})
        {
            const Held after = held(m, id);
            CHECK(after.pages == 0 && after.pool == 0);
        }
        CHECK(memory_line(m) == before); // its kernel stack too, and "p"'s child's
        CHECK(!m.rig.stopped());
    }
}

TEST(a_kernel_stack_whose_guard_changed_in_a_call_ends_the_program_at_the_calls_return)
{
    Run m;
    const std::string before = memory_line(m);
    REQUIRE(!before.empty());
    start_at(m, "HELLO o", "hello"); // waiting for a key in CON_IN, on its kernel stack
    const uint32_t rec = m.rec();
    const uint16_t stk = m.word(rec + PR_STACK), kstk = m.word(rec + PR_KSTK);
    REQUIRE(m.word(kstk) == K_GUARD);
    m.rig.poke_physical(kstk, 0x00); // as if the call had run over it
    m.rig.type("k");
    REQUIRE(m.until("HELLO: ended by a fault (BRK or COP)\r\n"));
    CHECK(m.word(rec + PR_EXIT) == E_FAULT);
    CHECK(m.word(label(m, "k_tkind")) == FK_GUARD);
    CHECK(m.word(stk) == K_GUARD); // ended at the return: its own overrun never ran
    REQUIRE(prompt(m));
    const Held after = held(m, PID);
    CHECK(after.pages == 0 && after.pool == 0);
    CHECK(memory_line(m) == before);
    CHECK(!m.rig.stopped());
}

// (DS2, hw/future/d2-switch.md; at 2 KB from OODOS 2.6, hw/future/sched.md, section 8) The file stack's guard, its
// lowest word, checked at each return from OOFS.BIN's C (fs.s's ofs_enter): changed, the kernel's own bug, said and
// halted. At the prompt no file call is under way, so the word is changed there, as if the C had run over it, and the
// next file call (the shell's search for the program) finds it.
TEST(a_file_call_that_overran_the_file_stacks_guard_is_said_and_the_machine_halts)
{
    Run m;
    const uint16_t lo = m.word(label(m, "k_fstk"));
    REQUIRE(m.word(lo) == K_GUARD); // boot.s's, in the file stack's lowest word
    m.rig.poke_physical(lo, 0x00);
    command(m, "HELLO");
    REQUIRE(m.until("; halted\r\n"));
    CHECK(m.said("\r\nOODOS: OOFS.BIN overran the file stack's guard at ")); // FK_FSTK's words
    CHECK(!m.said("Hello from assembly")); // the program never ran
    for (unsigned i = 0; i < 1000 && !m.rig.stopped(); ++i) // ((oodos#207) the halt after its words)
        m.rig.run_for(us(10));
    CHECK(m.rig.stopped());
}

// ---- (P1) the kernel lock ------------------------------------------------------------------------------------------

// hw/future/sched.md, P1: k_lock is taken at OS_CALL's entry and dropped at its return, and a program's own code runs
// without it. A program's call stopped in its handler finds it held, as K_LOCKED ($8000) with CPU 0's number + 1; the
// same program spinning in its own code finds it free; and after it has ended by Break, the shell's call returning at
// the prompt (CON_IN, a key typed) has dropped it at os_back, the return's last steps. (P3) At the prompt the shell
// sleeps in CON_IN, the lock dropped while it sleeps.
TEST(the_kernel_lock_is_held_inside_a_call_and_free_in_a_programs_own_code_and_at_a_calls_return)
{
    Run m(true); // ((2.13, oodos#95) Break is the USB keyboard's: the main screen's terminal)
    const uint32_t lock = label(m, "k_lock"), prog = label(m, "k_prog");
    const uint16_t child = static_cast<uint16_t>(m.rec() & 0xFFFF);

    command(m, "HELLO");
    REQUIRE(m.rig.break_at_long("os_version", ms(5000), [&](const Rig &) { return m.word(prog) == child; }));
    CHECK(m.word(lock) == 0x8001); // held, by CPU 0
    REQUIRE(m.until("HELLO: exit code 3\r\n"));
    REQUIRE(prompt(m));

    const auto at = start_at(m, "HELLO s", "hello"); // spin in its own code
    // (P3) Stopped in its own code, not in the tick's handler or the dispatcher's exit, which take longer now.
    own_code(m, at.at("") >> 16);
    REQUIRE(m.rig.regs816().pbr == at.at("") >> 16);
    CHECK(m.word(lock) == 0); // free: no call under way
    REQUIRE(m.rig.usb_key(0x48, true)); // Break: the program ended from its own code, the lock taken again for it
    m.rig.usb_key(0x48, false);
    REQUIRE(m.until("HELLO: ended by Break\r\n"));
    REQUIRE(prompt(m));

    REQUIRE(m.rig.type_usb("x")); // the shell's CON_IN returns with it
    REQUIRE(m.rig.break_at_long("os_back", ms(2000)));
    CHECK(m.word(lock) == 0); // dropped
    REQUIRE(m.until("x"));
    CHECK(!m.rig.stopped());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
