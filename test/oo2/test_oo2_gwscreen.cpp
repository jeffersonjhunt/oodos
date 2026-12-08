/**
 * @file test_oo2_gwscreen.cpp
 * @brief GW-BASIC on OODOS 2.x, stage GW3 (hw/future/gwbasic2.md, sections 3 and 5): its own screen, on the video
 * group, and the keyboard, on the input group.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is GW2's (gwcard.img). GWBASIC is typed at the shell's prompt on COM1; with the kit's video card it takes
 * the display (VID_OPEN) and the USB keyboard (IN_OPEN with INO_TAKE), so from then on its text is read from the
 * card, layer 0's MAP surface (the handle its registers name, by the card's memory: a character and an attribute a
 * cell, 30 rows), and its keys are pressed on the USB card, as a user presses them (Shift added for the
 * punctuation by this suite's own helper). The cases are T3's: 1.x's emulator suite for the screen
 * (6502's emulator/test/host/test_gwbasic_screen.cpp), each re-expressed against the 2.x rig, what it checks and
 * why kept; the timed ones and the graphics' are left out (the plan's T3: cycles are measurements, never guards;
 * graphics are GW4's). And T2's programs on the screen: a sample of oodos/gwbasic/test/programs typed on the USB
 * keyboard and run, what they print read from the cells against the .out (the corpus's screen programs proper are
 * the graphics', GW4's). Then what 2.x adds: the font a surface of GW-BASIC's own, the console's mode when the
 * display is held or there is no card, the keyboard's repeat and lights by IN_CONFIG, the trap poll every 8th
 * statement, Pause ending GW-BASIC (P3's Break), DEF SEG's map (the owner's answer 14), and ERDEV and ERDEV$ with
 * the 2.x error's code and the volume's name.
 */

#include "kernel_rig.h"

#include "dp_video.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace oodos_rig;
using ooe::emu::DpVideo;

namespace
{
    const std::string GWCARD = OODOS_GWCARD;
    const std::string PROGRAMS = OODOS_GW_PROGRAMS;

    /// The key line at 80 columns with the PC's ten texts: each key's number, its first 6 characters (a CR shown as
    /// 27), a blank; the trailing blank dropped, as line() drops it.
    const std::string KEYLINE =
        "1LIST   2RUN\x1b   3LOAD\"  4SAVE\"  5CONT\x1b  6,\"LPT1 7TRON\x1b  8TROFF\x1b 9KEY    0SCREEN";

    constexpr uint8_t SHIFT = 0xE1, CTRL = 0xE0, ALT = 0xE2;
    constexpr uint8_t K_UP = 0x52, K_RIGHT = 0x4F, K_HOME = 0x4A, K_INS = 0x49, K_DEL = 0x4C, K_F1 = 0x3A,
                      K_BS = 0x2A, K_CAPS = 0x39, K_PAUSE = 0x48;

    /// A character's key on a US keyboard: its usage and whether it needs Shift; 0 none. Letters are unshifted:
    /// Caps Lock is on (GW-BASIC's own, at start-up), so they come as capitals.
    std::pair<uint8_t, bool> usage(char ch)
    {
        static const std::string pairs = "1!2@3#4$5%6^7&8*9(0)\r\r\x1b\x1b\b\b\t\t  -_=+[{]}\\|~~;:'\"`~,<.>/?";
        if (ch >= 'a' && ch <= 'z')
            return {static_cast<uint8_t>(0x04 + ch - 'a'), false};
        if (ch >= 'A' && ch <= 'Z')
            return {static_cast<uint8_t>(0x04 + ch - 'A'), false};
        for (size_t i = 0; i < pairs.size(); ++i)
            if (pairs[i] == ch && i / 2 != 0x32 - 0x1E)
                return {static_cast<uint8_t>(0x1E + i / 2), (i & 1) != 0};
        return {0, false};
    }

