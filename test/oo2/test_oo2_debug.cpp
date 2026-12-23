/**
 * @file test_oo2_debug.cpp
 * @brief OODOS 2.14's debug channel (oodos issue 169): group $06's DBG_WRITE, DBG_LEVEL and DBG_CONFIG, the DEBUG
 * command, and where the lines go: COM1, marked and coloured by level; COM2; a file; nowhere.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to COM1's shell from progcard.img (DBGT.816, the test program, and the volumes in its FAT root), or
 * dbgcard.img, whose Startup is DEBUG COM1 TRACE. A debug line on COM1 is the marker ESC _ d ; L ; pid ; name ESC \
 * (oodos issue 182: the program's name), then "L " (its level's letter), the level's colour, the text, ESC [ 0 m (none
 * for I, which sets no colour) and CR LF. The setting marker, ESC _ s ; dest ; L ESC \, comes on COM1 at the start and
 * each time DEBUG sets something.
 * The rig's `out` is COM1's raw bytes (com1_raw), the shell's lines and the debug lines both: a debug line is found
 * by its marker. Every
 * count a test holds to is the test's own (the lines it asked for), never a size of the kernel's.
 */

#include "kernel_rig.h"

#include "os.h"

#include "serial_card.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;
using ooe::emu::SerialCard;
using ooe::emu::UartChannel;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, DBGCARD = OODOS_DBGCARD;
    const std::string ESC = "\x1b", ST = "\x1b\\", SGR0 = "\x1b[0m";

    struct Shell : Boot
    {
        explicit Shell(const std::string &card = PROGCARD) : Boot(card_media(card))
        {
            com1_raw = true; // (oodos#182) COM1's bytes as they came: the markers are what these tests read
            REQUIRE(prompt(*this));
        }

        /// `line` at COM1's prompt, and until its prompt comes back; what came in `out`.
        void run(const std::string &line)
        {
            command(*this, line);
            REQUIRE(prompt(*this));
            settle();
        }
        /// DBGT `args`, to its "dbgt: done" and the prompt after it. Its process ID.
        unsigned dbgt(const std::string &args)
        {
            command(*this, "DBGT " + args);
            REQUIRE(until("dbgt: done\r\n", 60000));
            REQUIRE(prompt(*this));
            settle();
            return id();
        }
        /// The ID DBGT said ("dbgt: id=N").
        unsigned id() const
        {
            const size_t at = out.find("dbgt: id=");
            REQUIRE(at != std::string::npos);
            return static_cast<unsigned>(std::stoul(out.substr(at + 9)));
        }
        /// What DBGT said after `key` ("dbgt: r=") to its line's end.
        std::string said(const std::string &key) const
        {
            const size_t at = out.find(key);
            if (at == std::string::npos)
                return "";
            const size_t e = out.find("\r\n", at);
            return out.substr(at + key.size(), e - at - key.size());
        }
        UartChannel &com2()
        {
            auto *s = dynamic_cast<SerialCard *>(rig.session().device("serial"));
            REQUIRE(s != nullptr);
            return s->com(1);
        }
        /// The TERM.BIN byte at `label` set to `v` (by its label: test-only).
        void poke(const std::string &label, uint8_t v)
        {
            const auto a = rig.label_long(label);
            REQUIRE(a.has_value());
            rig.poke_physical(*a, v);
        }
        /// (oodos#207) The machine run until every debug line has gone out (30 s at most): quiet (kernel_rig.h's), the
        /// debug ring and COM1's and COM2's transmit rings empty, no line or setting marker part sent, and both UARTs'
        /// transmitters empty: the lines, which wait for COM1's own, all come, whenever the test looks.
        void settle()
        {
            REQUIRE(run_until(*this, [&] { return quiet(*this) && lines_sent(); }, 30000));
        }
        bool lines_sent() const
        {
            const auto at = [&](const char *name) {
                const auto a = rig.label_long(name);
                REQUIRE(a.has_value());
                return *a;
            };
            constexpr uint16_t COM1_LSR = 0x6005, COM2_LSR = 0x600D; // (backplane.inc's SER + UART_LSR)
            constexpr uint8_t TEMT = 0x40;
            return word(at("dr_head")) == word(at("dr_tail")) && rig.peek_physical(at("dr_left")) == 0 &&
                   word(at("ds_left")) == 0 && word(at("c1_head")) == word(at("c1_tail")) &&
                   word(at("so_th")) == word(at("so_tt")) && (rig.session().peek_io(COM1_LSR) & TEMT) &&
                   (rig.session().peek_io(COM2_LSR) & TEMT);
        }
    };

    /// A debug line on COM1 as the kernel sends it: marker (with the program's name: DBGT's, or OODOS's own for its
    /// warning, process 1), letter, colour, text, reset, CR LF.
    std::string line(char letter, unsigned id, const std::string &text, std::string name = "")
    {
        if (name.empty())
            name = id == 1 ? "OODOS" : "DBGT";
        std::string colour, reset = SGR0;
        switch (letter)
        {
        case 'E': colour = ESC + "[31m"; break;
        case 'W': colour = ESC + "[33m"; break;
        case 'D': colour = ESC + "[36m"; break;
        case 'T': colour = ESC + "[2m"; break;
        default: reset = ""; break; // I: no colour set, none to undo
        }
        return ESC + "_d;" + letter + ";" + std::to_string(id) + ";" + name + ST + letter + " " + colour + text + reset +
               "\r\n";
    }

    /// The setting markers in `s` (COM1's), each as "dest;L".
    std::vector<std::string> settings(const std::string &s)
    {
        std::vector<std::string> v;
        for (size_t i = s.find(ESC + "_s;"); i != std::string::npos; i = s.find(ESC + "_s;", i + 1))
        {
            const size_t e = s.find(ST, i);
            REQUIRE(e != std::string::npos);
            v.push_back(s.substr(i + 4, e - i - 4));
        }
        return v;
    }

    bool has(const std::string &s, const std::string &t) { return s.find(t) != std::string::npos; }

    /// The debug lines in `s` (COM1's), each from its marker to its CR LF; the rest, the shell's, in `other`.
    std::vector<std::string> debug_lines(const std::string &s, std::string *other = nullptr)
    {
        std::vector<std::string> v;
        size_t i = 0;
        for (;;)
        {
            const size_t m = s.find(ESC + "_d;", i);
            if (other)
                *other += s.substr(i, m == std::string::npos ? std::string::npos : m - i);
            if (m == std::string::npos)
                break;
            const size_t e = s.find("\r\n", m);
            REQUIRE(e != std::string::npos);
            v.push_back(s.substr(m, e + 2 - m));
            i = e + 2;
        }
        return v;
    }
}

