/**
 * @file test_oo2_helpview.cpp
 * @brief HELP on the whole screen (OODOS 2.9, hw/future/help-system.md, milestone 2): on helpcard.img, with three
 * books (the system's, EDIT's and Basic's), HELP typed at the prompt and driven by keys and the mouse on the USB
 * keyboard; the screen's cells and colours read from the video card and checked against the screens the owner chose
 * (oodos#7): the index's two panes, a page and its end, a definition's box, the pick list, the find line, EDIT's pages
 * and Back across books; then Esc, and the console as it was.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * How long HELP takes to its first screen and to open a page is said, a measurement, not a check.
 */

#include "kernel_rig.h"

#include "usb_card.h"

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string HELPCARD = OODOS_HELPCARD;
    constexpr uint8_t VIDEO_MODULE = 9;
    // USB HID usages
    constexpr uint8_t U_D = 0x07, U_F = 0x09, U_G = 0x0A, U_O = 0x12, U_X = 0x1B, U_I = 0x0C, U_B = 0x05, U_N = 0x11, U_P = 0x13, U_ENTER = 0x28, U_ESC = 0x29, U_BS = 0x2A,
                      U_TAB = 0x2B, U_SLASH = 0x38, U_F1 = 0x3A, U_HOME = 0x4A, U_PGUP = 0x4B, U_END = 0x4D,
                      U_PGDN = 0x4E, U_RIGHT = 0x4F, U_LEFT = 0x50, U_DOWN = 0x51, U_UP = 0x52, U_LSHIFT = 0xE1,
                      U_LALT = 0xE2;

    // The colours (attribute = foreground | background << 4): D-Flat's help box's, and its status bar's.
    constexpr uint8_t ROW0 = 0x1F; // row 0: white on blue
    constexpr uint8_t PAGE = 0x70;  // a page: black on light grey
    constexpr uint8_t LINK = 0x7F;  // a link: white on light grey
    constexpr uint8_t SEL = 0x17;   // the chosen link or line: light grey on blue
    constexpr uint8_t HEAD = 0x71;  // a heading: blue on light grey
    constexpr uint8_t KEYS = 0x30;  // the key line: black on cyan
    constexpr uint8_t HOT = 0x34;   // a key's name on it: red on cyan
    constexpr uint8_t BOX = 0x30;   // a definition's box and the find line's: black on cyan
    constexpr uint8_t BOXSEL = 0x1F; // the chosen match in the find line's box: white on blue
    constexpr uint8_t SHADOW = 0x08; // a box's shadow: dark grey on black
    constexpr uint8_t DIM = 0x78;   // what is behind the pick list: dark grey on light grey

    // Text typed on the USB keyboard (type_usb()) comes out exactly as written, whatever the card's Caps Lock is
    // (ooe-6502#66); a key pressed by its usage (usb_key()) is the card's to cook, with no Caps Lock on firmware 1.2.

    struct Help : Boot
    {
        uint16_t text = 0; // HELP's text surface
        int px = 320, py = 240;

        /// (2.13, oodos#95) HELP's full screen is the main screen's: typed on the USB keyboard at its shell, its
        /// prompt read there.
        Help() : Boot(card_media(HELPCARD))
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
        ooe::emu::UsbCard &usb() const
        {
            ooe::emu::UsbCard *u = rig.session().usb();
            REQUIRE(u != nullptr);
            return *u;
        }
        /// The surface layer 0 shows (the card's register $11). (OODOS 2.12, oodos#94) HELP's screen is the terminal's
        /// second screen (ESC [ ? 1049 h), the kernel's K_H_ALT ($49) or K_H_ALT2 ($4A); the card here keeps the
        /// terminal at 80 x 30.
        unsigned shown() const { return card().peek(0x11) | card().peek(0x12) << 8; }
        bool second() const { return shown() == 0x49 || shown() == 0x4A; }
        /// The screen's size: layer 0's columns and rows (its registers $1C and $1D).
        unsigned cols() const { return card().peek(0x1C); }
        unsigned rows() const { return card().peek(0x1D); }

        /// `line` typed at the prompt (the main screen's), then until HELP holds the screen and row 0 holds `row0`; how long it
        /// took said.
        void start(const std::string &line, const std::string &row0)
        {
            const unsigned long t = now();
            command(*this, line);
            REQUIRE(wait([&] { return second(); }, 15000));
            text = static_cast<uint16_t>(shown());
            REQUIRE(row_has(0, row0, 15000));
            took((line + " typed to its first screen").c_str(), t);
            still();
        }

        /// Until HELP's screen is whole: HELP's screen copied to the card a part at a time, a check made mid-copy
        /// would see the screen before. (oodos#207) The copy done when HELP waits for its next key (calm()), not when
        /// two reads 50 ms apart happen to agree.
        void still() { REQUIRE(calm()); }

        uint16_t cell(unsigned x, unsigned y) const
        {
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, (y * cols() + x) * 2, 2);
            REQUIRE(b.size() == 2);
            return static_cast<uint16_t>(b[0] | b[1] << 8);
        }
        /// Row y's characters, as text (outside $20-$7E as '.').
        std::string row(unsigned y) const
        {
            const unsigned c = cols();
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, y * c * 2, c * 2);
            REQUIRE(b.size() == c * 2);
            std::string s;
            for (unsigned x = 0; x < c; ++x)
                s += (b[2 * x] >= 0x20 && b[2 * x] < 0x7F) ? static_cast<char>(b[2 * x]) : '.';
            return s;
        }
        void dump() const
        {
            for (unsigned y = 0; y < rows(); ++y)
                std::printf("  %2u |%s|\n", y, row(y).c_str());
        }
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
        /// Row y holds `s` (from column x, if given), within `limit_ms`; the screen said if it never does.
        bool row_has(unsigned y, const std::string &s, unsigned limit_ms = 5000, int x = -1)
        {
            const bool got = wait([&] {
                const size_t at = row(y).find(s);
                return x < 0 ? at != std::string::npos : at == static_cast<size_t>(x);
            }, limit_ms);
            if (!got)
            {
                std::printf("  row %u never held \"%s\"%s:\n", y, s.c_str(), x < 0 ? "" : " there");
                dump();
            }
            return got;
        }
        /// The first row from `from` that holds `s` (REQUIREd).
        unsigned find(const std::string &s, unsigned from = 0, unsigned limit_ms = 5000)
        {
            unsigned y = 0;
            const bool got = wait([&] {
                for (y = from; y < rows(); ++y)
                    if (row(y).find(s) != std::string::npos)
                        return true;
                return false;
            }, limit_ms);
            if (!got)
            {
                std::printf("  no row held \"%s\":\n", s.c_str());
                dump();
            }
            REQUIRE(got);
            return y;
        }
        unsigned col(unsigned y, const std::string &s) const
        {
            const size_t at = row(y).find(s);
            if (at == std::string::npos)
                dump();
            REQUIRE(at != std::string::npos);
            return static_cast<unsigned>(at);
        }
        /// Cells x0 to x1 of row y all have attribute `a`.
        bool attr(unsigned x0, unsigned x1, unsigned y, uint8_t a) const
        {
            for (unsigned x = x0; x <= x1; ++x)
            {
                const uint8_t got = static_cast<uint8_t>(cell(x, y) >> 8);
                if (got != a)
                {
                    std::printf("  cell (%u, %u)'s attribute is %02X, not %02X\n", x, y, got, a);
                    return false;
                }
            }
            return true;
        }
        bool attr(unsigned x, unsigned y, uint8_t a) const { return attr(x, x, y, a); }
        bool ch(unsigned x, unsigned y, uint8_t c) const
        {
            const uint8_t got = static_cast<uint8_t>(cell(x, y));
            if (got != c)
                std::printf("  cell (%u, %u) holds %02X, not %02X\n", x, y, got, c);
            return got == c;
        }

        /// (oodos#207) Until what the keyboard and the mouse sent has been read and acted on: the USB card holding
        /// nothing back (keys, button states, an interrupt not yet taken) and the machine quiet (kernel_rig.h's
        /// quiet(): HELP waiting for its next event). In place of a fixed time after each key.
        bool calm(unsigned limit_ms = 15000)
        {
            ooe::emu::UsbCard &u = usb();
            if (run_until(*this, [&] { return !u.queued() && !u.buttons_queued() && !u.irq() && quiet(rig); }, limit_ms))
                return true;
            std::printf("  the machine not quiet in %u ms\n", limit_ms);
            return false;
        }
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
            REQUIRE(calm());
        }
        void with(uint8_t mod, uint8_t usage)
        {
            REQUIRE(rig.usb_key(mod, true));
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
            REQUIRE(rig.usb_key(mod, false));
            REQUIRE(calm());
        }
        void alt(uint8_t usage) { with(U_LALT, usage); }
        void type(const std::string &t)
        {
            REQUIRE(rig.type_usb(t));
            REQUIRE(calm());
        }
        /// The mouse to cell (x, y), a little at a time; a click there.
        void to(unsigned x, unsigned y)
        {
            const int nx = static_cast<int>(x * 8 + 4), ny = static_cast<int>(y * 16 + 8);
            while (px != nx || py != ny)
            {
                const int dx = nx - px, dy = ny - py;
                px += dx > 40 ? 40 : dx < -40 ? -40 : dx;
                py += dy > 40 ? 40 : dy < -40 ? -40 : dy;
                usb().mouse_to(px, py);
                rig.run_for(ms(20)); // (a hand's pace along the path)
            }
            REQUIRE(calm());
        }
        void click(unsigned x, unsigned y)
        {
            to(x, y);
            usb().mouse_buttons(1);
            REQUIRE(calm());
            usb().mouse_buttons(0);
            REQUIRE(calm());
        }

        /// Esc: HELP ends, the prompt comes on COM1 and the console shows again (the kernel's surface on layer 0).
        void leave()
        {
            key(U_ESC);
            REQUIRE(prompt(*this));
            REQUIRE(wait([&] { return !second(); }));
        }

        /// The pages of RAM the kernel's allocator has given out (its m_used), in bytes.
        unsigned long used() const
        {
            const auto a = rig.label_long("m_used");
            REQUIRE(a.has_value());
            return (rig.peek_physical(*a) | rig.peek_physical(*a + 1) << 8) * 256ul;
        }
        /// `k` pressed, then until row 0 holds `s`; how long that took said, as `what`.
        void timed(uint8_t k, const std::string &s, const char *what)
        {
            const unsigned long t = now();
            key(k);
            REQUIRE(row_has(0, s));
            took(what, t);
            still();
        }

        unsigned long now() const { return static_cast<unsigned long>(rig.cycles() * 1000 / rig.cpu_hz()); }
        void took(const char *what, unsigned long since) const
        {
            std::printf("  %s: %lu ms of the machine's\n", what, now() - since);
        }
    };
} // namespace