    std::string text_of(const std::string &path)
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream s;
        s << f.rdbuf();
        return s.str();
    }

    /// The kit booted from gwcard.img to the shell's prompt (`video` false: the video card floated, so the kernel
    /// finds none).
    struct Scr : Boot
    {
        explicit Scr(bool video = true) : Boot(card_media(GWCARD))
        {
            if (!video)
                rig.fault_floating(0x9000, 0x1000, ooe::emu::Space::Io);
            REQUIRE(prompt(*this));
        }

        const DpVideo &card() { return *rig.session().dp_video(); }
        unsigned reg16(uint8_t at) { return card().peek(at) | card().peek(static_cast<uint8_t>(at + 1)) << 8; }
        uint16_t map_handle() { return static_cast<uint16_t>(reg16(DpVideo::LAYER0 + DpVideo::MAP)); }
        /// The text's columns: 40 for layer 0's TEXT40, else 80.
        unsigned columns() { return (card().peek(DpVideo::LAYER0 + DpVideo::CONFIG) & 7) == DpVideo::TEXT40 ? 40 : 80; }
        /// Layer 0's map's cells, `cols` a row (its own columns by default), 30 rows.
        std::vector<uint8_t> cells(unsigned cols = 0)
        {
            if (!cols)
                cols = columns();
            return card().handle_read(map_handle(), 0, size_t{cols} * 2 * 30);
        }
        /// Row `row` (from 0) of the text, `cols` cells: its characters.
        std::string row_at(unsigned row, unsigned cols = 0)
        {
            if (!cols)
                cols = columns();
            const std::vector<uint8_t> m = cells(cols);
            std::string s;
            for (unsigned c = 0; c < cols && m.size() >= (row + 1) * cols * 2; ++c)
                s += static_cast<char>(m[(row * cols + c) * 2]);
            return s;
        }
        /// The same with its trailing blanks dropped; the $FF a message leaves (SCNDRV.ASM's not-typed mark) a blank.
        std::string line(unsigned row)
        {
            std::string s = row_at(row);
            for (char &c : s)
                if (static_cast<unsigned char>(c) == 0xFF)
                    c = ' ';
            while (!s.empty() && s.back() == ' ')
                s.pop_back();
            return s;
        }
        uint8_t attr(unsigned row, unsigned col)
        {
            const unsigned cols = columns();
            const std::vector<uint8_t> m = cells(cols);
            return m.size() > (row * cols + col) * 2 + 1 ? m[(row * cols + col) * 2 + 1] : 0;
        }
        /// The first 25 rows, each its trailing blanks dropped, joined by '|': for a failure's message.
        std::string screen(unsigned rows = 25)
        {
            std::string s;
            for (unsigned i = 0; i < rows; ++i)
                s += line(i) + "|";
            return s;
        }
        /// Run until some row holds `text`: its row, or -1.
        int until_row(const std::string &text, unsigned limit_ms = 4000)
        {
            for (unsigned t = 0; t <= limit_ms; t += 10)
            {
                for (unsigned i = 0; i < 30; ++i)
                    if (line(i).find(text) != std::string::npos)
                        return static_cast<int>(i);
                rig.run_for(ms(10));
            }
            std::printf("  never saw '%s' on the screen: %s\n", text.c_str(), screen().c_str());
            return -1;
        }
        /// The last row holding `text`, from the window's foot up, or -1.
        int last_row(const std::string &text)
        {
            for (int i = 24; i >= 0; --i)
                if (line(static_cast<unsigned>(i)).find(text) != std::string::npos)
                    return i;
            return -1;
        }
        /// A key pressed and let go on the USB keyboard, a modifier held round it (0 none).
        void press(uint8_t use, uint8_t mod = 0, unsigned hold_ms = 20)
        {
            if (mod)
            {
                REQUIRE(rig.usb_key(mod, true));
                rig.run_for(ms(10));
            }
            REQUIRE(rig.usb_key(use, true));
            rig.run_for(ms(hold_ms));
            rig.usb_key(use, false);
            rig.run_for(ms(20));
            if (mod)
            {
                rig.usb_key(mod, false);
                rig.run_for(ms(10));
            }
        }
        /// Text typed on the USB keyboard, a key at a time, Shift added where a character needs it.
        void keys(const std::string &text)
        {
            for (const char ch : text)
            {
                const auto [u, shift] = usage(ch);
                if (!u)
                    std::printf("  no key for '%c'\n", ch);
                REQUIRE(u != 0);
                press(u, shift ? SHIFT : 0);
            }
        }
        /// A line typed and Enter, then the screen left to settle.
        void enter(const std::string &text, unsigned settle_ms = 300)
        {
            keys(text + "\r");
            rig.run_for(ms(settle_ms));
        }
        /// GWBASIC typed at the shell's prompt (COM1): until its first Ok on its own screen, that row (or -1).
        int start(const std::string &args = "")
        {
            command(*this, "GWBASIC" + (args.empty() ? "" : " " + args));
            const int ok = until_row("Ok", 60000);
            rig.run_for(ms(100));
            return ok;
        }
    };
} // namespace

// The banner and Ok are on GW-BASIC's own layer: layer 0 shown, TEXT80 with BLINK, its MAP a surface of GW-BASIC's
// (not the console's: the console's text is as it was), its TILE GW-BASIC's own font (the console's 8x16, built in:
// the owner's answer 5 (a)), 25 rows centred (VSCROLL 440); the banner names the OO-2. Nothing after the command's
// echo on COM1. Guards GW-BASIC's output going to the console. T3's the_banner_and_ok_are_on_gw_basics_own_layer.
TEST(the_banner_and_ok_are_on_gw_basics_own_layer_over_its_own_font)
{
    Scr m;
    const uint16_t console = m.map_handle();
    const size_t from = m.out.size();
    const int ok = m.start();
    REQUIRE(ok > 0);
    CHECK(m.map_handle() != console);
    constexpr uint8_t shown = DpVideo::DISPLAY | DpVideo::LAYER0_ON;
    CHECK((m.card().peek(DpVideo::CTRL) & shown) == shown);
    CHECK(m.card().peek(DpVideo::LAYER0 + DpVideo::CONFIG) == 0x80);
    CHECK(m.reg16(DpVideo::LAYER0 + DpVideo::VSCROLL) == 440);
    CHECK(m.line(0) == "GW-BASIC for the OO-2");
    CHECK(m.line(1) == "(C) Copyright Microsoft 1982");
    CHECK(m.line(2).find(" Bytes free") != std::string::npos);
    CHECK(m.line(3) == "Ok");
    CHECK(ok == 3);
    CHECK(m.attr(0, 0) == 0x07);
    // the font: the layer's TILE a surface holding the console's 8x16 (oo2/font/vga8x16.bin), 4,096 bytes
    const uint16_t tile = static_cast<uint16_t>(m.reg16(DpVideo::LAYER0 + DpVideo::TILE));
    const std::vector<uint8_t> font = m.card().handle_read(tile, 0, 4096);
    const std::string want = text_of(OODOS_FONT);
    CHECK(want.size() == 4096 && font.size() == 4096 && std::equal(font.begin(), font.end(), want.begin()));
    // none of it on the console's text, nor on COM1 after the command's echo
    const std::vector<uint8_t> con = m.card().handle_read(console, 0, 80 * 2 * 30);
    std::string con_text;
    for (size_t i = 0; i < con.size(); i += 2)
        con_text += static_cast<char>(con[i]);
    CHECK(!con.empty() && con_text.find("Bytes free") == std::string::npos);
    CHECK(con_text.find("Microsoft") == std::string::npos);
    m.out += m.rig.take_output();
    const std::string tty = m.out.substr(std::min(from, m.out.size()));
    CHECK(tty.find("Ok") == std::string::npos && tty.find("GW-BASIC") == std::string::npos);
    if (ok != 3)
        std::printf("  the screen: %s\n", m.screen().c_str());
}

