/**
 * @file test_oo2_vterm.cpp
 * @brief OODOS 2.13's virtual terminals on the main screen (oodos issue 158): four terminals, each with its own cells
 * on the video card, its own shell, its own input queue and its own scrollback, shown one at a time by Ctrl+Alt+F1 to
 * Ctrl+Alt+F4 on the USB keyboard; terminal 2 to 4 opened on their first switch with a new shell, and closed by EXIT or
 * Ctrl+D on an empty line, the screen back to terminal 1.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to the main screen's prompt (kernel_rig.h), from dflatcard.img (EDIT, HELP and the commands) or progcard.img
 * (LINES, VIDT). What the screen shows is the rig's screen_text(), which reads layer 0 through its MAP: the shown
 * terminal's surface, or its second screen while EDIT or HELP is up. The terminal shown is console.s's vt_show (0 for
 * terminal 1), read by its label. A hidden terminal's cells are checked by showing it again.
 */

#include "kernel_rig.h"

#include "usb_card.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD, DFCARD = OODOS_DFCARD;
    constexpr uint8_t VIDEO_MODULE = 9;
    // HID usages (the keyboard page).
    constexpr uint8_t U_LCTRL = 0xE0, U_LSHIFT = 0xE1, U_LALT = 0xE2, U_F1 = 0x3A, U_F4 = 0x3D, U_D = 0x07,
                      U_ESC = 0x29, U_PAGE_UP = 0x4B, U_PAUSE = 0x48;
    constexpr uint16_t K_H_TEXT = 0x42, K_H_VIEW = 0x46, K_H_VT = 0x1000; // kernel.inc's

    struct Screen : Boot
    {
        explicit Screen(const std::string &card) : Boot(card_media(card))
        {
            REQUIRE(prompt(*this));
            main_screen = true;
            REQUIRE(screen_ready(*this));
        }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }
        /// The surface layer 0 shows (its MAP, the card's register $11).
        uint16_t map() const { return static_cast<uint16_t>(card().peek(0x11) | card().peek(0x12) << 8); }
        /// The terminal shown, 0 to 3 (terminal 1 to 4).
        unsigned shown() const
        {
            const auto a = rig.label_long("vt_show");
            REQUIRE(a.has_value());
            return rig.peek_physical(*a);
        }
        /// What layer 0 shows, a line a row.
        std::string text() const { return rig.screen_text(); }

        /// `usage` pressed and let go with the modifiers in `mods` held round it, then until the USB card has
        /// reported them (keys_sent) and its interrupt is served: the kernel's to act on, which the caller waits for.
        void chord(const std::vector<uint8_t> &mods, uint8_t usage)
        {
            for (uint8_t k : mods)
                REQUIRE(rig.usb_key(k, true));
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
            for (auto k = mods.rbegin(); k != mods.rend(); ++k)
                REQUIRE(rig.usb_key(*k, false));
            reported();
        }
        /// (oodos#207) Until every key change typed is reported and read by the kernel (keys_sent: kernel_rig.h's
        /// usb_idle).
        void reported() { REQUIRE(keys_sent(*this)); }
        /// (oodos#207) Terminal n shown, the switch done: none asked for (vt_req), terminal n the one shown, and the
        /// video card's lock (vd_lk), under which run.s's vt_go opens and shows it (TE_SHOW draws its cells), free.
        bool switched(unsigned n) const
        {
            const auto req = rig.label_long("vt_req"), lk = rig.label_long("vd_lk");
            REQUIRE(req.has_value() && lk.has_value());
            return rig.peek_physical(*req) == 0 && shown() == n - 1 && word(*lk) == 0;
        }
        /// Ctrl+Alt+F`n`: terminal n asked for.
        void to(unsigned n) { chord({U_LCTRL, U_LALT}, static_cast<uint8_t>(U_F1 + n - 1)); }
        /// Ctrl+Alt+F`n`, and until terminal n is shown (switched) and the machine quiet (a new terminal's shell
        /// started and at its prompt); then its prompt on its last row.
        void show(unsigned n)
        {
            to(n);
            REQUIRE(wait([&] { return switched(n); }));
            REQUIRE(settle(*this));
            std::string bare = PROMPT;
            bare.erase(bare.find_last_not_of(' ') + 1);
            if (last_row() != bare)
                std::printf("  no prompt on terminal %u's last row:\n%s\n", n, console_text(rig).c_str());
            REQUIRE(last_row() == bare);
        }
        void key(uint8_t usage) { chord({}, usage); }
        /// Text typed on the USB keyboard, as written, until it is all reported (reported): the caller waits for
        /// what it asks.
        void type(const std::string &s)
        {
            REQUIRE(rig.type_usb(s));
            reported();
        }
        /// `line` typed and the prompt waited for again.
        void run(const std::string &line)
        {
            command(*this, line);
            REQUIRE(prompt(*this));
            REQUIRE(settle(*this)); // ((oodos#207) the output complete and the machine quiet: then the screen read)
        }

        /// Run until `ok()` holds, within `limit_ms`, COM1 taken in meanwhile.
        template <typename F> bool wait(F ok, unsigned limit_ms = 5000)
        {
            for (unsigned t = 0; t <= limit_ms; t += 10)
            {
                if (ok())
                    return true;
                rig.run_for(ms(10));
                out += rig.take_output();
            }
            return false;
        }
        /// (oodos#207) Until the machine is quiet (settle: the keys read, the programs waiting for more), then layer 0
        /// shows `s` (what a program drew in its cells, as EDIT does); the screen said if it doesn't.
        bool drawn(const std::string &s, unsigned limit_ms = 15000)
        {
            REQUIRE(settle(*this, limit_ms));
            const bool got = text().find(s) != std::string::npos;
            if (!got)
                std::printf("  no \"%s\" on the screen:\n%s\n", s.c_str(), text().c_str());
            return got;
        }
        /// The screen's rows, the blank ones at its foot dropped: the last is the cursor's line.
        std::string last_row() const
        {
            const auto rows = screen_rows(rig);
            return rows.empty() ? "" : rows.back();
        }
    };

    bool has(const std::string &s, const std::string &what)
    {
        const bool got = s.find(what) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in:\n%s\n", what.c_str(), s.c_str());
        return got;
    }
} // namespace