// The screens' characters (code page 437) the checks name.
constexpr uint8_t C_ARROW = 0x10, C_BACK = 0x11, C_UPARR = 0x1E, C_DNARR = 0x1F, C_SHADE = 0xB0, C_THUMB = 0xDB;

// HELP alone: the index (index-panes, A). The books on the left, the system's chosen, its pages on the right: Topics,
// then the commands in columns, the note; the jump line; the key line. Down chooses another book, and the right pane
// follows; Tab and a word typed jump to a page; Enter opens it; Back comes to the index again; Esc leaves HELP and the
// console is as it was, the memory HELP took given back. Guards the index not drawn, a pane not following, or the
// screen not given back.
TEST(help_alone_opens_the_index_two_panes_the_books_and_the_chosen_ones_pages)
{
    Help m;
    const unsigned long before = m.used();
    m.start("HELP", "HELP");
    REQUIRE(m.row_has(0, "3 books"));
    CHECK(m.row_has(0, " HELP  .  Index", 5000, 0));
    CHECK(m.ch(7, 0, C_ARROW));
    CHECK(m.attr(0, 79, 0, ROW0));
    CHECK(m.col(0, "3 books") == 72); // (its right end at column 78)
    // The left pane: its frame titled Books; the books two rows apart, the system's first and chosen; then a line,
    // Words A to Z and Using help.
    CHECK(m.row_has(1, " Books ", 5000, 7));
    CHECK(m.row_has(3, "OODOS  the system", 5000, 2));
    CHECK(m.attr(1, 20, 3, SEL));
    const unsigned basic = m.find("BASIC  the IDE"), edit = m.find("EDIT   the editor");
    CHECK(basic == 5 || basic == 7);
    CHECK(edit == 5 || edit == 7);
    CHECK(m.attr(2, 6, 5, LINK));
    CHECK(m.ch(5, 10, 0xC4));
    CHECK(m.row_has(11, "Words A to Z", 5000, 2));
    CHECK(m.row_has(13, "Using help", 5000, 2));
    // The right pane: the system's book, Topics, its commands in columns, the note, the jump line.
    CHECK(m.row_has(1, " OODOS: the system's book "));
    CHECK(m.row_has(2, "Topics", 5000, 24));
    CHECK(m.attr(24, 29, 2, HEAD));
    CHECK(m.row_has(3, "The card", 5000, 25)); // (oodos#45: no Contents among the system's topics; the pane is it)
    for (unsigned y = 2; y < 28; ++y)
        CHECK(m.row(y).find("Contents") == std::string::npos);
    unsigned cmds = 3; // (the heading, at column 24; a topic of that name is at 25)
    REQUIRE(m.wait([&] {
        for (cmds = 3; cmds < 28; ++cmds)
            if (m.row(cmds).compare(24, 9, "Commands ") == 0)
                return true;
        return false;
    }));
    CHECK(m.attr(24, 31, cmds, HEAD));
    const unsigned dir = m.find(" DIR ", cmds);
    CHECK(m.attr(m.col(dir, " DIR ") + 1, m.col(dir, " DIR ") + 3, dir, LINK));
    CHECK(m.row_has(cmds + 1, "BUFFER", 5000, 25));
    m.find("Made from the User's Guide, chapters 1-4.", cmds);
    // A title longer than its column, cut with "..." at the column's edge, clear of the frame.
    const unsigned add = m.find("Adding commands and vol...");
    CHECK(m.col(add, "Adding commands and vol...") == 52);
    CHECK(m.ch(78, add, ' '));
    m.find("Type a word to jump: ", cmds);
    // The key line: black on cyan, each key in red.
    CHECK(m.row_has(29, "Tab Pane"));
    CHECK(m.attr(m.col(29, "Tab"), m.col(29, "Tab") + 2, 29, HOT));
    CHECK(m.attr(m.col(29, "Pane"), m.col(29, "Pane") + 3, 29, KEYS));
    std::printf("  memory in use while HELP shows its index: %lu bytes more than at the prompt\n", m.used() - before);

    // Down: the next book chosen, the right pane its pages.
    m.key(U_DOWN);
    CHECK(m.row_has(1, basic == 5 ? " BASIC: the IDE's book " : " EDIT: the editor's book "));
    m.still();
    CHECK(m.attr(1, 20, 5, SEL));
    CHECK(m.attr(2, 6, 3, LINK));
    // (Basic's pane: no row runs into the frame; a long title ends "..." with a cell to spare)
    CHECK(m.wait([&] {
        for (unsigned y = 2; y < 28; ++y)
            if (m.row(y)[78] != ' ')
                return false;
        return true;
    }));
    m.key(U_DOWN);
    CHECK(m.row_has(1, basic == 5 ? " EDIT: the editor's book " : " BASIC: the IDE's book "));
    m.key(U_DOWN);
    CHECK(m.row_has(1, " Words A to Z "));
    m.find("BASIC", 2); // (each word with its book)
    m.key(U_HOME);      // (back to the first book's row: Up, as many as it takes)
    for (int i = 0; i < 3; ++i)
        m.key(U_UP);
    REQUIRE(m.row_has(1, " OODOS: the system's book "));

    // Tab to the right pane, a word typed: the first page it starts, chosen; Enter opens it.
    m.key(U_TAB);
    m.type("DI");
    CHECK(m.row_has(m.find("Type a word to jump: "), "Type a word to jump: DI"));
    m.still();
    CHECK(m.attr(m.col(dir, " DIR ") + 1, m.col(dir, " DIR ") + 3, dir, SEL));
    m.timed(U_ENTER, "OODOS", "Enter to DIR's page");
    CHECK(m.row_has(0, "DIR"));
    CHECK(m.row_has(1, "DIR: a folder's entries"));
    // Back: the index again, as it was.
    m.key(U_BS);
    CHECK(m.row_has(0, "Index"));
    m.still();
    CHECK(m.attr(m.col(dir, " DIR ") + 1, m.col(dir, " DIR ") + 3, dir, SEL));

    // Esc: the prompt, the console's surface shown, and HELP's memory given back.
    m.leave();
    CHECK(m.rig.screen_text().find(PROMPT) != std::string::npos);
    REQUIRE(m.calm());
    CHECK(m.used() == before);
    // (For the measurements: the same program as text, to a file, from the line typed to the prompt again.)
    const unsigned long t = m.now();
    command(m, "HELP -T DIR > D.TXT");
    REQUIRE(prompt(m));
    m.took("HELP -T DIR > D.TXT typed to the prompt again", t);
}

