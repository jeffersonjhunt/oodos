/**
 * @file test_oo2_dflat.cpp
 * @brief D-Flat on the OO-2 (hw/future/dflat.md): DFDEMO.816 and DFEDIT.816, D-Flat's demos, run from the shell,
 * keys typed on the USB keyboard and the mouse moved and clicked, and the screen's cells checked at each step: a few
 * characters and attributes in known places, not the whole screen. Then the demo ends and the console is back. DFEDIT's
 * Open and Save As dialogs move between folders and volumes, and the file it saved is read back from the card by oofs.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is dflatcard.img: the shell, DFDEMO.816 and DFEDIT.816 in SYSTEM:/System/Commands, SYSTEM:/Docs/hello.txt
 * and SYSTEM:/Docs/Notes/inner.txt, and WORK.OOF in the FAT root, a volume with away.txt. Each demo says
 * "NAME: at text=N" on COM1 once its screen is up (the console being COM1's alone while it holds the display): N is
 * its text surface, the card's handle, whose bytes are the cells (a character, then an attribute, 80 a row), read by
 * the test API.
 */

#include "kernel_rig.h"

#include "fs_rig.h"
#include "usb_card.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string DFCARD = OODOS_DFCARD, OOFS = OODOS_OOFS, SCRATCH = OODOS_SCRATCH;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr unsigned KERNEL_HANDLES = 3; // the console's palette, font and text
    constexpr uint16_t K_H_FONT = 0x41, K_H_TEXT = 0x42;
    constexpr unsigned COLS = 80, W = 640;
    // USB HID usages
    constexpr uint8_t U_A = 0x04, U_D = 0x07, U_F = 0x09, U_H = 0x0B, U_N = 0x11, U_O = 0x12, U_R = 0x15, U_S = 0x16,
                      U_V = 0x19, U_W = 0x1A, U_X = 0x1B, U_ENTER = 0x28, U_ESC = 0x29, U_BS = 0x2A, U_TAB = 0x2B,
                      U_END = 0x4D, U_LCTRL = 0xE0, U_LALT = 0xE2;

    // D-Flat's colours (config.c's): attribute = foreground | background << 4.
    constexpr uint8_t APPL = 0x17;     // the application window: light grey on blue
    constexpr uint8_t MENUBAR = 0x70;  // black on light grey
    constexpr uint8_t POPDOWN = 0x30;  // black on cyan
    constexpr uint8_t SELECTED = 0x70; // a pop-down's selection: black on light grey
    constexpr uint8_t DIALOG = 0x17;   // light grey on blue
    constexpr uint8_t APPLCHAR = 0xB0; // the application window's texture

    /// `text` as typed on the USB keyboard to come out as written: Caps Lock is on from power-up, so each letter's
    /// case is swapped.
    std::string keys(std::string text)
    {
        for (char &c : text)
            if (c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 32);
            else if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + 32);
        return text;
    }

    struct Demo : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media; // the card, its bytes the test's to read
        uint16_t text = 0;                            // the demo's text surface

        Demo() : Demo(card_media(DFCARD)) {}
        explicit Demo(std::shared_ptr<ooe::emu::MemoryMedia> m) : Boot(m), media(std::move(m))
        {
            REQUIRE(prompt(*this));
        }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }

        /// A demo typed at the prompt (DFDEMO, DFEDIT), and its line "name: at text=N" waited for.
        void start(const std::string &line = "DFDEMO", const std::string &name = "dfdemo")
        {
            const unsigned long t = now();
            const std::string at_text = name + ": at text=";
            command(*this, line);
            REQUIRE(until(at_text));
            took((line + " typed to its screen up").c_str(), t);
            REQUIRE(until("\r\n"));
            const size_t at = out.find(at_text);
            text = static_cast<uint16_t>(std::stoul(out.substr(at + at_text.size())));
            CHECK(text >= 0x0100 && text <= 0x011F);
        }

        /// A program that says nothing of its screen (EDIT) typed at the prompt: its text surface is the one layer 0
        /// shows once it holds the display (the layer's map, the card's register $11).
        void start_shown(const std::string &line)
        {
            const unsigned long t = now();
            command(*this, line);
            const bool shown = wait([&] {
                const unsigned h = card().peek(0x11) | card().peek(0x12) << 8;
                return h >= 0x0100 && h <= 0x011F; // a program's surface (the kernel's are $4x; 0 while it sets up)
            }, 15000);
            REQUIRE(shown);
            took((line + " typed to its screen up").c_str(), t);
            text = static_cast<uint16_t>(card().peek(0x11) | card().peek(0x12) << 8);
            CHECK(text >= 0x0100 && text <= 0x011F);
        }

        /// The cell at (x, y): its character low, its attribute high.
        uint16_t cell(unsigned x, unsigned y) const
        {
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, (y * COLS + x) * 2, 2);
            REQUIRE(b.size() == 2);
            return static_cast<uint16_t>(b[0] | b[1] << 8);
        }
        /// Row y's characters, as text (outside $20-$7E as '.').
        std::string row(unsigned y) const
        {
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, y * COLS * 2, COLS * 2);
            REQUIRE(b.size() == COLS * 2);
            std::string s;
            for (unsigned x = 0; x < COLS; ++x)
                s += (b[2 * x] >= 0x20 && b[2 * x] < 0x7F) ? static_cast<char>(b[2 * x]) : '.';
            return s;
        }
        void dump() const
        {
            for (unsigned y = 0; y < 30; ++y)
                std::printf("  %2u |%s|\n", y, row(y).c_str());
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
        /// Row y holds `s`, within `limit_ms`; the screen said if it never does.
        bool row_has(unsigned y, const std::string &s, unsigned limit_ms = 5000)
        {
            const bool got = wait([&] { return row(y).find(s) != std::string::npos; }, limit_ms);
            if (!got)
            {
                std::printf("  row %u never held \"%s\":\n", y, s.c_str());
                dump();
            }
            return got;
        }
        /// Row y no longer holds `s`.
        bool row_lacks(unsigned y, const std::string &s, unsigned limit_ms = 5000)
        {
            const bool got = wait([&] { return row(y).find(s) == std::string::npos; }, limit_ms);
            if (!got)
            {
                std::printf("  row %u still holds \"%s\":\n", y, s.c_str());
                dump();
            }
            return got;
        }
        /// The first row from `from` that holds `s`, within `limit_ms` (REQUIREd: the screen said if none does).
        unsigned find(const std::string &s, unsigned from = 0, unsigned limit_ms = 5000)
        {
            unsigned y = 0;
            const bool got = wait([&] {
                for (y = from; y < 30; ++y)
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
        /// No row from `from` holds `s` any more.
        bool gone(const std::string &s, unsigned from = 0, unsigned limit_ms = 5000)
        {
            const bool got = wait([&] {
                for (unsigned y = from; y < 30; ++y)
                    if (row(y).find(s) != std::string::npos)
                        return false;
                return true;
            }, limit_ms);
            if (!got)
            {
                std::printf("  a row still holds \"%s\":\n", s.c_str());
                dump();
            }
            return got;
        }
        /// The column of `s` in row y (REQUIREd there).
        unsigned col(unsigned y, const std::string &s) const
        {
            const size_t at = row(y).find(s);
            if (at == std::string::npos)
                dump();
            REQUIRE(at != std::string::npos);
            return static_cast<unsigned>(at);
        }
        bool attr(unsigned x, unsigned y, uint8_t a) const
        {
            const uint8_t got = static_cast<uint8_t>(cell(x, y) >> 8);
            if (got != a)
                std::printf("  cell (%u, %u)'s attribute is %02X, not %02X\n", x, y, got, a);
            return got == a;
        }

        /// A key on the USB keyboard, pressed and let go.
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            rig.run_for(ms(30));
            REQUIRE(rig.usb_key(usage, false));
            rig.run_for(ms(30));
        }
        /// A modifier held with a key.
        void with(uint8_t mod, uint8_t usage)
        {
            REQUIRE(rig.usb_key(mod, true));
            rig.run_for(ms(30));
            key(usage);
            REQUIRE(rig.usb_key(mod, false));
            rig.run_for(ms(30));
        }
        void alt(uint8_t usage) { with(U_LALT, usage); }
        /// Text typed on the USB keyboard, as written.
        void type(const std::string &t)
        {
            REQUIRE(rig.type_usb(keys(t)));
            rig.run_for(ms(100));
        }
        /// A dialog's name field emptied (End, then Backspace enough) and `name` typed in it, then Enter.
        void name(const std::string &n)
        {
            key(U_END);
            for (int i = 0; i < 24; ++i)
                key(U_BS);
            type(n + "\r");
        }

        /// A file's bytes on the card's SYSTEM volume (path from its root): SYSTEM.OOF taken from the card's FAT root
        /// as the OO-2 left it, and the file copied out of it by oofs.
        std::vector<uint8_t> system_file(const std::string &path) const
        {
            const std::vector<uint8_t> oof = fat_file(media->bytes(), "SYSTEM.OOF");
            std::system(("mkdir -p '" + SCRATCH + "'").c_str());
            const std::string img = SCRATCH + "/SYSTEM.OOF", got = SCRATCH + "/got";
            {
                std::ofstream f(img, std::ios::binary);
                f.write(reinterpret_cast<const char *>(oof.data()), static_cast<std::streamsize>(oof.size()));
            }
            std::remove(got.c_str());
            const std::string cmd = "'" + OOFS + "' '" + img + "' cp ':" + path + "' '" + got + "'";
            const int rc = std::system(cmd.c_str());
            if (rc != 0)
                std::printf("  %s: %d\n", cmd.c_str(), rc);
            std::ifstream f(got, std::ios::binary);
            return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
        }

        /// The machine's milliseconds since power-on.
        unsigned long now() const { return static_cast<unsigned long>(rig.cycles() * 1000 / rig.cpu_hz()); }
        /// How long something took, said (a measurement, not a check).
        void took(const char *what, unsigned long since) const
        {
            std::printf("  %s: %lu ms of the machine's\n", what, now() - since);
        }
        /// The last frame's pixel at (x, y) is $0RGB colour `c` (a few frames on, so it shows what was set).
        bool pixel(unsigned x, unsigned y, uint16_t c)
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
            const uint32_t *p = rig.session().video_frame();
            REQUIRE(p != nullptr);
            const uint32_t r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
            const uint32_t want = 0xFF000000u | (b * 17) << 16 | (g * 17) << 8 | r * 17;
            if (p[y * W + x] != want)
                std::printf("  pixel (%u, %u) is %08X, not %08X\n", x, y, p[y * W + x], want);
            return p[y * W + x] == want;
        }

        ooe::emu::UsbCard &usb() const
        {
            ooe::emu::UsbCard *u = rig.session().usb();
            REQUIRE(u != nullptr);
            return *u;
        }
        /// The mouse moved by (dx, dy), a little at a time, as a hand moves it.
        void move(int dx, int dy)
        {
            while (dx || dy)
            {
                const int sx = dx > 40 ? 40 : dx < -40 ? -40 : dx, sy = dy > 40 ? 40 : dy < -40 ? -40 : dy;
                usb().mouse_move(sx, sy);
                dx -= sx;
                dy -= sy;
                rig.run_for(ms(20));
            }
            rig.run_for(ms(50));
        }
        /// The left button clicked.
        void click()
        {
            usb().mouse_buttons(1);
            rig.run_for(ms(80));
            usb().mouse_buttons(0);
            rig.run_for(ms(80));
        }
    };
} // namespace