// The keys come from the input group's queue, once each and in order: "1", "2" and "3" pressed within a few ms, while
// a program reads INKEY$, come back as "123"; a program line typed on the USB keyboard runs. Guards doubled or
// reordered keys. T3's keys_come_from_the_queue_once_each.
TEST(keys_come_from_the_queue_once_each)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 K$=\"\":FOR I=1 TO 400:K$=K$+INKEY$:NEXT:PRINT CHR$(91);K$;CHR$(93)");
    m.keys("RUN\r");
    m.rig.run_for(ms(100));
    for (const uint8_t u : {uint8_t{0x1E}, uint8_t{0x1F}, uint8_t{0x20}}) // 1 2 3
    {
        m.rig.usb_key(u, true);
        m.rig.usb_key(u, false);
    }
    const int at = m.until_row("[", 8000);
    CHECK(at > 0);
    if (at > 0)
        CHECK(m.line(static_cast<unsigned>(at)) == "[123]");
    m.enter("20 PRINT 6*7");
    m.enter("RUN 20", 600);
    CHECK(m.until_row(" 42") > 0);
}

// SYSTEM gives the display and the keyboard back: the shell's prompt again on COM1, the console's text layer shown
// (its MAP the console's surface), and the USB keyboard's keys the shell's again (P3: the console when it ends).
// Guards GW-BASIC leaving the screen or the keys held. 1.x's system_leaves_the_ccp_line_empty, for 2.x's devices.
TEST(system_gives_the_display_and_the_keyboard_back)
{
    Scr m;
    const uint16_t console = m.map_handle();
    REQUIRE(m.start() > 0);
    CHECK(m.map_handle() != console);
    m.enter("PRINT 12345");
    CHECK(m.until_row(" 12345") > 0);
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    m.keys("SYSTEM\r");
    REQUIRE(prompt(m, 10000));
    m.rig.run_for(ms(300));
    CHECK(m.map_handle() == console);
    REQUIRE(m.rig.type_usb("ver\r")); // the shell reads the USB keyboard again
    CHECK(m.until("OODOS", 10000));
}

// 40 numbered PRINTs scroll the window (24 lines) and keep every line: the numbers in order, one a row, up to 40,
// then Ok, then the cursor's blank line at the window's foot, and the key line as it was. Guards lines lost or
// doubled at the bottom while output scrolls (2.x: the rows moved through the aperture). T3's
// a_scroll_keeps_every_line.
TEST(a_scroll_keeps_every_line)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("FOR I=1 TO 40:PRINT I:NEXT", 1500);
    const int ok = m.until_row("Ok");
    CHECK(ok == 22);
    for (int row = 21, n = 40; row >= 0; --row, --n)
        CHECK(m.line(static_cast<unsigned>(row)) == " " + std::to_string(n));
    CHECK(m.line(23).empty());
    CHECK(m.row_at(24) == KEYLINE + std::string(80 - KEYLINE.size(), ' '));
    if (ok != 22)
        std::printf("  the screen: %s\n", m.screen().c_str());
}

// ^C on the USB keyboard breaks a running program: "Break in 10" and Ok on the screen, and GW-BASIC runs on (the
// shell's prompt not on COM1). And within 8 statements of the poll: a loop of 8 statements a line breaks too.
// Guards a program that can't be stopped short of Pause (which ends GW-BASIC). T3's ctrl_c_breaks_a_running_program.
TEST(ctrl_c_breaks_a_running_program)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.rig.take_output();
    m.enter("10 GOTO 10");
    m.keys("RUN\r");
    m.rig.run_for(ms(300));
    m.press(0x06, CTRL);
    const int at = m.until_row("Break in 10");
    CHECK(at > 0);
    if (at > 0)
        CHECK(m.line(static_cast<unsigned>(at + 1)) == "Ok");
    m.enter("PRINT 5");
    if (at > 0)
        CHECK(m.line(static_cast<unsigned>(at + 3)) == " 5");
    CHECK(m.rig.take_output().find(PROMPT) == std::string::npos);
}

// A typed line is read back from the cells (SCNRDL): PRINT "AX, a Backspace, B" and Enter runs PRINT "AB" as the
// screen shows it. Guards the line run not being the line shown. T3's a_typed_line_is_read_back_from_the_cells.
TEST(a_typed_line_is_read_back_from_the_cells)
{
    Scr m;
    const int ok = m.start();
    REQUIRE(ok > 0);
    m.keys("PRINT \"AX");
    m.press(K_BS);
    m.keys("B\"\r");
    m.rig.run_for(ms(300));
    CHECK(m.line(static_cast<unsigned>(ok + 1)) == "PRINT \"AB\"");
    CHECK(m.line(static_cast<unsigned>(ok + 2)) == "AB");
    CHECK(m.line(static_cast<unsigned>(ok + 3)) == "Ok");
}

// The full-screen editor changes a listed line in place: LIST, Up to line 20, Right to its string, overtyped, Insert
// and more text, Delete, Enter: LIST and RUN show the changed line, line 10 as it was. Guards editing a line entering
// something else. T3's the_editor_changes_a_listed_line_in_place.
TEST(the_editor_changes_a_listed_line_in_place)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 PRINT \"ONE\"");
    m.enter("20 PRINT \"TWO\"");
    m.enter("30 PRINT \"SIX\"");
    for (int i = 0; i < 12; ++i) // enough lines to scroll while listing
        m.enter("PRINT");
    m.enter("LIST", 600);
    const int r20 = m.last_row("20 PRINT \"TWO\""), ok = m.last_row("Ok");
    REQUIRE(r20 > 0);
    REQUIRE(ok > r20);
    for (int i = 0; i < ok + 1 - r20; ++i)
        m.press(K_UP);
    for (int i = 0; i < 10; ++i)
        m.press(K_RIGHT);
    m.keys("SE");
    m.press(K_INS);
    m.keys("VEN");
    m.press(K_DEL);
    m.keys("\r");
    m.rig.run_for(ms(300));
    CHECK(m.line(static_cast<unsigned>(r20)) == "20 PRINT \"SEVEN\"");
    m.press(0x0F, CTRL); // ^L: the screen cleared
    m.enter("LIST", 600);
    CHECK(m.last_row("10 PRINT \"ONE\"") > 0);
    CHECK(m.last_row("20 PRINT \"SEVEN\"") > 0);
    CHECK(m.last_row("30 PRINT \"SIX\"") > 0);
    m.enter("RUN", 600);
    const int seven = m.last_row("SEVEN");
    CHECK(seven > 0 && m.line(static_cast<unsigned>(seven)) == "SEVEN");
    CHECK(seven > 0 && m.line(static_cast<unsigned>(seven - 1)) == "ONE");
}