// HELP DIR: straight to its page (page-a), row 0 its book and title and how far it is scrolled, the title and the
// headings in the heading colour, the text black on grey, the scroll bar; End to its end (page-end); a link chosen by
// Tab, followed by Enter, Back to the same place; F1's page, Using help; the mouse on a link and on the bar.
TEST(help_dir_opens_its_page_which_scrolls_and_follows_its_links_and_comes_back)
{
    Help m;
    m.start("HELP DIR", "DIR");
    CHECK(m.row_has(0, " HELP  .  OODOS  .  DIR", 5000, 0));
    CHECK(m.ch(7, 0, C_ARROW));
    CHECK(m.ch(17, 0, C_ARROW));
    CHECK(m.attr(0, 79, 0, ROW0));
    REQUIRE(m.row_has(0, "lines 1-28 of "));
    const std::string r0 = m.row(0);
    const unsigned n = static_cast<unsigned>(std::stoul(r0.substr(r0.find(" of ") + 4)));
    CHECK(n > 28);
    CHECK(r0.find(" of " + std::to_string(n)) + 4 + std::to_string(n).size() == 79); // (its right end at column 78)
    CHECK(m.row_has(1, "DIR: a folder's entries", 5000, 1));
    CHECK(m.attr(1, 23, 1, HEAD));
    CHECK(m.row_has(3, "Forms", 5000, 1));
    CHECK(m.attr(1, 5, 3, HEAD));
    CHECK(m.attr(1, 40, 4, PAGE));
    CHECK(m.ch(79, 1, C_UPARR));
    CHECK(m.ch(79, 2, C_THUMB));
    CHECK(m.ch(79, 3, C_SHADE));
    CHECK(m.ch(79, 28, C_DNARR));
    CHECK(m.row_has(29, "Tab Link"));
    CHECK(m.row_has(29, "Bksp Back"));
    CHECK(m.attr(1, 3, 29, HOT));

    // Down a line, then End: its last 28 lines, the thumb at the bar's foot; Home again.
    m.key(U_DOWN);
    CHECK(m.row_has(0, "lines 2-29 of "));
    m.key(U_END);
    CHECK(m.row_has(0, "lines " + std::to_string(n - 27) + "-" + std::to_string(n) + " of " + std::to_string(n)));
    m.still(); // (row 0 drawn first: the bar's thumb comes later in the same copy)
    CHECK(m.ch(79, 27, C_THUMB));
    m.find("Examples");
    m.key(U_PGUP);
    m.key(U_HOME);
    CHECK(m.row_has(0, "lines 1-28 of "));

    // Tab: the first link, chosen (in sight); Enter follows it; Back returns, scrolled as it was.
    m.key(U_TAB);
    unsigned y = 0, x = 0;
    REQUIRE(m.wait([&] {
        for (y = 1; y <= 28; ++y)
            for (x = 1; x < 79; ++x)
                if ((m.cell(x, y) >> 8) == SEL)
                    return true;
        return false;
    }));
    const std::string top = m.row(0);
    std::string word;
    for (unsigned i = x; i < 79 && (m.cell(i, y) >> 8) == SEL; ++i)
        word += static_cast<char>(m.cell(i, y) & 0xFF);
    std::printf("  the first link: \"%s\", row %u\n", word.c_str(), y);
    m.timed(U_ENTER, "OODOS", "Enter to a link's page");
    REQUIRE(m.wait([&] { return m.row(0) != top; }));
    m.alt(U_B);
    REQUIRE(m.wait([&] { return m.row(0) == top; })); // (Back drawn: then the copy to the card finished)
    m.still();
    CHECK(m.row_has(0, top.substr(0, 30)));
    CHECK(m.row(0) == top);
    CHECK(m.attr(x, y, SEL)); // (the link still chosen)

    // The mouse: the bar's down arrow scrolls a line; a click on the link follows it, a click on Back's ... Backspace.
    m.click(79, 28);
    CHECK(m.row_has(0, "lines 2-29 of "));
    m.click(x, y - 1);
    REQUIRE(m.wait([&] { return m.row(0).find(" DIR ") == std::string::npos; }));
    m.key(U_BS);
    CHECK(m.row_has(0, "DIR"));

    // F1: Using help, from the system's book; Back.
    m.key(U_F1);
    CHECK(m.row_has(0, "Using help"));
    CHECK(m.row_has(1, "Using help", 5000, 1));
    m.key(U_BS);
    CHECK(m.row_has(0, " DIR "));
    m.leave();
}