// ---- levels, the filter, DEBUG ---------------------------------------------------------------------------------------

// With nothing set: COM1 at info. The E, W and I lines in order, not the D and T lines, which returned DBG_FILTERED.
TEST(with_nothing_set_error_warning_and_info_reach_com1_and_debug_and_trace_are_filtered)
{
    Shell m;
    const unsigned id = m.dbgt("levels");
    CHECK(m.said("dbgt: r=") == "0 0 0 1 1");
    const std::vector<std::string> d = debug_lines(m.out);
    REQUIRE(d.size() == 3);
    CHECK(d[0] == line('E', id, "lvl 1"));
    CHECK(d[1] == line('W', id, "lvl 2"));
    CHECK(d[2] == line('I', id, "lvl 3"));
}

// DEBUG TRACE: all five; DEBUG OFF: none, each call DBG_FILTERED; DEBUG itself says what is set; a bad word refused.
TEST(debug_trace_sends_every_level_and_debug_off_none)
{
    Shell m;
    m.run("DEBUG TRACE");
    unsigned id = m.dbgt("levels");
    CHECK(m.said("dbgt: r=") == "0 0 0 0 0");
    std::vector<std::string> d = debug_lines(m.out);
    REQUIRE(d.size() == 5);
    CHECK(d[3] == line('D', id, "lvl 4"));
    CHECK(d[4] == line('T', id, "lvl 5"));
    m.run("DEBUG");
    CHECK(has(m.out, "Debug lines go to COM1, TRACE and above"));
    m.dbgt("printf");
    CHECK(m.said("dbgt: level=") == "5");
    CHECK(has(m.out, line('D', m.id(), "pf 42 x")));

    m.run("DEBUG OFF");
    m.dbgt("levels");
    CHECK(m.said("dbgt: r=") == "1 1 1 1 1");
    CHECK(debug_lines(m.out).empty());
    m.dbgt("printf");
    CHECK(m.said("dbgt: level=") == "0");
    m.run("DEBUG");
    CHECK(has(m.out, "Debug lines go nowhere (DEBUG OFF)"));

    m.run("debug w"); // a level alone: the destination kept (OFF: COM1)
    id = m.dbgt("levels");
    CHECK(m.said("dbgt: r=") == "0 0 1 1 1");
    CHECK(debug_lines(m.out).size() == 2);
    m.run("DEBUG LOUD");
    CHECK(has(m.out, "DEBUG: LOUD?"));
    m.dbgt("bad");
    CHECK(m.said("dbgt: bad=") == std::to_string(E_BADARG) + " " + std::to_string(E_BADARG));
}