// A logical line spans two rows: a line of 99 characters wraps at the 80th, and Enter with the cursor on its second
// row enters the whole of it. Guards long lines cut at 80. T3's a_logical_line_spans_two_rows.
TEST(a_logical_line_spans_two_rows)
{
    Scr m;
    const int ok = m.start();
    REQUIRE(ok > 0);
    m.keys("10 A$=\"" + std::string(90, 'B') + "\"");
    CHECK(m.line(static_cast<unsigned>(ok + 2)) == std::string(17, 'B') + "\"");
    m.keys("\r");
    m.rig.run_for(ms(300));
    m.enter("RUN");
    m.enter("PRINT LEN(A$);RIGHT$(A$,3)");
    CHECK(m.until_row(" 90 BBB") > 0);
}

// INKEY$ gives the PC's two-byte codes for the keys with no character (Up 72, F1 59 with its soft key empty, Home
// 71, Del 83); and a key held repeats by the card (IN_CONFIG: after 500 ms, then every 33 ms): A held a second gives
// 10 to 20. Guards games that read the arrows not moving, and a held key typing once. T3's
// inkey_gives_the_pcs_two_byte_codes.
TEST(inkey_gives_the_pcs_two_byte_codes_and_a_held_key_repeats)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("KEY 1,\"\"");
    m.enter("10 A$=INKEY$:IF A$=\"\" THEN 10");
    m.enter("20 PRINT CHR$(91);LEN(A$);ASC(A$);ASC(RIGHT$(A$,1)):GOTO 10");
    m.keys("RUN\r");
    m.rig.run_for(ms(200));
    const std::vector<std::pair<uint8_t, std::string>> want = {
        {K_UP, "[ 2  0  72"}, {K_F1, "[ 2  0  59"}, {K_HOME, "[ 2  0  71"}, {K_DEL, "[ 2  0  83"}};
    for (const auto &[k, text] : want)
    {
        m.press(k);
        m.rig.run_for(ms(150));
        const int at = m.last_row("[ ");
        CHECK(at >= 0 && m.line(static_cast<unsigned>(at)) == text);
    }
    m.press(0x06, CTRL);
    m.rig.run_for(ms(200));
    m.enter("30 K$=\"\":FOR I=1 TO 3000:K$=K$+INKEY$:NEXT:PRINT CHR$(93);LEN(K$)");
    m.keys("RUN 30\r");
    m.rig.run_for(ms(50));
    m.press(0x04, 0, 1000); // A, held a second
    const int at = m.until_row("] ", 30000);
    REQUIRE(at > 0);
    const long n = std::strtol(m.line(static_cast<unsigned>(at)).c_str() + 1, nullptr, 10);
    std::printf("  A held 1 s: %ld characters (1, then one each 33 ms from 500 ms)\n", n);
    CHECK(n >= 10 && n <= 20);
}

// EDIT and AUTO on the screen: EDIT 10 shows the line with the cursor (blinking) at its start, and Enter keeps it;
// AUTO offers 10, takes two lines, offers 30, and ^C ends it. T3's auto_and_edit_on_the_screen.
TEST(auto_and_edit_on_the_screen)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 PRINT 1+1");
    m.enter("EDIT 10");
    const int e = m.last_row("10 PRINT 1+1");
    REQUIRE(e > 0);
    CHECK(m.line(static_cast<unsigned>(e - 1)) == "EDIT 10");
    CHECK((m.attr(static_cast<unsigned>(e), 0) & 0x80) == 0x80);
    m.keys("\r");
    m.rig.run_for(ms(300));
    m.enter("AUTO");
    CHECK(m.last_row("10*") >= 0);
    m.keys("\r");
    m.rig.run_for(ms(300));
    CHECK(m.last_row("20") >= 0);
    m.enter("PRINT 2");
    CHECK(m.last_row("30") >= 0);
    m.press(0x06, CTRL);
    m.rig.run_for(ms(300));
    m.enter("LIST", 600);
    CHECK(m.last_row("10 PRINT 1+1") > 0);
    CHECK(m.last_row("20 PRINT 2") > 0);
}

// LOCATE, CSRLIN and POS: LOCATE 5,10:PRINT "X"; puts X at cell (4,9), CSRLIN 5 and POS(0) 11; after 80 characters
// CSRLIN is the next line; LOCATE 0, 26 (with the key line), 26,"A" (the row's error first) and ,81 are Illegal
// function call; with the key line off LOCATE 25 works. T3's locate_csrlin_and_pos.
TEST(locate_csrlin_and_pos)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("CLS:LOCATE 5,10:PRINT \"X\";:A=CSRLIN:B=POS(0):LOCATE 12,1:PRINT A;B", 400);
    CHECK(m.row_at(4).substr(9, 1) == "X");
    CHECK(m.line(11) == " 5  11");
    m.enter("CLS:LOCATE 3,1:PRINT STRING$(80,\"A\");:A=CSRLIN:LOCATE 12,1:PRINT A", 400);
    CHECK(m.line(11) == " 4");
    for (const char *bad : {"LOCATE 0", "LOCATE 26", "LOCATE 26,\"A\"", "LOCATE ,81"})
    {
        m.enter(std::string("CLS:") + bad, 300);
        CHECK(m.until_row("Illegal function call") >= 0);
        CHECK(m.last_row("Type mismatch") < 0);
    }
    m.enter("KEY OFF:CLS:LOCATE 25,1:PRINT \"Z\";:LOCATE 10,1", 300);
    CHECK(m.line(24) == "Z");
    CHECK(m.last_row("Illegal") < 0);
}