// (oodos#45) The system's contents, its first page, laid out as the index's pane: row 0 names it Contents, and the
// page has no title row; Topics, then each chapter, its topics two columns of links by their short titles; then
// Commands, every command's name in four columns, as text, not links. One screen. Tab chooses the first topic, Enter
// opens it, Back returns; I is the index. Guards a command a link again (the page's 50) or the layout lost.
TEST(the_systems_contents_lists_the_topics_as_links_and_the_commands_as_names_on_one_screen)
{
    Help m;
    m.start("HELP OODOS/CONTENTS", "Contents");
    CHECK(m.row_has(0, " HELP  .  OODOS  .  Contents", 5000, 0));
    CHECK(m.row(0).find("lines ") == std::string::npos); // (one screen: no scrolling)
    CHECK(m.row_has(1, "Topics", 5000, 1));
    CHECK(m.attr(1, 6, 1, HEAD));
    CHECK(m.row_has(2, "1. Starting", 5000, 3));
    CHECK(m.attr(3, 13, 2, HEAD));
    CHECK(m.row_has(3, "The card", 5000, 6));
    CHECK(m.attr(6, 13, 3, LINK));
    const unsigned jobs = m.find("     Jobs ");
    CHECK(m.row_has(jobs, "Jobs", 5000, 6));
    CHECK(m.attr(6, 9, jobs, LINK));
    CHECK(m.attr(10, 41, jobs, PAGE));
    CHECK(m.row_has(jobs, "Errors", 5000, 42));
    CHECK(m.attr(42, 47, jobs, LINK));
    const unsigned c3 = m.find("3. Commands");
    CHECK(m.attr(3, 5, c3, HEAD));
    CHECK(m.attr(6, 13, c3, LINK));
    const unsigned cmds = m.find("Commands (HELP name shows one)", c3 + 1);
    CHECK(m.row_has(cmds, "Commands (HELP name shows one)", 5000, 1));
    CHECK(m.attr(1, 30, cmds, HEAD));
    CHECK(m.row_has(cmds + 1, "BUFFER", 5000, 3));
    CHECK(m.attr(1, 78, cmds + 1, PAGE));
    const unsigned dir = m.find(" DIR ", cmds);
    CHECK(m.attr(1, 78, dir, PAGE));
    // Tab: The card chosen; Enter opens it; Back: the contents again.
    m.key(U_TAB);
    CHECK(m.wait([&] { return (m.cell(6, 3) >> 8) == SEL && (m.cell(13, 3) >> 8) == SEL; }));
    m.timed(U_ENTER, "The card", "Enter to The card");
    m.key(U_BS);
    CHECK(m.row_has(0, "Contents"));
    m.still();
    CHECK(m.row_has(1, "Topics", 5000, 1));
    m.key(U_I);
    CHECK(m.row_has(0, "Index"));
    m.leave();
}