// The issue's own case: a line run on terminal 1, then Ctrl+Alt+F2 shows a new terminal with its own shell, EDIT run
// there; Ctrl+Alt+F1 shows terminal 1 as it was left, Ctrl+Alt+F2 EDIT as it was left, and EDIT, ended, gives terminal
// 2's prompt back. Guards a switch that loses a screen, shows one terminal's cells for another, or starts a second
// shell on terminal 1's.
TEST(two_shells_and_edit_each_keep_their_screen)
{
    Screen m(DFCARD);
    m.run("NOSUCH1");
    const std::string one = console_text(m.rig);
    REQUIRE(has(one, "NOSUCH1"));
    CHECK(m.shown() == 0);
    CHECK(m.map() == K_H_TEXT);

    m.show(2); // a new terminal: its shell's prompt alone, on its own surface
    CHECK(m.map() == K_H_TEXT + K_H_VT);
    CHECK(screen_rows(m.rig).size() == 1);
    CHECK(m.text().find("NOSUCH1") == std::string::npos);
    command(m, "EDIT Docs/hello.txt");
    REQUIRE(m.drawn("Hello from the OO-2."));
    const uint16_t edit = m.map();
    CHECK(edit != K_H_TEXT + K_H_VT);

    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    CHECK(m.map() == K_H_TEXT);
    CHECK(console_text(m.rig) == one);

    m.to(2);
    REQUIRE(m.wait([&] { return m.switched(2); }));
    CHECK(m.map() == edit);
    CHECK(has(m.text(), "Hello from the OO-2."));

    m.chord({U_LALT}, 0x1B); // Alt+X: nothing changed, so EDIT ends
    REQUIRE(prompt(m));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    CHECK(m.shown() == 1);
    CHECK(m.map() == K_H_TEXT + K_H_VT);
    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    CHECK(console_text(m.rig) == one);
}

