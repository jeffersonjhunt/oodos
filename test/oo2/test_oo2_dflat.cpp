/**
 * @file test_oo2_dflat.cpp
 * @brief D-Flat on the OO-2 (hw/future/dflat.md): DFDEMO.816, D-Flat's demo, run from the shell, keys typed on the
 * USB keyboard and the mouse moved and clicked, and the screen's cells checked at each step: a few characters and
 * attributes in known places, not the whole screen. Then the demo ends and the console is back.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is dflatcard.img: the shell and DFDEMO.816 in SYSTEM:/System/Commands. The demo says "dfdemo: at text=N" on
 * COM1 once its screen is up (the console being COM1's alone while it holds the display): N is its text surface, the
 * card's handle, whose bytes are the cells (a character, then an attribute, 80 a row), read by the test API.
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
    const std::string DFCARD = OODOS_DFCARD;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr unsigned KERNEL_HANDLES = 3; // the console's palette, font and text
    constexpr uint16_t K_H_FONT = 0x41, K_H_TEXT = 0x42;
    constexpr unsigned COLS = 80, W = 640;
    // USB HID usages
    constexpr uint8_t U_F = 0x09, U_H = 0x0B, U_X = 0x1B, U_ENTER = 0x28, U_ESC = 0x29, U_LALT = 0xE2;

    // D-Flat's colours (config.c's): attribute = foreground | background << 4.
    constexpr uint8_t APPL = 0x17;     // the application window: light grey on blue
    constexpr uint8_t MENUBAR = 0x70;  // black on light grey
    constexpr uint8_t POPDOWN = 0x30;  // black on cyan
    constexpr uint8_t SELECTED = 0x70; // a pop-down's selection: black on light grey
    constexpr uint8_t DIALOG = 0x17;   // light grey on blue
    constexpr uint8_t APPLCHAR = 0xB0; // the application window's texture

    struct Demo : Boot
    {
        uint16_t text = 0; // the demo's text surface

        Demo() : Boot(card_media(DFCARD)) { REQUIRE(prompt(*this)); }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }

        /// DFDEMO typed at the prompt, and its line "dfdemo: at text=N" waited for.
        void start()
        {
            const unsigned long t = now();
            command(*this, "DFDEMO");
            REQUIRE(until("dfdemo: at text="));
            took("DFDEMO typed to its screen up", t);
            REQUIRE(until("\r\n"));
            const size_t at = out.find("dfdemo: at text=");
            text = static_cast<uint16_t>(std::stoul(out.substr(at + 16)));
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
        /// Alt held with a key.
        void alt(uint8_t usage)
        {
            REQUIRE(rig.usb_key(U_LALT, true));
            rig.run_for(ms(30));
            key(usage);
            REQUIRE(rig.usb_key(U_LALT, false));
            rig.run_for(ms(30));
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

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