// HELP DELETE: the word is in two books, so the pick list (pick), the system's book first; Down and Enter open Basic's
// page; Alt+N and Alt+P go along Basic's chain of keywords, row 0 naming them; Back goes back through them and to the
// list. HELP BASIC/DELETE never asks.
TEST(a_word_in_two_books_gives_the_pick_list_the_systems_first_and_basic_s_pages_chain)
{
    Help m;
    m.start("HELP DELETE", "DELETE");
    CHECK(m.row_has(0, " HELP  .  DELETE", 5000, 0));
    CHECK(m.row_has(0, "2 pages match"));
    CHECK(m.col(0, "2 pages match") == 66);
    CHECK(m.ch(0, 1, C_SHADE));
    CHECK(m.attr(0, 1, DIM));
    const unsigned top = m.find("DELETE is in 2 books");
    CHECK(m.ch(10, top, 0xDA));
    CHECK(m.ch(69, top, 0xBF));
    const unsigned first = m.find("DELETE     OODOS", top);
    CHECK(m.col(first, "DELETE     OODOS") == 12);
    CHECK(m.row_has(first, "delete a file, a folder or a pattern's", 5000, 31));
    CHECK(m.attr(11, 68, first, SEL));
    const unsigned second = m.find("DELETE     BASIC", first + 1);
    CHECK(m.row_has(second, "DELETE statement", 5000, 31));
    CHECK(m.attr(11, 68, second, PAGE));
    m.find("Enter: open", second);
    CHECK(m.attr(70, 71, top + 1, SHADOW));
    CHECK(m.row_has(29, "Choose"));

    m.key(U_DOWN);
    CHECK(m.wait([&] { return (m.cell(20, second) >> 8) == SEL; }));
    m.timed(U_ENTER, "BASIC", "Enter to Basic's DELETE");
    CHECK(m.row_has(0, " HELP  .  BASIC  .  DELETE", 5000, 0));
    CHECK(m.row_has(1, "DELETE statement"));
    // Basic's keywords are a chain: Prev and Next named on row 0 (the left arrow before, the right after).
    CHECK(m.ch(78, 0, C_ARROW));
    CHECK(m.wait([&] {
        for (unsigned x = 40; x < 78; ++x)
            if ((m.cell(x, 0) & 0xFF) == C_BACK)
                return true;
        return false;
    }));
    m.alt(U_N);
    REQUIRE(m.wait([&] { return m.row(1).find("DELETE statement") == std::string::npos; }));
    CHECK(m.row_has(0, " HELP  .  BASIC  .  ", 5000, 0));
    const std::string next = m.row(0);
    m.alt(U_P);
    CHECK(m.row_has(1, "DELETE statement"));
    m.key(U_BS);
    CHECK(m.row_has(0, next.substr(0, 30)));
    m.key(U_BS);
    CHECK(m.row_has(1, "DELETE statement"));
    m.key(U_BS);
    CHECK(m.row_has(0, "2 pages match"));
    m.leave();

    // book/word: straight there.
    m.start("HELP BASIC/DELETE", "BASIC");
    CHECK(m.row_has(1, "DELETE statement"));
    m.leave();
}