TEST(the_demo_runs_its_menus_and_dialog_by_keys_and_the_mouse_and_gives_the_console_back)
{
    Demo m;
    m.start();

    // The application window: its title in its top border, the menu bar under it, the texture below.
    REQUIRE(m.row_has(0, "D-Flat on the OO-2"));
    REQUIRE(m.row_has(1, "File"));
    const unsigned file = m.col(1, "File"), help = m.col(1, "Help");
    CHECK(m.attr(file + 1, 1, MENUBAR)); // ('F' is the shortcut's colour)
    CHECK(m.cell(40, 15) == (APPL << 8 | APPLCHAR));

    // Alt+F: the File menu pulled down under its name, Exit in it.
    unsigned long t = m.now();
    m.alt(U_F);
    REQUIRE(m.row_has(3, "Exit"));
    m.took("Alt+F to the menu", t);
    const unsigned exitx = m.col(3, "Exit");
    CHECK(m.attr(exitx, 3, SELECTED) || m.attr(exitx, 3, POPDOWN));
    // Escape: it goes, the texture back where it was.
    m.key(U_ESC);
    REQUIRE(m.row_lacks(3, "Exit"));

    // Alt+H, then Enter on About: the dialog box, its text and its button.
    m.alt(U_H);
    REQUIRE(m.row_has(3, "About..."));
    t = m.now();
    m.key(U_ENTER);
    unsigned dy = 0;
    REQUIRE(m.wait([&] {
        for (unsigned y = 2; y < 30; ++y)
            if (m.row(y).find("D-Flat on the OO-2") != std::string::npos)
                return (dy = y), true;
        return false;
    }));
    unsigned by = 0;
    const bool button = m.wait([&] {
        for (unsigned y = dy; y < 30; ++y)
            if (m.row(y).find("OK") != std::string::npos)
                return (by = y), true;
        return false;
    });
    m.took("Enter to the dialog, its button drawn", t);
    if (!button)
        m.dump();
    REQUIRE(button);
    CHECK(m.attr(m.col(dy, "D-Flat on the OO-2"), dy, DIALOG));
    // Enter: the button pressed, the dialog gone.
    m.key(U_ENTER);
    REQUIRE(m.row_lacks(dy, "D-Flat on the OO-2"));
    CHECK(m.cell(40, dy) == (APPL << 8 | APPLCHAR));

    // The mouse: to File on the menu bar (from the screen's middle, 320, 240 in pixels) and clicked: the menu opens.
    m.move(static_cast<int>(file * 8 + 4) - 320, 1 * 16 + 8 - 240);
    // The pointer is drawn there, a sprite over the text: white inside its black edge.
    CHECK(m.pixel(file * 8 + 4 + 1, 1 * 16 + 8 + 2, 0xFFF));
    CHECK(m.pixel(file * 8 + 4, 1 * 16 + 8 + 2, 0x000));
    m.click();
    REQUIRE(m.row_has(3, "Exit"));
    // A click on Exit: the demo ends, and says so.
    m.move(static_cast<int>(m.col(3, "Exit") - file) * 8, 2 * 16);
    m.click();
    REQUIRE(m.until("dfdemo: done\r\n"));
    REQUIRE(prompt(m));

    // The console is back: the kernel's text over its font on layer 0, and only the kernel's handles left.
    m.rig.run_for(ms(100));
    ooe::emu::DpCard &c = m.card();
    CHECK(c.handles() == KERNEL_HANDLES);
    CHECK((c.peek(0x11) | c.peek(0x12) << 8) == K_H_TEXT);
    CHECK((c.peek(0x13) | c.peek(0x14) << 8) == K_H_FONT);
    CHECK(m.rig.screen_text().find(PROMPT) != std::string::npos);
    (void)help;
}