// ---- marking ---------------------------------------------------------------------------------------------------------

// Each line marked with its writer's process ID; while the program prints its own lines to COM1 between them, the two
// streams part by the marker, every line whole.
TEST(debug_lines_are_marked_and_never_cut_into_com1s_own_lines)
{
    Shell m;
    const unsigned n = 40;
    const unsigned id = m.dbgt("mix " + std::to_string(n));
    std::string shell;
    const std::vector<std::string> d = debug_lines(m.out, &shell);
    REQUIRE(d.size() == n);
    for (unsigned i = 0; i < n; ++i)
    {
        CHECK(d[i] == line('I', id, "dbg " + std::to_string(i)));
        CHECK(has(shell, "out " + std::to_string(i) + "\r\n"));
    }
    CHECK(!has(shell, "dbg "));
    // A program's own escape codes pass through to COM1; the warning's tab kept.
    m.dbgt("colour");
    CHECK(has(m.out, line('I', m.id(), ESC + "[35mpink" + SGR0 + " plain")));
    CHECK(has(m.out, line('W', m.id(), "tab\there")));
}

// A string with LFs in it is a line each; a line past DBG_LINE characters is cut to DBG_LINE, its last "~".
TEST(a_string_of_several_lines_is_a_line_each_and_a_long_one_is_cut)
{
    Shell m;
    const unsigned id = m.dbgt("multi");
    CHECK(m.said("dbgt: r=") == "0");
    const std::vector<std::string> ms = debug_lines(m.out); // (each a line of its own: COM1's may come between)
    REQUIRE(ms.size() == 3);
    CHECK(ms[0] == line('I', id, "m1"));
    CHECK(ms[1] == line('I', id, "m2"));
    CHECK(ms[2] == line('I', id, "m3"));
    m.dbgt("long");
    const std::vector<std::string> d = debug_lines(m.out);
    REQUIRE(d.size() == 1);
    std::string text;
    for (unsigned i = 0; i + 1 < DBG_LINE; ++i)
        text += static_cast<char>('0' + i % 10);
    CHECK(d[0] == line('I', m.id(), text + "~"));
}

// (oodos issue 182) A dbg_printf line's marker names its program: its file's name, the extension left out, cut to 8.
TEST(a_dbg_printf_line_is_marked_with_its_programs_name)
{
    Shell m;
    m.run("MOUNT WORK: WORK.IMG");
    m.run("COPY SYSTEM:/System/Commands/DBGT.816 WORK:/DEBUGTESTER.816");
    m.run("DEBUG DEBUG");
    command(m, "WORK:/DEBUGTESTER printf");
    REQUIRE(m.until("dbgt: done\r\n", 60000));
    REQUIRE(prompt(m));
    m.settle();
    const std::vector<std::string> d = debug_lines(m.out);
    REQUIRE(d.size() == 1);
    CHECK(d[0] == line('D', m.id(), "pf 42 x", "DEBUGTES"));
}