// The find line (find-live, A): / on a page, then a word; the matches, words and titles, listed as it is typed, in a box
// at the foot; Down chooses, Enter opens; Esc leaves the page as it was.
TEST(the_find_line_lists_the_matches_as_a_word_is_typed_and_opens_one)
{
    Help m;
    m.start("HELP DIR", "DIR");
    m.key(U_SLASH);
    CHECK(m.row_has(29, "Find:", 5000, 1));
    CHECK(m.attr(1, 5, 29, HOT));
    CHECK(m.row_has(29, "Enter Go   Esc Cancel"));
    unsigned long t = m.now();
    REQUIRE(m.rig.type_usb("D"));
    REQUIRE(m.row_has(20, " matches ", 15000));
    m.took("D typed to its matches listed", t);
    t = m.now();
    REQUIRE(m.rig.type_usb("E"));
    REQUIRE(m.row_has(29, "Find: DE", 15000, 1));
    REQUIRE(m.wait([&] { return m.row(21).find("DATA ") == std::string::npos; }, 15000));
    m.took("E typed to the matches for DE", t);
    m.type("LE");
    CHECK(m.row_has(29, "Find: DELE", 15000, 1));
    CHECK(m.row_has(20, " 2 matches ", 15000));
    m.still();
    CHECK(m.ch(0, 20, 0xDA));
    CHECK(m.ch(44, 20, 0xBF));
    CHECK(m.ch(0, 28, 0xC0));
    CHECK(m.row_has(21, "DELETE   OODOS  ", 5000, 2));
    CHECK(m.attr(1, 43, 21, BOXSEL));
    m.find("DELETE   BASIC  ", 21);
    // Esc: the page as it was.
    m.key(U_ESC);
    CHECK(m.row_has(29, "Tab Link"));
    REQUIRE(m.wait([&] { return m.row(20).find(" matches ") == std::string::npos; }));
    CHECK(m.row_has(0, " DIR "));
    // Again, Down to Basic's, Enter.
    m.key(U_SLASH);
    m.type("DELE");
    REQUIRE(m.row_has(20, " matches ", 15000));
    m.key(U_DOWN);
    CHECK(m.wait([&] { return (m.cell(3, 22) >> 8) == BOXSEL; }));
    m.key(U_ENTER);
    CHECK(m.row_has(0, " HELP  .  BASIC  .  DELETE", 5000, 0));
    CHECK(m.row_has(1, "DELETE statement"));
    m.leave();
}