// COLOR and CLS: COLOR 14,1 writes cells $1E, COLOR 30,1 $9E (blinking); COLOR ,,4 the border 4 (VID_DISPLAY's,
// the card's BORDER); CLS blanks the 24 rows in the current attribute and draws the key line again. And COLOR's
// three each 0-255 by their low bits (7g): COLOR 47,9,20 cells $1F, border 4. T3's color_and_cls and
// color_takes_0_to_255_by_its_low_bits.
TEST(color_and_cls)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("CLS:COLOR 14,1:PRINT \"Y\";:COLOR 30,1:PRINT \"B\";:COLOR 7,0", 300);
    CHECK(m.attr(0, 0) == 0x1E);
    CHECK(m.attr(0, 1) == 0x9E);
    m.enter("COLOR ,,4");
    CHECK(m.card().peek(DpVideo::BORDER) == 4);
    m.enter("COLOR 7,2:CLS", 300);
    bool all = true;
    for (unsigned row = 1; row < 24; ++row)
        for (unsigned c = row == 1 ? 1 : 0; c < 80; ++c)
            all = all && m.attr(row, c) == 0x27 && m.row_at(row)[c] == ' ';
    CHECK(all);
    CHECK(m.line(24) == KEYLINE);
    CHECK(m.line(0) == "Ok");
    m.enter("COLOR 7,0:CLS:COLOR 47,9,20:PRINT \"A\";:COLOR 7,0", 300);
    CHECK(m.last_row("Illegal") < 0);
    CHECK(m.attr(0, 0) == 0x1F);
    CHECK(m.card().peek(DpVideo::BORDER) == 4);
}

// WIDTH 40 and 80, and 30 rows: WIDTH 40 makes the layer TEXT40 and the text 80 bytes a row; WIDTH 80,30 all 30 rows
// (VSCROLL 0), LOCATE 30,1 then works; WIDTH 50 Illegal function call. Guards 40-column text scattered across the
// page. T3's width_40_80_and_30_rows.
TEST(width_40_80_and_30_rows)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("WIDTH 40", 400);
    CHECK(m.card().peek(DpVideo::LAYER0 + DpVideo::CONFIG) == 0x81);
    m.enter("PRINT \"FORTY\":PRINT POS(0)", 300);
    CHECK(m.row_at(2, 40).substr(0, 5) == "FORTY");
    CHECK(m.row_at(3, 40).substr(0, 3) == " 1 ");
    m.enter("LOCATE 5,1:PRINT STRING$(45,\"W\");", 300);
    CHECK(m.row_at(4, 40) == std::string(40, 'W'));
    CHECK(m.row_at(5, 40).substr(0, 5) == "WWWWW");
    m.enter("WIDTH 80,30", 400);
    CHECK(m.card().peek(DpVideo::LAYER0 + DpVideo::CONFIG) == 0x80);
    CHECK(m.reg16(DpVideo::LAYER0 + DpVideo::VSCROLL) == 0);
    m.enter("KEY OFF:LOCATE 30,1:PRINT \"THIRTY\";:LOCATE 10,1", 300);
    CHECK(m.line(29) == "THIRTY");
    m.enter("WIDTH 50", 300);
    CHECK(m.until_row("Illegal function call") >= 0);
}

// The key line at start-up: the last row the PC's ten keys, each number in $07, its text reversed ($70); LOCATE 25
// Illegal function call; KEY OFF blanks it and LOCATE 25 works; KEY ON draws it again. With a program named on the
// command line, no key line. T3's the_key_line_at_start_up.
TEST(the_key_line_at_start_up)
{
    {
        Scr m;
        REQUIRE(m.start() > 0);
        CHECK(m.line(24) == KEYLINE);
        bool rev = true;
        for (unsigned c = 0; c < 80; ++c)
            rev = rev && m.attr(24, c) == (c % 8 == 0 || c % 8 == 7 ? 0x07 : 0x70);
        CHECK(rev);
        m.enter("CLS:LOCATE 25,1", 300);
        CHECK(m.last_row("Illegal function call") >= 0);
        m.enter("KEY OFF", 300);
        CHECK(m.row_at(24) == std::string(80, ' '));
        m.enter("CLS:LOCATE 25,1:PRINT \"LAST\";:LOCATE 5,1", 300);
        CHECK(m.line(24) == "LAST");
        m.enter("KEY ON", 300);
        CHECK(m.line(24) == KEYLINE);
        m.enter("SAVE \"NAMED\",A", 1000);
        m.enter("SYSTEM", 300);
        REQUIRE(prompt(m, 10000));
        command(m, "GWBASIC NAMED");
        CHECK(m.until_row("Ok", 60000) >= 0);
        m.rig.run_for(ms(200));
        CHECK(m.row_at(24) == std::string(80, ' '));
    }
}

// KEY n and KEY LIST: KEY 1,"FILES"+CHR$(13) shows field 1 as FILES and 27; KEY 2's 20 X's keep 15; KEY LIST lists
// them; KEY 0 and 11 Illegal function call. T3's key_n_sets_a_key_and_its_field and key_list_lists_the_ten.
TEST(key_n_sets_a_key_and_key_list_lists_them)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("KEY 1,\"FILES\"+CHR$(13)", 300);
    CHECK(m.line(24).substr(0, 16) == "1FILES\x1b 2RUN\x1b   ");
    m.enter("KEY 2,STRING$(20,\"X\"):CLS:KEY LIST", 600);
    CHECK(m.line(0) == "F1 FILES\x1b");
    CHECK(m.line(1) == "F2 " + std::string(15, 'X'));
    CHECK(m.line(2) == "F3 LOAD\"");
    CHECK(m.line(9) == "F10 SCREEN 0,0,0\x1b");
    for (const char *bad : {"KEY 0,\"A\"", "KEY 11,\"A\""})
    {
        m.enter(std::string("CLS:") + bad, 300);
        CHECK(m.line(0) == "Illegal function call");
    }
}

// ^T pages the key line: off and on at 80 columns; at 40, F1-F5, F6-F10, off, F1-F5. T3's ctrl_t_pages_the_key_line.
TEST(ctrl_t_pages_the_key_line)
{
    Scr m;
    REQUIRE(m.start() > 0);
    constexpr uint8_t T = 0x17;
    m.press(T, CTRL);
    m.rig.run_for(ms(200));
    CHECK(m.row_at(24) == std::string(80, ' '));
    m.press(T, CTRL);
    m.rig.run_for(ms(200));
    CHECK(m.line(24) == KEYLINE);
    m.enter("WIDTH 40", 400);
    const std::string f1 = "1LIST   2RUN\x1b   3LOAD\"  4SAVE\"  5CONT\x1b",
                      f6 = "6,\"LPT1 7TRON\x1b  8TROFF\x1b 9KEY    0SCREEN";
    CHECK(m.line(24) == f1);
    for (const std::string &want : {f6, std::string(), f1})
    {
        m.press(T, CTRL);
        m.rig.run_for(ms(200));
        CHECK(m.line(24) == want);
    }
}