// ---- drop and count --------------------------------------------------------------------------------------------------

// Trace lines in a loop with no wait, then one more: every line whole, in order; before the first line after each run
// of drops, a warning with that run's count; the counts' sum the lines written less those that came, and equal to the
// calls that returned DBG_DROPPED. DEBUG says the total.
TEST(a_flood_drops_whole_lines_counts_them_and_says_so)
{
    Shell m;
    m.run("DEBUG TRACE");
    const unsigned n = 400;
    // (oodos#222) "flood end" written once every line before it has gone out (the debug ring and the UARTs empty:
    // lines_sent()), which DBGT waits for on its go byte; it waited 2 s, and a slower drain would have dropped it.
    command(m, "DBGT flood " + std::to_string(n));
    REQUIRE(m.until("dbgt: at go="));
    REQUIRE(run_until(m, [&] { return addresses(m.out, "dbgt").count("go") != 0; }, 5000));
    const uint32_t go = addresses(m.out, "dbgt").at("go");
    REQUIRE(run_until(m, [&] { return m.lines_sent(); }, 30000));
    m.rig.poke_physical(go, 1);
    REQUIRE(m.until("dbgt: done\r\n", 60000));
    REQUIRE(prompt(m));
    m.settle();
    const unsigned id = m.id();
    const unsigned dropped = static_cast<unsigned>(std::stoul(m.said("dbgt: dropped=")));
    CHECK(has(m.said("dbgt: dropped="), " end=0"));
    const std::vector<std::string> d = debug_lines(m.out);
    REQUIRE(d.size() >= 2);
    unsigned got = 0, next = 0, warned = 0, pending = 0;
    for (const std::string &l : d)
    {
        const std::string t = ST + "T " + ESC + "[2mf ";
        const size_t f = l.find(t);
        if (f != std::string::npos)
        {
            const unsigned i = static_cast<unsigned>(std::stoul(l.substr(f + t.size())));
            CHECK(i - next == pending); // in order, the lines between them the warning's count
            CHECK(l == line('T', id, "f " + std::to_string(i)));
            next = i + 1;
            pending = 0;
            ++got;
        }
        else if (has(l, "debug lines dropped"))
        {
            const size_t c = l.find("-- ");
            REQUIRE(c != std::string::npos);
            pending = static_cast<unsigned>(std::stoul(l.substr(c + 3)));
            CHECK(l == line('W', 1, "-- " + std::to_string(pending) + " debug lines dropped"));
            warned += pending;
        }
    }
    CHECK(dropped > 0);
    CHECK(got + dropped == n);
    CHECK(warned == dropped);
    CHECK(d.back() == line('E', id, "flood end"));
    m.run("DEBUG");
    CHECK(has(m.out, std::to_string(dropped) + " lines dropped"));
}

// ---- from anywhere ---------------------------------------------------------------------------------------------------