// The find line's box holds a long match (oodos#58): UND matches a title of 34 characters, longer than the word's
// column, so its line is cut with "..." inside the box's width and the box's right frame stays whole on every row.
TEST(a_long_match_in_the_find_box_is_cut_inside_the_box)
{
    Help m;
    m.start("HELP DIR", "DIR");
    m.key(U_SLASH);
    REQUIRE(m.row_has(29, "Find:", 5000, 1));
    m.type("UND");
    REQUIRE(m.row_has(29, "Find: UND", 15000, 1));
    REQUIRE(m.row_has(20, " match", 15000));
    const unsigned y = m.find("Undefined user function", 21);
    m.still();
    CHECK(y <= 27);
    const std::string r = m.row(y);
    CHECK(r.compare(41, 3, "...") == 0);
    for (unsigned i = 21; i <= 27; ++i)
    {
        CHECK(m.ch(0, i, 0xB3));
        CHECK(m.ch(44, i, 0xB3));
    }
    CHECK(m.ch(44, 28, 0xD9));
    m.key(U_ESC);
    CHECK(m.row_has(29, "Tab Link"));
    m.leave();
}

// EDIT's book in the same viewer (edit-page): Copy's page (oodos#36: Copy leaves the text where it is), Prev and Next
// named short on row 0, the links to EDIT's contents and to the index at its foot; a definition's box (define); Back
// across books, to the system's.
TEST(edit_s_pages_open_like_any_other_with_their_chain_definitions_and_back_across_books)
{
    Help m;
    // From DIR's page, I, EDIT's book, its first page; Back to the index, Back to DIR's page in the system's book.
    m.start("HELP DIR", "DIR");
    m.key(U_I);
    REQUIRE(m.row_has(0, "Index"));
    for (unsigned i = 0; i < 2 && m.row(1).find(" EDIT: ") == std::string::npos; ++i)
        m.key(U_DOWN);
    REQUIRE(m.row_has(1, " EDIT: the editor's book "));
    m.key(U_TAB);
    m.timed(U_ENTER, "EDIT", "Enter to EDIT's first page, from the index");
    m.key(U_BS);
    CHECK(m.row_has(0, "Index"));
    m.key(U_BS);
    CHECK(m.row_has(0, " HELP  .  OODOS  .  DIR", 5000, 0));
    m.leave();

    m.start("HELP EDIT/ID_COPY", "EDIT");
    CHECK(m.row_has(0, " HELP  .  EDIT  .  The Copy Command", 5000, 0));
    CHECK(m.row_has(0, ". Cut   Paste .", 5000, 64));
    CHECK(m.ch(64, 0, C_BACK));
    CHECK(m.ch(16, 0, C_ARROW));
    CHECK(m.ch(78, 0, C_ARROW));
    CHECK(m.row_has(1, "The Copy Command", 5000, 1));
    m.find("puts a copy of the marked block's text on the");
    m.find("is in the document: nothing is removed.");
    const unsigned foot = m.find("EDIT's contents    All help");
    CHECK(m.attr(1, 15, foot, LINK));
    CHECK(m.attr(20, 27, foot, LINK));
    CHECK(m.attr(16, 19, foot, PAGE));
    // Alt+N: Paste; Alt+P twice: Cut; a click on row 0's Next: Copy.
    m.alt(U_N);
    CHECK(m.row_has(0, "The Paste Command"));
    m.alt(U_P);
    m.alt(U_P);
    CHECK(m.row_has(0, "The Cut Command"));
    m.still(); // (2.12: the screen sent to the terminal a part at a time)
    m.click(m.col(0, "Copy ") + 1, 0);
    CHECK(m.row_has(0, "The Copy Command"));
    // The foot's All help: the index; Back: Copy's page; EDIT's contents.
    m.click(22, foot);
    CHECK(m.row_has(0, "Index"));
    m.key(U_BS);
    CHECK(m.row_has(0, "The Copy Command"));
    m.click(3, foot);
    REQUIRE(m.wait([&] { return m.row(0).find("The Copy Command") == std::string::npos; }));
    CHECK(m.row_has(0, " HELP  .  EDIT  .  ", 5000, 0));
    m.leave();

    // A definition: its text in a box, black on cyan, titled with the link's words; any key closes it.
    m.start("HELP EDIT/ID_INSERT", "EDIT");
    m.key(U_TAB);
    m.key(U_ENTER);
    const unsigned box = m.find("A toggle command is one that is");
    m.still();
    const unsigned x = m.col(box, "A toggle command");
    CHECK(m.attr(x, x + 10, box, BOX));
    CHECK(m.row_has(box - 1, " toggle "));
    CHECK(m.attr(x - 2, x - 2, box, BOX));
    CHECK(m.ch(x - 2, box, 0xB3));
    m.find("Any key: back", box);
    m.key(U_DOWN);
    REQUIRE(m.wait([&] { return m.row(box).find("A toggle command") == std::string::npos; }));
    CHECK(m.row_has(1, "The Insert Toggle"));
    m.leave();
}