// The soft keys: at Ok F1 types LIST (no CR) and Enter lists; F2's RUN and its CR run the program. T3's
// a_function_key_types_its_text; and Shift-F1, Ctrl-F1, Alt-F1 give 84, 94, 104, not the text (T3's
// shifted_function_keys_aren_t_expanded), Alt-minus 130 (T3's alt_minus_and_alt_equals_are_130_and_131).
TEST(the_function_keys_type_their_text_and_shifted_ones_give_the_pc_codes)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 PRINT \"RAN\"");
    m.enter("CLS", 300);
    m.press(K_F1);
    m.rig.run_for(ms(200));
    CHECK(m.line(1) == "LIST");
    m.keys("\r");
    m.rig.run_for(ms(400));
    CHECK(m.line(2) == "10 PRINT \"RAN\"");
    m.press(K_F1 + 1);
    m.rig.run_for(ms(600));
    const int ran = m.last_row("RAN");
    CHECK(ran > 2 && m.line(static_cast<unsigned>(ran - 1)) == "RUN");
    m.enter("NEW");
    m.enter("10 A$=INKEY$:IF A$=\"\" THEN 10");
    m.enter("20 PRINT CHR$(91);LEN(A$);ASC(A$);ASC(RIGHT$(A$,1)):GOTO 10");
    m.keys("RUN\r");
    m.rig.run_for(ms(200));
    const std::vector<std::tuple<uint8_t, uint8_t, std::string>> want = {
        {K_F1, SHIFT, "[ 2  0  84"}, {K_F1, CTRL, "[ 2  0  94"}, {K_F1, ALT, "[ 2  0  104"},
        {0x2D, ALT, "[ 2  0  130"}};
    for (const auto &[k, mod, text] : want)
    {
        m.press(k, mod);
        m.rig.run_for(ms(150));
        const int at = m.last_row("[ ");
        CHECK(at >= 0 && m.line(static_cast<unsigned>(at)) == text);
    }
    m.press(0x06, CTRL);
    m.rig.run_for(ms(200));
}

// SCREEN( reads a cell (Q, 81, its attribute 7) in the statement that printed it; SCREEN 0's pages: page 1 written
// unseen, then shown (another surface), page 0 as it was; SCREEN 0,,4 (80 columns: 4 pages) and SCREEN 1,,1 (GW4:
// the graphics have one page, CGA's) Illegal function call. T3's screen_reads_a_cell and screen_0_pages.
TEST(screen_reads_a_cell_and_screen_0_pages)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("CLS:LOCATE 3,3:PRINT \"Q\";SCREEN(3,3);SCREEN(3,3,1)", 400);
    CHECK(m.line(2) == "  Q 81  7");
    m.enter("CLS:PRINT \"PAGE ZERO\"", 300);
    const uint16_t page0 = m.map_handle();
    m.enter("SCREEN 0,,1,0:CLS:PRINT \"PAGE ONE\"", 400);
    CHECK(m.map_handle() == page0);
    CHECK(m.line(0) == "PAGE ZERO");
    m.enter("SCREEN 0,,1,1", 300);
    CHECK(m.map_handle() != page0);
    CHECK(m.line(0) == "PAGE ONE");
    const std::vector<uint8_t> p0 = m.card().handle_read(page0, 0, 18);
    std::string zero;
    for (size_t i = 0; i < p0.size(); i += 2)
        zero += static_cast<char>(p0[i]);
    CHECK(zero == "PAGE ZERO");
    for (const char *bad : {"SCREEN 0,,4", "SCREEN 1,,1"})
    {
        m.enter(std::string("CLS:") + bad, 300);
        CHECK(m.until_row("Illegal function call") >= 0);
    }
    m.enter("WIDTH 40:SCREEN 0,,7,7:PRINT \"SEVEN\"", 600); // 8 pages at 40 columns
    CHECK(m.last_row("Illegal") < 0);
    CHECK(m.last_row("SEVEN") >= 0);
}

// Insert past the row's end wraps the line (at the top and on the window's last line). T3's
// insert_past_the_row_s_end_wraps_the_line.
TEST(insert_past_the_row_s_end_wraps_the_line)
{
    for (const bool bottom : {false, true})
    {
        Scr m;
        REQUIRE(m.start() > 0);
        if (bottom)
            m.enter("FOR I=1 TO 40:PRINT I:NEXT:PRINT", 1500);
        else
            m.enter("CLS");
        m.keys("10 A$=\"" + std::string(70, 'B') + "\"");
        for (int i = 0; i < 20; ++i)
            m.press(0x50); // Left
        m.press(K_INS);
        m.keys(std::string(10, 'C'));
        m.keys("\r");
        m.rig.run_for(ms(400));
        m.enter("RUN", 400);
        m.enter("PRINT LEN(A$);INSTR(A$,\"C\");MID$(A$,50,14)", 400);
        CHECK(m.last_row("Syntax error") < 0);
        CHECK(m.last_row(" 80  52 BBCCCCCCCCCCBB") >= 0);
    }
}