// The program's lines reach COM1 from the main screen's terminal 1, from terminal 2 while it is hidden, and while it
// holds the display.
TEST(a_programs_lines_reach_com1_from_any_terminal_and_while_it_holds_the_display)
{
    Shell m;
    m.main_screen = true;
    m.screen_log = true;
    REQUIRE(screen_ready(m));
    command(m, "DBGT vid");
    REQUIRE(m.until("dbgt: done"));
    REQUIRE(prompt(m));
    m.settle();
    CHECK(m.said("dbgt: vid=") == "0 r=0");
    CHECK(debug_lines(m.com1).size() == 1);
    CHECK(has(m.com1, ST + "I held\r\n"));
    CHECK(!has(m.out, "held")); // and not on the screen

    // Terminal 2 (Ctrl+Alt+F2), a line waiting; back to terminal 1 before it writes: hidden then. ((oodos#222) DBGT
    // waits on its go byte, written once terminal 1 is shown, where it slept 2 s and the switch back had to be sooner.)
    constexpr uint8_t U_LCTRL = 0xE0, U_LALT = 0xE2, U_F1 = 0x3A;
    const auto shown = m.rig.label_long("vt_show");
    REQUIRE(shown.has_value());
    auto to = [&](unsigned t) {
        REQUIRE(m.rig.usb_key(U_LCTRL, true));
        REQUIRE(m.rig.usb_key(U_LALT, true));
        REQUIRE(m.rig.usb_key(static_cast<uint8_t>(U_F1 + t - 1), true));
        REQUIRE(m.rig.usb_key(static_cast<uint8_t>(U_F1 + t - 1), false));
        REQUIRE(m.rig.usb_key(U_LALT, false));
        REQUIRE(m.rig.usb_key(U_LCTRL, false));
        // (oodos#207) until terminal t is shown, not a fixed time
        REQUIRE(run_until(m, [&] { return m.rig.peek_physical(*shown) == t - 1; }, 5000));
    };
    to(2);
    // (oodos#207) Terminal 2's output from its start: its shell's prompt, then DBGT's first line, as it is sent.
    m.take();
    m.vt = 1;
    m.taken = 0;
    m.sapc = 0;
    m.scr.clear();
    REQUIRE(screen_ready(m));
    REQUIRE(m.rig.type_usb("DBGT one hidden go\r"));
    REQUIRE(screen_until(m, "dbgt: id=", 10000)); // started
    REQUIRE(run_until(m, [&] { return addresses(m.scr, "dbgt").count("go") != 0; }, 10000)); // waiting on go
    const uint32_t go = addresses(m.scr, "dbgt").at("go");
    to(1);
    CHECK(m.rig.peek_physical(*shown) == 0);
    m.rig.poke_physical(go, 1);
    run_until(m, [&] { return has(m.com1, "I hidden\r\n"); }, 5000);
    CHECK(has(m.com1, ST + "I hidden\r\n"));
}

// ---- full-screen COM1 ------------------------------------------------------------------------------------------------

// While a program has written cells to COM1's terminal (CON_CELLS: full-screen, oodos issue 159; termc1.s sets
// dg_c1fs), a line goes inside the APC string alone: marker, level, process and text, nothing a terminal shows; once
// the program has ended (c1_end), lines are plain again.
TEST(while_com1_is_full_screen_a_line_goes_inside_the_apc_string)
{
    Shell m;
    const unsigned id = m.dbgt("cells");
    REQUIRE(has(m.out, "dbgt: cells=0\r\n"));
    // Its escape codes taken out, the tab kept (a character an APC string may hold): nothing a terminal acts on.
    CHECK(has(m.out, ESC + "_d;I;" + std::to_string(id) + ";DBGT;pink plain" + ST));
    CHECK(has(m.out, ESC + "_d;W;" + std::to_string(id) + ";DBGT;tab\there" + ST));
    CHECK(!has(m.out, ST + "I "));
    m.dbgt("multi");
    CHECK(has(m.out, line('I', m.id(), "m1")));
}

// ---- DEBUG FILE ------------------------------------------------------------------------------------------------------

// Two runs append to one file; each line its letter and a space and the text, no escape codes (a program's colour
// taken out too); DEBUG names the file by its full path.
TEST(debug_file_appends_each_run_letter_first_without_escape_codes)
{
    Shell m;
    m.run("MOUNT WORK: WORK.IMG");
    command(m, "CD WORK:/");
    REQUIRE(m.until("WORK:/> "));
    command(m, "DEBUG FILE dbg.txt TRACE"); // (a name in the current folder: DEBUG makes it WORK:/dbg.txt)
    REQUIRE(m.until("WORK:/> "));
    command(m, "CD SYSTEM:/");
    REQUIRE(prompt(m));
    m.run("DEBUG");
    CHECK(has(m.out, "Debug lines go to the file WORK:/dbg.txt, TRACE and above"));
    m.dbgt("colour");
    m.dbgt("multi");
    m.settle();
    CHECK(debug_lines(m.out).empty()); // none on COM1
    m.dbgt("colour");
    m.settle();
    m.run("DEBUG COM1");
    m.run("TYPE WORK:/dbg.txt");
    const std::string want = "I pink plain\r\nW tab\there\r\n";
    const size_t a = m.out.find(want);
    REQUIRE(a != std::string::npos);
    CHECK(has(m.out, want + "I m1\r\nI m2\r\nI m3\r\n" + want));
    CHECK(!has(m.out.substr(a), ESC + "["));
}