// (OODOS 2.12, oodos#94; the owner's "EDIT's smallest size is 80 x 30" and "HELP reflows paragraphs to the width,
// tables and code as written", 2026-12-17) EDIT and HELP fill the terminal at 80 x 30 and at a smaller font's size,
// Gohufont 6x11's 106 x 43, and EDIT follows a change of font made while it runs. Guards a screen drawn at 80 x 30
// whatever the terminal's size, the windows not laid out again when it changes, and HELP's text left at its book's 70
// columns, or a table's rows run together, on a wider screen.
TEST(edit_and_help_fill_the_terminal_at_its_size_and_follow_a_change_of_font)
{
    Help m;
    // The font list in EDIT's Options, Display, the entry starting with `letter` (unshifted: lower case) chosen,
    // or the first (the console's) with Home; OK.
    auto font = [&](uint8_t letter) {
        m.alt(U_O);
        m.find("Save options", 2);
        m.key(U_D);
        m.find("Font:", 2);
        m.alt(U_F);
        if (letter)
            m.key(letter);
        else
            m.key(U_HOME);
        m.key(U_ENTER);
    };
    // EDIT at 80 x 30: the menu bar on row 1, the status line on the last row.
    command(m, "EDIT NEW.TXT"); // (a file not there yet: its window, maximized, titled NEW.TXT)
    REQUIRE(m.wait([&] { return m.second(); }, 15000));
    m.text = static_cast<uint16_t>(m.shown());
    REQUIRE(m.row_has(0, "Edit 1.0", 15000));
    CHECK(m.cols() == 80);
    CHECK(m.rows() == 30);
    CHECK(m.row_has(29, "F1=Help"));
    REQUIRE(m.row_has(2, "NEW.TXT", 15000));
    m.still();
    const unsigned title80 = m.col(2, "NEW.TXT");

    // Gohufont 6x11 chosen: the terminal 106 x 43, and EDIT laid out again on it, its maximized window too (its title
    // centred on the wider row) and the status line on the new last row, its clock at the right.
    font(U_G);
    REQUIRE(m.wait([&] { return m.cols() == 106 && m.rows() == 43 && m.second(); }));
    m.text = static_cast<uint16_t>(m.shown());
    CHECK(m.row_has(0, "Edit 1.0"));
    CHECK(m.row_has(42, "F1=Help"));
    REQUIRE(m.row_has(2, "NEW.TXT"));
    m.still();
    const std::string foot = m.row(42);
    const size_t clock = foot.find_last_of('m');
    CHECK(clock != std::string::npos && clock >= 100);
    CHECK(m.col(2, "NEW.TXT") > title80 + 8);
    // The console's entry again: 80 x 30, laid out again.
    font(0);
    REQUIRE(m.wait([&] { return m.cols() == 80 && m.rows() == 30 && m.second(); }));
    m.text = static_cast<uint16_t>(m.shown());
    CHECK(m.row_has(29, "F1=Help"));
    REQUIRE(m.row_has(2, "NEW.TXT"));
    m.still();
    CHECK(m.col(2, "NEW.TXT") == title80);
    m.alt(U_X);
    REQUIRE(prompt(m));

    // HELP at 106 x 43 (FONT at the prompt): the keys on the last row; DIR's paragraphs filled past the 80th column,
    // its table's rows as written, each on its own row.
    command(m, "FONT Gohufont 6x11");
    REQUIRE(prompt(m));
    m.start("HELP DIR", "DIR");
    CHECK(m.cols() == 106);
    CHECK(m.rows() == 43);
    CHECK(m.row_has(42, "Tab Link"));
    size_t widest = 0;
    for (unsigned y = 1; y < 42; ++y)
    {
        const size_t r = m.row(y).substr(0, 104).find_last_not_of(' ');
        widest = r != std::string::npos && r > widest ? r : widest;
    }
    CHECK(widest >= 80);
    const unsigned on = m.find("-O:N    sorted by name");
    CHECK(m.row(on).find("-O:N") == 3);
    CHECK(m.row(on).substr(m.col(on, "by name") + 7, 104 - m.col(on, "by name") - 7).find_first_not_of(' ') ==
          std::string::npos);
    CHECK(m.row(on + 1).find("-O:S") == 3);
    m.leave();
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