// Output on a hidden terminal goes to its own cells and its own scrollback: LINES started on terminal 2, terminal 1
// shown while it runs; terminal 1's screen is unchanged, and terminal 2, shown again, has its last lines and its end,
// and Shift+PgUp there looks back at its own earlier lines. Guards a hidden terminal's output drawn on the screen, lost,
// or kept in another terminal's scrollback.
TEST(a_hidden_terminals_output_goes_to_its_own_cells_and_scrollback)
{
    Screen m(PROGCARD);
    m.run("NOSUCH1");
    m.show(2);
    command(m, "LINES B 40");
    REQUIRE(screen_until(m, "BBBB")); // (terminal 2's output: LINES under way)
    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); })); // (te_show's cells drawn: oodos#169)
    // (oodos#207) What layer 0 shows, terminal 1's surface: console_text reads the surface of the terminal last
    // written (sc_th), terminal 2's while LINES writes there.
    const std::string one = m.text();
    REQUIRE(has(one, "NOSUCH1"));
    REQUIRE(screen_until(m, "lines B: done", 30000)); // (oodos#207: terminal 2's output, hidden, to its end)
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    CHECK(m.text() == one);
    CHECK(one.find("BBBB") == std::string::npos);

    m.show(2);
    CHECK(has(m.text(), "lines B: done"));
    CHECK(has(m.text(), "0040"));
    m.chord({U_LSHIFT}, U_PAGE_UP);
    REQUIRE(m.wait([&] { return m.map() == K_H_VIEW; }));
    REQUIRE(settle(m)); // (the view drawn)
    CHECK(has(m.text(), "BBBB"));
    CHECK(m.text().find("NOSUCH1") == std::string::npos);
    m.key(U_ESC);
    REQUIRE(m.wait([&] { return m.map() == K_H_TEXT + K_H_VT; }));

    m.to(1); // terminal 1's scrollback has none of terminal 2's lines
    REQUIRE(m.wait([&] { return m.switched(1); }));
    m.chord({U_LSHIFT}, U_PAGE_UP);
    REQUIRE(m.wait([&] { return m.map() == K_H_VIEW; }));
    REQUIRE(settle(m)); // (the view drawn)
    CHECK(m.text().find("BBBB") == std::string::npos);
    m.key(U_ESC);
}

// Keys go to the terminal shown, and each keeps what was typed to it: a few letters typed on terminal 1, others on
// terminal 2, each line still being edited; each terminal's line has its own. Guards one input queue shared between
// the terminals, or keys sent to a hidden one.
TEST(keys_go_to_the_terminal_shown)
{
    Screen m(PROGCARD);
    m.show(2);
    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    screen_mark(m); // (terminal 1's output from here)
    m.type("abc");
    REQUIRE(screen_until(m, "abc"));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    REQUIRE(m.last_row() == PROMPT + "abc");
    m.to(2);
    REQUIRE(m.wait([&] { return m.switched(2); }));
    screen_mark(m); // (terminal 2's)
    m.type("xyz");
    REQUIRE(screen_until(m, "xyz"));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    REQUIRE(m.last_row() == PROMPT + "xyz");
    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    CHECK(m.last_row() == PROMPT + "abc");
    screen_mark(m); // (terminal 1's)
    m.type("\r");
    REQUIRE(screen_until(m, "abc: no such command")); // (the shell's word for the line: terminal 1's alone)
    m.to(2);
    REQUIRE(m.wait([&] { return m.switched(2); }));
    CHECK(m.last_row() == PROMPT + "xyz");
}

// Two programs reading the input group at once, one on each terminal: HELP on terminal 1, EDIT on terminal 2. Keys
// typed on terminal 2 reach EDIT alone; Esc on terminal 1 ends HELP alone, and EDIT, shown again, has its text.
// Guards the input group's one owner, a second IN_OPEN refused, or a key taken by the hidden program.
TEST(help_and_edit_read_keys_at_once_on_two_terminals)
{
    Screen m(DFCARD);
    command(m, "HELP");
    REQUIRE(m.wait([&] { return m.map() != K_H_TEXT; }, 15000));
    REQUIRE(settle(m)); // (HELP drawn, waiting for a key)
    const std::string help = m.text();
    m.to(2);
    REQUIRE(m.wait([&] { return m.switched(2); }));
    REQUIRE(settle(m)); // (terminal 2's shell started, at its prompt)
    command(m, "EDIT Docs/hello.txt");
    REQUIRE(m.drawn("Hello from the OO-2."));
    m.type("Typed in EDIT");
    REQUIRE(m.drawn("Typed in EDIT"));

    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    CHECK(m.text() == help); // (the letters typed reached EDIT alone)
    screen_mark(m); // (terminal 1's output from here: its shell's prompt after HELP)
    m.key(U_ESC);
    REQUIRE(m.wait([&] { return m.map() == K_H_TEXT; }));
    REQUIRE(screen_ready(m));

    m.to(2);
    REQUIRE(m.wait([&] { return m.switched(2); }));
    CHECK(has(m.text(), "Typed in EDIT"));
    m.type(" too");
    CHECK(m.drawn("Typed in EDIT too"));
}