// A file on a volume that fills: the kernel says why on COM1, the lines go on to COM1, and DEBUG says E_NOSPACE's
// words.
TEST(a_full_volume_sends_the_lines_to_com1_after_saying_so)
{
    Shell m;
    m.run("MOUNT SMALL: SMALL.IMG");
    m.run("DEBUG FILE SMALL:/dbg.txt");
    m.dbgt("fill SMALL:/fill");
    CHECK(m.said("dbgt: fill=") == std::to_string(E_NOSPACE));
    m.dbgt("one first");
    m.settle();
    CHECK(has(m.out, "Debug file: the volume is full; debug lines go to COM1\r\n"));
    const unsigned id = m.dbgt("one after");
    CHECK(has(m.out, line('I', id, "after")));
    m.run("DEBUG");
    CHECK(has(m.out, "Debug lines go to COM1, INFO and above"));
    CHECK(has(m.out, "The file stopped: the volume is full (SMALL:/dbg.txt)"));
}

// ---- DEBUG COM2 ------------------------------------------------------------------------------------------------------

// The lines on COM2 at 115,200 8-N-1, COM1 none; COM2 refused to a program (E_BUSY) until DEBUG OFF.
TEST(debug_com2_sends_the_lines_there_and_holds_com2_until_off)
{
    Shell m;
    std::string sent;
    m.com2().on_transmit([&sent](uint8_t b) { sent += static_cast<char>(b); });
    m.run("DEBUG COM2 DEBUG");
    CHECK(m.com2().divisor() == 1);
    CHECK(m.com2().lcr() == 0x03);
    const unsigned id = m.dbgt("levels");
    m.settle();
    CHECK(debug_lines(m.out).empty());
    CHECK(has(sent, line('E', id, "lvl 1")));
    CHECK(has(sent, line('D', id, "lvl 4")));
    CHECK(!has(sent, "lvl 5"));
    m.dbgt("sio");
    CHECK(m.said("dbgt: sio=") == std::to_string(E_BUSY));
    m.run("DEBUG OFF");
    m.dbgt("sio");
    CHECK(m.said("dbgt: sio=") == "0");
}

// ---- the setting marker (oodos issue 182) ----------------------------------------------------------------------------

// DEBUG COM1 TRACE says the setting on COM1, unseen by a terminal: ESC _ s ; COM1 ; T ESC \. DEBUG alone, which only
// asks, says none.
TEST(debug_com1_trace_sends_a_setting_marker)
{
    Shell m;
    m.run("DEBUG COM1 TRACE");
    CHECK(settings(m.out) == std::vector<std::string>{"COM1;T"});
    m.run("DEBUG");
    CHECK(settings(m.out).empty());
}

// At the start, before anything sets it, COM1 gets the setting there is: COM1 at info. With Startup's DEBUG COM1
// TRACE, the last marker is TRACE's, so a Debug window reading them in order ends with the setting of now.
TEST(the_start_sends_the_setting_marker)
{
    {
        Shell m;
        CHECK(settings(m.out) == std::vector<std::string>{"COM1;I"});
    }
    Shell m(DBGCARD);
    REQUIRE(screen_ready(m)); // (Startup done)
    m.settle();
    const std::vector<std::string> v = settings(m.out); // (COM1's, from the start)
    REQUIRE(!v.empty());
    CHECK(v.back() == "COM1;T");
}

// ---- Startup ---------------------------------------------------------------------------------------------------------

// dbgcard.img's Startup holds DEBUG COM1 TRACE: from the first prompt, trace lines are sent.
TEST(a_startup_with_debug_com1_trace_boots_with_trace_lines_sent)
{
    Shell m(DBGCARD);
    REQUIRE(screen_ready(m)); // (the main screen's shell runs Startup: its prompt, Startup done)
    const unsigned id = m.dbgt("levels");
    CHECK(m.said("dbgt: r=") == "0 0 0 0 0");
    CHECK(has(m.out, line('T', id, "lvl 5")));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