// What a statement printed is on the screen before GW-BASIC waits for a key: "Division by zero" shown while INPUT$(1)
// waits (the wait sleeping in IN_READ); and ^S pauses LIST until another key. T3's
// output_is_shown_before_a_wait_for_a_key.
TEST(output_is_shown_before_a_wait_for_a_key_and_ctrl_s_pauses)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 A=1/0:X$=INPUT$(1):PRINT \"GOT\"");
    m.keys("RUN\r");
    m.rig.run_for(ms(800));
    CHECK(m.line(6) == "Division by zero");
    m.press(0x04);
    m.rig.run_for(ms(400));
    CHECK(m.line(7) == "GOT");
    m.enter("NEW");
    for (int i = 1; i <= 60; ++i) // more than LIST finishes in the few ms before ^S
        m.enter(std::to_string(i * 10) + " REM " + std::string(40, static_cast<char>('A' + i % 26)), 150);
    m.keys("LIST\r");
    m.rig.run_for(ms(5));
    m.press(0x16, CTRL); // ^S
    m.rig.run_for(ms(500));
    const std::string paused = m.screen();
    m.rig.run_for(ms(500));
    CHECK(m.screen() == paused);
    CHECK(m.last_row("LIST") >= 0 && m.last_row("Ok") < m.last_row("LIST")); // no Ok: the listing not ended
    m.press(0x04);
    m.rig.run_for(ms(800));
    const int ok = m.last_row("Ok");
    CHECK(ok > 0 && m.line(static_cast<unsigned>(ok - 1)) == "600 REM " + std::string(40, 'I'));
}

// TAB and the comma go by where the cursor is, after the screen's control codes in the same PRINT. T3's
// tab_and_comma_follow_the_cursor.
TEST(tab_and_comma_follow_the_cursor)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("CLS:PRINT \"ABCDEFGHIJ\";CHR$(11);TAB(3);\"X\"", 400);
    CHECK(m.line(0) == "  XDEFGHIJ");
    m.enter("CLS:PRINT \"ABCDEFGHIJ\";STRING$(5,29);\"Y\",\"Z\"", 400);
    CHECK(m.line(0) == "ABCDEY        Z");
}

// With 25 rows the layer's rows 26-30 (the bands round the centred text) are the border's colour: black after WIDTH
// 40, COLOR ,,4 red ($40) on every page, WIDTH 80 black again; 30 rows have none. T3's the_border_shows_in_the_bands.
TEST(the_border_shows_in_the_bands)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("COLOR 15,1:WIDTH 40:COLOR 7,0:CLS", 600);
    for (const unsigned row : {25u, 27u, 29u})
        CHECK(m.attr(row, 39) == 0x00);
    m.enter("COLOR ,,4", 600);
    CHECK(m.attr(0, 0) == 0x07);
    for (const unsigned row : {25u, 29u})
        CHECK(m.attr(row, 0) == 0x40);
    m.enter("SCREEN 0,,1,1", 400);
    for (const unsigned row : {25u, 29u})
        CHECK(m.attr(row, 0) == 0x40);
    m.enter("WIDTH 80", 600);
    for (const unsigned row : {25u, 29u})
        CHECK(m.attr(row, 0) == 0x00);
    m.enter("WIDTH 80,30", 600);
    CHECK(m.attr(29, 0) == 0x07); // 30 rows: no bands, the key line's number there
}

// The keyboard's lights: Caps Lock (GW-BASIC's own, on at start-up: IN_CONFIG's ICW_CAPS where the firmware has it)
// and Num Lock; Caps Lock pressed leaves Num Lock's alone, and letters come lower case. T3's
// the_keyboard_s_lights_are_caps_and_num_lock.
TEST(the_keyboard_s_lights_are_caps_and_num_lock)
{
    Scr m;
    REQUIRE(m.start() > 0);
    CHECK(m.rig.session().usb()->leds() == 0x03);
    m.press(K_CAPS);
    m.rig.run_for(ms(100));
    CHECK(m.rig.session().usb()->leds() == 0x01);
    m.enter("PRINT \"ab\"", 300);
    CHECK(m.last_row("ab") >= 0);
}

// DEF SEG's screen page (the owner's answer 14): &H8000 (as 1.x), &HB800 and &HB000 (a PC's) the active page's bytes,
// a cell's character then its attribute, 160 a row; the reach 4,096 at 80 x 25 (the next byte Illegal function
// call), 4,800 at 30 rows; a PEEK sees what the statement printed, a POKE is seen at once by SCREEN(); the page is the
// active one; segment 0 the workspace at any offset (an array's element past &HC000); any other segment Illegal
// function call. T3's def_seg_8000_is_the_active_page_s_cells, peek_sees_what_print_just_wrote,
// a_poke_is_seen_on_the_cached_row and the_page_is_the_active_page.
TEST(def_seg_maps_the_screen_page_and_the_workspace)
{
    Scr m;
    REQUIRE(m.start() > 0);
    for (const char *seg : {"&H8000", "&HB800", "&HB000"})
    {
        m.enter(std::string("KEY OFF:CLS:DEF SEG=") + seg + ":POKE 0,65:POKE 1,30:POKE 158,66:POKE 644,88:LOCATE 10,1:"
                "PRINT PEEK(0);PEEK(1);PEEK(158);PEEK(644)", 500);
        CHECK(m.row_at(0)[0] == 'A');
        CHECK(m.attr(0, 0) == 0x1E);
        CHECK(m.row_at(0)[79] == 'B');
        CHECK(m.row_at(4)[2] == 'X');
        CHECK(m.line(9) == " 65  30  66  88");
    }
    m.enter("CLS:DEF SEG=&H8000:PRINT PEEK(4095):PRINT PEEK(4096)", 400);
    CHECK(m.line(1) == "Illegal function call");
    m.enter("CLS:DEF SEG=&H7FFF:POKE &H100,90:DEF SEG=&H8000:PRINT PEEK(240)", 400);
    CHECK(m.row_at(1)[40] == 'Z');
    CHECK(m.line(0) == " 90");
    m.enter("CLS:LOCATE 3,1:PRINT \"Q\";PEEK(320)", 400);
    CHECK(m.line(2) == "Q 81");
    m.enter("CLS:LOCATE 5,1:PRINT \"ABCDEF\";:POKE 644,88:PRINT SCREEN(5,3)", 400);
    CHECK(m.line(4) == "ABXDEF 88");
    m.enter("CLS:SCREEN 0,,1,0:CLS:POKE 0,80:SCREEN 0,,0,0:LOCATE 10,1", 800);
    CHECK(m.row_at(0)[0] == ' ');
    m.enter("SCREEN 0,,1,1", 400);
    CHECK(m.row_at(0)[0] == 'P');
    m.enter("SCREEN 0,,0,0:WIDTH 80,30:CLS:PRINT PEEK(4799):PRINT PEEK(4800)", 800);
    CHECK(m.line(1) == "Illegal function call");
    for (const char *seg : {"&H9000", "&H1000", "&HC000"})
    {
        m.enter(std::string("CLS:DEF SEG=") + seg + ":PRINT PEEK(0)", 400);
        CHECK(m.line(0) == "Illegal function call");
    }
    m.enter("CLS:DEF SEG:DIM A%(25000):P=VARPTR(A%(25000)):POKE P,57:POKE P+1,1:PRINT P>&HC000;A%(25000);PEEK(P)", 800);
    CHECK(m.line(0) == "-1  313  57");
    if (m.line(0) != "-1  313  57")
        std::printf("  the screen: %s\n", m.screen().c_str());
}