// While a program holds the display (VIDT, by VID_OPEN), Ctrl+Alt+F2 does nothing: the screen is the program's until it
// gives it back. Then Ctrl+Alt+F2 works again. Guards a switch drawn over a program's screen.
TEST(a_program_holding_the_display_keeps_it_through_ctrl_alt_f2)
{
    Screen m(PROGCARD);
    command(m, "VIDT draw");
    REQUIRE(screen_until(m, "vidt: filled"));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    const uint16_t map = m.map();
    m.to(2);
    REQUIRE(settle(m)); // (the switch asked for, and refused: VIDT waiting for a key)
    CHECK(m.shown() == 0);
    CHECK(m.map() == map);
    REQUIRE(m.rig.usb_key(U_PAUSE, true) && m.rig.usb_key(U_PAUSE, false)); // Break: the display given back
    REQUIRE(prompt(m));
    m.show(2);
    CHECK(m.map() == K_H_TEXT + K_H_VT);
}

// FONT on terminal 1 changes every main-screen terminal's size: terminal 2, open and hidden then, shows at the new
// size with its prompt, and a line typed there wraps at the new width. Guards a hidden terminal left at the old size,
// its cells read at the wrong pitch.
TEST(font_changes_every_terminals_size)
{
    Screen m(DFCARD);
    const auto ncol = m.rig.label_long("sc_ncol");
    const auto nrow = m.rig.label_long("sc_nrow");
    REQUIRE(ncol.has_value());
    REQUIRE(nrow.has_value());
    const unsigned cols0 = m.word(*ncol), rows0 = m.word(*nrow);
    m.show(2);
    m.to(1);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    m.run("FONT Gohufont 6x11");
    const unsigned cols = m.word(*ncol), rows = m.word(*nrow);
    CHECK((cols != cols0 || rows != rows0));

    m.show(2);
    CHECK(m.word(*ncol) == cols);
    CHECK(m.word(*nrow) == rows);
    CHECK(m.card().peek(0x1C) == cols);
    CHECK(m.card().peek(0x1D) == rows);
    m.run("NOSUCH2");
    CHECK(has(console_text(m.rig), "NOSUCH2"));
}

// Alt+F4 is D-Flat's still: EDIT on terminal 2 closes on it, and terminal 2 stays shown with its prompt. Guards the
// switch's chord taking Alt+F4 without Ctrl.
TEST(alt_f4_in_edit_still_closes_edit)
{
    Screen m(DFCARD);
    m.show(2);
    command(m, "EDIT");
    REQUIRE(m.wait([&] { return m.map() != K_H_TEXT + K_H_VT; }, 15000));
    REQUIRE(settle(m)); // (EDIT up, waiting for a key)
    m.chord({U_LALT}, U_F4);
    REQUIRE(prompt(m));
    REQUIRE(settle(m)); // ((oodos#207) then the screen read)
    CHECK(m.shown() == 1);
    CHECK(m.map() == K_H_TEXT + K_H_VT);
}

// Ctrl+D with text on the line does nothing; on an empty line it ends terminal 2's shell, terminal 2 closes and the
// screen is terminal 1's as it was. Ctrl+Alt+F2 then opens it again, new: its prompt alone, nothing of before. Guards a
// closed terminal shown, its old lines kept, or Ctrl+D ending a line with text.
TEST(ctrl_d_on_an_empty_line_closes_terminal_2)
{
    Screen m(DFCARD);
    m.run("NOSUCH1");
    const std::string one = console_text(m.rig);
    m.show(2);
    m.run("NOSUCH2");
    m.type("ab");
    m.chord({U_LCTRL}, U_D);
    REQUIRE(settle(m)); // (the shell has taken both, waiting for the next key)
    CHECK(m.shown() == 1);
    CHECK(m.last_row() == PROMPT + "ab");
    m.key(0x2A); // Backspace twice: the line empty again
    m.key(0x2A);
    REQUIRE(settle(m));
    REQUIRE(m.last_row() == PROMPT.substr(0, PROMPT.size() - 1));
    m.chord({U_LCTRL}, U_D);
    REQUIRE(m.wait([&] { return m.switched(1); }));
    CHECK(m.map() == K_H_TEXT);
    CHECK(console_text(m.rig) == one);

    m.show(2);
    CHECK(screen_rows(m.rig).size() == 1);
    CHECK(m.text().find("NOSUCH2") == std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