TEST(alt_x_ends_the_demo_from_the_keyboard)
{
    Demo m;
    m.start();
    REQUIRE(m.row_has(1, "File"));
    m.alt(U_X);
    REQUIRE(m.until("dfdemo: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == KERNEL_HANDLES);
}

// ---- DFEDIT: D-Flat's edit box with its Open and Save As dialogs, on OODOS's folders and volumes ----------------------

// hello.txt as the card holds it (CMakeLists.txt's, its lines given CR LF by mksyscard.py), and what DFEDIT saves
// after a line is typed at its end.
const std::string HELLO = "Hello from the OO-2.\r\nD-Flat's editor read this.\r\n",
                  SAVED = HELLO + "Typed on the OO-2.\r\n";

TEST(the_editor_opens_a_file_through_folders_and_volumes_saves_it_as_another_and_reopens_it)
{
    Demo m;
    command(m, "MOUNT WORK: WORK.OOF"); // a second volume, for the dialog's list of them
    REQUIRE(prompt(m));
    m.start("DFEDIT", "dfedit");
    REQUIRE(m.row_has(0, "D-Flat Editor"));
    REQUIRE(m.row_has(1, "File"));
    REQUIRE(m.row_has(2, "Untitled"));

    // File, Open: the dialog, in the shell's folder (SYSTEM:/), its folders and the volumes listed.
    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_O);
    const unsigned top = m.find("Open File"), path = m.find("SYSTEM:/", top); // the dialog's path line
    const unsigned lists = m.find("Volumes:", top) + 1;
    CHECK(m.find("Docs", lists) >= lists);
    CHECK(m.find("System", lists) >= lists);
    CHECK(m.find("WORK:", lists) >= lists);
    m.find("SYSTEM:", lists);

    // A folder's name typed, then Enter: into it. Its own folder, Notes, chosen from the list (Alt+D, its first
    // letter, Enter): into that, inner.txt there. ".." typed: back up to Docs, hello.txt among its files.
    m.name("Docs");
    REQUIRE(m.row_has(path, "SYSTEM:/Docs"));
    CHECK(m.find("hello.txt", lists) >= lists);
    m.alt(U_D);
    m.type("n"); // (D-Flat's list box finds a line by its first letter in lower case)
    m.key(U_ENTER);
    REQUIRE(m.row_has(path, "SYSTEM:/Docs/Notes"));
    CHECK(m.find("inner.txt", lists) >= lists);
    m.alt(U_F); // the name field ("~Filename:")
    m.name("..");
    REQUIRE(m.row_lacks(path, "Notes"));
    REQUIRE(m.row_has(path, "SYSTEM:/Docs"));

    // The other volume, chosen from the list (Alt+V, its letter, Enter): its root, away.txt there.
    m.alt(U_V);
    m.type("w");
    m.key(U_ENTER);
    REQUIRE(m.row_has(path, "WORK:/"));
    CHECK(m.find("away.txt", lists) >= lists);
    // And back to SYSTEM:'s Docs by a whole path, the file named in it: opened.
    m.alt(U_F);
    m.name("SYSTEM:/Docs/hello.txt");
    REQUIRE(m.until("dfedit: opened SYSTEM:/Docs/hello.txt (" + std::to_string(HELLO.size()) + " bytes)\r\n"));
    REQUIRE(m.gone("Open File"));
    REQUIRE(m.row_has(2, "hello.txt"));
    const unsigned first = m.find("Hello from the OO-2.");
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));

    // A line typed at the end (Ctrl+End, Enter: the edit box keeps no line break after the last line), then File,
    // Save As: the name typed, the file written where the dialog was (SYSTEM:/Docs), its title the new name.
    m.with(U_LCTRL, U_END);
    m.type("\rTyped on the OO-2.");
    REQUIRE(m.row_has(first + 2, "Typed on the OO-2."));
    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_A);
    const unsigned save_top = m.find("Save As");
    CHECK(m.find("SYSTEM:/Docs", save_top) > save_top);
    CHECK(m.row_has(save_top + 2, "Filename: hello.txt"));
    m.name("saved.txt");
    REQUIRE(m.until("dfedit: saved SYSTEM:/Docs/saved.txt (" + std::to_string(SAVED.size()) + " bytes)\r\n"));
    REQUIRE(m.gone("Save As"));
    REQUIRE(m.row_has(2, "saved.txt"));

    // New: an empty, untitled document (nothing changed since the save, so no question). Then Open saved.txt again:
    // the three lines back.
    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_N);
    REQUIRE(m.row_has(2, "Untitled"));
    REQUIRE(m.gone("Hello from the OO-2."));
    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_O);
    m.find("Open File");
    m.name("saved.txt");
    REQUIRE(m.until("dfedit: opened SYSTEM:/Docs/saved.txt (" + std::to_string(SAVED.size()) + " bytes)\r\n"));
    CHECK(m.row_has(first + 2, "Typed on the OO-2."));

    // Alt+X: nothing changed, so no question; the editor ends, the console back.
    m.alt(U_X);
    REQUIRE(m.until("dfedit: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == KERNEL_HANDLES);

    // The file on the card, read by oofs from the card's bytes: the two lines and the typed one, each with CR LF.
    const std::vector<uint8_t> got = m.system_file("Docs/saved.txt");
    if (std::string(got.begin(), got.end()) != SAVED)
        std::printf("  saved.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == SAVED);
}

TEST(the_editor_asks_before_changed_text_is_lost)
{
    Demo m;
    m.start("DFEDIT", "dfedit");
    REQUIRE(m.row_has(2, "Untitled"));
    m.type("Not kept.");
    REQUIRE(m.row_has(3, "Not kept."));
    // Alt+X: the question; No: the editor ends, nothing written.
    m.alt(U_X);
    const unsigned q = m.find("The text has changed.");
    CHECK(m.find("Save it?", q) == q + 1);
    m.key(U_N);
    REQUIRE(m.until("dfedit: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.out.find("dfedit: saved") == std::string::npos);
}

// ---- EDIT.APP: FreeDOS Edit on D-Flat (hw/future/edit.md) -----------------------------------------------------------

TEST(edit_opens_its_command_lines_file_searches_replaces_saves_shows_two_windows_and_quits)
{
    Demo m;
    m.start_shown("EDIT Docs/hello.txt");
    REQUIRE(m.row_has(0, "FreeDOS Edit 0.7d"));
    REQUIRE(m.row_has(1, "Search"));
    CHECK(m.row_has(1, "Window"));
    // The file in a document window, maximized, its name in its title; the status line at the foot.
    const unsigned title = m.find("hello.txt", 2);
    const unsigned first = m.find("Hello from the OO-2.", title);
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    const unsigned status = m.find("Line:    1  Col:   1", first);
    // (A key pressed in the moment after the status line first shows was lost, in testing: EDIT is still
    // maximizing the window. A person's first key comes later; the test waits half a second.)
    m.rig.run_for(ms(500));

    // Search, Find: "editor" typed, Enter: the cursor to it, on line 2.
    m.alt(U_S);
    REQUIRE(m.find("Replace", 2) > 1);
    m.key(U_F);
    m.find("Search Text");
    m.type("editor\r");
    REQUIRE(m.gone("Search Text"));
    REQUIRE(m.row_has(status, "Line:    2"));

    // Search, Replace: "read" by "opened", after the cursor on that line; Yes to D-Flat's question.
    m.alt(U_S);
    m.key(U_R);
    m.find("Replace Text");
    m.type("read");
    m.key(U_TAB);
    m.type("opened\r");
    REQUIRE(m.gone("Replace Text"));
    m.find("Replace the text?");
    m.type("y");
    REQUIRE(m.row_has(first + 1, "D-Flat's editor opened this."));

    // A line typed at the end, then File, Save: the file written where it came from.
    m.with(U_LCTRL, U_END);
    m.type("\rTyped in EDIT.");
    REQUIRE(m.row_has(first + 2, "Typed in EDIT."));
    m.alt(U_F);
    m.find("Save as");
    m.key(U_S);
    m.rig.run_for(ms(500));

    // File, New: a second window, untitled. The Window menu lists both.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_N);
    m.find("Untitled", 2);
    m.alt(U_W);
    const unsigned list = m.find("Untitled", 3);
    CHECK(m.find("hello.txt", 3) <= list + 1);
    m.key(U_ESC);

    // Alt+X: nothing unsaved, so no question; EDIT ends, the console back.
    m.alt(U_X);
    REQUIRE(prompt(m));
    m.rig.run_for(ms(100));
    CHECK(m.card().handles() == KERNEL_HANDLES);
    CHECK((m.card().peek(0x11) | m.card().peek(0x12) << 8) == K_H_TEXT);

    // The file on the card, read by oofs: the replaced line and the typed one, each line with CR LF.
    const std::string want = "Hello from the OO-2.\r\nD-Flat's editor opened this.\r\nTyped in EDIT.\r\n";
    const std::vector<uint8_t> got = m.system_file("Docs/hello.txt");
    if (std::string(got.begin(), got.end()) != want)
        std::printf("  hello.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == want);
}

TEST(edit_shows_its_help_and_asks_before_changed_text_is_lost)
{
    Demo m;
    m.start_shown("EDIT");
    REQUIRE(m.row_has(0, "FreeDOS Edit 0.7d"));
    // Help, Help for help: a help window from EDIT.HLP in the bundle. Escape closes it.
    m.alt(U_H);
    m.find("About...");
    m.key(U_H);
    const unsigned help = m.find("Help for Help");
    CHECK(m.find("There are three ways to get into the Help system:", help) > help);
    m.key(U_ESC);
    REQUIRE(m.gone("Help for Help"));

    // File, New, a word typed; Alt+X: the question; No: EDIT ends, nothing saved.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_N);
    m.find("Untitled", 2);
    m.type("Not kept.");
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == KERNEL_HANDLES);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