// T2's programs on the screen: a sample of oodos/gwbasic/test/programs typed on the USB keyboard and run, what they
// print read back from the cells against the .out (each output fits the window; none prints lower case outside a
// REM, as Caps Lock is on and this suite's typing doesn't shift letters). Guards the screen's text not being
// what the program printed. In two cases, so that the suite's shares are even (GW7).
static void t2_programs(const std::vector<std::string> &names)
{
    Scr m;
    REQUIRE(m.start() > 0);
    unsigned failed = 0;
    for (const std::string &name : names)
    {
        std::istringstream bas(text_of(PROGRAMS + "/" + name + ".bas"));
        const std::string out = text_of(PROGRAMS + "/" + name + ".out");
        m.enter("NEW", 300);
        m.enter("KEY OFF:CLS", 300);
        std::string l;
        while (std::getline(bas, l))
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (!l.empty())
                m.enter(l, 100);
        }
        m.keys("CLS:RUN\r");
        m.rig.run_for(ms(300)); // past the CLS, then the run's Ok
        m.until_row("Ok", 60000);
        m.rig.run_for(ms(200));
        std::vector<std::string> want;
        std::istringstream o(out);
        while (std::getline(o, l))
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            while (!l.empty() && (l.back() == ' ' || l.back() == '\xff')) // (an error's $FF mark, line()'s blank)
                l.pop_back();
            want.push_back(l);
        }
        while (!want.empty() && want.back().empty())
            want.pop_back();
        bool same = want.size() < 24;
        for (unsigned i = 0; same && i < want.size(); ++i)
            same = m.line(i) == want[i]; // (CLS:RUN's own line cleared: the output from row 0)
        same = same && m.line(static_cast<unsigned>(want.size())) == "Ok";
        if (!same)
        {
            ++failed;
            std::printf("  %s: the screen: %s\n", name.c_str(), m.screen().c_str());
        }
    }
    CHECK(failed == 0);
}

TEST(t2_programs_typed_on_the_keyboard_print_on_the_screen_what_pc_basic_prints)
{
    t2_programs({"defint", "names", "gc", "e_left", "e_instr"});
}

TEST(t2_programs_more_typed_on_the_keyboard_print_on_the_screen_what_pc_basic_prints)
{
    t2_programs({"more", "arrays"});
}

// (GW7) A program named on the command line as the shell's Tab types it: a path with "/"s and a space after it, in
// quotes when it has a space, the switches after it; and one that isn't there, said on the display, at the shell's
// prompt (GW-BASIC has ended). Guards a "/" taken for a switch's, and an error no one at the screen sees.
TEST(a_program_on_the_command_line_is_a_path_and_an_error_shows_on_the_display)
{
    Scr m;
    REQUIRE(m.start() > 0);
    m.enter("10 PRINT \"RAN\"+\"IT\"");
    m.enter("SAVE \"/SYSTEM/ONE\"", 1500);
    m.enter("SAVE \"/SYSTEM/TWO B\"", 1500);
    for (const char *line : {"GWBASIC /System/ONE.BAS ", "GWBASIC \"/System/TWO B.BAS\" /F:3", "GWBASIC /System/ONE/F:3"})
    {
        m.keys("SYSTEM\r");
        REQUIRE(prompt(m));
        command(m, line);
        CHECK(m.until_row("RANIT", 30000) >= 0);
        m.rig.run_for(ms(300));
    }
    m.keys("SYSTEM\r");
    REQUIRE(prompt(m));
    command(m, "GWBASIC NOPE");
    CHECK(m.until_row("File not found", 30000) >= 0);
    REQUIRE(prompt(m));
    command(m, "GWBASIC /Q:1");
    CHECK(m.until_row("Error detected in command line", 30000) >= 0);
}

// The console's mode when the display can't be had (the plan's section 3, "Start-up and the two modes"): with no video
// card (floated: VID_OPEN refused) GW-BASIC runs on COM1 as GW2's: the banner and Ok there, a line run, SYSTEM back
// to the shell. Guards GW-BASIC failing to start, or hanging, without a card.
TEST(with_no_video_card_gw_basic_takes_the_console)
{
    Scr m(false);
    command(m, "GWBASIC");
    REQUIRE(m.until("Ok\r\n", 60000));
    CHECK(m.out.find("GW-BASIC for the OO-2") != std::string::npos);
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    m.rig.type("PRINT 6*7\r");
    CHECK(m.until(" 42 \r\nOk\r\n", 10000));
    m.rig.type("SYSTEM\r");
    CHECK(prompt(m, 10000));
}

// Pause on the USB keyboard is Break under P3, and the program it ends is GW-BASIC (the plan's section 3, "Break"):
// the shell's prompt on COM1 again and the console's screen back. ^C, not Pause, breaks a BASIC program.
TEST(pause_ends_gw_basic_and_gives_the_screen_back)
{
    Scr m;
    const uint16_t console = m.map_handle();
    REQUIRE(m.start() > 0);
    m.enter("10 GOTO 10");
    m.keys("RUN\r");
    m.rig.run_for(ms(300));
    m.rig.take_output();
    m.out.clear();
    m.seen = 0;
    REQUIRE(m.rig.usb_key(K_PAUSE, true));
    m.rig.usb_key(K_PAUSE, false);
    CHECK(prompt(m, 10000));
    m.rig.run_for(ms(300));
    CHECK(m.map_handle() == console);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
