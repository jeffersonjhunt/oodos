/**
 * @file test_oo2_dflat.cpp
 * @brief D-Flat on the OO-2 (hw/future/dflat.md): DFDEMO.816 and DFEDIT.816, D-Flat's demos, run from the shell,
 * keys typed on the USB keyboard and the mouse moved and clicked, and the screen's cells checked at each step: a few
 * characters and attributes in known places, not the whole screen. Then the demo ends and the console is back. DFEDIT's
 * Open and Save As dialogs move between folders and volumes, and the file it saved is read back from the card by oofs.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is dflatcard.img: the shell, DFDEMO.816 and DFEDIT.816 in SYSTEM:/System/Commands, SYSTEM:/Docs/hello.txt,
 * SYSTEM:/Docs/tabs.txt (640 lines with tabs), SYSTEM:/Docs/lines.txt (200 lines), SYSTEM:/Docs/Notes/inner.txt,
 * Compare's files in SYSTEM:/Docs/Cmp and files at EDIT's size limit in SYSTEM:/Docs/Size, and WORK.OOF in the FAT
 * root, a volume with away.txt. Each demo says "NAME: at text=N" on COM1 once its screen is up (to 2.13 inside
 * ESC _ and ESC \, which the screen drops; from 2.14 a debug line, DBG_WRITE at DBG_INFO, which COM1 gets marked). (OODOS 2.12, oodos#94) A D-Flat program's screen is the terminal's second screen
 * (ESC [ ? 1049 h): the surface layer 0 shows then, its MAP the kernel's K_H_ALT or K_H_ALT2, whose bytes are the
 * cells (a character, then an attribute, the terminal's columns a row, layer 0's registers' size), read by the test API.
 */

#include "kernel_rig.h"

#include "fs_rig.h"
#include "usb_card.h"

#include "host/undo_host.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <algorithm>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string DFCARD = OODOS_DFCARD, OOFS = OODOS_OOFS, SCRATCH = OODOS_SCRATCH, FONTS = OODOS_FONTS_BUILD;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr uint16_t K_H_FONT = 0x200, K_H_TEXT = 0x42;
    constexpr uint16_t K_H_ALT = 0x49, K_H_ALT2 = 0x4A; // (2.12) the terminal's second screen, by its two layouts
    constexpr unsigned COLS = 80, W = 640;
    constexpr uint16_t IN_WAIT = 0x1207; // os.inc's
    /// (oodos#222) How many times a D-Flat program, left alone, is watched being woken by its own deadline (its timers,
    /// the cursor's blink, its 1 s at most: kernel_rig.h's timer_wakes) where a test shows that nothing happens by
    /// itself: the span in what the program does, not in time.
    constexpr unsigned TIMER_WAKES = 3;
    // USB HID usages
    constexpr uint8_t U_A = 0x04, U_C = 0x06, U_D = 0x07, U_E = 0x08, U_F = 0x09, U_H = 0x0B, U_I = 0x0C, U_N = 0x11,
                      U_O = 0x12, U_P = 0x13, U_R = 0x15, U_S = 0x16, U_T = 0x17, U_V = 0x19, U_W = 0x1A, U_X = 0x1B,
                      U_ENTER = 0x28, U_ESC = 0x29, U_BS = 0x2A, U_TAB = 0x2B, U_HOME = 0x4A, U_DEL = 0x4C,
                      U_END = 0x4D, U_LCTRL = 0xE0, U_LSHIFT = 0xE1, U_LALT = 0xE2;

    // D-Flat's colours (config.c's): attribute = foreground | background << 4.
    constexpr uint8_t APPL = 0x17;     // the application window: light grey on blue
    constexpr uint8_t MENUBAR = 0x70;  // black on light grey
    constexpr uint8_t POPDOWN = 0x30;  // black on cyan
    constexpr uint8_t SELECTED = 0x70; // a pop-down's selection: black on light grey
    constexpr uint8_t DIALOG = 0x17;   // light grey on blue
    constexpr uint8_t APPLCHAR = 0xB0; // the application window's texture

    // Text typed on the USB keyboard (type_usb()) comes out exactly as written, whatever the card's Caps Lock is
    // (ooe-6502#66); a key pressed by its usage (usb_key()) is the card's to cook, with no Caps Lock on firmware 1.2.

    struct Demo : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media; // the card, its bytes the test's to read
        uint16_t text = 0;                            // the demo's text surface: the terminal's second screen
        unsigned cols = COLS, rows = 30;              // its size (2.12: the terminal's)

        Demo() : Demo(card_media(DFCARD)) {}
        /// (2.13) `sprites`: the card's text cursor and pointer left unused, as on a card without their bits: TERM.BIN's
        /// h_cur and h_ptr cleared as its start has just set them (te_init, at t_size0).
        explicit Demo(std::shared_ptr<ooe::emu::MemoryMedia> m, bool sprites = false) : Boot(m), media(std::move(m))
        {
            if (sprites)
            {
                REQUIRE(rig.break_at_long("t_size0", ms(20000)));
                for (const char *f : {"h_cur", "h_ptr"})
                {
                    const auto at = rig.label_long(f);
                    REQUIRE(at.has_value());
                    rig.poke_physical(*at, 0);
                }
            }
            REQUIRE(prompt(*this));
            // (2.13, oodos#95) D-Flat's programs need the main screen: typed on the USB keyboard at its shell, its
            // prompt read there; what they say (dfp_say) comes to COM1 still.
            main_screen = true;
            REQUIRE(screen_ready(*this));
            kernel_handles = card().handles();
        }
        /// The handles the kernel holds on the video card with the shell at its prompt (the console's own): a program
        /// leaves the card with these alone. (How many is the console's affair, not counted here.)
        unsigned kernel_handles = 0;

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }

        /// The surface layer 0 shows (its MAP, the card's register $11).
        uint16_t map() const { return static_cast<uint16_t>(card().peek(0x11) | card().peek(0x12) << 8); }
        /// The terminal's second screen shown: a D-Flat program's screen is up.
        bool second() const { return map() == K_H_ALT || map() == K_H_ALT2; }
        /// The screen's surface and size taken from layer 0's registers (MAP, and its columns and rows, $1C and $1D).
        void screen_is()
        {
            text = map();
            cols = card().peek(0x1C);
            rows = card().peek(0x1D);
            REQUIRE(cols >= 80);
            REQUIRE(rows >= 30);
        }

        /// A demo typed at the prompt (DFDEMO, DFEDIT), its line "name: at text=" waited for, and its screen.
        void start(const std::string &line = "DFDEMO", const std::string &name = "dfdemo")
        {
            const unsigned long t = now();
            command(*this, line);
            REQUIRE(until(name + ": at text="));
            REQUIRE(wait([&] { return second(); }, 15000));
            took((line + " typed to its screen up").c_str(), t);
            screen_is();
        }

        /// A program that says nothing of its screen (EDIT) typed at the prompt: its screen is the terminal's second
        /// one, once layer 0 shows it.
        void start_shown(const std::string &line)
        {
            const unsigned long t = now();
            command(*this, line);
            REQUIRE(wait([&] { return second(); }, 15000));
            took((line + " typed to its screen up").c_str(), t);
            px = 320; // (where the host's pointer starts its path: the screen's middle)
            py = 240;
            screen_is();
        }

        /// The cell at (x, y): its character low, its attribute high.
        uint16_t cell(unsigned x, unsigned y) const
        {
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, (y * cols + x) * 2, 2);
            REQUIRE(b.size() == 2);
            return static_cast<uint16_t>(b[0] | b[1] << 8);
        }
        /// Row y's characters, as text (outside $20-$7E as '.').
        std::string row(unsigned y) const
        {
            const std::vector<uint8_t> b = rig.dp_read(VIDEO_MODULE, text, y * cols * 2, cols * 2);
            REQUIRE(b.size() == cols * 2);
            std::string s;
            for (unsigned x = 0; x < cols; ++x)
                s += (b[2 * x] >= 0x20 && b[2 * x] < 0x7F) ? static_cast<char>(b[2 * x]) : '.';
            return s;
        }
        void dump() const
        {
            for (unsigned y = 0; y < rows; ++y)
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
                for (y = from; y < rows; ++y)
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
                for (unsigned y = from; y < rows; ++y)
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

        /// (oodos#207) Until what the keyboard and the mouse sent has been read and acted on: the machine quiet
        /// (kernel_rig.h's quiet(), its usb_idle the USB card's side: the program waiting for its next event). In place of a fixed time after each key.
        bool calm(unsigned limit_ms = 15000)
        {
            if (run_until(*this, [&] { return quiet(*this); }, limit_ms))
                return true;
            std::printf("  the machine not quiet in %u ms\n", limit_ms);
            return false;
        }
        /// A key on the USB keyboard, pressed and let go (the card reports them a poll apart), and acted on.
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
            REQUIRE(calm());
        }
        /// A modifier held with a key.
        void with(uint8_t mod, uint8_t usage)
        {
            REQUIRE(rig.usb_key(mod, true));
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
            REQUIRE(rig.usb_key(mod, false));
            REQUIRE(calm());
        }
        void alt(uint8_t usage) { with(U_LALT, usage); }
        /// Text typed on the USB keyboard, as written, and acted on.
        void type(const std::string &t)
        {
            REQUIRE(rig.type_usb(t));
            REQUIRE(calm());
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
        std::vector<uint8_t> system_file(const std::string &path) const { return volume_file("SYSTEM.OOF", path); }

        /// A file's bytes on a volume the card's FAT root holds (SYSTEM.OOF, WORK.OOF), as system_file.
        std::vector<uint8_t> volume_file(const std::string &volume, const std::string &path) const
        {
            const std::vector<uint8_t> oof = fat_file(media->bytes(), volume);
            std::system(("mkdir -p '" + SCRATCH + "'").c_str());
            const std::string img = SCRATCH + "/" + volume, got = SCRATCH + "/got";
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
        /// The last frame's pixel at (x, y) is $0RGB colour `c`, once the frame shows what was set ((oodos#222)
        /// kernel_rig.h's shown_frame: drawn and shown, not a few frames guessed).
        bool pixel(unsigned x, unsigned y, uint16_t c)
        {
            REQUIRE(shown_frame(*this));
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
        /// The mouse moved by (dx, dy), a little at a time, as a hand moves a USB mouse: relative movement, which the
        /// card adds to the pointer's place (the port takes the mouse as absolute, the card keeping the place).
        void move(int dx, int dy)
        {
            px += dx;
            py += dy;
            while (dx || dy)
            {
                const int sx = dx > 40 ? 40 : dx < -40 ? -40 : dx, sy = dy > 40 ? 40 : dy < -40 ? -40 : dy;
                usb().mouse_move(sx, sy);
                dx -= sx;
                dy -= sy;
                REQUIRE(keys_sent(*this)); // ((oodos#222) each step read before the next, as a hand's pace gives)
            }
            REQUIRE(calm());
        }
        /// The mouse to the middle of cell (x, y), as the Mac app and the web page move it: the host's pointer given
        /// as a point on the screen (mouse_to) at each step of a hand's path from where it was (px, py, in pixels).
        int px = 320, py = 240;
        void to(unsigned x, unsigned y)
        {
            const int nx = static_cast<int>(x * 8 + 4), ny = static_cast<int>(y * 16 + 8);
            while (px != nx || py != ny)
            {
                const int dx = nx - px, dy = ny - py;
                px += dx > 40 ? 40 : dx < -40 ? -40 : dx;
                py += dy > 40 ? 40 : dy < -40 ? -40 : dy;
                usb().mouse_to(px, py);
                REQUIRE(keys_sent(*this)); // ((oodos#222) each step read before the next, as a hand's pace gives)
            }
            REQUIRE(calm());
        }
        /// Sprite n's entry in the program's sprite table (the card's VIDEO_SPRTAB, $0C): its image, in 256-byte units
        /// of the image surface, its place in pixels, its depth (0 off) and its width in pixels.
        struct Sprite
        {
            unsigned image = 0, x = 0, y = 0, depth = 0, width = 0;
        };
        Sprite sprite(unsigned n) const
        {
            const unsigned tab = card().peek(0x0C) | card().peek(0x0D) << 8;
            const std::vector<uint8_t> e = rig.dp_read(VIDEO_MODULE, static_cast<uint16_t>(tab), n * 8, 8);
            REQUIRE(e.size() == 8);
            Sprite s;
            s.image = e[0] | (e[1] & 0x7F) << 8;
            s.x = e[2] | (e[3] & 3) << 8;
            s.y = e[4] | (e[5] & 3) << 8;
            s.depth = (e[6] >> 2) & 3;
            s.width = 8u << ((e[7] >> 4) & 3);
            return s;
        }
        /// The image surface's bytes for image `image` (the card's VIDEO_SPRIMG, $40), `len` of them.
        std::vector<uint8_t> sprite_image(unsigned image, unsigned len) const
        {
            const unsigned surf = card().peek(0x40) | card().peek(0x41) << 8;
            return rig.dp_read(VIDEO_MODULE, static_cast<uint16_t>(surf), image * 256, len);
        }
        /// (2.13, oodos#125 and #140) Whether OODOS has the card draw the text cursor and the mouse pointer (the card
        /// has the feature bits, and TERM.BIN took them: its h_cur and h_ptr, bit 7), or draws them as sprites 1 and 0.
        bool card_draws(const char *flag) const
        {
            auto &at = flags[flag];
            if (!at)
            {
                const auto l = rig.label_long(flag);
                REQUIRE(l.has_value());
                at = *l;
            }
            return (rig.peek_physical(at) & 0x80) != 0;
        }
        mutable std::map<std::string, uint32_t> flags; // (their addresses, looked up once)
        /// The text cursor, from wherever it is drawn: its cell's top left in pixels, shown or not, the cell's lines
        /// its shape covers, and how it is coloured (`swapped`: the cell's colours swapped, the card's way; else `ink`,
        /// the sprite's colour, a palette index).
        struct Cursor
        {
            unsigned x = 0, y = 0;
            bool shown = false, swapped = false;
            unsigned ink = 0;
            std::vector<unsigned> rows;
        };
        Cursor cursor() const
        {
            Cursor c;
            if (card_draws("h_cur"))
            {
                const ooe::emu::DpCard &v = card();
                const unsigned cw = v.peek(0x1A), ch = v.peek(0x1B), nrow = v.peek(0x1D);
                const unsigned top = ch ? ((v.peek(0x17) | v.peek(0x18) << 8) / ch) : 0; // layer 0's top row (VSCROLL)
                const unsigned cx = v.peek(0x74) | v.peek(0x75) << 8, cy = v.peek(0x76) | v.peek(0x77) << 8;
                c.x = cx * cw;
                c.y = nrow ? (cy + nrow - top % nrow) % nrow * ch : cy * ch;
                c.shown = (v.peek(0x70) & 1) != 0;
                c.swapped = (v.peek(0x70) & 4) == 0;
                for (unsigned r = v.peek(0x72); r <= v.peek(0x73) && r < ch; ++r)
                    c.rows.push_back(r);
                return c;
            }
            const Sprite s = sprite(1);
            c.x = s.x;
            c.y = s.y;
            c.shown = s.depth == 3;
            const std::vector<uint8_t> img = sprite_image(s.image, 128);
            for (unsigned r = 0; r < 16 && img.size() == 128; ++r)
                if (img[r * 8])
                {
                    c.rows.push_back(r);
                    c.ink = img[r * 8];
                }
            return c;
        }
        /// The mouse pointer, from wherever it is drawn: its place (the hotspot's) in pixels, shown or not, busy (the
        /// hourglass) or not, its width, and its image's bytes (a byte a pixel; empty for the card's own arrow).
        struct Pointer
        {
            unsigned x = 0, y = 0, width = 0;
            bool shown = false, busy = false;
            std::vector<uint8_t> image;
        };
        Pointer pointer() const
        {
            Pointer p;
            if (card_draws("h_ptr"))
            {
                const ooe::emu::DpCard &v = card();
                const uint16_t img = static_cast<uint16_t>(v.peek(0x38) | v.peek(0x39) << 8);
                p.x = v.peek(0x32) | v.peek(0x33) << 8;
                p.y = v.peek(0x34) | v.peek(0x35) << 8;
                p.shown = (v.peek(0x30) & 1) != 0;
                p.busy = img == 0x4D; // kernel.inc's K_H_PBUSY
                p.width = 8;          // (the card's arrow)
                if (const ooe::emu::DpCard::Handle *h = img ? v.handle(img) : nullptr)
                {
                    p.width = h->width;
                    p.image = v.handle_read(img, 0, h->size);
                }
                return p;
            }
            const Sprite s = sprite(0);
            p.shown = s.depth == 3;
            p.busy = s.image != 0;
            p.width = s.width;
            p.x = s.x + (p.busy ? 7 : 0); // (the hourglass's middle at the place)
            p.y = s.y + (p.busy ? 7 : 0);
            if (p.busy)
                p.image = sprite_image(s.image, 256);
            return p;
        }
        /// The next frame the card draws, whole (640 x 480, a pixel a word).
        std::vector<uint32_t> frame()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 1)
                rig.run_for(ms(2));
            const uint32_t *p = rig.session().video_frame();
            REQUIRE(p != nullptr);
            return std::vector<uint32_t>(p, p + 640 * 480);
        }
        /// Rows 0 to `rows` - 1's cells, characters and attributes, as the card holds them.
        std::vector<uint8_t> screen(unsigned n) const { return rig.dp_read(VIDEO_MODULE, text, 0, n * cols * 2); }

        /// The left button pressed, or let go.
        void button(bool down)
        {
            usb().mouse_buttons(down ? 1 : 0);
            REQUIRE(calm());
        }
        /// The left button clicked.
        void click()
        {
            usb().mouse_buttons(1);
            REQUIRE(calm());
            usb().mouse_buttons(0);
            REQUIRE(calm());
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
    // (2.12: the screen sent to the terminal a rectangle at a time, row 1 before the texture under it)
    CHECK(m.wait([&] { return m.cell(40, 15) == (APPL << 8 | APPLCHAR); }, 2000));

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

    // The mouse: to File on the menu bar, as the host moves it, and clicked: the menu opens.
    m.to(file, 1);
    // The pointer is drawn there, a sprite over the text: white inside its black edge.
    CHECK(m.pixel(file * 8 + 4 + 1, 1 * 16 + 8 + 2, 0xFFF));
    CHECK(m.pixel(file * 8 + 4, 1 * 16 + 8 + 2, 0x000));
    m.click();
    REQUIRE(m.row_has(3, "Exit"));
    // A click on Exit, the mouse moved there by its own movement from where the host left it: the demo ends, and says
    // so.
    m.move(static_cast<int>(m.col(3, "Exit") - file) * 8, 2 * 16);
    m.click();
    REQUIRE(m.until("dfdemo: done\r\n"));
    REQUIRE(prompt(m));

    // The console is back: the kernel's text over its font on layer 0, and only the kernel's handles left.
    REQUIRE(m.calm());
    ooe::emu::DpCard &c = m.card();
    CHECK(c.handles() == m.kernel_handles);
    CHECK((c.peek(0x11) | c.peek(0x12) << 8) == K_H_TEXT);
    CHECK((c.peek(0x13) | c.peek(0x14) << 8) == K_H_FONT);
    CHECK(m.rig.screen_text().find(PROMPT) != std::string::npos);
    (void)help;
}

// (OODOS 2.9, the font manager's milestone 3) A D-Flat program's screen shows the console's font by its number, as the
// font manager holds it: layer 0's TILE is the font ($0200, the built-in), and the program makes no font of its own.
// (2.12, oodos#94) Its screen is the terminal's second screen, and the card holds the kernel's surfaces alone: that
// screen and the pointer's images and table. Guards the port's copy coming back: some 167 ms of every D-Flat program's
// first screen, 4 KB of card memory and a surface. The time from the program's first CON_SIZE to its first CON_CELLS
// (its screen sent), and to its screen up ("dfdemo: at text="), traced an instruction at a time, is said: a
// measurement, not a check.
TEST(a_dflat_programs_screen_shows_the_consoles_font_by_its_number_and_makes_no_copy_of_it)
{
    constexpr uint16_t CON_SIZE = 0x0109, CON_CELLS = 0x010B;
    Demo m;
    command(m, "DFDEMO");
    const double hz = static_cast<double>(m.rig.cpu_hz());
    const uint64_t limit = m.rig.cycles() + m.rig.cpu_hz() * 10;
    uint64_t sized = 0, sent = 0;
    while (!sent && m.rig.cycles() < limit)
    {
        const auto &r = m.rig.regs816();
        if (r.pbr == 0 && r.pc == 0xF800)
        {
            if (r.x == CON_SIZE && !sized)
                sized = m.rig.cycles();
            else if (r.x == CON_CELLS && sized)
                sent = m.rig.cycles();
        }
        m.rig.run(1);
    }
    REQUIRE(sized != 0);
    REQUIRE(sent != 0);
    REQUIRE(m.until("dfdemo: at text="));
    const uint64_t up = m.rig.cycles();
    std::printf("  DFDEMO's first screen: CON_SIZE to its cells sent %.1f ms, to its screen up %.1f ms of the "
                "machine's\n",
                static_cast<double>(sent - sized) * 1000.0 / hz, static_cast<double>(up - sized) * 1000.0 / hz);
    REQUIRE(m.wait([&] { return m.second(); }));
    m.screen_is();
    REQUIRE(m.row_has(1, "File"));
    CHECK((m.card().peek(0x13) | m.card().peek(0x14) << 8) == K_H_FONT);
    CHECK(m.card().handles() == m.kernel_handles + 1); // the second screen (the pointer, never shown here, made none)
    m.alt(U_X);
    REQUIRE(m.until("dfdemo: done\r\n"));
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == m.kernel_handles);
}

// Guards a click on a dialog's button: D-Flat's button waits for the mouse's buttons to be let go (WAITMOUSE), and it
// asked the port's note of them, which only the next pass brings up to date, so the program waited for ever.
TEST(a_click_on_a_dialogs_button_presses_it)
{
    Demo m;
    m.start();
    REQUIRE(m.row_has(1, "File"));
    m.alt(U_H);
    REQUIRE(m.row_has(3, "About..."));
    m.key(U_ENTER);
    const unsigned dy = m.find("D-Flat on the OO-2", 2), by = m.find("OK", dy);
    m.to(m.col(by, "OK"), by);
    m.click();
    REQUIRE(m.row_lacks(dy, "D-Flat on the OO-2"));
    CHECK(m.cell(40, dy) == (APPL << 8 | APPLCHAR));
    m.alt(U_X);
    REQUIRE(m.until("dfdemo: done\r\n"));
    REQUIRE(prompt(m));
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
    CHECK(m.card().handles() == m.kernel_handles);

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


// Guards D-Flat closed and opened again, as a program running a child does (the BASIC IDE running OOBASIC): the port's
// note of what the sprites showed outlived the display they were on, so the new display's cursor and pointer weren't
// drawn until they moved (or the program hid and showed them itself).
TEST(the_editor_runs_a_child_and_shows_its_cursor_and_pointer_again_at_once)
{
    Demo m;
    m.start("DFEDIT", "dfedit");
    REQUIRE(m.row_has(2, "Untitled"));
    m.to(40, 15);
    const unsigned px = 40 * 8 + 4, py = 15 * 16 + 8;
    REQUIRE(m.wait([&] { const auto p = m.pointer(); return p.x == px && p.y == py && p.shown; }, 2000));
    const Demo::Cursor c0 = m.cursor(); // the cursor, where the edit box has it

    // File, Run ECHO: the screen given up, ECHO.816 run with the console's keys, the screen taken again.
    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_R);
    REQUIRE(m.until("dfedit: run\r\n"));
    REQUIRE(screen_until(m, "echo: ready")); // ((2.13) the main screen's
    m.type("hi.");
    REQUIRE(m.until("dfedit: back 0\r\n"));
    REQUIRE(m.row_has(2, "Untitled"));
    {
        // ((2.13) ECHO's end on the main screen's text surface, K_H_TEXT, under DFEDIT's second screen again.)
        const std::vector<uint8_t> b = m.rig.dp_read(VIDEO_MODULE, 0x42, 0, COLS * 30 * 2);
        std::string text;
        for (size_t i = 0; i < b.size(); i += 2)
            text += static_cast<char>(b[i]);
        CHECK(text.find("echo: done") != std::string::npos);
    }

    // Nothing moved: the pointer and the cursor shown where they were, the cursor in its cell's colour, within less
    // than a blink.
    const unsigned long t = m.now();
    const bool both = m.wait([&] {
        const Demo::Pointer p = m.pointer();
        const Demo::Cursor c = m.cursor();
        return p.x == px && p.y == py && p.shown && c.x == c0.x && c.y == c0.y && c.shown;
    }, 200);
    const Demo::Pointer p = m.pointer();
    const Demo::Cursor c = m.cursor();
    if (!both)
        std::printf("  after %lu ms the pointer is at (%u, %u) shown %d, the cursor at (%u, %u) shown %d\n",
                    m.now() - t, p.x, p.y, p.shown, c.x, c.y, c.shown);
    CHECK(both);
    CHECK(m.pixel(px + 1, py + 2, 0xFFF)); // the pointer: white inside its black edge
    CHECK(m.pixel(px, py + 2, 0x000));
    unsigned fg = (m.cell(c0.x / 8, c0.y / 16) >> 8) & 0x0F;
    if (m.card_draws("h_cur"))
        CHECK(c.swapped); // (2.13) the card's: the cell's own colours swapped
    else
        CHECK(c.ink == (fg ? fg : 17)); // (black as the console's palette entry 17: 0 is clear)

    m.alt(U_X);
    REQUIRE(m.until("dfedit: done\r\n"));
    REQUIRE(prompt(m));
}

// Guards D-Flat's return from a child being quick, with the screen as it was. Coming back cost some 460 ms each time
// (the BASIC IDE's every run, F5): the port made its font again from the console's glyphs a byte at a time, drew its
// sprites' images and set every cell blank, before the program repainted every cell. The port keeps its cells (2.12:
// in the program's memory, sent to the terminal's second screen by CON_CELLS), so the screen is there again at once.
// Traced an instruction at a time from the child's last key: from DFEDIT's CON_SIZE (dfp_open, just after PROC_RUN
// comes back) to its first CON_CELLS, the time said (a measurement, not checked: oodos#222); and the cells, the
// layer's font and the pointer's images byte for byte as before.
TEST(the_editor_comes_back_from_a_child_quickly_with_its_screen_font_and_images_as_they_were)
{
    constexpr uint16_t CON_SIZE = 0x0109, CON_CELLS = 0x010B;
    Demo m;
    m.start("DFEDIT", "dfedit");
    REQUIRE(m.row_has(2, "Untitled"));
    m.type("Text on the screen before the child,\rand after it.");
    REQUIRE(m.row_has(4, "and after it."));
    REQUIRE(m.calm());
    auto tile = [&] { return static_cast<uint16_t>(m.card().peek(0x13) | m.card().peek(0x14) << 8); };
    // The pointer's and the cursor's images: the sprites' (2.12), or (2.13) the card's shape registers and the
    // pointer's surface, if it names one.
    auto images_now = [&] {
        if (!m.card_draws("h_ptr"))
        {
            const uint16_t sprimg = static_cast<uint16_t>(m.card().peek(0x40) | m.card().peek(0x41) << 8);
            return m.rig.dp_read(VIDEO_MODULE, sprimg, 0, 3 * 256);
        }
        std::vector<uint8_t> v = m.pointer().image;
        for (unsigned r = 0x71; r <= 0x73; ++r) // (CURBLINK, CURTOP, CURBOT: not CURCTL, which blinks)
            v.push_back(m.card().peek(r));
        v.push_back(m.card().peek(0x38));
        v.push_back(m.card().peek(0x39));
        return v;
    };
    const std::vector<uint8_t> cells = m.screen(30), font = m.rig.dp_read(VIDEO_MODULE, tile(), 0, 4096),
                               images = images_now();
    REQUIRE(cells.size() == 30 * COLS * 2);
    REQUIRE(font.size() == 4096);
    REQUIRE(!images.empty());
    // (The program's font is the console's, as a text layer's font: character c's row r at c * 16 + r.)
    CHECK(font == m.rig.dp_read(VIDEO_MODULE, K_H_FONT, 0, 4096));

    m.alt(U_F);
    REQUIRE(m.row_has(3, "New"));
    m.key(U_R);
    REQUIRE(screen_until(m, "echo: ready")); // ((2.13) the main screen's
    REQUIRE(m.rig.type_usb("hi."));
    const double hz = static_cast<double>(m.rig.cpu_hz());
    const uint64_t c0 = m.rig.cycles(), limit = c0 + m.rig.cpu_hz() * 5;
    uint64_t opened = 0, back = 0;
    while (!back && m.rig.cycles() < limit)
    {
        const auto &r = m.rig.regs816();
        if (r.pbr == 0 && r.pc == 0xF800)
        {
            if (r.x == CON_SIZE && !opened)
                opened = m.rig.cycles();
            else if (r.x == CON_CELLS && opened)
                back = m.rig.cycles();
        }
        m.rig.run(1);
    }
    REQUIRE(opened != 0);
    REQUIRE(back != 0);
    const double took = static_cast<double>(back - opened) * 1000.0 / hz;
    std::printf("  DFEDIT's return from its child, its screen taken (CON_SIZE) to its cells sent: %.1f ms of the "
                "machine's\n", took);
    REQUIRE(m.until("dfedit: back 0\r\n"));

    REQUIRE(m.wait([&] { return m.second(); }));
    m.screen_is();
    std::vector<uint8_t> after; // (2.12: the screen sent a part at a time, settled within a few frames)
    m.wait([&] { return (after = m.screen(30)) == cells; }, 500);
    if (after != cells)
    {
        std::printf("  the screen came back changed:\n");
        m.dump();
    }
    CHECK(after == cells);
    CHECK(m.rig.dp_read(VIDEO_MODULE, tile(), 0, 4096) == font);
    CHECK(images_now() == images);

    m.alt(U_X);
    m.find("Save it?");
    m.key(U_N);
    REQUIRE(m.until("dfedit: done\r\n"));
    REQUIRE(prompt(m));
    REQUIRE(m.calm());
    CHECK(m.card().handles() == m.kernel_handles);
}

// ---- EDIT.APP: Edit 1.0, FreeDOS Edit's fork on D-Flat (hw/future/edit.md) ------------------------------------------

TEST(edit_opens_its_command_lines_file_searches_replaces_saves_shows_two_windows_and_quits)
{
    Demo m;
    m.start_shown("EDIT Docs/hello.txt");
    REQUIRE(m.row_has(0, "Edit 1.0"));
    REQUIRE(m.row_has(1, "Search"));
    CHECK(m.row_has(1, "Window"));
    // The file in a document window, maximized, its name in its title; the status line at the foot.
    const unsigned title = m.find("hello.txt", 2);
    const unsigned first = m.find("Hello from the OO-2.", title);
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    const unsigned status = m.find("Line:    1  Col:   1", first);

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
    REQUIRE(m.row_lacks(status, "*")); // (the status line's flag for changed text)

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
    REQUIRE(m.calm());
    CHECK(m.card().handles() == m.kernel_handles);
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
    REQUIRE(m.row_has(0, "Edit 1.0"));
    // Help, Help for help: a help window from EDIT.HLP in the bundle. Escape closes it.
    m.alt(U_H);
    m.find("About...");
    m.key(U_H);
    const unsigned help = m.find("Help for Help");
    CHECK(m.find("There are three ways to get into the Help system:", help) > help);
    m.key(U_ESC);
    REQUIRE(m.gone("Help for Help"));
    // Help, About: Edit 1.0, where it came from, its licence. Enter closes it.
    m.alt(U_H);
    m.find("About...");
    m.key(U_A);
    const unsigned about = m.find("About Edit");
    CHECK(m.find("Edit 1.0 for OODOS", about) > about);
    CHECK(m.find("Forked from FreeDOS Edit 0.7d", about) > about);
    CHECK(m.find("Built on D-Flat, by Al Stevens", about) > about);
    CHECK(m.find("GNU GPL, version 2", about) > about);
    m.key(U_ENTER);
    REQUIRE(m.gone("About Edit"));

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
    CHECK(m.card().handles() == m.kernel_handles);
}

/// Key changes (a HID usage, down or up) given to the USB keyboard all at once, each taken at the keyboard's pace, with
/// nothing waited for between them: as fast typing gives them, ahead of what the program does with each.
static void at_once(Demo &m, std::initializer_list<std::pair<uint8_t, bool>> changes)
{
    for (const auto &c : changes)
        REQUIRE(m.rig.usb_key(c.first, c.second));
    REQUIRE(keys_sent(m)); // ((oodos#207) all sent, ahead of what the program does with them)
}

// Up and Enter typed straight after Window, More Windows, as the dialog opens and before its list of windows is filled:
// ten windows, each with a line of its own, the tenth in front. Up reaches the filled list, where the tenth is chosen,
// and moves to the ninth; Enter brings the ninth to the front. Guards a key typed while a dialog opens taken before
// the dialog's list was filled (oodos#47): Up went to the empty list and was lost, and Enter kept the tenth. Every
// D-Flat dialog opens the same way, in EDIT and in Basic.
TEST(edit_gives_keys_typed_as_a_dialog_opens_to_its_filled_list_in_order)
{
    constexpr uint8_t U_UP = 0x52;
    Demo m;
    m.start_shown("EDIT");
    REQUIRE(m.row_has(0, "Edit 1.0"));
    for (int i = 0; i < 10; ++i)
    {
        m.alt(U_F);
        m.find("Save as");
        m.key(U_N);
        REQUIRE(m.gone("Save as"));
        const std::string line = std::string("Text ") + static_cast<char>('A' + i);
        m.type(line);
        m.find(line, 2);
    }
    const unsigned text = m.find("Text J", 2);
    m.alt(U_W);
    m.find("More Windows", 2);
    at_once(m, {{U_O, true}, {U_O, false}, {U_UP, true}, {U_UP, false}, {U_ENTER, true}, {U_ENTER, false}});
    CHECK(m.row_has(text, "Text I"));
    REQUIRE(m.gone("More Windows", 2));
    m.alt(U_X);
    for (int i = 0; i < 10; ++i)
    {
        m.find("has not been saved yet");
        m.key(U_N);
    }
    REQUIRE(prompt(m));
}

// Enter typed straight after Yes to "Tabs detected", while EDIT loads the file, is the OK of the message that the file
// is too large once its tabs are expanded, which follows the load: the box closes, all of it, and no window of the file
// is left. Guards a key typed during a load, before the message box opens, lost (oodos#47): the load's passes dropped
// the keyboard's events, and the box was left up.
TEST(edit_keeps_a_key_typed_while_it_loads_for_the_message_box_that_follows)
{
    Demo m;
    m.start_shown("EDIT Docs/Size/tabsover.txt");
    m.find("Tabs detected", 2, 15000);
    REQUIRE(m.calm());
    at_once(m, {{U_ENTER, true}, {U_ENTER, false}, {U_ENTER, true}, {U_ENTER, false}}); // (Yes: expand them; OK)
    REQUIRE(m.wait([&] { return m.row(29).find("Loading...") == std::string::npos; }, 60000));
    REQUIRE(m.calm());
    for (const char *line : {"Error", "too large for this version of Edit", "tabsover.txt"})
        CHECK(m.gone(line, 2, 0));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

/// EDIT typed with a file, up with the file shown and its status line: the rows of the file's first line and of the
/// status line.
static void edit_up(Demo &m, const std::string &line, unsigned &first, unsigned &status, const char *first_text)
{
    m.start_shown(line);
    REQUIRE(m.row_has(1, "Search"));
    first = m.find(first_text, 3);
    status = m.find("Line:    1  Col:   1", first);
}

TEST(edit_opens_through_folders_and_volumes_and_saves_as_another_name_on_the_other_volume)
{
    Demo m;
    command(m, "MOUNT WORK: WORK.OOF");
    REQUIRE(prompt(m));
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");

    // File, Open: D-Flat's dialog in the shell's folder; into Docs, then Notes by the list, inner.txt there.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_O);
    const unsigned top = m.find("Open File"), path = m.find("SYSTEM:/", top);
    const unsigned lists = m.find("Volumes:", top) + 1;
    m.name("Docs");
    REQUIRE(m.row_has(path, "SYSTEM:/Docs"));
    m.alt(U_D);
    m.type("n");
    m.key(U_ENTER);
    REQUIRE(m.row_has(path, "SYSTEM:/Docs/Notes"));
    CHECK(m.find("inner.txt", lists) >= lists);
    // The other volume by the list: its root, away.txt opened by its name, in a second window.
    m.alt(U_V);
    m.type("w");
    m.key(U_ENTER);
    REQUIRE(m.row_has(path, "WORK:/"));
    m.alt(U_F);
    m.name("away.txt");
    REQUIRE(m.gone("Open File"));
    // (Its window opens, then is maximized: its place is taken once its title is on row 2.)
    REQUIRE(m.row_has(2, "away.txt"));
    const unsigned away = m.find("On the other volume.", 3);
    REQUIRE(away == first);

    // A line typed at its end; File, Save as: the dialog where the file is (WORK:/), "copy.txt" typed: written there,
    // the window's title the new name.
    m.with(U_LCTRL, U_END);
    m.type("\rCopied in EDIT.");
    REQUIRE(m.row_has(away + 1, "Copied in EDIT."));
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    const unsigned save = m.find("Save As", 3); // (the dialog's title; the menu's item is "Save as...")
    CHECK(m.find("WORK:/", save) > save);
    m.name("copy.txt");
    REQUIRE(m.gone("Save As", 3));
    m.find("copy.txt", 2);

    // The Window menu: hello.txt's window and copy.txt's.
    m.alt(U_W);
    const unsigned list = m.find("hello.txt", 3);
    CHECK(m.find("copy.txt", 3) <= list + 1);
    m.key(U_ESC);

    m.alt(U_X);
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == m.kernel_handles);
    // On WORK: copy.txt, the line added; away.txt as it was.
    const std::vector<uint8_t> copy = m.volume_file("WORK.OOF", "copy.txt");
    const std::vector<uint8_t> was = m.volume_file("WORK.OOF", "away.txt");
    CHECK(std::string(copy.begin(), copy.end()) == "On the other volume.\r\nCopied in EDIT.\r\n");
    CHECK(std::string(was.begin(), was.end()) == "On the other volume.\n");
}

TEST(edit_cuts_copies_and_pastes_through_the_clipboard)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");

    // Shift+End: the first line selected. Edit, Copy. Ctrl+End, Enter, Edit, Paste: the line again, third.
    m.with(U_LSHIFT, U_END);
    m.alt(U_E);
    m.find("Paste", 3);
    m.key(U_C);
    m.with(U_LCTRL, U_END);
    m.key(U_ENTER);
    m.alt(U_E);
    m.find("Paste", 3);
    m.key(U_P);
    REQUIRE(m.row_has(first + 2, "Hello from the OO-2."));

    // Ctrl+Home, Shift+End: the first line selected again. Edit, Cut: that line empty. Ctrl+End, Enter, Ctrl+V (the
    // Edit menu's key): it pasted fourth.
    m.with(U_LCTRL, U_HOME);
    m.with(U_LSHIFT, U_END);
    m.alt(U_E);
    m.find("Paste", 3);
    m.key(U_T);
    REQUIRE(m.row_lacks(first, "Hello"));
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    m.with(U_LCTRL, U_END);
    m.key(U_ENTER);
    m.with(U_LCTRL, U_V);
    REQUIRE(m.row_has(first + 3, "Hello from the OO-2."));

    // Ctrl+S saves; Alt+X ends EDIT; the file holds the four lines.
    m.with(U_LCTRL, U_S);
    REQUIRE(m.row_lacks(status, "*"));
    m.alt(U_X);
    REQUIRE(prompt(m));
    const std::vector<uint8_t> got = m.system_file("Docs/hello.txt");
    const std::string want = "\r\nD-Flat's editor read this.\r\nHello from the OO-2.\r\nHello from the OO-2.\r\n";
    if (std::string(got.begin(), got.end()) != want)
        std::printf("  hello.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == want);
}

TEST(edit_takes_the_mouse_on_its_menus_its_text_and_a_dragged_selection)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");

    // Guards the mouse taken as relative with no limits, when the Mac app and the web page give the card points on the
    // screen: the pointer stayed at the screen's middle. One point given (mouse_to): the pointer, sprite 0, is there,
    // and a click on File opens its menu.
    const unsigned fx = m.col(1, "File") * 8 + 4, fy = 1 * 16 + 8;
    m.usb().mouse_to(static_cast<int>(fx), static_cast<int>(fy));
    const bool there = m.wait([&] { const auto p = m.pointer(); return p.x == fx && p.y == fy; }, 2000);
    const Demo::Pointer p = m.pointer();
    if (!there)
        std::printf("  the pointer is at (%u, %u), not (%u, %u)\n", p.x, p.y, fx, fy);
    CHECK(there);
    CHECK(p.shown);
    m.click();
    CHECK(m.find("Open...", 2) < m.find("Save as...", 2));
    m.key(U_ESC);
    REQUIRE(m.gone("Save as"));
    m.px = static_cast<int>(fx);
    m.py = static_cast<int>(fy);

    // A click on Search on the menu bar: its menu; a click on Find: the dialog. Escape closes it.
    m.to(m.col(1, "Search") + 1, 1);
    m.click();
    const unsigned find = m.find("Find", 3);
    m.to(m.col(find, "Find") + 1, find);
    m.click();
    m.find("Search Text");
    m.key(U_ESC);
    REQUIRE(m.gone("Search Text"));

    // A click on "editor" in the second line: the cursor there (the status line's column).
    const unsigned ed = m.col(first + 1, "editor");
    m.to(ed, first + 1);
    m.click();
    REQUIRE(m.row_has(status, "Line:    2"));
    CHECK(m.row_has(status, "Col:  " + std::to_string(ed - m.col(first + 1, "D-Flat") + 1)));

    // The button held at the line's start and dragged over "D-Flat's ", let go; Del: the selection gone.
    const unsigned d = m.col(first + 1, "D-Flat");
    m.to(d, first + 1);
    m.button(true);
    m.to(d + 9, first + 1);
    m.button(false);
    m.key(U_DEL);
    REQUIRE(m.row_has(first + 1, "editor read this."));
    CHECK(m.row_lacks(first + 1, "D-Flat"));

    // Alt+X: the question (the text changed); No: EDIT ends.
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == m.kernel_handles);
}

TEST(edit_saves_its_options_in_its_bundle_and_reads_them_back_next_time)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(m.row_has(status, "INS"));

    // Options, Insert: overtype (OVER on the status line). Options, Save options: Edit.cfg in the bundle.
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_I);
    REQUIRE(m.row_has(status, "OVER"));
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_S);
    REQUIRE(m.gone("Save options", 3));
    m.alt(U_X);
    REQUIRE(prompt(m));
    CHECK(!m.system_file("System/Commands/EDIT.APP/Edit.cfg").empty());

    // EDIT again: overtype from the start, from Edit.cfg.
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(m.row_has(status, "OVER"));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

/// Options, Insert (overtype), then Options, Save options, and EDIT ended, the shell's prompt (`at`) again: Edit.cfg
/// written in the bundle EDIT took as its own.
static void edit_saves_overtype(Demo &m, unsigned status, const std::string &at)
{
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_I);
    REQUIRE(m.row_has(status, "OVER"));
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_S);
    REQUIRE(m.gone("Save options", 3));
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, at).empty());
}

// (OODOS 2.15, oodos#213) EDIT's bundle is the one it was run from, by argv[0] (PROC_PATH: a bundle's COMMAND.816),
// wherever the current folder is. Guards EDIT guessing it (the current folder's EDIT.APP, else the system's), which goes
// wrong both ways: the system's EDIT run by its path from a folder holding another EDIT.APP, and a copy run by its path
// from a folder holding none.
TEST(edit_finds_its_own_bundle_when_run_by_a_path_from_another_folder)
{
    Demo m;
    unsigned first = 0, status = 0;
    const std::string DOCS = "SYSTEM:/Docs> ";
    command(m, "COPY SYSTEM:/System/Commands/EDIT.APP SYSTEM:/Docs/EDIT.APP");
    REQUIRE(prompt(m));
    command(m, "CD SYSTEM:/Docs");
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());

    // The system's EDIT by its full path, from Docs, which holds the copy: its options saved in the system's bundle.
    edit_up(m, "SYSTEM:/System/Commands/EDIT.APP hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(m.row_has(status, "INS"));
    edit_saves_overtype(m, status, DOCS);
    CHECK(!m.system_file("System/Commands/EDIT.APP/Edit.cfg").empty());
    CHECK(m.system_file("Docs/EDIT.APP/Edit.cfg").empty());

    // The copy by its path, from the root, which holds no EDIT.APP: its own bundle, with no Edit.cfg (insert, not the
    // system's overtype), its own help, and its options saved there.
    command(m, "CD SYSTEM:/");
    REQUIRE(prompt(m));
    edit_up(m, "Docs/EDIT.APP Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(m.row_has(status, "INS"));
    m.alt(U_H);
    m.find("About...");
    m.key(U_H);
    const unsigned help = m.find("Help for Help");
    CHECK(m.find("There are three ways to get into the Help system:", help) > help);
    m.key(U_ESC);
    edit_saves_overtype(m, status, PROMPT);
    CHECK(!m.system_file("Docs/EDIT.APP/Edit.cfg").empty());
}

// ---- (OODOS 2.9, the font manager's milestone 3) the screen's font: Options, Display's Font list, OPTIONS.TXT ----

/// A PSF2 file of the card's fonts (the build's) as a text layer's font: 256 glyphs of 16 bytes.
static std::vector<uint8_t> psf_glyphs(const std::string &psf)
{
    const std::vector<uint8_t> f = read_file(FONTS + "/" + psf);
    REQUIRE(f.size() >= 32 + 4096);
    return std::vector<uint8_t>(f.begin() + 32, f.begin() + 32 + 4096);
}

/// Layer 0's TILE, the font the screen shows (the card's register $13).
static uint16_t screen_font(Demo &m)
{
    return static_cast<uint16_t>(m.card().peek(0x13) | m.card().peek(0x14) << 8);
}

/// The screen's font, once it is `want` (or, `other` true, once it is anything but `want`), within 3 s of the
/// machine's: a font chosen is shown after the dialog's repaint, loaded from its file if it isn't on the card.
static uint16_t screen_font_now(Demo &m, uint16_t want, bool other = false)
{
    m.wait([&] { return (screen_font(m) == want) != other; }, 3000);
    return screen_font(m);
}

/// Options, Display...: the dialog up, the row of its "Font:" said.
static unsigned display_dialog(Demo &m)
{
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_D);
    return m.find("Font:", 2);
}

/// A line at the prompt, and the prompt again.
static void at_prompt(Demo &m, const std::string &line)
{
    command(m, line);
    REQUIRE(prompt(m));
}

// The Font list lists the console's font first, marked, then (2.12, oodos#94: the screen follows any font's cell) each
// family's each size, in name order; a font chosen there is shown at once (layer 0's TILE, its glyphs the file's), Save
// options writes it to OPTIONS.TXT in the bundle, the console keeps its own font when EDIT ends, and the next EDIT
// starts in it. The console's entry chosen again follows the console, saved as an empty FONT=; and with nothing chosen
// EDIT shows whatever FONT made the console's. Guards the choice lost at a restart, the wrong font shown, and the
// console's font changed by a program's choice. EDIT's start, with the font saved and without, is said.
TEST(edit_shows_the_font_chosen_in_display_saves_it_in_options_txt_and_starts_in_it_again)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(screen_font(m) == K_H_FONT);
    const unsigned fy = display_dialog(m);
    const unsigned cy = m.find("OO Term 8x16 (consol", fy);
    // (the list shows four: the others in name order, a family's each size, Fixed's smallest before its larger)
    const unsigned fx = m.find("Fixed 4x6", fy);
    CHECK(cy < fx);
    CHECK(m.find("Fixed 5x7", fy) == fx + 1);
    // Alt+F to the list, s to Spleen 8x16, Enter: chosen, the dialog closed by OK, the screen in Spleen at once.
    m.alt(U_F);
    m.key(U_S); // ('s', the list's jump: firmware 1.2 keeps no Caps Lock)
    REQUIRE(m.find("Spleen 8x16", fy) > fy);
    m.key(U_ENTER);
    REQUIRE(m.gone("Font:", 2));
    const uint16_t spleen = screen_font_now(m, K_H_FONT, true);
    CHECK(spleen > K_H_FONT && spleen <= 0x27F);
    CHECK(m.rig.dp_read(VIDEO_MODULE, spleen, 0, 4096) == psf_glyphs("Spleen/8x16.PSF"));
    // Save options: OPTIONS.TXT beside Edit.cfg.
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_S);
    REQUIRE(m.gone("Save options", 3));
    m.alt(U_X);
    REQUIRE(prompt(m));
    const std::vector<uint8_t> opts = m.system_file("System/Commands/EDIT.APP/OPTIONS.TXT");
    CHECK(std::string(opts.begin(), opts.end()) == "FONT=Spleen 8x16\r\n");
    CHECK(screen_font_now(m, K_H_FONT) == K_H_FONT); // the console's own, as it was

    // EDIT again: in Spleen from its first screen; the list has it chosen, and OK (Enter, the focus on Color) keeps it,
    // the menus answering after (the list, which never had the focus, once left the keyboard lost).
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(screen_font(m) == spleen);
    display_dialog(m);
    m.key(U_ENTER);
    REQUIRE(m.gone("Font:", 2));
    CHECK(screen_font(m) == spleen);
    // The console's entry: the built-in again, followed; saved as FONT= alone.
    display_dialog(m);
    m.alt(U_F);
    m.key(U_HOME);
    m.key(U_ENTER);
    REQUIRE(m.gone("Font:", 2));
    CHECK(screen_font_now(m, K_H_FONT) == K_H_FONT);
    m.alt(U_O);
    m.find("Save options", 3);
    m.key(U_S);
    REQUIRE(m.gone("Save options", 3));
    m.alt(U_X);
    REQUIRE(prompt(m));
    const std::vector<uint8_t> none = m.system_file("System/Commands/EDIT.APP/OPTIONS.TXT");
    CHECK(std::string(none.begin(), none.end()) == "FONT=\r\n");

    // Nothing chosen: EDIT follows the console's font, as FONT set it.
    at_prompt(m, "FONT Spleen");
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(screen_font(m) == spleen);
    m.alt(U_X);
    REQUIRE(prompt(m));
    CHECK(screen_font(m) == spleen);
}

// A saved font that can't be had falls back to the console's font with no error box: one whose file is spoilt, and one
// not installed. Chosen in the Font list, the spoilt one is refused with a message, and the screen keeps its font.
// Guards EDIT failing to start, or starting with an error box, because a font went away or went bad after it was saved.
TEST(edit_falls_back_to_the_consoles_font_without_a_word_when_its_saved_font_is_spoilt_or_gone)
{
    Demo m;
    unsigned first = 0, status = 0;
    at_prompt(m, "MKDIR SYSTEM:/System/Fonts/Spoilt");
    at_prompt(m, "ECHO not a font at all > SYSTEM:/System/Fonts/Spoilt/8x16.PSF");
    at_prompt(m, "ECHO FONT=Spoilt 8x16 > SYSTEM:/System/Commands/EDIT.APP/OPTIONS.TXT");
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(screen_font(m) == K_H_FONT);
    CHECK(m.gone("Error", 2));
    // Chosen in the list (Spleen 8x16, then Spoilt 8x16): refused, said, and the screen as it was.
    const unsigned fy = display_dialog(m);
    m.alt(U_F);
    m.key(U_S);
    m.key(U_S);
    CHECK(m.find("Spoilt 8x16", fy) > m.find("Spleen 8x16", fy));
    m.key(U_ENTER);
    m.find("can't be shown", 2);
    m.key(U_ENTER);
    REQUIRE(m.gone("can't be shown", 2));
    CHECK(screen_font(m) == K_H_FONT);
    m.alt(U_X);
    REQUIRE(prompt(m));

    at_prompt(m, "ECHO FONT=Nothing 8x16 > SYSTEM:/System/Commands/EDIT.APP/OPTIONS.TXT");
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(screen_font(m) == K_H_FONT);
    CHECK(m.gone("Error", 2));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

TEST(edit_r_opens_files_read_only_and_b_shows_it_in_monochrome)
{
    Demo m;
    unsigned first = 0, status = 0;
    // -R: the viewer: its title says so, the status line's flag is R, and a key typed changes nothing.
    edit_up(m, "EDIT -R Docs/hello.txt", first, status, "Hello from the OO-2.");
    CHECK(m.row_has(0, "Edit 1.0 (viewer mode)"));
    CHECK(m.row(status).find(" R ") != std::string::npos);
    // (End after it: once the cursor is at the line's end, the x has been taken, and refused.)
    m.type("x");
    m.key(U_END);
    REQUIRE(m.row_has(status, "Col:  21"));
    CHECK(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_lacks(first, "xHello"));
    const uint16_t colour = m.cell(m.col(0, "Edit 1.0"), 0);
    m.alt(U_X);
    REQUIRE(prompt(m));

    // -b (a switch in either case): D-Flat's monochrome colours: the title's attribute not the colour scheme's.
    edit_up(m, "EDIT -b Docs/hello.txt", first, status, "Hello from the OO-2.");
    const uint16_t mono = m.cell(m.col(0, "Edit 1.0"), 0);
    std::printf("  the title's cell: %04X in colour, %04X with -b\n", colour, mono);
    CHECK((mono >> 8) != (colour >> 8));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

// Guards a word starting with '/' taken for a switch (on OODOS it is a path from the root: the owner, 2026-12-10), and a
// name not found from the current folder.
TEST(edit_takes_a_name_in_the_current_folder_a_path_from_the_root_and_dash_switches_and_slash_r_is_a_file)
{
    Demo m;
    unsigned first = 0, status = 0;
    const std::string DOCS = "SYSTEM:/Docs> ";
    command(m, "CD Docs");
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());

    // A plain name: the current folder's file.
    edit_up(m, "EDIT hello.txt", first, status, "Hello from the OO-2.");
    CHECK(m.row_lacks(0, "(viewer mode)"));
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());

    // A path from the root, from that folder: the same file, not a switch.
    edit_up(m, "EDIT /Docs/Notes/inner.txt", first, status, "A file in a folder in a folder.");
    CHECK(m.row_lacks(0, "(viewer mode)"));
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());

    // A switch with a file: -R, the viewer.
    edit_up(m, "EDIT -R hello.txt", first, status, "Hello from the OO-2.");
    CHECK(m.row_has(0, "(viewer mode)"));
    CHECK(m.row(status).find(" R ") != std::string::npos);
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());

    // /R: a file R in the root, made new; a line typed and File, Save: written there.
    m.start_shown("EDIT /R");
    REQUIRE(m.row_has(1, "Search"));
    CHECK(m.row_lacks(0, "(viewer mode)"));
    status = m.find("Line:    1  Col:   1", 2);
    m.type("Made by EDIT.");
    REQUIRE(m.row_has(status, "*"));
    m.alt(U_F);
    m.find("Save as");
    m.key(U_S);
    REQUIRE(m.row_lacks(status, "*"));
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, DOCS).empty());
    const std::vector<uint8_t> got = m.system_file("R");
    if (std::string(got.begin(), got.end()) != "Made by EDIT.\r\n")
        std::printf("  R holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == "Made by EDIT.\r\n");
}

// (OODOS 2.15, oodos#229) D-Flat's paths are as long as OODOS's, 511 characters: EDIT in a folder deeper than 255
// opens a file there by its name, lists the folder in its dialog and saves as another name there. To 2.14 (MAXPATH 128)
// it lost the current folder there. A whole path that would pass 511 is refused with a message, never cut short.
TEST(edit_opens_lists_and_saves_in_a_folder_whose_path_passes_255_characters_and_refuses_one_past_511)
{
    Demo m;
    unsigned first = 0, status = 0;
    // SYSTEM:/T and five levels of 60-character names below it, each made and gone into: a path of 314 characters.
    auto level = [](unsigned i) {
        const std::string n = "Level" + std::to_string(i) + "_";
        return n + std::string(60 - n.size(), 'x');
    };
    std::string at = "SYSTEM:/T";
    command(m, "MKDIR T");
    REQUIRE(prompt(m));
    command(m, "CD T");
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    for (unsigned i = 1; i <= 5; ++i)
    {
        command(m, "MKDIR " + level(i));
        REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
        at += "/" + level(i);
        command(m, "CD " + level(i));
        REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    }
    REQUIRE(at.size() > 255);
    const std::string rel = at.substr(8);
    command(m, "ECHO Deep in the folders. > A.TXT");
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    // A copy of it by a name of 80 characters, longer than the dialog's field was (64).
    const std::string longname = "Long_" + std::string(71, 'l') + ".TXT";
    command(m, "COPY A.TXT " + longname);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());

    // EDIT A.TXT: the file there, by its name.
    edit_up(m, "EDIT A.TXT", first, status, "Deep in the folders.");
    // File, Open: the dialog lists the folder's files (A.TXT) and its folder above (".."); Esc.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_O);
    const unsigned top = m.find("Open File"), lists = m.find("Volumes:", top) + 1;
    CHECK(m.find("A.TXT", lists) >= lists);
    CHECK(m.find("..", lists) >= lists);
    m.key(U_ESC);
    REQUIRE(m.gone("Open File"));
    // (R229-1) File, Open: A.TXT highlighted in the list of files, then the long name chosen from it (by its first
    // letter, then Enter): that file opens, in a window of its own, not A.TXT again.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_O);
    m.find("Open File");
    m.alt(U_I);
    m.type("a");
    m.type("l");
    m.key(U_ENTER);
    REQUIRE(m.gone("Open File"));
    // (The title as wide as the window: D-Flat's control box is written over its second character.)
    REQUIRE(m.row_has(2, longname.substr(2, 40)));
    // A line typed; File, Save as, B.TXT: written there, beside A.TXT.
    m.with(U_LCTRL, U_END);
    m.type("\rSaved there.");
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    m.find("Save As", 3);
    m.name("B.TXT");
    REQUIRE(m.gone("Save As", 3));
    m.find("B.TXT", 2);
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());

    // (R229-4) A folder of a 180-character name there (a path of 495): Save as a name of 16 there would make 512
    // characters, refused; one of 15 makes 511, written.
    const std::string big = "Big_" + std::string(176, 'b'), name16 = "C" + std::string(11, 'c') + ".TXT",
                      name15 = "D" + std::string(10, 'd') + ".TXT";
    command(m, "MKDIR " + big);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    command(m, "COPY A.TXT " + big);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    at += "/" + big;
    command(m, "CD " + big);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());
    REQUIRE(at.size() + 1 + name16.size() == 512);
    REQUIRE(at.size() + 1 + name15.size() == 511);
    edit_up(m, "EDIT A.TXT", first, status, "Deep in the folders.");
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    m.find("Save As", 3);
    m.name(name16);
    m.find("The path would be longer than", 3);
    m.key(U_ENTER);
    REQUIRE(m.gone("The path would be longer than", 3));
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    m.find("Save As", 3);
    m.name(name15);
    REQUIRE(m.gone("Save As", 3));
    m.find(name15, 2);
    m.alt(U_X);
    REQUIRE(!screen_prompt(m, 30000, at + "> ").empty());

    const std::vector<uint8_t> b = m.system_file(rel + "/B.TXT");
    const std::string bt(b.begin(), b.end());
    CHECK(bt.rfind("Deep in the folders.", 0) == 0);
    CHECK(bt.find("\nSaved there.\r\n") != std::string::npos);
    CHECK(m.system_file(rel + "/" + big + "/" + name16).empty());
    const std::vector<uint8_t> d = m.system_file(rel + "/" + big + "/" + name15);
    CHECK(std::string(d.begin(), d.end()).rfind("Deep in the folders.", 0) == 0);
}

// (OODOS 2.15, oodos#238) A name whose folder isn't there: refused and said ("That folder can't be found:", the folder
// as typed), never taken as the current folder's name. In EDIT's Open and Save As dialogs, which stay open with the
// name in their field; and from EDIT's command line, which opens no window for it. No file is written, there or here.
TEST(edit_says_a_folder_that_cant_be_found_in_its_dialogs_and_from_its_command_line_and_writes_nothing)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // The box over a dialog: its message, the folder on its next row; OK (Enter), and the dialog still there, the
    // name typed still in its field.
    const auto refused = [&](const char *dialog, const std::string &typed) {
        const unsigned y = m.find("That folder can't be found:", 3);
        CHECK(m.row_has(y + 1, "Nosuch"));
        m.key(U_ENTER);
        REQUIRE(m.gone("That folder can't be found:", 3));
        const unsigned top = m.find(dialog, 3);
        CHECK(m.row_has(m.find("Filename:", top), typed));
    };

    // File, Open: Nosuch/Gone_A.TXT.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_O);
    m.find("Open File");
    m.name("Nosuch/Gone_A.TXT");
    refused("Open File", "Nosuch/Gone_A.TXT");
    m.key(U_ESC);
    REQUIRE(m.gone("Open File"));
    CHECK(m.row_has(2, "hello.txt"));
    // File, Save as: Nosuch/Gone_B.TXT.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    m.find("Save As", 3);
    m.name("Nosuch/Gone_B.TXT");
    refused("Save As", "Nosuch/Gone_B.TXT");
    m.key(U_ESC);
    REQUIRE(m.gone("Save As", 3));
    CHECK(m.row_has(2, "hello.txt"));
    m.alt(U_X);
    REQUIRE(prompt(m));

    // EDIT Nosuch/Gone_C.TXT: said as EDIT starts; OK, and no window for it.
    m.start_shown("EDIT Nosuch/Gone_C.TXT");
    const unsigned y = m.find("That folder can't be found:", 3);
    CHECK(m.row_has(y + 1, "Nosuch"));
    m.key(U_ENTER);
    REQUIRE(m.gone("That folder can't be found:", 3));
    CHECK(m.gone("Gone_C.TXT"));
    m.alt(U_X);
    REQUIRE(prompt(m));

    for (const char *n : {"Gone_A.TXT", "Gone_B.TXT", "Gone_C.TXT"})
    {
        CHECK(m.system_file(n).empty());
        CHECK(m.system_file(std::string("Docs/") + n).empty());
    }
}

// (OODOS 2.15, oodos#240) Save As cancelled (Esc) goes back to the document quietly: no box ("No name given - not
// saved." was one, and took the next key), the name as it was, the next key the document's. So for Save (Ctrl+S) of an
// untitled document, whose Save As is cancelled.
TEST(edit_goes_back_to_the_document_quietly_when_save_as_is_cancelled)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // File, Save as; Esc: hello.txt's still, and End goes to its line's end (column 21).
    m.alt(U_F);
    m.find("Save as");
    m.key(U_A);
    m.find("Save As", 3);
    m.key(U_ESC);
    REQUIRE(m.gone("Save As", 3));
    CHECK(m.row_has(2, "hello.txt"));
    m.key(U_END);
    CHECK(m.row_has(status, "Col:  21"));
    // File, New, a line typed; Ctrl+S, its Save As; Esc: Untitled still, and Home goes to the line's start.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_N);
    m.find("Untitled", 2);
    m.type("Not kept.");
    m.with(U_LCTRL, U_S);
    m.find("Save As", 3);
    m.key(U_ESC);
    REQUIRE(m.gone("Save As", 3));
    CHECK(m.row_has(2, "Untitled"));
    m.key(U_HOME);
    CHECK(m.row_has(status, "Col:   1"));
    CHECK(m.row_has(first, "Not kept."));
    // Alt+X: the question for Untitled (hello.txt unchanged); No: EDIT ends.
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == m.kernel_handles);
}

// Guards D-Flat's watch box drawn over a dialog (it wrote its turning hand straight to the screen each clock tick, over
// the "Tabs detected" question's No button), and the busy state left on after a load.
TEST(edit_is_busy_with_an_hourglass_and_says_loading_and_draws_nothing_over_its_question)
{
    Demo m;
    constexpr unsigned STATUS = 29;
    m.start_shown("EDIT Docs/tabs.txt");
    // The tabs found: D-Flat's question, while EDIT is busy loading. The pointer is the arrow while it waits.
    const unsigned q = m.find("Tabs detected", 2, 15000);
    const unsigned buttons = m.find("Yes", q);
    REQUIRE(m.row_has(buttons, " No ")); // (the dialog drawn, and its focus set, a moment later)
    REQUIRE(m.calm());
    const unsigned no = m.col(buttons, " No ") + 1;
    const uint16_t no_cell = m.cell(no, buttons);
    CHECK(m.row_has(STATUS, "Loading..."));
    CHECK(!m.pointer().busy);
    CHECK(m.pointer().width == 8);
    // Across EDIT's timers, not a cell above the status bar changes: nothing is drawn over the question. ((oodos#222)
    // Looked at each time EDIT, woken by its deadline with no key, has done its timers' work and waits again
    // (kernel_rig.h's timer_wakes), TIMER_WAKES times, in place of 2.5 s.)
    const std::vector<uint8_t> was = m.screen(STATUS);
    unsigned changed = 0;
    const unsigned long from = m.now();
    for (unsigned i = 0; i < TIMER_WAKES; ++i)
    {
        REQUIRE(timer_wakes(m, "EDIT", 1));
        const std::vector<uint8_t> now = m.screen(STATUS);
        for (size_t b = 0; b < was.size() && b < now.size(); ++b)
            if (now[b] != was[b] && changed++ < 4)
                std::printf("  cell (%zu, %zu) changed: %02X to %02X\n", (b / 2) % COLS, b / 2 / COLS, was[b], now[b]);
    }
    m.took("EDIT's timers, the question up", from);
    CHECK(changed == 0);
    CHECK(m.cell(no, buttons) == no_cell);
    CHECK(!m.pointer().busy);

    // Yes: the tabs expanded as the file loads. Meanwhile the pointer is the hourglass (16 x 16, its image white and
    // black, not the arrow's) and the status bar says it is loading.
    const unsigned long t = m.now();
    REQUIRE(m.rig.usb_key(U_ENTER, true)); // ((oodos#207) not key(): the load watched while it runs, not after)
    REQUIRE(m.rig.usb_key(U_ENTER, false));
    std::vector<uint8_t> glass; // the busy pointer's image, as first seen
    const bool loaded = m.wait([&] {
        const Demo::Pointer p = m.pointer();
        if (glass.empty() && p.busy && p.width == 16 && m.row(STATUS).find("Loading...") != std::string::npos)
            glass = p.image;
        return m.row(STATUS).find("Loading...") == std::string::npos;
    }, 30000);
    REQUIRE(loaded);
    m.took("tabs.txt loaded, from Yes", t);
    REQUIRE(glass.size() >= 256);
    // An hourglass: full across at the top and the foot, narrow at the waist (clear at its sides, drawn in its middle).
    for (unsigned x = 0; x < 16; ++x)
    {
        CHECK(glass[x] != 0);
        CHECK(glass[15 * 16 + x] != 0);
    }
    for (unsigned x = 0; x < 16; ++x)
        CHECK((glass[7 * 16 + x] != 0) == (x >= 4 && x < 12));

    // Done: the file shown, the arrow back, and the busy message gone (EDIT's own line and column in its place).
    // (Each tab to the next column of 4.)
    const unsigned first = m.find("1   A line with a tab in it,    and another, for EDIT", 2);
    CHECK(m.row_has(first + 1, "2   A line with a tab in it,    and another, for EDIT"));
    CHECK(m.row_has(first + 9, "10  A line with a tab in it,    and another, for EDIT"));
    // Ctrl+End: the file's last lines, whole (it was read in pieces).
    m.with(U_LCTRL, U_END);
    const unsigned last = m.find("640 A line with a tab in it,    and another, for EDIT", 2);
    CHECK(m.row_has(last - 1, "639 A line with a tab in it,    and another, for EDIT"));
    m.with(U_LCTRL, U_HOME);
    CHECK(m.row_has(STATUS, "Line:    1  Col:   1"));
    CHECK(m.row_lacks(STATUS, "Busy"));
    CHECK(!m.pointer().busy);
    CHECK(m.pointer().width == 8);

    m.alt(U_X);
    REQUIRE(prompt(m));
    CHECK(m.card().handles() == m.kernel_handles);
}

// Guards the text cursor drawn in light grey whatever the text's colours: on EDIT's black on light grey it couldn't be
// seen, and as an opaque block in insert mode it hid the character under it.
TEST(edit_shows_a_blinking_cursor_in_the_texts_colour_over_the_character_under_it)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // Down: the cursor to "D-Flat's" on the second line.
    m.key(0x51);
    REQUIRE(m.row_has(status, "Line:    2"));
    const unsigned cx = m.col(first + 1, "D-Flat"), cy = first + 1;
    REQUIRE(m.wait([&] { const auto c = m.cursor(); return c.x == cx * 8 && c.y == cy * 16; }, 2000));
    // The rows its shape covers.
    const std::vector<unsigned> rows = m.cursor().rows;
    REQUIRE(!rows.empty());

    // Frames a little under half a blink apart, over two blinks: in one at least, every pixel of those rows of the cell
    // differs from the cell's background (the sprite's cursor, seen), or (2.13) from the same pixel in another frame
    // (the card's, the cell's colours swapped, seen); in one at least, some differ from the background and some don't
    // (the "D", seen).
    bool cursor = false, character = false;
    const bool swapped = m.cursor().swapped;
    std::vector<std::vector<uint32_t>> seen;
    for (int i = 0; i < 7; ++i)
    {
        const std::vector<uint32_t> f = m.frame();
        const uint32_t bg = f[(cy * 16) * 640 + cx * 8]; // (the cell's top row: blank in the font, and no cursor)
        unsigned ink = 0, all = 0;
        std::vector<uint32_t> px;
        for (unsigned r : rows)
            for (unsigned x = 0; x < 8; ++x, ++all)
            {
                px.push_back(f[(cy * 16 + r) * 640 + cx * 8 + x]);
                ink += px.back() != bg;
            }
        if (!swapped)
            cursor = cursor || ink == all;
        for (const std::vector<uint32_t> &o : seen)
        {
            unsigned diff = 0;
            for (size_t k = 0; k < px.size(); ++k)
                diff += px[k] != o[k];
            cursor = cursor || (swapped && diff == all);
        }
        seen.push_back(px);
        character = character || (ink > 0 && ink < all);
        m.rig.run_for(ms(90)); // (time is the subject: samples just under half a blink apart)
    }
    CHECK(cursor);
    CHECK(character);

    // (2.12, the owner 2026-12-17) Insert: overtype, in its own shape: an underline at the cell's foot, where insert's
    // block starts higher.
    m.key(0x49);
    REQUIRE(m.row_has(status, "OVER"));
    std::vector<unsigned> over;
    REQUIRE(m.wait([&] {
        over = m.cursor().rows;
        return over != rows;
    }, 2000));
    CHECK((!over.empty() && over.front() > rows.front() && over.back() == 15));

    m.alt(U_X);
    REQUIRE(prompt(m));
}

// Guards the sprites' cursor and pointer on a card that doesn't draw them itself (2.13, oodos#125 and #140: the
// terminal falls back to 2.12's sprites without the card's feature bits): EDIT's cursor is sprite 1 on its cell, in
// its shape's rows, the card's own cursor and pointer unused; the pointer is sprite 0, where the mouse is.
TEST(edit_shows_its_cursor_and_pointer_as_sprites_on_a_card_that_doesnt_draw_them)
{
    Demo m(card_media(DFCARD), true);
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(!m.card_draws("h_cur"));
    REQUIRE(!m.card_draws("h_ptr"));
    REQUIRE(m.wait([&] { const auto c = m.sprite(1); return c.depth == 3 && c.y == first * 16; }, 2000));
    CHECK(!m.cursor().rows.empty());
    CHECK((m.card().peek(0x70) & 1) == 0); // CURCTL: the card's cursor hidden
    const unsigned fx = m.col(1, "File") * 8 + 4, fy = 1 * 16 + 8;
    m.usb().mouse_to(static_cast<int>(fx), static_cast<int>(fy));
    REQUIRE(m.wait([&] { const auto p = m.sprite(0); return p.x == fx && p.y == fy && p.depth == 3; }, 2000));
    CHECK((m.card().peek(0x30) & 1) == 0); // PTRCTL: the card's pointer hidden
    m.alt(U_X);
    REQUIRE(prompt(m));
}

// Guards a click whose press and release reach the program together: within one of the port's passes, both in one
// IN_READ. Each event carries the buttons as they were, and the port takes them in order, one change a pass, so D-Flat
// sees the press and then the release, as it does a slower click. (A press and release given to the card with no time
// between, as the web page can on a slow host, are the next case's.)
TEST(edit_takes_a_quick_click_whose_press_and_release_come_together)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    const unsigned fx = m.col(1, "File") * 8 + 4, fy = 1 * 16 + 8;
    m.usb().mouse_to(static_cast<int>(fx), static_cast<int>(fy));
    REQUIRE(m.wait([&] { const auto p = m.pointer(); return p.x == fx && p.y == fy; }, 2000));
    m.usb().mouse_buttons(1);
    m.rig.run_for(us(100)); // (enough for the kernel's handler to read the press; far less than a pass)
    m.usb().mouse_buttons(0);
    CHECK(m.find("Open...", 2) < m.find("Save as...", 2));
    m.key(U_ESC);
    REQUIRE(m.gone("Save as"));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

// Guards a click whose press and release are given to the card back to back, with no machine time between, as the web
// page can on a slow host when both land between two of its runs of the machine. The USB card paces button changes as
// a real mouse's reports are paced (ooe-6502 456d258: it makes the release only once the machine has read the press,
// 1 ms after it at least), so the kernel's handler reads the press, then the release, and EDIT's File menu opens.
TEST(edit_takes_a_click_whose_press_and_release_are_given_back_to_back)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    const unsigned fx = m.col(1, "File") * 8 + 4, fy = 1 * 16 + 8;
    m.usb().mouse_to(static_cast<int>(fx), static_cast<int>(fy));
    REQUIRE(m.wait([&] { const auto p = m.pointer(); return p.x == fx && p.y == fy; }, 2000));
    m.usb().mouse_buttons(1);
    m.usb().mouse_buttons(0);
    CHECK(m.find("Open...", 2) < m.find("Save as...", 2));
    m.key(U_ESC);
    REQUIRE(m.gone("Save as"));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

/// The status line's column (its "Col:" number).
static int status_col(Demo &m, unsigned status)
{
    const std::string r = m.row(status);
    const size_t at = r.find("Col:");
    return at == std::string::npos ? -1 : std::atoi(r.c_str() + at + 4);
}

/// The machine's time from a key going down (`mod` held, if not 0) to the status line changing: a measurement, said,
/// not checked.
static void key_time(Demo &m, const char *what, uint8_t usage, uint8_t mod, unsigned status)
{
    REQUIRE(m.calm());
    if (mod)
    {
        REQUIRE(m.rig.usb_key(mod, true));
        REQUIRE(m.calm());
    }
    const std::string was = m.row(status);
    const uint64_t c0 = m.rig.cycles();
    REQUIRE(m.rig.usb_key(usage, true));
    bool changed = false;
    for (int i = 0; i < 20000 && !changed; ++i)
    {
        m.rig.run_for(us(100));
        changed = m.row(status) != was;
    }
    const double t = static_cast<double>(m.rig.cycles() - c0) * 1000.0 / static_cast<double>(m.rig.cpu_hz());
    REQUIRE(m.rig.usb_key(usage, false));
    REQUIRE(m.calm());
    if (mod)
    {
        REQUIRE(m.rig.usb_key(mod, false));
        REQUIRE(m.calm());
    }
    REQUIRE(changed);
    std::printf("  %s, key down to the status line: %.1f ms of the machine's\n", what, t);
}

// Guards the keyboard after a click on the application window's resize corner (its bottom right cell, 79,29): D-Flat
// starts sizing the window, and sizing hides and shows it; it had the focus from the click, so hidden it left the focus
// with no window and every key went nowhere. Shown again, the focus goes to the document (the port's applicat.c).
TEST(edit_keeps_the_keyboard_after_a_click_on_its_resize_corner)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    key_time(m, "EDIT, the first character typed in a two-line file", U_X, 0, status);
    key_time(m, "EDIT, the next", U_X, 0, status);
    key_time(m, "EDIT, Right", 0x4F, 0, status);
    m.key(U_HOME);
    m.key(U_DEL);
    m.key(U_DEL);
    REQUIRE(m.row_lacks(first, "XHello"));
    m.to(79, 29);
    m.click();
    REQUIRE(m.calm());
    m.alt(U_F);
    CHECK(m.find("Save as", 2) > 1);
    m.key(U_ESC);
    REQUIRE(m.gone("Save as"));
    m.type("Q");
    CHECK(m.row_has(first, "QHello from the OO-2."));
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
}

// Guards a held key against running on after it is let go. The USB card repeats a held key every 33 ms; typing at the
// top of Docs/tabs.txt (640 lines) takes EDIT longer than that for each character, so repeats came faster than they
// were taken, queued, and went on being typed for a second and more after the key was let go. The port now drops a
// repeat that comes while D-Flat hasn't taken the key before it (oo2input.c), so the typing stops within a repeat.
TEST(edit_stops_typing_a_held_key_when_it_is_let_go)
{
    Demo m;
    constexpr unsigned STATUS = 29;
    m.start_shown("EDIT Docs/tabs.txt");
    m.find("Tabs detected", 2, 15000);
    REQUIRE(m.calm());
    m.key(U_ENTER);
    REQUIRE(m.wait([&] { return m.row(STATUS).find("Line:") != std::string::npos; }, 30000));
    m.with(U_LCTRL, U_HOME);
    REQUIRE(m.row_has(STATUS, "Line:    1  Col:   1"));
    key_time(m, "EDIT, a character typed at the top of a 640-line file", U_X, 0, STATUS);
    key_time(m, "EDIT, the next", U_X, 0, STATUS);
    key_time(m, "EDIT, Down", 0x51, 0, STATUS);
    key_time(m, "EDIT, Up", 0x52, 0, STATUS);
    // X held for the card's delay (500 ms) and some 24 repeats, then let go.
    REQUIRE(m.rig.usb_key(U_X, true));
    m.rig.run_for(ms(1300));
    const int held = status_col(m, STATUS);
    const unsigned long up = m.now();
    REQUIRE(m.rig.usb_key(U_X, false));
    // ((oodos#222) Until the typing has stopped: the machine quiet, the keys read and acted on, EDIT waiting for the
    // next (kernel_rig.h's quiet), in place of 3 s; the column's last change noted as it goes, a measurement.)
    int last = held;
    unsigned long last_at = up;
    REQUIRE(run_until(
        m,
        [&] {
            const int c = status_col(m, STATUS);
            if (c != last)
            {
                last = c;
                last_at = m.now();
            }
            return quiet(m);
        },
        15000));
    std::printf("  X held 1,300 ms: column %d when let go, %d at the end, the last change %lu ms after\n", held, last,
                last_at - up);
    CHECK(held > 5);            // (it repeated)
    CHECK(last - held <= 2);    // the character in hand, and one repeat taken while it was
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
}

// Guards Ctrl+Down and Ctrl+Del as keys of their own. The PC's BIOS codes for them (0x91, 0x93), with D-Flat's rule
// (0x1000 | scan | 0x80), were Alt+W's and Alt+R's, so Ctrl+Down opened EDIT's Window menu (and the keypad's Ctrl+Del
// the IDE's Run menu). The port gives them codes of their own (keys.h), which nothing in D-Flat or EDIT acts on, as
// D-Flat's keys table has neither.
TEST(edit_takes_ctrl_down_and_ctrl_del_as_keys_of_their_own)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.with(U_LCTRL, 0x51);
    REQUIRE(m.calm());
    CHECK(m.gone("Close all", 2, 0)); // (a line of the Window menu)
    // (Ctrl with the Delete key is the USB card's Ctrl-Reset, which no program sees; the keypad's Delete, Num Lock
    // off, comes to the port as the same editing key.)
    m.with(U_LCTRL, 0x63);
    REQUIRE(m.calm());
    CHECK(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(status, "Line:    1  Col:   1"));
    m.type("Q");
    CHECK(m.row_has(first, "QHello from the OO-2."));
    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
}

// ---- EDIT's Undo and Redo (hw/future/undo.md): D-Flat's edit box, many steps back and forward ----------------------

namespace
{
    unsigned undo_seed();
    constexpr uint8_t U_Y = 0x1C, U_Z = 0x1D, U_UP = 0x52, U_DOWN = 0x51, U_LEFT = 0x50, U_RIGHT = 0x4F;

    /// A key with two modifiers held (Shift+Ctrl+End, Shift+Alt+Backspace).
    void with2(Demo &m, uint8_t mod1, uint8_t mod2, uint8_t usage)
    {
        REQUIRE(m.rig.usb_key(mod1, true));
        REQUIRE(m.rig.usb_key(mod2, true));
        m.key(usage);
        REQUIRE(m.rig.usb_key(mod2, false));
        REQUIRE(m.rig.usb_key(mod1, false));
        REQUIRE(m.calm());
    }
    /// A key pressed n times with Shift held throughout (a block marked from the keyboard).
    void shifted(Demo &m, uint8_t usage, unsigned n)
    {
        REQUIRE(m.rig.usb_key(U_LSHIFT, true));
        for (unsigned i = 0; i < n; ++i)
            m.key(usage);
        REQUIRE(m.rig.usb_key(U_LSHIFT, false));
        REQUIRE(m.calm());
    }
    void undo(Demo &m) { m.with(U_LCTRL, U_Z); }
    void redo(Demo &m) { m.with(U_LCTRL, U_Y); }

    /// EDIT ended: Alt+X, and No if it asks to save.
    void edit_quit(Demo &m, bool asks)
    {
        m.alt(U_X);
        if (asks)
        {
            m.find("has not been saved yet");
            m.key(U_N);
        }
        REQUIRE(prompt(m));
    }
} // namespace

// (oodos#9) EDIT's Help, All help...: HELP runs on the whole screen, at its index of every book; Esc, and EDIT is back
// as it was, its document in focus. F1 on All help... shows its page, whose link to the system's book (<OODOS/HELP>)
// is plain text in the help box, in the page's colours, and Tab and Enter find no link to follow. Guards HELP not run,
// EDIT not back or not taking keys, or a link to another book shown as one that leads nowhere.
TEST(edit_s_all_help_runs_help_and_comes_back_and_a_link_to_another_book_is_plain_text)
{
    constexpr uint8_t U_L = 0x0F, U_F1 = 0x3A;
    Demo m;
    m.start_shown("EDIT Docs/hello.txt");
    REQUIRE(m.row_has(0, "Edit 1.0"));
    m.find("Hello from the OO-2.", 2);
    m.alt(U_H);
    m.find("All help...");
    // (2.12) HELP's screen and EDIT's are each the terminal's second screen, in turn: told apart by row 0.
    const auto up = [&](const char *row0) {
        return m.wait([&] {
            if (!m.second())
                return false;
            m.text = m.map();
            return m.row(0).find(row0) != std::string::npos;
        }, 15000);
    };
    const unsigned long t = m.now();
    m.key(U_L);
    REQUIRE(up(" HELP  .  Index"));
    m.find("OODOS  the system");
    m.find("EDIT   the editor");
    m.took("All help... to HELP's index", t);
    const unsigned long back = m.now();
    m.key(U_ESC);
    REQUIRE(up("Edit 1.0"));
    m.find("Hello from the OO-2.", 2);
    m.took("Esc in HELP to EDIT's screen again", back);
    m.type("Z");
    m.find("ZHello from the OO-2.", 2);

    // F1 on All help...: its page; "HELP" at the end of its last line is plain, not a link.
    m.alt(U_H);
    m.find("All help...");
    m.key(U_HOME); // (the menu opens at the item chosen last)
    for (int i = 0; i < 4; ++i)
        m.key(U_DOWN);
    m.key(U_F1);
    const unsigned title = m.find("The All Help Command");
    const unsigned y = m.find("the system's book says more, under HELP.", title);
    const unsigned x = m.col(y, "under HELP.");
    const uint8_t page = static_cast<uint8_t>(m.cell(x, y) >> 8);
    for (unsigned i = 6; i < 10; ++i)
        CHECK(m.attr(x + i, y, page));
    m.key(U_TAB);
    m.key(U_ENTER);
    REQUIRE(m.calm());
    CHECK(m.row_has(title, "The All Help Command"));
    for (unsigned i = 6; i < 10; ++i)
        CHECK(m.attr(x + i, y, page));
    m.key(U_ESC);
    REQUIRE(m.gone("The All Help Command"));
    m.key(U_ESC);
    m.key(U_ESC);
    edit_quit(m, true);
}

// (oodos#60) A definition in EDIT's help stays until a key or a click: EDIT with no file, F1, Tab to "function keys",
// Enter: its box shows, and is still there a second later (on the PC it waited for Enter to be let go, which the
// port can't see, so it closed at once). A key closes it, and only it: the help window stays. Enter again, and a click
// closes it the same way. Guards the box closing at once, or the key or click that closes it acting on the help too.
TEST(edit_s_help_shows_a_definition_until_a_key_or_a_click)
{
    constexpr uint8_t U_F1 = 0x3A;
    Demo m;
    m.start_shown("EDIT");
    REQUIRE(m.row_has(0, "Edit 1.0"));
    m.key(U_F1);
    const unsigned page = m.find("function keys");
    m.key(U_TAB);
    m.key(U_ENTER);
    const unsigned def = m.find("Function keys are key combinations that");
    REQUIRE(timer_wakes(m, "EDIT", TIMER_WAKES)); // ((oodos#222) EDIT woken on its own, in place of 1 s)
    CHECK(m.row_has(def, "Function keys are key combinations that"));
    // A key: the box goes, the help window stays (Esc taken by the box, not passed to the help).
    m.key(U_ESC);
    CHECK(m.gone("Function keys are key combinations that"));
    CHECK(m.row_has(page, "function keys"));
    // Enter again: the box; a click (away from any link): the box goes, the help stays.
    m.key(U_ENTER);
    m.find("Function keys are key combinations that");
    REQUIRE(timer_wakes(m, "EDIT", TIMER_WAKES));
    CHECK(m.row_has(def, "Function keys are key combinations that"));
    m.to(70, 28);
    m.click();
    CHECK(m.gone("Function keys are key combinations that"));
    CHECK(m.row_has(page, "function keys"));
    m.key(U_ESC);
    REQUIRE(m.gone("function keys"));
    edit_quit(m, false);
}

// (oodos#148) EDIT starts without reading its help file, and F1 reads it: EDIT typed at the prompt, and run until its
// screen is up and for 2 s after, each system call watched, and no FS_OPEN of EDIT.HLP among them; then F1, watched the
// same way until its help page is up, and EDIT.HLP opened for it. Guards the help file read at the start again (about
// half of Basic's IDE's start), or help that no longer opens when it is first asked for.
TEST(edit_starts_without_its_help_file_and_reads_it_at_f1)
{
    constexpr uint8_t U_F1 = 0x3A;
    Demo m;
    // FS_OPENs of a path ending ".HLP" (any case), counted at OS_CALL's entry: the block at A/Y, its path at +4.
    unsigned opens = 0;
    const auto watch = [&](const std::function<bool()> &done) {
        return [&, done](const ooe::test_api::Rig &r) {
            const auto &g = r.regs816();
            if (g.x == 0x0304) // FS_OPEN
            {
                const uint32_t opb = static_cast<uint32_t>(g.y & 0xFF) << 16 | g.a;
                const uint32_t at = r.peek_cpu(opb + 4) | r.peek_cpu(opb + 5) << 8 | r.peek_cpu(opb + 6) << 16;
                std::string path;
                for (uint32_t i = 0; i < 128; ++i)
                {
                    const char c = static_cast<char>(r.peek_cpu(at + i));
                    if (c == 0)
                        break;
                    path += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
                }
                if (path.size() >= 4 && path.compare(path.size() - 4, 4, ".HLP") == 0)
                    ++opens;
            }
            return done();
        };
    };
    // (Looked at without running the machine, as the calls are watched.)
    const auto shown = [&](const char *text) {
        for (unsigned y = 0; y < m.rows; ++y)
            if (m.row(y).find(text) != std::string::npos)
                return true;
        return false;
    };
    command(m, "EDIT");
    m.rig.break_at_long(0x00F800, ms(15000), watch([&] { return m.second(); }));
    REQUIRE(m.second());
    m.screen_is();
    m.rig.break_at_long(0x00F800, ms(15000), watch([&] { return shown("Edit 1.0"); }));
    REQUIRE(m.row_has(0, "Edit 1.0", 0));
    // ((oodos#222) Watched until EDIT, its start done, has waited in IN_WAIT and been woken by its own deadline
    // TIMER_WAKES times (each IN_WAIT after its first is one: no key comes), in place of 2 s.)
    unsigned waits = 0;
    REQUIRE(m.rig.break_at_long(0x00F800, ms(15000), watch([&] {
        waits += m.rig.regs816().x == IN_WAIT;
        return waits > TIMER_WAKES;
    })));
    REQUIRE(waits > TIMER_WAKES);
    std::printf("  EDIT started: %u opens of its help file\n", opens);
    CHECK(opens == 0);
    // F1: the help page, and the file read for it. ((oodos#222) F1 let go once the kernel has read its press, not
    // after 30 ms.)
    REQUIRE(m.rig.usb_key(U_F1, true));
    REQUIRE(m.rig.break_at_long(0x00F800, ms(5000), watch([&] { return usb_idle(m); })));
    REQUIRE(usb_idle(m));
    REQUIRE(m.rig.usb_key(U_F1, false));
    m.rig.break_at_long(0x00F800, ms(5000), watch([&] { return shown("function keys"); }));
    std::printf("  F1: %u opens of the help file\n", opens);
    CHECK(opens >= 1);
    m.find("function keys");
    m.key(U_ESC);
    REQUIRE(m.gone("function keys"));
    edit_quit(m, false);
}

// Guards Undo and Redo by all four keys, and typing taken back a word at a time: a word and the blanks after it is a
// step, Enter the last of its step; Undo puts the cursor back where it was, Redo after what it made again.
TEST(edit_undoes_and_redoes_typing_a_word_at_a_time_by_all_four_keys)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.with(U_LCTRL, U_END);
    m.type("\rone two three");
    REQUIRE(m.row_has(first + 2, "one two three"));
    undo(m); // Ctrl+Z: "three"
    REQUIRE(m.row_lacks(first + 2, "three"));
    CHECK(m.row_has(first + 2, "one two"));
    CHECK(m.row_has(status, "Line:    3  Col:   9"));
    m.alt(U_BS); // Alt+Backspace: "two "
    REQUIRE(m.row_lacks(first + 2, "two"));
    CHECK(m.row_has(first + 2, "one"));
    undo(m); // "one "
    REQUIRE(m.row_lacks(first + 2, "one"));
    CHECK(m.row_has(status, "Line:    3  Col:   1"));
    undo(m); // Enter
    REQUIRE(m.row_has(status, "Line:    2  Col:  27"));
    redo(m); // Ctrl+Y: Enter again
    REQUIRE(m.row_has(status, "Line:    3  Col:   1"));
    with2(m, U_LSHIFT, U_LALT, U_BS); // Shift+Alt+Backspace: "one "
    REQUIRE(m.row_has(first + 2, "one"));
    CHECK(m.row_has(status, "Line:    3  Col:   5"));
    redo(m);
    redo(m);
    REQUIRE(m.row_has(first + 2, "one two three"));
    CHECK(m.row_has(status, "Line:    3  Col:  14"));
    // Nothing more to redo: the text as it is.
    redo(m);
    REQUIRE(m.calm());
    CHECK(m.row_has(first + 2, "one two three"));
    edit_quit(m, true);
}

// Guards a run of Backspace and a run of Del each one step, the cursor back where it was before the run, and a block
// typed over: its deletion and the word typed one step, Undo giving the block back, marked.
TEST(edit_undoes_a_run_of_backspace_or_del_and_a_block_typed_over_as_one_step_with_the_block_back)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.key(U_END);
    for (int i = 0; i < 3; ++i)
        m.key(U_BS);
    REQUIRE(m.row_lacks(first, "OO-2"));
    CHECK(m.row_has(first, "Hello from the OO"));
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(status, "Col:  21"));
    m.key(U_HOME);
    for (int i = 0; i < 6; ++i)
        m.key(U_DEL);
    REQUIRE(m.row_lacks(first, "Hello"));
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(status, "Col:   1"));

    // "from" marked (Shift+Right four times from its start) and typed over by "to": one step.
    for (int i = 0; i < 6; ++i)
        m.key(U_RIGHT);
    const unsigned x = m.col(first, "from");
    const uint8_t plain = static_cast<uint8_t>(m.cell(x, first) >> 8);
    shifted(m, U_RIGHT, 4);
    m.type("to");
    REQUIRE(m.row_has(first, "Hello to the OO-2."));
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    // The block marked again: its cells in the block's colours, the cell after it not.
    const uint8_t marked = static_cast<uint8_t>(m.cell(x, first) >> 8);
    if (marked == plain)
        std::printf("  'from' is in %02X after Undo, as it was unmarked\n", marked);
    CHECK(marked != plain);
    CHECK(static_cast<uint8_t>(m.cell(x + 3, first) >> 8) == marked);
    CHECK(static_cast<uint8_t>(m.cell(x + 5, first) >> 8) == plain);
    CHECK(m.row_has(status, "Col:  11")); // where it was when "to" was typed: the block's end
    redo(m);
    REQUIRE(m.row_has(first, "Hello to the OO-2."));
    edit_quit(m, true);
}

// Guards Cut and Paste each as one step of Undo and of Redo. (Replace's "replace every match" as one step:
// edit_replaces_every_match_round_the_whole_text_from_the_middle_as_one_step.)
TEST(edit_undoes_and_redoes_a_cut_and_a_paste_each_as_one_step)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.with(U_LSHIFT, U_END);
    m.with(U_LCTRL, U_X);
    REQUIRE(m.row_lacks(first, "Hello"));
    m.key(U_DOWN);
    m.key(U_END);
    m.with(U_LCTRL, U_V);
    REQUIRE(m.row_has(first + 1, "read this.Hello from the OO-2."));
    undo(m); // the paste
    REQUIRE(m.row_lacks(first + 1, "this.Hello"));
    CHECK(m.row_lacks(first, "Hello"));
    undo(m); // the cut
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    redo(m);
    REQUIRE(m.row_lacks(first, "Hello"));
    redo(m);
    REQUIRE(m.row_has(first + 1, "read this.Hello from the OO-2."));
    undo(m);
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    edit_quit(m, false); // (undone back to the text as loaded: nothing to save)
}

// Guards Save keeping the history, and the changed mark following the text: undone back to what was saved, the text
// is unchanged (no "*", and Alt+X asks nothing); undone past it, changed again.
TEST(edit_keeps_its_history_past_a_save_and_its_changed_mark_follows_the_text)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.with(U_LCTRL, U_END);
    m.type("\rSaved.");
    REQUIRE(m.row_has(status, "*"));
    m.with(U_LCTRL, U_S);
    REQUIRE(m.row_lacks(status, "*"));
    m.type("More");
    REQUIRE(m.row_has(first + 2, "Saved.More"));
    REQUIRE(m.row_has(status, "*"));
    undo(m);
    REQUIRE(m.row_lacks(first + 2, "More"));
    CHECK(m.row_lacks(status, "*"));
    undo(m);
    REQUIRE(m.row_lacks(first + 2, "Saved."));
    CHECK(m.row_has(status, "*"));
    redo(m);
    REQUIRE(m.row_has(first + 2, "Saved."));
    CHECK(m.row_lacks(status, "*"));
    edit_quit(m, false);
    const std::vector<uint8_t> got = m.system_file("Docs/hello.txt");
    const std::string want = "Hello from the OO-2.\r\nD-Flat's editor read this.\r\nSaved.\r\n";
    if (std::string(got.begin(), got.end()) != want)
        std::printf("  hello.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == want);
}

// Guards a history for each window: Undo in one changes nothing in another. And the one-line boxes in dialogs keep
// none: Ctrl+Z in Find's text changes neither it nor the document.
TEST(edit_keeps_a_history_for_each_window_and_none_in_a_dialogs_text_box)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.type("AAA");
    REQUIRE(m.row_has(first, "AAAHello"));
    // Find: "abc" typed, Ctrl+Z: the box still holds it, the document still "AAAHello". Escape.
    m.alt(U_S);
    m.find("Replace", 2);
    m.key(U_F);
    const unsigned dlg = m.find("Search Text");
    m.type("abc");
    const unsigned field = m.find("abc", dlg);
    undo(m);
    REQUIRE(m.calm());
    CHECK(m.row_has(field, "abc"));
    m.key(U_ESC);
    REQUIRE(m.gone("Search Text"));
    CHECK(m.row_has(first, "AAAHello"));

    // File, New: "BBB" typed there, then undone. Back to hello.txt (Alt+F6): "AAA" still; undone there.
    m.alt(U_F);
    m.find("Save as");
    m.key(U_N);
    m.find("Untitled", 2);
    m.type("BBB");
    const unsigned b = m.find("BBB", 2);
    undo(m);
    REQUIRE(m.row_lacks(b, "BBB"));
    m.alt(0x3F); // Alt+F6
    REQUIRE(m.find("AAAHello", 2) == first);
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_lacks(first, "AAA"));
    // The other window's Redo still there.
    m.alt(0x3F);
    m.find("Untitled", 2);
    redo(m);
    CHECK(m.find("BBB", 2) == b);
    edit_quit(m, true);
}

// Guards the Edit menu: Undo and Redo dim with nothing to undo or redo, enabled once there is, Redo showing Ctrl+Y;
// and in the viewer (-R), both dim and Ctrl+Z changing nothing.
TEST(edit_menu_shows_undo_and_redo_dim_or_enabled_and_the_viewer_has_neither)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // The menu's item colours: Paragraph is always enabled in an editable document, Cut dim with no block.
    auto look = [&](bool undo_on, bool redo_on) {
        m.alt(U_E);
        const unsigned para = m.find("Paragraph", 2);
        const unsigned u = m.find("Undo", 2), r = m.find("Redo", 2), c = m.find("Cut", 2);
        CHECK(m.row_has(r, "Ctrl+Y"));
        CHECK(m.row_has(u, "Ctrl+Z"));
        // (Each read at a letter that isn't the item's highlighted one: "P", "C", "R" and Undo's "n".)
        const uint8_t on = static_cast<uint8_t>(m.cell(m.col(para, "Paragraph"), para) >> 8);
        const uint8_t off = static_cast<uint8_t>(m.cell(m.col(c, "Cut"), c) >> 8);
        const uint8_t ua = static_cast<uint8_t>(m.cell(m.col(u, "Undo") + 1, u) >> 8);
        const uint8_t ra = static_cast<uint8_t>(m.cell(m.col(r, "Redo"), r) >> 8);
        // (Undo, the first item, may carry the selection bar: then it is neither colour, and isn't checked here.)
        if (ua == on || ua == off)
            CHECK((ua == on) == undo_on);
        CHECK(on != off);
        if (ra != (redo_on ? on : off))
            std::printf("  Redo's colour %02X; enabled %02X, dim %02X\n", ra, on, off);
        CHECK(ra == (redo_on ? on : off));
        m.key(U_ESC);
        m.key(U_ESC);
        REQUIRE(m.gone("Paragraph", 2));
    };
    look(false, false);
    m.type("Q");
    REQUIRE(m.row_has(first, "QHello"));
    look(true, false);
    undo(m);
    REQUIRE(m.row_has(first, "Hello from"));
    CHECK(m.row_lacks(first, "QHello"));
    look(false, true);
    // Edit, Redo from the menu, by its letter.
    m.alt(U_E);
    m.find("Paragraph", 2);
    m.key(0x12); // o
    REQUIRE(m.row_has(first, "QHello"));
    edit_quit(m, true);

    // The viewer: Undo and Redo dim, and Ctrl+Z or Alt+Backspace changes nothing.
    edit_up(m, "EDIT -R Docs/hello.txt", first, status, "Hello from the OO-2.");
    undo(m);
    m.alt(U_BS);
    REQUIRE(m.calm());
    CHECK(m.row_has(first, "Hello from the OO-2."));
    m.alt(U_E);
    const unsigned r = m.find("Redo", 2), c = m.find("Cut", 2);
    const uint8_t off = static_cast<uint8_t>(m.cell(m.col(c, "Cut"), c) >> 8);
    CHECK(static_cast<uint8_t>(m.cell(m.col(r, "Redo"), r) >> 8) == off);
    m.key(U_ESC);
    m.key(U_ESC);
    edit_quit(m, false);
}

// Guards the log's limit in use: a 640-line file (some 48 KB) all cut (one step of all its bytes), pasted, and cut
// again: the first cut no longer fits beside the second and is dropped. Undo twice gives the text and then nothing;
// a third Undo changes nothing.
TEST(edit_drops_the_oldest_step_when_its_log_is_full)
{
    Demo m;
    constexpr unsigned STATUS = 29;
    m.start_shown("EDIT Docs/tabs.txt");
    m.find("Tabs detected", 2, 15000);
    REQUIRE(m.calm());
    m.key(U_ENTER);
    REQUIRE(m.wait([&] { return m.row(STATUS).find("Line:") != std::string::npos; }, 30000));
    const unsigned first = m.find("A line with a tab in it,", 2);
    auto cut_all = [&] {
        m.with(U_LCTRL, U_HOME);
        with2(m, U_LSHIFT, U_LCTRL, U_END);
        m.with(U_LCTRL, U_X);
        REQUIRE(m.gone("A line with a tab", 2, 15000));
    };
    cut_all();
    m.with(U_LCTRL, U_V);
    REQUIRE(m.find("A line with a tab in it,", 2, 15000) == first);
    cut_all();
    undo(m); // the second cut
    REQUIRE(m.find("A line with a tab in it,", 2, 15000) == first);
    undo(m); // the paste
    REQUIRE(m.gone("A line with a tab", 2, 15000));
    undo(m); // the first cut: dropped
    REQUIRE(m.calm());
    CHECK(m.gone("A line with a tab", 2, 0));
    CHECK(m.row_has(STATUS, "Line:    1  Col:   1"));
    edit_quit(m, true);
}

namespace
{
    /// A file's bytes, as text, from the card's SYSTEM volume.
    std::string file_text(Demo &m, const std::string &path)
    {
        const std::vector<uint8_t> b = m.system_file(path);
        return std::string(b.begin(), b.end());
    }
} // namespace

// Guards Undo and Redo against what a user does: seeded random keys in EDIT (words and blanks typed, Enter, Tab,
// Backspace and Del, the cursor moved, a block marked with Shift and deleted or typed over, cut, copied and pasted,
// Insert toggled), saved as one file; then everything undone and saved as another, which must be the file as it was
// opened; then everything redone and saved as a third, byte for byte the first. The seed is fixed and printed; OODOS_SEED
// picks another.
TEST(edit_undoes_and_redoes_seeded_random_editing_byte_for_byte)
{
    const unsigned seed = undo_seed();
    std::mt19937 rng(seed);
    auto r = [&](unsigned n) { return static_cast<unsigned>(rng() % n); };
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    int events = 0;
    for (int op = 0; op < 60; ++op)
    {
        const unsigned k = r(100);
        if (k < 35)
        {
            std::string w;
            for (unsigned i = 0, n = 1 + r(6); i < n; ++i)
                w += "etaoinshrdlu"[r(12)];
            m.type(w + (r(3) ? " " : r(2) ? "\r" : "  "));
        }
        else if (k < 40)
            m.key(U_TAB);
        else if (k < 50)
            for (unsigned i = 0, n = 1 + r(4); i < n; ++i)
                m.key(U_BS);
        else if (k < 57)
            for (unsigned i = 0, n = 1 + r(4); i < n; ++i)
                m.key(U_DEL);
        else if (k < 75)
        {
            static const uint8_t moves[] = {U_LEFT, U_RIGHT, U_UP, U_DOWN, U_HOME, U_END};
            m.key(moves[r(6)]);
        }
        else if (k < 85)
        {
            // a block marked, then deleted, typed over, cut or copied
            shifted(m, r(4) ? U_RIGHT : U_DOWN, 1 + r(8));
            const unsigned what = r(4);
            if (what == 0)
                m.key(U_DEL);
            else if (what == 1)
                m.type("X");
            else
                m.with(U_LCTRL, what == 2 ? U_X : U_C);
        }
        else if (k < 92)
            m.with(U_LCTRL, U_V);
        else if (k < 95)
            m.key(0x49); // Insert: overtype, or back to insert
        else
            m.with(U_LCTRL, r(2) ? U_HOME : U_END);
        ++events;
    }
    REQUIRE(m.calm());
    auto save_as = [&](const std::string &name) {
        m.alt(U_F);
        m.find("Save as");
        m.key(U_A);
        m.find("Save As", 3);
        m.name(name);
        REQUIRE(m.gone("Save As", 3));
    };
    save_as("rnd1.txt");
    // Everything undone (Undo pressed more times than there were changes: the rest beep), saved; everything redone.
    for (int i = 0; i < events + 5; ++i)
        undo(m);
    REQUIRE(m.calm());
    save_as("rnd0.txt");
    for (int i = 0; i < events + 5; ++i)
        redo(m);
    REQUIRE(m.calm());
    save_as("rnd2.txt");
    edit_quit(m, false);
    const std::string was = "Hello from the OO-2.\r\nD-Flat's editor read this.\r\n";
    const std::string r0 = file_text(m, "rnd0.txt"), r1 = file_text(m, "rnd1.txt"),
                      r2 = file_text(m, "rnd2.txt");
    std::printf("  %d events of keys, %zu bytes saved\n", events, r1.size());
    if (r0 != was)
        std::printf("  everything undone: \"%s\"\n", r0.c_str());
    CHECK(r0 == was);
    if (r2 != r1)
        std::printf("  everything redone: \"%s\"\n  as typed: \"%s\"\n", r2.c_str(), r1.c_str());
    CHECK(!r1.empty() && r2 == r1);
}

// ---- EDIT's windows arranged (hw/future/dflat-compare.md, milestone A): Tile side by side, Tile stacked, Cascade --------

namespace
{
    constexpr uint8_t U_SPACE = 0x2C, U_F2 = 0x3B, U_F4 = 0x3D;
    // D-Flat's frame corners (dflat.h): the window with the focus has a double line, the others a single one.
    constexpr uint8_t C_NW = 0xDA, C_SW = 0xC0, C_FNW = 0xC9, C_FSW = 0xC8;

    /// A window's frame has its top left corner at (x, y) and its bottom left at (x, b), within `limit_ms`: either
    /// line, as the focus gives it.
    bool frame_at(Demo &m, unsigned x, unsigned y, unsigned b, unsigned limit_ms = 5000)
    {
        uint8_t nw = 0, sw = 0;
        const bool ok = m.wait([&] {
            nw = static_cast<uint8_t>(m.cell(x, y));
            sw = static_cast<uint8_t>(m.cell(x, b));
            return (nw == C_NW || nw == C_FNW) && (sw == C_SW || sw == C_FSW);
        }, limit_ms);
        if (!ok)
        {
            std::printf("  no frame from (%u, %u) to row %u: %02X, %02X\n", x, y, b, nw, sw);
            m.dump();
        }
        return ok;
    }
    /// The character at (x, y) is c, within 5 s.
    bool char_at(Demo &m, unsigned x, unsigned y, uint8_t c)
    {
        const bool ok = m.wait([&] { return static_cast<uint8_t>(m.cell(x, y)) == c; });
        if (!ok)
            std::printf("  (%u, %u) holds %02X, not %02X\n", x, y, static_cast<uint8_t>(m.cell(x, y)), c);
        return ok;
    }
    /// The window with the focus minimized by its system menu (Alt+Space, Minimize).
    void minimize(Demo &m)
    {
        m.alt(U_SPACE);
        m.find("Minimize", 2);
        m.key(U_N);
        REQUIRE(m.gone("Minimize", 2));
        REQUIRE(m.calm());
    }
} // namespace

// Guards Shift with F2 to F10 against deleting a marked block. The edit box passed F1-F10 up to the menus but not their
// Shift forms, so one of those went on to the edit box's typing, which deletes a marked block before it types (and the
// key typed nothing). The edit box passes them up now, as it does the plain keys.
TEST(edit_leaves_a_marked_block_alone_at_shift_with_a_function_key)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    shifted(m, U_RIGHT, 6); // "Hello " marked
    m.with(U_LSHIFT, U_F2);
    REQUIRE(m.calm());
    CHECK(m.row_has(first, "Hello from the OO-2.", 0));
    m.with(U_LSHIFT, U_F4);
    REQUIRE(m.calm());
    CHECK(m.row_has(first, "Hello from the OO-2.", 0));
    // The block is still marked: typing replaces it.
    m.type("Hi ");
    CHECK(m.row_has(first, "Hi from the OO-2."));
    edit_quit(m, true);
}

/// Row y holds the line `s` from column x0, where the line starts (so not a line ending in `s`).
static void line_is(Demo &m, unsigned y, unsigned x0, const std::string &s)
{
    REQUIRE(m.row_has(y, s));
    CHECK(m.col(y, s) == x0);
}

// Guards Shift with a cursor key, pressed again after Shift was let go, going on with the mark the cursor is at an end
// of (oodos#84): it started a new mark at the cursor, so Shift+Right tapped three times marked one character. Each mark
// is checked by typing over it.
TEST(edit_extends_and_shrinks_a_mark_by_shift_with_a_key_pressed_again)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(m.row_has(first, "Hello from the OO-2.")); // (drawn, as it may be again after edit_up found it)
    const unsigned x0 = m.col(first, "Hello");
    // Shift+Right three times, Shift let go each time: "Hel" marked.
    for (int i = 0; i < 3; ++i)
        m.with(U_LSHIFT, U_RIGHT);
    m.type("J");
    line_is(m, first, x0, "Jlo from the OO-2.");
    // Shift+Right four times, then Shift+Left back over the mark: it shrinks to "Jlo".
    m.key(U_HOME);
    for (int i = 0; i < 4; ++i)
        m.with(U_LSHIFT, U_RIGHT);
    m.with(U_LSHIFT, U_LEFT);
    m.type("X");
    line_is(m, first, x0, "X from the OO-2.");
    // From the line's end, Shift+Left six times: " OO-2." marked, the mark grown leftward from its beginning.
    m.key(U_END);
    for (int i = 0; i < 6; ++i)
        m.with(U_LSHIFT, U_LEFT);
    m.type(".");
    line_is(m, first, x0, "X from the.");
    CHECK(m.row_lacks(first, "OO-2"));
    // Ctrl+Shift+Right twice, a word at a time: "X from " marked.
    m.key(U_HOME);
    with2(m, U_LSHIFT, U_LCTRL, U_RIGHT);
    with2(m, U_LSHIFT, U_LCTRL, U_RIGHT);
    m.type("Y ");
    line_is(m, first, x0, "Y the.");
    edit_quit(m, true);
}

// Guards the cases around it (oodos#84): with the cursor moved off a mark, Shift with a key starts a new mark at the
// cursor; and Shift held across the presses marks as it did.
TEST(edit_starts_a_new_mark_away_from_one_and_marks_with_shift_held)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(m.row_has(first, "Hello from the OO-2.")); // (drawn, as it may be again after edit_up found it)
    const unsigned x0 = m.col(first, "Hello");
    // Shift held across five presses: "Hello" marked.
    shifted(m, U_RIGHT, 5);
    m.type("Howdy");
    line_is(m, first, x0, "Howdy from the OO-2.");
    // "Ho" marked by two taps, the cursor moved on by Right, then Shift+Right: only "d" marked, a new mark.
    m.key(U_HOME);
    m.with(U_LSHIFT, U_RIGHT);
    m.with(U_LSHIFT, U_RIGHT);
    m.key(U_RIGHT);
    m.with(U_LSHIFT, U_RIGHT);
    m.type("Z");
    line_is(m, first, x0, "HowZy from the OO-2.");
    edit_quit(m, true);
}

// Guards three minimized windows' icons each in a place of its own. D-Flat looked for the first icon in the place it
// wanted, moved one place left of it and stopped looking, so the third icon went where the second already was. The
// icons now take the first free place in a row along the bottom of the application's client area, right to left.
TEST(edit_puts_three_minimized_windows_icons_side_by_side)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt Docs/lines.txt Docs/Notes/inner.txt", first, status, "A file in a folder");
    for (int i = 0; i < 3; ++i)
        minimize(m);
    // Ten columns each, along rows 26-28, from the right (the client area's right column is 78).
    for (unsigned x : {69u, 59u, 49u})
        CHECK(frame_at(m, x, 26, 28));
    edit_quit(m, false);
}

namespace
{
    /// Window, then an item by its letter.
    void window_menu(Demo &m, uint8_t letter)
    {
        m.alt(U_W);
        m.find("Tile side by side", 2);
        m.key(letter);
        REQUIRE(m.gone("Tile side by side", 2));
        REQUIRE(m.calm());
    }
    /// A window's title is in row y between columns x0 and x1, within 5 s.
    bool title_in(Demo &m, unsigned y, unsigned x0, unsigned x1, const std::string &name)
    {
        const bool ok = m.wait([&] {
            const size_t at = m.row(y).find(name, x0 + 1);
            return at != std::string::npos && at + name.size() <= x1;
        });
        if (!ok)
        {
            std::printf("  \"%s\" not in row %u between columns %u and %u\n", name.c_str(), y, x0, x1);
            m.dump();
        }
        return ok;
    }
} // namespace

// Guards Tile side by side and Tile stacked, by the menu and by Shift+F4, with three windows: the client area's 78 x 27
// cells (columns 1-78, rows 2-28) cut in three columns of 26, or three rows of 9, the active window first and then the
// others from front to back, each maximized window restored. Shift+F4 tiles side by side, and pressed again while they
// are so, stacked. A tile is its window's restored place: Maximize, then Restore, brings it back. The text is still
// typed into the active window.
TEST(edit_tiles_three_windows_side_by_side_and_stacked_by_the_menu_and_shift_f4)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt Docs/lines.txt Docs/Notes/inner.txt", first, status, "A file in a folder");
    auto side = [&] {
        for (unsigned x : {1u, 27u, 53u})
            CHECK(frame_at(m, x, 2, 28));
        CHECK(char_at(m, 1, 2, C_FNW)); // the active window, first, has the focus
        CHECK(title_in(m, 2, 1, 26, "inner.txt"));
        CHECK(title_in(m, 2, 27, 52, "lines.txt"));
        CHECK(title_in(m, 2, 53, 78, "hello.txt"));
    };
    auto stacked = [&] {
        CHECK(frame_at(m, 1, 2, 10));
        CHECK(frame_at(m, 1, 11, 19));
        CHECK(frame_at(m, 1, 20, 28));
        CHECK(title_in(m, 2, 1, 78, "inner.txt"));
        CHECK(title_in(m, 11, 1, 78, "lines.txt"));
        CHECK(title_in(m, 20, 1, 78, "hello.txt"));
    };
    window_menu(m, U_S);
    side();
    window_menu(m, U_T);
    stacked();
    // Shift+F4: side by side (they were stacked), then again, stacked. (The time to the last tile's frame, said.)
    const unsigned long t = m.now();
    m.with(U_LSHIFT, U_F4);
    CHECK(frame_at(m, 53, 2, 28));
    CHECK(m.row_has(1, "Help"));
    m.took("Shift+F4 to three tiles drawn", t);
    side();
    m.with(U_LSHIFT, U_F4);
    REQUIRE(m.calm());
    stacked();
    // Maximize, then Restore (the window's system menu): back to its tile.
    m.alt(U_SPACE);
    m.find("Maximize", 2);
    m.key(U_X);
    REQUIRE(m.gone("Maximize", 2));
    CHECK(m.gone("lines.txt", 2));
    m.alt(U_SPACE);
    m.find("Restore", 2);
    m.key(U_R);
    REQUIRE(m.gone("Restore", 2));
    REQUIRE(m.calm());
    stacked();
    // A key typed goes into the active window, at its cursor.
    m.type("Q");
    CHECK(m.row_has(3, "QA file in a folder"));
    // The Window menu's list, below the new items, still chooses the window by its number: lines.txt's.
    m.alt(U_W);
    m.find("Close all", 2);
    const unsigned at = m.find(". lines.txt", 3); // ("2. lines.txt": not its title)
    const char digit = m.row(at)[m.col(at, ". lines.txt") - 1];
    REQUIRE(digit >= '1' && digit <= '3');
    m.key(static_cast<uint8_t>(0x1E + (digit - '1')));
    REQUIRE(m.gone("Tile side by side", 2));
    CHECK(char_at(m, 1, 11, C_FNW));
    CHECK(char_at(m, 1, 2, C_NW));
    edit_quit(m, true);
}

// Guards two and four windows tiled each way, and Cascade: two side by side are 39 columns each, stacked 13 rows and
// 14 (the remainder to the last); four are 2 x 2 either way. Cascaded, four windows are the same size, 71 x 23 (each a
// row down and two columns right of the one behind, less a column and a row for the shadow), the active one in front.
TEST(edit_tiles_two_and_four_windows_and_cascades_them)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt Docs/lines.txt", first, status, "Line 1 of 200");
    window_menu(m, U_S);
    CHECK(frame_at(m, 1, 2, 28));
    CHECK(frame_at(m, 40, 2, 28));
    CHECK(title_in(m, 2, 1, 39, "lines.txt"));
    CHECK(title_in(m, 2, 40, 78, "hello.txt"));
    window_menu(m, U_T);
    CHECK(frame_at(m, 1, 2, 14));
    CHECK(frame_at(m, 1, 15, 28));
    CHECK(title_in(m, 15, 1, 78, "hello.txt"));

    // File, New twice: four windows, the new ones maximized over the others; tiled, 2 x 2 either way.
    for (int i = 0; i < 2; ++i)
    {
        m.alt(U_F);
        m.find("Save as");
        m.key(U_N);
        REQUIRE(m.calm());
    }
    for (uint8_t how : {U_S, U_T})
    {
        window_menu(m, how);
        CHECK(frame_at(m, 1, 2, 14));
        CHECK(frame_at(m, 40, 2, 14));
        CHECK(frame_at(m, 1, 15, 28));
        CHECK(frame_at(m, 40, 15, 28));
        CHECK(title_in(m, 2, 1, 39, "Untitled"));
        CHECK(title_in(m, 2, 40, 78, "Untitled"));
        CHECK(title_in(m, 15, 1, 39, "lines.txt") || title_in(m, 15, 1, 39, "hello.txt"));
    }

    // Cascade: from the back, each a row down and two columns right; the active window in front, with the focus.
    window_menu(m, U_A);
    for (unsigned i = 0; i < 4; ++i)
        CHECK(frame_at(m, 1 + 2 * i, 2 + i, 24 + i));
    CHECK(char_at(m, 7, 5, C_FNW));
    CHECK(char_at(m, 7 + 70, 5, 0xBB)); // its top right corner: 71 wide
    edit_quit(m, false);
}

// Guards minimized windows left as icons: a tile command lines them up along the bottom of the client area and tiles
// the other windows in the rows above them (24 rows with one row of icons).
TEST(edit_leaves_minimized_windows_as_icons_and_tiles_above_them)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt Docs/lines.txt Docs/Notes/inner.txt", first, status, "A file in a folder");
    minimize(m);
    window_menu(m, U_S);
    CHECK(frame_at(m, 1, 2, 25));
    CHECK(frame_at(m, 40, 2, 25));
    CHECK(frame_at(m, 69, 26, 28));
    CHECK(m.row_has(27, "A file i")); // the icon (its text's first line)
    window_menu(m, U_T);
    CHECK(frame_at(m, 1, 2, 13));
    CHECK(frame_at(m, 1, 14, 25));
    CHECK(frame_at(m, 69, 26, 28));
    edit_quit(m, false);
}

// Guards the arranging commands dim with one window, and Shift+F4 then changing nothing; enabled with two.
TEST(edit_dims_tile_and_cascade_with_one_window)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // (Each read at a letter that isn't the item's highlighted one; Close all's "l" is always enabled.)
    auto look = [&](bool on) {
        m.alt(U_W);
        const unsigned side = m.find("Tile side by side", 2), stack = m.find("Tile stacked", 2),
                       cas = m.find("Cascade", 2), all = m.find("Close all", 2);
        CHECK(m.row_has(side, "Shift+F4"));
        const uint8_t en = static_cast<uint8_t>(m.cell(m.col(all, "Close all") + 1, all) >> 8);
        for (const auto &[y, s] : {std::pair<unsigned, const char *>{side, "Tile side"}, {stack, "Tile st"},
                                   {cas, "Cascade"}})
        {
            const uint8_t a = static_cast<uint8_t>(m.cell(m.col(y, s), y) >> 8);
            if ((a == en) != on)
                std::printf("  %s's colour %02X, Close all's %02X\n", s, a, en);
            CHECK((a == en) == on);
        }
        m.key(U_ESC);
        m.key(U_ESC);
        REQUIRE(m.gone("Tile side by side", 2));
    };
    look(false);
    m.with(U_LSHIFT, U_F4);
    REQUIRE(m.calm());
    CHECK(m.row_has(first, "Hello from the OO-2.", 0));
    CHECK(static_cast<uint8_t>(m.cell(0, 2)) != C_FNW); // still maximized: its frame isn't drawn at the left
    m.alt(U_F);
    m.find("Save as");
    m.key(U_N);
    m.find("Untitled", 2);
    look(true);
    // F1 on Tile side by side (the menu opens at the active window's line; Home goes to the first): its help.
    m.alt(U_W);
    m.find("Tile side by side", 2);
    m.key(U_HOME);
    m.key(0x3A); // F1
    const unsigned help = m.find("The Tile Side by Side Command", 2);
    CHECK(m.find("Shortcut key: Shift+F4.", help) > help);
    m.key(U_ESC);
    REQUIRE(m.gone("The Tile Side by Side Command", 2));
    m.key(U_ESC);
    m.key(U_ESC);
    edit_quit(m, false);
}

// ---- The edit box's log of changes (hw/future/undo.md): oodos2/dflat/undo.c, compiled for the host -------------------
//
// A document is a window with only the fields undo.c uses (host/undo_host.h). Each change is made as the edit box makes
// it: recorded by UndoChange or UndoKey just before, then made to the text; each event of D-Flat's is UndoSerial counted
// on. The seeded case's seed is fixed and printed; OODOS_SEED picks another.

extern "C"
{
    unsigned UndoSerial;
    static int undo_beeps;
    void beep(void) { ++undo_beeps; }
    /// D-Flat's: each line's offset, a line after each '\n' that has text after it.
    void BuildTextPointers(WINDOW wnd)
    {
        std::vector<unsigned> at;
        for (unsigned i = 0; wnd->text[i]; ++i)
            if (i == 0 || wnd->text[i - 1] == '\n')
                at.push_back(i);
        free(wnd->TextPointers);
        wnd->TextPointers = static_cast<unsigned *>(malloc((at.size() + 1) * sizeof(unsigned)));
        std::copy(at.begin(), at.end(), wnd->TextPointers);
        wnd->wlines = static_cast<int>(at.size());
    }
    /// D-Flat's: the line `lp` is in.
    int TextLineNumber(WINDOW wnd, char *lp)
    {
        int n = 0;
        for (; n < wnd->wlines; ++n)
        {
            char *cp = reinterpret_cast<char *>(wnd->text) + wnd->TextPointers[n];
            if (cp == lp)
                return n;
            if (cp > lp)
                break;
        }
        return n - 1;
    }
}

namespace
{
    /// A document: its text, changed and recorded as the edit box does it.
    struct Doc
    {
        struct window w = {};
        explicit Doc(const std::string &t = "")
        {
            w.multiline = TRUE;
            w.height = 25;
            w.width = 78;
            put(t);
            w.TextChanged = FALSE;
        }
        ~Doc()
        {
            UndoClear(&w);
            free(w.text);
            free(w.TextPointers);
        }
        Doc(const Doc &) = delete;
        Doc &operator=(const Doc &) = delete;
        std::string text() const { return reinterpret_cast<char *>(w.text); }
        /// The text set, not recorded.
        void put(const std::string &t)
        {
            if (w.text == nullptr || t.size() + 1 > w.textlen)
            {
                w.text = static_cast<unsigned char *>(realloc(w.text, t.size() + 3));
                w.textlen = static_cast<unsigned>(t.size() + 1);
            }
            std::memcpy(w.text, t.c_str(), t.size() + 1);
            BuildTextPointers(&w);
        }
        /// The cursor at offset `pos`.
        void at(unsigned pos)
        {
            const std::string t = text();
            w.CurrLine = w.CurrCol = 0;
            for (unsigned i = 0; i < pos; ++i)
                if (t[i] == '\n')
                    ++w.CurrLine, w.CurrCol = 0;
                else
                    ++w.CurrCol;
        }
        unsigned pos() const
        {
            return w.wlines ? w.TextPointers[w.CurrLine] + static_cast<unsigned>(w.CurrCol) : 0;
        }
        /// The text changed at `pos`: `out` bytes out, `in` put in, after the record (none if kind < 0).
        void change(unsigned pos, unsigned out, const std::string &in, int kind)
        {
            if (kind >= 0)
                UndoChange(&w, pos, out, static_cast<unsigned>(in.size()), kind);
            std::string t = text();
            t.replace(pos, out, in);
            put(t);
            w.TextChanged = TRUE;
        }
        /// A key typed at `pos`, put in or over the character there.
        void key(unsigned pos, char c, bool over = false)
        {
            UndoKey(&w, pos, static_cast<unsigned char>(c), over ? TRUE : FALSE);
            std::string t = text();
            t.replace(pos, over ? 1 : 0, std::string(1, c));
            put(t);
            w.TextChanged = TRUE;
        }
        /// Keys typed from `pos`, each an event of its own.
        void type(unsigned pos, const std::string &s)
        {
            for (char c : s)
            {
                ++UndoSerial;
                at(pos);
                key(pos++, c);
            }
        }
        bool undo() { return UndoStep(&w) != FALSE; }
        bool redo() { return RedoStep(&w) != FALSE; }
    };
} // namespace

// Guards the steps a user sees: a word typed and the blanks after it, Enter the last of its step; a run of Backspace,
// of Del, and of keys typed over, one step each; a cursor move ending a step; the cursor put back where it was.
TEST(undo_log_on_the_host_takes_back_a_word_a_run_of_backspace_or_del_and_a_moved_cursors_step)
{
    Doc d;
    d.type(0, "one two  three\nfour");
    CHECK(d.undo() && d.text() == "one two  three\n");
    CHECK(d.undo() && d.text() == "one two  ");
    CHECK(d.w.CurrLine == 0 && d.w.CurrCol == 9);
    CHECK(d.undo() && d.text() == "one ");
    CHECK(d.redo() && d.text() == "one two  ");
    CHECK(d.w.CurrCol == 9 && CanUndo(&d.w) && CanRedo(&d.w));
    CHECK(d.redo() && d.redo() && d.text() == "one two  three\nfour");
    CHECK(!d.redo());

    // Backspace three times from the end: one step, the cursor back after "four".
    for (int i = 0; i < 3; ++i)
    {
        ++UndoSerial;
        const unsigned p = static_cast<unsigned>(d.text().size()) - 1;
        d.at(p);
        d.change(p, 1, "", UK_BACK);
    }
    CHECK(d.text() == "one two  three\nf");
    CHECK(d.undo() && d.text() == "one two  three\nfour");
    CHECK(d.w.CurrLine == 1 && d.w.CurrCol == 4);
    // Del three times at the start: one step. Then the cursor moved, and Del again: a step of its own.
    for (int i = 0; i < 3; ++i)
    {
        ++UndoSerial;
        d.at(0);
        d.change(0, 1, "", UK_DEL);
    }
    ++UndoSerial;
    UndoBreak(&d.w);
    d.at(0);
    d.change(0, 1, "", UK_DEL);
    CHECK(d.text() == "two  three\nfour");
    CHECK(d.undo() && d.text() == " two  three\nfour");
    CHECK(d.undo() && d.text() == "one two  three\nfour");
    // Keys typed over "two": one step; the redo (of the Del runs) ended by a new change.
    CHECK(CanRedo(&d.w));
    for (int i = 0; i < 3; ++i)
    {
        ++UndoSerial;
        d.at(4 + i);
        d.key(4 + i, "TWO"[i], true);
    }
    CHECK(d.text() == "one TWO  three\nfour");
    CHECK(!CanRedo(&d.w));
    CHECK(d.undo() && d.text() == "one two  three\nfour");
    CHECK(d.redo() && d.text() == "one TWO  three\nfour");
}

// Guards the changed mark following the text: undone back to the state last saved, the text is unchanged; a key typed
// just after a save, in the word before it, is a step of its own, so that state can be reached.
TEST(undo_log_on_the_host_knows_the_saved_state_and_keeps_the_history_past_a_save)
{
    Doc d;
    d.type(0, "abc");
    d.w.TextChanged = FALSE; // (saved)
    d.type(3, "d");
    CHECK(d.w.TextChanged);
    CHECK(d.undo() && d.text() == "abc" && !d.w.TextChanged);
    CHECK(d.undo() && d.text() == "" && d.w.TextChanged);
    CHECK(d.redo() && d.text() == "abc" && !d.w.TextChanged);
    CHECK(d.redo() && d.text() == "abcd" && d.w.TextChanged);
    // Undone to the saved state and changed another way: that state can't be reached by Redo, only by the undo of it.
    CHECK(d.undo() && !d.w.TextChanged);
    d.type(3, "X");
    CHECK(d.w.TextChanged && !CanRedo(&d.w));
    CHECK(d.undo() && d.text() == "abc" && !d.w.TextChanged);
}

// Guards one event's changes as one step (Cut's delete, a block typed over), Replace's "every match" held as one
// step, and the whole text replaced by the program (Basic's sort and Renumber) as one step of what differs.
TEST(undo_log_on_the_host_makes_one_step_of_an_event_a_held_change_and_a_new_whole_text)
{
    Doc d("alpha beta gamma\n");
    // A block "beta" marked, typed over by "XY": the block's delete and the keys one step; the block back marked.
    ++UndoSerial;
    d.at(6);
    d.w.BlkBegLine = 0, d.w.BlkBegCol = 6, d.w.BlkEndLine = 0, d.w.BlkEndCol = 10;
    d.change(6, 4, "", UK_OTHER);
    ClearTextBlock((&d.w));
    d.key(6, 'X');
    d.type(7, "Y");
    CHECK(d.text() == "alpha XY gamma\n");
    CHECK(d.undo() && d.text() == "alpha beta gamma\n");
    CHECK(d.w.BlkBegCol == 6 && d.w.BlkEndCol == 10 && d.w.CurrCol == 6);
    CHECK(!CanUndo(&d.w));

    // Held: every "a" made "AA", each a change not recorded, then one step.
    ++UndoSerial;
    d.at(0);
    UndoHold(&d.w);
    for (unsigned p = 0; p < d.text().size(); ++p)
        if (d.text()[p] == 'a')
        {
            d.change(p, 1, "AA", UK_OTHER);
            ++p;
        }
    UndoHeld(&d.w);
    CHECK(d.text() == "AAlphAA betAA gAAmmAA\n");
    CHECK(d.undo() && d.text() == "alpha beta gamma\n");
    CHECK(!CanUndo(&d.w));
    CHECK(d.redo() && d.text() == "AAlphAA betAA gAAmmAA\n");

    // A new whole text: one step.
    ++UndoSerial;
    UndoSetText(&d.w, const_cast<char *>("10 PRINT\n20 END\n"));
    CHECK(d.text() == "10 PRINT\n20 END\n" && d.w.TextChanged);
    CHECK(d.undo() && d.text() == "AAlphAA betAA gAAmmAA\n");
    CHECK(d.redo() && d.text() == "10 PRINT\n20 END\n");
}

// Guards the limits: at 1,000 steps the oldest go, down to 900; at 64 KB of log the oldest go to make room; a change
// as large as the whole text (65,000 bytes) is still undone and redone; and one event whose changes outgrow the log
// clears the history (with a beep), its later changes not recorded, the next event's again.
TEST(undo_log_on_the_host_drops_the_oldest_steps_at_its_limits_and_undoes_a_whole_texts_change)
{
    {
        Doc d;
        std::string want;
        std::vector<std::string> was;
        for (int i = 0; i < 1100; ++i)
        {
            was.push_back(d.text());
            d.type(static_cast<unsigned>(d.text().size()), "a ");
        }
        int n = 0;
        while (d.undo())
            ++n;
        std::printf("  1,100 words typed: %d undone\n", n);
        CHECK(n >= 900 && n <= 1000);
        CHECK(n > 0 && n <= 1100 && d.text() == was[1100 - n]);
        for (int i = 0; i < n; ++i)
            d.redo();
        CHECK(d.text().size() == 2200);
    }
    {
        const std::string big(40000, 'x');
        Doc d(big);
        ++UndoSerial;
        d.change(0, 40000, "", UK_OTHER); // all cut
        ++UndoSerial;
        d.change(0, 0, big, UK_OTHER); // pasted
        ++UndoSerial;
        d.change(0, 40000, "", UK_OTHER); // cut again: the first cut dropped for room
        CHECK(d.undo() && d.text() == big);
        CHECK(d.undo() && d.text().empty());
        CHECK(!d.undo() && d.text().empty());
        CHECK(d.redo() && d.text() == big);
        CHECK(d.redo() && d.text().empty());
    }
    {
        const std::string whole(65000, 'y');
        Doc d(whole);
        ++UndoSerial;
        d.change(0, 65000, "", UK_OTHER);
        ++UndoSerial;
        d.at(0);
        d.key(0, 'z');
        CHECK(d.undo() && d.text().empty());
        CHECK(d.undo() && d.text() == whole);
        CHECK(d.redo() && d.text().empty());
        CHECK(d.undo() && d.text() == whole);
    }
    {
        const std::string whole(65000, 'w');
        Doc d(whole);
        ++UndoSerial;
        d.type(0, "q"); // a step before
        const int beeps = undo_beeps;
        ++UndoSerial;
        d.change(0, 40000, "", UK_OTHER);
        d.change(0, 0, std::string(40000, 'v'), UK_OTHER);
        d.change(0, 40000, "", UK_OTHER); // 80,000 bytes held in one step: more than the log
        CHECK(undo_beeps == beeps + 1);
        CHECK(!CanUndo(&d.w));
        d.change(0, 1, "", UK_OTHER); // (the same event: not recorded)
        CHECK(!CanUndo(&d.w));
        const std::string after = d.text();
        ++UndoSerial;
        d.at(0);
        d.key(0, 'k');
        CHECK(d.undo() && d.text() == after);
        CHECK(!d.undo());
    }
}

namespace
{
    /// A seeded case's seed: fixed, or OODOS_SEED's (check.h's seed(), which says it).
    unsigned undo_seed() { return oodos_test::seed(20261218u); }
} // namespace

// Guards Undo and Redo against any mix of changes: seeded random keys typed, typed over, Del and Backspace runs, cursor
// moves, blocks deleted, cleared and pasted, replacements, held changes, new whole texts, saves, and Undo and Redo
// between them. Each Undo must give back a text the document had before (an earlier one each time), each Redo a later
// one; an unchanged mark only on the text last saved; and at the end, everything undone gives the first text and
// everything redone the last, byte for byte.
TEST(undo_log_on_the_host_undoes_and_redoes_seeded_random_changes_byte_for_byte)
{
    const unsigned seed = undo_seed();
    std::mt19937 rng(seed);
    auto r = [&](unsigned n) { return n ? static_cast<unsigned>(rng() % n) : 0u; };
    auto word = [&](unsigned n) {
        std::string s;
        for (unsigned i = 0; i < n; ++i)
            s += "abcde  \n"[r(8)];
        return s;
    };
    for (int run = 0; run < 20; ++run)
    {
        Doc d(word(r(200)));
        std::vector<std::string> states{d.text()}; // the text after each event, in order
        size_t now = 0;                            // which of them the text is
        std::string saved = d.text();
        unsigned pos = 0, undos = 0, redos = 0;
        bool ok = true;
        for (int op = 0; op < 300 && ok; ++op)
        {
            ++UndoSerial;
            std::string t = d.text();
            const unsigned len = static_cast<unsigned>(t.size());
            pos = std::min(pos, len);
            const unsigned k = r(100);
            if (k < 8 && CanUndo(&d.w))
            {
                ok = d.undo();
                size_t j = now;
                while (j > 0 && states[--j] != d.text())
                    ;
                if (!ok || states[j] != d.text() || j >= now)
                {
                    std::printf("  run %d op %d: Undo gave a text not had before it\n", run, op);
                    ok = false;
                }
                now = j;
                pos = d.pos();
                ++undos;
            }
            else if (k < 13 && CanRedo(&d.w))
            {
                ok = d.redo();
                size_t j = now + 1;
                while (j < states.size() && states[j] != d.text())
                    ++j;
                if (!ok || j >= states.size())
                {
                    std::printf("  run %d op %d: Redo gave a text not had after it\n", run, op);
                    ok = false;
                }
                now = j;
                pos = d.pos();
                ++redos;
            }
            else
            {
                if (k < 15)
                {
                    d.w.TextChanged = FALSE; // saved
                    saved = t;
                    continue;
                }
                if (k < 22)
                {
                    UndoBreak(&d.w); // the cursor moved
                    pos = r(len + 1);
                    continue;
                }
                d.at(pos);
                if (k < 60)
                    d.key(pos, "abcd  \n"[r(7)]), ++pos; // a key typed
                else if (k < 64 && pos < len && t[pos] != '\n')
                    d.key(pos, t[pos] == 'x' ? 'y' : 'x', true), ++pos; // typed over
                else if (k < 70 && pos < len)
                    d.change(pos, 1, "", UK_DEL);
                else if (k < 76 && pos > 0)
                {
                    d.at(--pos);
                    d.change(pos, 1, "", UK_BACK);
                }
                else if (k < 80)
                {
                    // a block marked and deleted, or typed over (its delete and a key, one event)
                    const unsigned a = r(len + 1), b = a + r(len - a + 1);
                    d.at(a);
                    d.w.BlkBegLine = d.w.CurrLine, d.w.BlkBegCol = d.w.CurrCol;
                    d.at(b);
                    d.w.BlkEndLine = d.w.CurrLine, d.w.BlkEndCol = d.w.CurrCol;
                    d.at(a);
                    d.change(a, b - a, "", UK_OTHER);
                    ClearTextBlock((&d.w));
                    if (r(2))
                        d.key(a, a < len && t[a] == 'T' ? 'U' : 'T');
                    pos = a;
                }
                else if (k < 84)
                    d.change(pos, 0, word(r(30)), UK_OTHER); // pasted
                else if (k < 87)
                {
                    // cleared: a block's text out, its line ends kept
                    const unsigned a = r(len + 1), b = a + r(len - a + 1);
                    std::string nl;
                    for (unsigned i = a; i < b; ++i)
                        if (t[i] == '\n')
                            nl += '\n';
                    if (nl.size() < b - a) // (a block of line ends alone: nothing to clear)
                        d.change(a, b - a, nl, UK_OTHER);
                }
                else if (k < 91)
                {
                    // held: some replacements, then one step
                    UndoHold(&d.w);
                    for (int n = r(4); n >= 0; --n)
                    {
                        const unsigned l = static_cast<unsigned>(d.text().size()), a = r(l + 1);
                        d.change(a, r(std::min(5u, l - a) + 1), word(r(5)), UK_OTHER);
                    }
                    UndoHeld(&d.w);
                }
                else if (k < 94)
                {
                    // a new whole text, from this one
                    std::string n = t;
                    const unsigned a = r(len + 1);
                    n.replace(a, r(len - a + 1), word(r(20)));
                    UndoSetText(&d.w, const_cast<char *>(n.c_str()));
                }
                else
                {
                    // one event of several changes: a word wrapped (a blank made a line end), a key typed after it
                    const unsigned a = r(len + 1);
                    d.change(a, 0, "w", UK_TYPE);
                    if (a < static_cast<unsigned>(d.text().size()) - 1)
                        d.change(a + 1, 1, "\n", UK_OTHER);
                    pos = a + 1;
                }
                if (d.text() != states[now])
                {
                    states.resize(now + 1);
                    states.push_back(d.text());
                    now = states.size() - 1;
                }
            }
            if (!d.w.TextChanged && d.text() != saved)
            {
                std::printf("  run %d op %d: unchanged, but not the text saved\n", run, op);
                ok = false;
            }
        }
        CHECK(ok);
        // Everything undone: the first text; everything redone: the last.
        const std::string last = states.back();
        while (now + 1 < states.size() && d.redo())
            ;
        CHECK(d.text() == last);
        int steps = 0;
        while (d.undo())
            ++steps;
        if (d.text() != states[0])
            std::printf("  run %d: everything undone (%d steps) isn't the first text\n", run, steps);
        CHECK(d.text() == states[0]);
        while (d.redo())
            ;
        if (d.text() != last)
            std::printf("  run %d: everything redone isn't the last text\n", run);
        CHECK(d.text() == last);
        if (run == 0)
            std::printf("  run 0: %zu states, %u Undos and %u Redos on the way, %d steps undone at the end\n",
                        states.size(), undos, redos, steps);
    }
}

// ---- Search and Replace that wrap around (D-Flat's search.c, the OO-2's port), in EDIT ------------------------------

namespace
{
    constexpr uint8_t U_F3 = 0x3C, U_PGDN = 0x4E;
    const char *const WRAPPED = "Search wrapped to the top";

    /// The focused text box emptied (End, then Backspace enough): the dialogs keep what was last typed.
    void emptied(Demo &m)
    {
        m.key(U_END);
        for (int i = 0; i < 12; ++i)
            m.key(U_BS);
    }

    /// Search, Find (Ctrl+F's dialog), its text box emptied: the dialog's row of its "Wrap around" box.
    unsigned find_dialog(Demo &m)
    {
        m.alt(U_S);
        m.find("Replace", 2);
        m.key(U_F);
        const unsigned dlg = m.find("Search Text");
        const unsigned wrap = m.find("Wrap around:", dlg);
        emptied(m);
        return wrap;
    }

    /// Search, Replace: the dialog's row of its "Wrap around" box; `from` typed, Tab, `to` typed, each box emptied
    /// first.
    unsigned replace_dialog(Demo &m, const std::string &from, const std::string &to)
    {
        m.alt(U_S);
        m.find("Replace", 2);
        m.key(U_R);
        const unsigned dlg = m.find("Replace Text");
        const unsigned wrap = m.find("Wrap around:", dlg);
        emptied(m);
        m.type(from);
        m.key(U_TAB);
        emptied(m);
        m.type(to);
        return wrap;
    }

    /// Ctrl+Home, then Down `down` times and Right `right` times.
    void cursor_to(Demo &m, unsigned down, unsigned right)
    {
        m.with(U_LCTRL, U_HOME);
        for (unsigned i = 0; i < down; ++i)
            m.key(U_DOWN);
        for (unsigned i = 0; i < right; ++i)
            m.key(U_RIGHT);
    }
} // namespace

// Guards Find going on from the top for a match above the cursor, saying so; F3 the same; and the box on at first.
TEST(edit_finds_text_above_the_cursor_by_wrapping_around_and_f3_wraps_too)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");

    // At the end of the text, Find "Hello": the box is on at first; the match on line 1, and the status bar says the
    // search wrapped.
    m.with(U_LCTRL, U_END);
    const unsigned wrap = find_dialog(m);
    CHECK(m.row_has(wrap, "[X]"));
    m.type("Hello\r");
    REQUIRE(m.gone("Search Text"));
    REQUIRE(m.row_has(status, WRAPPED));
    m.key(U_RIGHT);
    CHECK(m.row_has(status, "Line:    1  Col:   2"));
    CHECK(m.row_lacks(status, WRAPPED));

    // From the top, Find "o": line 1, column 5, not wrapped; F3: column 9; F3: line 2's "editor"; F3: round to the
    // first again, wrapped.
    m.with(U_LCTRL, U_HOME);
    find_dialog(m);
    m.type("o\r");
    REQUIRE(m.gone("Search Text"));
    REQUIRE(m.row_has(status, "Line:    1  Col:   5"));
    m.key(U_F3);
    REQUIRE(m.row_has(status, "Line:    1  Col:   9"));
    m.key(U_F3);
    REQUIRE(m.row_has(status, "Line:    2  Col:  14"));
    m.key(U_F3);
    REQUIRE(m.row_has(status, WRAPPED));
    m.key(U_RIGHT);
    CHECK(m.row_has(status, "Line:    1  Col:   6"));
    // F3 again: on to column 9, not wrapped.
    m.key(U_F3);
    CHECK(m.row_has(status, "Line:    1  Col:   9"));
    edit_quit(m, false);
}

// Guards a search for text that isn't there: one pass round, "No match found", and EDIT still takes keys; Replace of
// every match likewise.
TEST(edit_says_no_match_found_once_round_the_text_when_nothing_matches)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    cursor_to(m, 1, 5);
    find_dialog(m);
    m.type("zzz\r");
    REQUIRE(m.gone("Search Text"));
    m.find("No match found");
    m.key(U_ENTER);
    REQUIRE(m.gone("No match found"));
    m.key(U_F3);
    m.find("No match found");
    m.key(U_ENTER);
    REQUIRE(m.gone("No match found"));
    replace_dialog(m, "zzz", "y");
    m.alt(U_E); // Replace Every Match
    m.key(U_ENTER);
    // ((oodos#207) The dialog gone: its own field. Its title, "Replace Text", is in the message's box's title too,
    // "Search/Replace Text", which is up by the time EDIT has acted on Enter.)
    REQUIRE(m.gone("Wrap around:"));
    m.find("No match found");
    m.key(U_ENTER);
    REQUIRE(m.gone("No match found"));
    CHECK(m.row_lacks(status, WRAPPED));
    m.key(U_RIGHT);
    CHECK(m.row_has(status, "Line:    2  Col:   7"));
    CHECK(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    edit_quit(m, false);
}

// Guards Replace of every match over the whole text from the middle, as one step of Undo and of Redo, and the text
// undone saved byte for byte as it was.
TEST(edit_replaces_every_match_round_the_whole_text_from_the_middle_as_one_step)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // The cursor in line 1's "from": its "the" and line 2's two below it, "Hello" above. Four in all.
    cursor_to(m, 0, 7);
    const unsigned wrap = replace_dialog(m, "e", "E");
    CHECK(m.row_has(wrap, "[X]"));
    m.alt(U_E); // Replace Every Match
    m.key(U_ENTER);
    REQUIRE(m.gone("Replace Text"));
    REQUIRE(m.row_has(first, "HEllo from thE OO-2."));
    CHECK(m.row_has(first + 1, "D-Flat's Editor rEad this."));
    CHECK(m.row_has(status, WRAPPED));
    CHECK(m.row_lacks(first, "e"));
    CHECK(m.row_lacks(first + 1, "e"));
    undo(m); // every one back at once
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    redo(m);
    REQUIRE(m.row_has(first, "HEllo from thE OO-2."));
    CHECK(m.row_has(first + 1, "D-Flat's Editor rEad this."));
    undo(m);
    REQUIRE(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(first + 1, "D-Flat's editor read this."));
    REQUIRE(m.row_lacks(status, "*")); // back to the text as loaded
    // File, Save, then Alt+X: the file as it was (each line ended CR LF, as EDIT writes it).
    m.alt(U_F);
    m.find("Save as");
    m.key(U_S);
    edit_quit(m, false);
    const std::string want = "Hello from the OO-2.\r\nD-Flat's editor read this.\r\n";
    const std::vector<uint8_t> got = m.system_file("Docs/hello.txt");
    if (std::string(got.begin(), got.end()) != want)
        std::printf("  hello.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == want);
}

// Guards a replacement that holds the text it replaces: each match replaced once, the new text never searched again,
// and the search ending.
TEST(edit_replaces_a_with_aa_round_the_text_each_once_and_ends)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    // The cursor on the "a" of "read": it first, then on from the top to the "a" of "Flat".
    cursor_to(m, 1, 18);
    replace_dialog(m, "a", "aa");
    m.alt(U_E); // Replace Every Match
    m.key(U_ENTER);
    REQUIRE(m.gone("Replace Text"));
    REQUIRE(m.row_has(first + 1, "D-Flaat's editor reaad this."));
    CHECK(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_has(status, WRAPPED));
    m.key(U_RIGHT); // EDIT takes keys: the search ended
    CHECK(m.row_has(status, "Line:    2"));
    undo(m); // both back in one step
    REQUIRE(m.row_has(first + 1, "D-Flat's editor read this."));
    CHECK(m.row_lacks(status, "*"));
    edit_quit(m, false);
}

// Guards the box off: the search from the cursor down only, as D-Flat's did, and the box remembered so, in both
// dialogs, until EDIT ends.
TEST(edit_with_wrap_around_off_searches_and_replaces_from_the_cursor_down_only)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    cursor_to(m, 1, 0);
    unsigned wrap = find_dialog(m);
    REQUIRE(m.row_has(wrap, "[X]"));
    m.type("Hello");
    m.alt(U_W); // Wrap around, off
    REQUIRE(m.row_has(wrap, "[ ]"));
    m.key(U_ENTER);
    REQUIRE(m.gone("Search Text"));
    m.find("No match found");
    m.key(U_ENTER);
    REQUIRE(m.gone("No match found"));
    CHECK(m.row_lacks(status, WRAPPED));

    // Replace, every "e" by "E": the box still off; only line 2's.
    cursor_to(m, 1, 0);
    wrap = replace_dialog(m, "e", "E");
    CHECK(m.row_has(wrap, "[ ]"));
    m.alt(U_E); // Replace Every Match
    m.key(U_ENTER);
    REQUIRE(m.gone("Replace Text"));
    REQUIRE(m.row_has(first + 1, "D-Flat's Editor rEad this."));
    CHECK(m.row_has(first, "Hello from the OO-2."));
    CHECK(m.row_lacks(status, WRAPPED));
    undo(m);
    REQUIRE(m.row_has(first + 1, "D-Flat's editor read this."));

    // Find, the box still off; on again, and kept on.
    wrap = find_dialog(m);
    CHECK(m.row_has(wrap, "[ ]"));
    m.alt(U_W);
    CHECK(m.row_has(wrap, "[X]"));
    m.key(U_ESC);
    REQUIRE(m.gone("Search Text"));
    wrap = find_dialog(m);
    CHECK(m.row_has(wrap, "[ ]")); // Cancel: what it was left at isn't kept
    m.key(U_ESC);
    REQUIRE(m.gone("Search Text"));
    edit_quit(m, false); // (the replacement undone: nothing to save)
}

// A measurement, not a check (OODOS_MEASURE=1): Find over Docs/tabs.txt (640 lines, some 40 KB), for text that isn't
// there from the middle (once round the whole text) and for the last line's text from the top.
MEASURE(edit_search_time_over_a_large_file_is_measured)
{
    Demo m;
    constexpr unsigned STATUS = 29;
    m.start_shown("EDIT Docs/tabs.txt");
    m.find("Tabs detected", 2, 15000);
    REQUIRE(m.calm());
    m.key(U_ENTER);
    REQUIRE(m.wait([&] { return m.row(STATUS).find("Line:    1") != std::string::npos; }, 30000));

    // From line 320, for "zzz": once round.
    for (int i = 0; i < 319; i += 25)
        m.key(U_PGDN);
    find_dialog(m);
    m.type("zzz");
    unsigned long t = m.now();
    m.key(U_ENTER);
    m.find("No match found", 0, 30000);
    m.took("Find, no match once round tabs.txt, Enter to its box", t);
    m.key(U_ENTER);
    REQUIRE(m.gone("No match found"));

    // From the top, "640 A": the last line.
    m.with(U_LCTRL, U_HOME);
    find_dialog(m);
    m.type("640 A");
    t = m.now();
    m.key(U_ENTER);
    REQUIRE(m.wait([&] { return m.row(STATUS).find("Line:  640") != std::string::npos; }, 30000));
    m.took("Find, tabs.txt's last line from the top, Enter to the status line", t);
    edit_quit(m, false);
}

// Guards EDIT writing a file in one write, or a few for a large one. Before OODOS 2.7 it wrote each line by itself,
// and the C library's stream, line-buffered, made each line a FS_WRITE of its own, some 0.12 s each on OOFS: saving
// 200 lines took some 25 s. Its stream now has room for the whole text. Ctrl+S on Docs/lines.txt (200 lines, 12 KB)
// traced an instruction at a time: the FS_WRITEs counted, far fewer than the lines, and the time from the key to the
// status line's "*" gone, said (a measurement: oodos#222); the file read back from the card.
TEST(edit_saves_a_200_line_file_in_one_write_and_soon)
{
    constexpr unsigned LINES = 200;
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/lines.txt", first, status, "Line 1 of 200,");
    m.type("x");
    REQUIRE(m.row_has(first, "xLine 1 of 200,"));
    REQUIRE(m.row_has(status, "*"));
    REQUIRE(m.calm());

    const double hz = static_cast<double>(m.rig.cpu_hz());
    const uint64_t ms1 = m.rig.cpu_hz() / 1000;
    REQUIRE(m.rig.usb_key(U_LCTRL, true));
    REQUIRE(m.calm());
    REQUIRE(m.rig.usb_key(U_S, true));
    const uint64_t c0 = m.rig.cycles();
    uint64_t next = c0 + ms1;
    unsigned writes = 0, calls = 0;
    bool down = true, saved = false;
    double t = 0;
    while (!saved && t < 40000.0)
    {
        const auto &r = m.rig.regs816();
        if (r.pbr == 0 && r.pc == 0xF800)
        {
            ++calls;
            writes += r.x == 0x0307; // FS_WRITE
        }
        m.rig.run(1);
        if (m.rig.cycles() >= next)
        {
            next += ms1;
            t = static_cast<double>(m.rig.cycles() - c0) * 1000.0 / hz;
            if (down && usb_idle(m)) // ((oodos#222) let go once the press is read, not after 30 ms)
            {
                REQUIRE(m.rig.usb_key(U_S, false));
                REQUIRE(m.rig.usb_key(U_LCTRL, false));
                down = false;
            }
            saved = !down && m.row(status).find('*') == std::string::npos;
        }
    }
    std::printf("  Ctrl+S on 200 lines: %u FS_WRITEs (%u system calls), key to saved %.1f ms of the machine's\n", writes,
                calls, t);
    REQUIRE(saved);
    CHECK(writes >= 1);
    CHECK(writes * 10 < LINES); // (far fewer than a write a line; the count and the time said, not pinned: oodos#222)
    edit_quit(m, false);

    std::string want = "x";
    for (int n = 1; n <= 200; ++n)
        want += "Line " + std::to_string(n) + " of 200, for EDIT to save in one write, or a few.\r\n";
    const std::vector<uint8_t> got = m.system_file("Docs/lines.txt");
    CHECK(std::string(got.begin(), got.end()) == want);
}

// Guards EDIT loading every file it opens whole. Through OODOS 2.7 it took files to 64,000 bytes but read at most
// 61,440 of them, saying nothing: a file of 61,441-64,000 bytes was cut short, and saved so. Files either side of
// those sizes (Docs/Size, numbered lines of 64 bytes, CR LF), each opened, an "x" typed at its start and saved by
// Ctrl+S: read back from the card, each is "x" and the file, byte for byte.
TEST(edit_loads_and_saves_back_whole_a_file_of_up_to_64000_bytes)
{
    Demo m;
    for (const unsigned n : {61440u, 61441u, 63999u, 64000u})
    {
        const std::string path = "Docs/Size/size" + std::to_string(n) + ".txt";
        const std::vector<uint8_t> was = m.system_file(path);
        REQUIRE(was.size() == n);
        m.start_shown("EDIT " + path);
        const unsigned first = m.find("Line 00001 of a file", 3, 60000);
        const unsigned status = m.find("Line:    1  Col:   1", first);
        m.type("x");
        REQUIRE(m.row_has(first, "xLine 00001"));
        REQUIRE(m.row_has(status, "*"));
        const unsigned long t = m.now();
        m.with(U_LCTRL, U_S);
        REQUIRE(m.wait([&] { return m.row(status).find('*') == std::string::npos; }, 30000));
        m.took(("Ctrl+S on " + std::to_string(n) + " bytes").c_str(), t);
        edit_quit(m, false);
        const std::vector<uint8_t> got = m.system_file(path);
        const std::string want = "x" + std::string(was.begin(), was.end());
        if (std::string(got.begin(), got.end()) != want)
            std::printf("  %s: saved %zu bytes, %zu wanted\n", path.c_str(), got.size(), want.size());
        CHECK(std::string(got.begin(), got.end()) == want);
    }
}

// (oodos#147) Guards keys typed fast into a long file all arriving. At the top of a 600-line file of some 40 KB, each
// key takes EDIT longer than the gap to the next at the test API's pace (a change every 8 ms, some 60 characters a
// second): the P6 profile's line (oocc#88), 52 characters and Enter, typed at once, lost 4 of the 53. Typed so here,
// the line and Enter all arrive, in order: the line is the file's first, the old first line under it.
TEST(edit_takes_every_key_typed_fast_at_the_top_of_a_long_file)
{
    const std::string line = "Typed by the profile, a line at the top of the file.";
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/long600.txt", first, status, "Line 1 of 600,");
    const unsigned long t = m.now();
    REQUIRE(m.rig.type_usb(line + "\r"));
    const bool all = m.wait([&] {
        return m.row(first + 1).find("Line 1 of 600,") != std::string::npos &&
               m.row(status).find("Line:    2  Col:   1") != std::string::npos;
    }, 20000);
    REQUIRE(m.calm());
    m.took("53 keys typed at once, to the last shown", t);
    if (!all || m.row(first).find(line) == std::string::npos)
        m.dump();
    CHECK(all);
    CHECK(m.row(first).find(line) != std::string::npos);
    CHECK(m.row(first + 1).find("Line 1 of 600,") != std::string::npos);
    edit_quit(m, true);
}

// Guards EDIT refusing, and saying so, a file it can't hold whole: one of 64,001 bytes, by its size; and one of
// 43,000 bytes whose tabs, expanded, make it more than its window holds (65,000 bytes), which before OODOS 2.8 it cut
// short or left empty, saying nothing. Neither is left open in a window to be saved over; the files stay as they were.
TEST(edit_refuses_with_a_message_a_file_too_large_by_its_size_or_its_tabs_expanded)
{
    Demo m;
    const std::vector<uint8_t> big = m.system_file("Docs/Size/size64001.txt");
    REQUIRE(big.size() == 64001);
    m.start_shown("EDIT Docs/Size/size64001.txt");
    m.find("File too large for this version of Edit", 2, 15000);
    m.key(U_ENTER);
    REQUIRE(m.gone("File too large"));
    edit_quit(m, false);
    CHECK(m.system_file("Docs/Size/size64001.txt") == big);

    const std::vector<uint8_t> tabs = m.system_file("Docs/Size/tabsover.txt");
    m.start_shown("EDIT Docs/Size/tabsover.txt");
    m.find("Tabs detected", 2, 15000);
    REQUIRE(m.calm());
    m.key(U_ENTER); // (Yes: expand them)
    // (Enter once the message is up, its OK shown, as a user would: Enter typed while the box was still being drawn
    // left it half shown and open, a key in a dialog's opening as oodos#47 has for a list's)
    m.find("OK", m.find("too large for this version of Edit", 2, 60000));
    m.key(U_ENTER);
    REQUIRE(m.gone("too large"));
    for (unsigned y = 2; y < 29; ++y) // (no window of it left)
        CHECK(m.row(y).find("tabsover.txt") == std::string::npos);
    edit_quit(m, false);
    CHECK(m.system_file("Docs/Size/tabsover.txt") == tabs);
}

// Guards EDIT asleep while nothing happens (hw/future/input-wait.md). Before OODOS 2.7 the port's idle only yielded the
// CPU, so EDIT with nothing to do kept it busy. Now it sleeps in IN_WAIT until an event, D-Flat's next timer or the
// cursor's next blink: left alone 2 s, the CPU idles most of the time, and the cursor still blinks and the status
// line's clock still ticks. The CPU's idle share is said (sampled every 250 us: k_cur 0, its idle context).
TEST(edit_sleeps_while_nothing_happens_and_still_blinks_its_cursor_and_ticks_its_clock)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    REQUIRE(m.calm());
    const auto cur = m.rig.label_long("k_cur");
    REQUIRE(cur.has_value());
    unsigned idle = 0, samples = 0, blinks = 0, ticks = 0;
    bool depth = m.cursor().shown;
    std::string clock = m.row(status).substr(COLS - 8);
    for (unsigned t = 0; t < 2000; t += 10) // (time is the subject: 2 s of the idle machine, sampled)
    {
        for (unsigned k = 0; k < 40; ++k)
        {
            m.rig.run_for(us(250));
            ++samples;
            idle += m.word(*cur) == 0;
        }
        const bool d = m.cursor().shown;
        blinks += d != depth;
        depth = d;
        const std::string c = m.row(status).substr(COLS - 8);
        ticks += c != clock;
        clock = c;
    }
    std::printf("  EDIT left alone 2 s: the CPU idle %.1f%% of the time (%u samples); the cursor changed %u times, the "
                "clock %u\n", 100.0 * idle / samples, samples, blinks, ticks);
    CHECK(idle * 2 > samples); // asleep most of the time (yielding, it was never idle)
    CHECK(blinks >= 4);        // 270 ms shown, 270 hidden: some 7 changes in 2 s
    CHECK(ticks >= 1);         // the clock's colon, each second
    m.alt(U_X);
    REQUIRE(prompt(m));
}

// Guards the text cursor keeping up with the typing while EDIT sleeps between keys (hw/future/input-wait.md). The
// port shows the cursor's moves (a sprite) once a pass; after a key, D-Flat went to sleep in IN_WAIT with the move not
// yet shown, so the cursor stayed behind until the next event or the next blink: 29 to 152 ms after the key, where
// OODOS 2.6.1 took 13 to 15. The port now shows what is pending before it sleeps. A character typed by a short press
// and by a held key: from the key going down to the cursor shown in the next cell (2.6.1 took 13 to 15 ms; the 60 ms
// press's release let a late cursor catch up); and while the key repeats, from the status line's column changing to
// the cursor shown at that column, which the same pass does (it waited for the next repeat, some 22 ms), the cursor
// shown each time. The times are said: measurements, not checked (oodos#222).
TEST(edit_shows_the_cursor_in_the_next_cell_soon_after_a_typed_key_pressed_or_held)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    const double hz = static_cast<double>(m.rig.cpu_hz());
    // The cursor's column, from wherever it is drawn (2.13: the card): shown on the first file row, or -1.
    auto cursor_col = [&]() -> int {
        const Demo::Cursor c = m.cursor();
        return c.shown && c.y == first * 16 ? static_cast<int>(c.x / 8) : -1;
    };
    REQUIRE(m.calm());
    REQUIRE(m.wait([&] { return cursor_col() >= 0; }, 1000));
    const int x0 = cursor_col(), col0 = status_col(m, status); // the status line's column is 1 at the cursor's x0

    // X down, the key-down to the cursor in column `to_x` timed (100 us steps); let go after `hold_ms` (0: held).
    auto press = [&](int to_x, unsigned hold_ms) {
        const uint64_t c0 = m.rig.cycles();
        REQUIRE(m.rig.usb_key(U_X, true));
        bool down = true, there = false;
        double t = 0;
        for (int i = 0; i < 10000 && !there; ++i)
        {
            m.rig.run_for(us(100));
            t = static_cast<double>(m.rig.cycles() - c0) * 1000.0 / hz;
            if (down && hold_ms && t >= hold_ms)
            {
                REQUIRE(m.rig.usb_key(U_X, false));
                down = false;
            }
            there = cursor_col() == to_x;
        }
        REQUIRE(there);
        return std::make_pair(t, down);
    };
    // Short presses: X down 60 ms, three times.
    double worst = 0;
    for (int i = 1; i <= 3; ++i)
    {
        REQUIRE(m.calm());
        const auto r = press(x0 + i, 60);
        if (r.second)
        {
            REQUIRE(m.rig.usb_key(U_X, false));
        }
        REQUIRE(m.calm());
        std::printf("  X pressed 60 ms, key down to the cursor in the next cell: %.1f ms of the machine's\n", r.first);
        worst = std::max(worst, r.first);
    }

    // A held key: down to the cursor in the next cell, then held on through some 20 repeats (the card's delay 500 ms,
    // then every 33), each column the status line shows timed to the cursor shown there.
    REQUIRE(m.calm());
    REQUIRE(status_col(m, status) == col0 + 3);
    const auto held = press(x0 + 4, 0);
    std::printf("  X held, key down to the cursor in the next cell: %.1f ms of the machine's\n", held.first);
    const uint64_t h0 = m.rig.cycles();
    int col = status_col(m, status), shown = cursor_col();
    double col_at = 0, lag_worst = 0;
    std::vector<double> lags;
    bool waiting = false;
    // (Columns are taken for 1,200 ms; the last taken is given up to 100 ms more to be shown.)
    for (double t = 0; t < 1200.0 || (waiting && t < 1300.0);)
    {
        m.rig.run_for(us(100));
        t = static_cast<double>(m.rig.cycles() - h0) * 1000.0 / hz;
        const int c = status_col(m, status), s = cursor_col();
        if (c != col && t < 1200.0)
        {
            col = c;
            col_at = t;
            waiting = true;
        }
        if (s >= 0)
            shown = s;
        if (waiting && shown == x0 + (col - col0))
        {
            lags.push_back(t - col_at);
            lag_worst = std::max(lag_worst, t - col_at);
            waiting = false;
        }
    }
    REQUIRE(m.rig.usb_key(U_X, false));
    REQUIRE(m.calm());
    std::sort(lags.begin(), lags.end());
    std::printf("  X held 1,200 ms more: %zu columns, the status line's column to the cursor there: median %.1f ms, "
                "at most %.1f%s\n", lags.size(), lags.empty() ? 0.0 : lags[lags.size() / 2], lag_worst,
                waiting ? "; the last never shown" : "");
    CHECK(lags.size() >= 10); // (it repeated)
    CHECK(!waiting);

    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
}

// The status bar's clock, D-Flat's CLOCKTICK about once a second, is work EDIT does while it waits for a key: a key
// pressed at any point of the clock's second, the moments just before the clock changes among them (where that work
// is), shows the cursor in the next cell; the worst time said, a measurement (oodos#222). (Its time from localtime and
// sprintf was some 12 ms of the machine's, and a key that came then waited for it.)
TEST(edit_shows_the_cursor_in_the_next_cell_soon_after_a_key_pressed_anywhere_in_the_clocks_second)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    const double hz = static_cast<double>(m.rig.cpu_hz());
    auto now_ms = [&] { return static_cast<double>(m.rig.cycles()) * 1000.0 / hz; };
    auto cursor_col = [&]() -> int {
        const Demo::Cursor c = m.cursor();
        return c.shown && c.y == first * 16 ? static_cast<int>(c.x / 8) : -1;
    };
    // The clock's colon, which it shows and hides by turns, one each CLOCKTICK ("12:34pm").
    auto colon = [&]() -> char {
        const std::string r = m.row(status);
        size_t at = r.rfind("am ");
        if (at == std::string::npos)
            at = r.rfind("pm ");
        REQUIRE(at != std::string::npos && at >= 3);
        return r[at - 3];
    };
    // The machine's time when the colon next changes, watched each 100 us.
    auto next_tick = [&]() -> double {
        const char c = colon();
        const double t0 = now_ms();
        while (colon() == c)
        {
            REQUIRE(now_ms() - t0 < 3000.0);
            m.rig.run_for(us(100));
        }
        return now_ms();
    };
    REQUIRE(m.calm());
    REQUIRE(m.wait([&] { return cursor_col() >= 0; }, 1000));
    const int x0 = cursor_col();
    next_tick();
    const double t1 = next_tick(), period = next_tick() - t1;
    REQUIRE(period > 500.0 && period < 2000.0);
    std::printf("  the status bar's clock changes every %.1f ms of the machine's\n", period);

    // X pressed `before` ms before the clock's next change, and the key-down to the cursor in the next cell timed; X
    // let go, Backspace, and the cursor back. Each ms through the 16 before the change, then across the second.
    std::vector<double> befores;
    for (int b = 1; b <= 16; ++b)
        befores.push_back(b);
    for (const double b : {150.0, 400.0, 650.0, 900.0})
        befores.push_back(b);
    double worst = 0, worst_at = 0;
    for (const double before : befores)
    {
        const double at = next_tick() + period - before;
        m.rig.run_for(us(static_cast<unsigned>((at - now_ms()) * 1000.0))); // (time is the subject: the phase)
        const uint64_t c0 = m.rig.cycles();
        REQUIRE(m.rig.usb_key(U_X, true));
        double t = 0;
        for (int i = 0; i < 10000 && cursor_col() != x0 + 1; ++i)
        {
            m.rig.run_for(us(100));
            t = static_cast<double>(m.rig.cycles() - c0) * 1000.0 / hz;
        }
        REQUIRE(cursor_col() == x0 + 1);
        REQUIRE(m.rig.usb_key(U_X, false));
        std::printf("  X pressed %.0f ms before the clock's change: key down to the cursor in the next cell %.1f ms\n",
                    before, t);
        if (t > worst)
        {
            worst = t;
            worst_at = before;
        }
        REQUIRE(m.calm());
        m.key(U_BS);
        REQUIRE(m.wait([&] { return cursor_col() == x0; }, 1000));
    }
    std::printf("  at most %.1f ms (%.0f ms before the change)\n", worst, worst_at);

    m.alt(U_X);
    m.find("has not been saved yet");
    m.key(U_N);
    REQUIRE(prompt(m));
}

// Guards a window moved and sized by the keyboard taking every arrow, typed however fast (oodos#126). A step moves the
// pointer itself to the frame's new corner; the next pass took that as the mouse's move and posted it behind the next
// arrow, so when arrows came faster than the steps were drawn, each second one was undone: 20 Lefts typed at a normal
// rate sized Basic's edit box 10 columns. Here two Rights and two Downs typed at once move EDIT's window (restored)
// two columns right and two rows down, and two Lefts and an Up typed at once size it two columns narrower and a row
// shorter.
TEST(edit_moves_and_sizes_a_window_by_every_arrow_typed_at_once)
{
    constexpr uint8_t U_LEFT = 0x50, U_RIGHT = 0x4F, U_DOWN = 0x51, U_UP = 0x52, U_M = 0x10, C_FNE = 0xBB;
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    m.alt(U_SPACE);
    m.find("Restore", 2);
    m.key(U_R);
    REQUIRE(m.gone("Restore", 2));
    REQUIRE(m.calm());
    // The window's frame: its top left corner (the focus's double line), its bottom left, and its top right.
    unsigned x = 0, y = 0, b = 0, r = 0;
    for (unsigned row = 2; row < m.rows && !x; ++row)
        for (unsigned col = 0; col < m.cols && !x; ++col)
            if (static_cast<uint8_t>(m.cell(col, row)) == C_FNW)
            {
                x = col;
                y = row;
            }
    REQUIRE(x != 0);
    for (b = y + 1; b < m.rows && static_cast<uint8_t>(m.cell(x, b)) != C_FSW; ++b)
        ;
    for (r = m.cols - 1; r > x && static_cast<uint8_t>(m.cell(r, y)) != C_FNE; --r)
        ;
    REQUIRE(b < m.rows);
    REQUIRE(r > x + 20);
    auto arrows = [&](std::initializer_list<uint8_t> keys) {
        for (const uint8_t k : keys)
        {
            REQUIRE(m.rig.usb_key(k, true));
            REQUIRE(m.rig.usb_key(k, false));
        }
        REQUIRE(m.calm());
        m.key(U_ENTER);
    };
    m.alt(U_SPACE);
    m.find("Move", 2);
    m.key(U_M);
    REQUIRE(m.gone("Move", 2));
    arrows({U_RIGHT, U_RIGHT, U_DOWN, U_DOWN});
    CHECK(frame_at(m, x + 2, y + 2, b + 2));
    CHECK(char_at(m, r + 2, y + 2, C_FNE));
    m.alt(U_SPACE);
    m.find("Size", y + 2);
    m.key(U_S);
    REQUIRE(m.gone("Size", y + 2));
    arrows({U_LEFT, U_LEFT, U_UP});
    CHECK(frame_at(m, x + 2, y + 2, b + 1));
    CHECK(char_at(m, r, y + 2, C_FNE));
    m.alt(U_X);
    REQUIRE(prompt(m));
}

// (oodos#136) FONT Fixed 4x6 makes the screen 160 by 80, and D-Flat's rectangles reach past column 127: they were
// signed bytes, so a right edge there went negative, a frame's width with it, and drawing the frame wrote over the
// stack (EDIT ended by a fault opening any file). EDIT opens the card's notice at that size: its first line and the
// status line show, the frame reaches the screen's right edge, and EDIT ends to the prompt with no fault said.
TEST(edit_opens_a_file_on_a_160_column_screen_and_ends_without_a_fault)
{
    Demo m;
    at_prompt(m, "FONT Fixed 4x6");
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/NOTICE.TXT", first, status, "Third-party");
    REQUIRE(m.cols == 160);
    // The application window's frame: its right side, in the last column, is its left side's line.
    const uint8_t side = static_cast<uint8_t>(m.cell(0, first));
    CHECK(side != ' ');
    CHECK(static_cast<uint8_t>(m.cell(159, first)) == side);
    m.alt(U_X);
    REQUIRE(prompt(m));
    CHECK(m.out.find("fault") == std::string::npos);
}

// (oodos#136) The one place a window's edge could be taken past what a RECT holds (253, rect.h): moved right, a window
// as wide as the 160-column screen would reach column 300 or so, its moving frame's right edge wrapped past 255, and
// the cells it saved and put back were the wrong ones (the application window's frame wiped). Two windows tiled
// stacked are 158 columns wide; the active one moved right by the keyboard as far as it goes stops with its frame
// whole, the screen round it as it was, and EDIT ends with no fault.
TEST(edit_moves_a_160_column_wide_window_right_as_far_as_it_goes_and_ends_without_a_fault)
{
    constexpr uint8_t U_RIGHT = 0x4F, U_M = 0x10;
    Demo m;
    at_prompt(m, "FONT Fixed 4x6");
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt Docs/lines.txt", first, status, "Line 1 of 200");
    REQUIRE(m.cols == 160);
    window_menu(m, U_T);
    const unsigned y = 2;
    REQUIRE(char_at(m, 1, y, C_FNW));
    unsigned b = y + 1;
    for (; b < m.rows && static_cast<uint8_t>(m.cell(1, b)) != C_FSW; ++b)
        ;
    REQUIRE(b < m.rows);
    const uint8_t side = static_cast<uint8_t>(m.cell(0, y + 1)); // (the application window's frame)
    m.alt(U_SPACE);
    m.find("Move", 2);
    m.key(U_M);
    REQUIRE(m.gone("Move", 2));
    for (int i = 0; i < 16; ++i)
    {
        for (int k = 0; k < 10; ++k)
        {
            REQUIRE(m.rig.usb_key(U_RIGHT, true));
            REQUIRE(m.rig.usb_key(U_RIGHT, false));
        }
        REQUIRE(m.calm());
    }
    m.key(U_ENTER);
    REQUIRE(m.calm());
    // The frame's top left corner, well to the right now, and its bottom left below it.
    unsigned x = 0;
    REQUIRE(m.wait([&] {
        for (x = 2; x < m.cols; ++x)
            if (static_cast<uint8_t>(m.cell(x, y)) == C_FNW)
                return true;
        return false;
    }));
    CHECK(x > 60);
    CHECK(frame_at(m, x, y, b));
    // The rest of the screen as it was: the application window's frame on both sides.
    CHECK(static_cast<uint8_t>(m.cell(0, y + 1)) == side);
    CHECK(static_cast<uint8_t>(m.cell(159, y + 1)) == side);
    edit_quit(m, false);
    CHECK(m.out.find("fault") == std::string::npos);
}

// ---- Compare's matching (hw/future/dflat-compare.md, milestone B): oodos2/dflat/compare.c, compiled for the host -----
//
// Two documents (the undo tests' Doc, a window with a text and its line table) compared as Window, Compare compares
// them; their changes made as the edit box makes them, so undo.c tells compare.c of each (CompareTouched), and
// CompareSync matches again where they changed, as compare.c does after each event. The reference is a plain table of
// the longest common run of lines (the fewest lines out of one and into the other), on the host.

#include "host/compare_host.h"

namespace
{
    std::vector<std::string> lines_of(const std::string &t)
    {
        std::vector<std::string> v;
        size_t at = 0;
        while (at < t.size())
        {
            const size_t nl = t.find('\n', at);
            if (nl == std::string::npos)
            {
                v.push_back(t.substr(at));
                break;
            }
            v.push_back(t.substr(at, nl - at));
            at = nl + 1;
        }
        return v;
    }
    /// A line as compare.c compares it under the choices: blanks out, case folded.
    std::string as_compared(const std::string &l, unsigned flags)
    {
        std::string s;
        for (char c : l)
        {
            const unsigned char u = static_cast<unsigned char>(c);
            if ((flags & CF_BLANKS) && (u == ' ' || u == '\t' || u == 137 || u == 140))
                continue;
            s += (flags & CF_CASE) && u >= 'a' && u <= 'z' ? static_cast<char>(u - 32) : c;
        }
        return s;
    }
    struct Diff
    {
        unsigned a, na, b, nb;
    };
    std::vector<Diff> diffs()
    {
        std::vector<Diff> v;
        for (unsigned i = 0; i < CompareCount(); ++i)
        {
            Diff d{};
            CompareDiff(i, &d.a, &d.na, &d.b, &d.nb);
            v.push_back(d);
        }
        return v;
    }
    /// The differences say what a user would act on: in order, each with lines, at least one line alike between two,
    /// and every line outside them the same as its partner, in step. Their lines counted in *moved; "" if all holds,
    /// else what didn't.
    std::string check_diffs(const std::vector<std::string> &A, const std::vector<std::string> &B, unsigned flags,
                            unsigned *moved = nullptr)
    {
        const std::vector<Diff> d = diffs();
        unsigned i = 0, j = 0, total = 0;
        char why[160];
        for (size_t k = 0; k < d.size(); ++k)
        {
            if (d[k].na == 0 && d[k].nb == 0)
                return "an empty difference";
            if (d[k].a < i || d[k].b < j || d[k].a - i != d[k].b - j || (k > 0 && d[k].a == i))
            {
                std::snprintf(why, sizeof why, "difference %zu at %u,%u out of step (after %u,%u)", k, d[k].a, d[k].b, i,
                              j);
                return why;
            }
            for (; i < d[k].a; ++i, ++j)
                if (as_compared(A[i], flags) != as_compared(B[j], flags))
                {
                    std::snprintf(why, sizeof why, "lines %u and %u differ but aren't marked", i, j);
                    return why;
                }
            i = d[k].a + d[k].na;
            j = d[k].b + d[k].nb;
            total += d[k].na + d[k].nb;
        }
        if (i > A.size() || j > B.size() || A.size() - i != B.size() - j)
            return "the ends out of step";
        for (; i < A.size(); ++i, ++j)
            if (as_compared(A[i], flags) != as_compared(B[j], flags))
            {
                std::snprintf(why, sizeof why, "lines %u and %u differ but aren't marked", i, j);
                return why;
            }
        if (moved)
            *moved = total;
        return "";
    }
    /// The fewest lines out of A and into B: n + m less twice the longest common run (a table, on the host).
    unsigned fewest(const std::vector<std::string> &A, const std::vector<std::string> &B, unsigned flags)
    {
        const size_t n = A.size(), m = B.size();
        std::vector<std::string> a, b;
        for (auto &l : A)
            a.push_back(as_compared(l, flags));
        for (auto &l : B)
            b.push_back(as_compared(l, flags));
        std::vector<unsigned> row(m + 1, 0), prev(m + 1, 0);
        for (size_t i = 1; i <= n; ++i)
        {
            for (size_t j = 1; j <= m; ++j)
                row[j] = a[i - 1] == b[j - 1] ? prev[j - 1] + 1 : std::max(prev[j], row[j - 1]);
            std::swap(row, prev);
        }
        return static_cast<unsigned>(n + m - 2 * prev[m]);
    }
    std::string join(const std::vector<std::string> &v)
    {
        std::string t;
        for (auto &l : v)
            t += l + "\n";
        return t;
    }
} // namespace

// Guards the lines a user sees marked: a changed line against its partner, an inserted line only on its side, a
// deleted one only on the other, and the lines between them alike; two lines whose hashes are the same but whose text
// isn't (compare.c's hash is h * 33 + c: "aA" and "b " collide) are told apart; with no differences, none.
TEST(compare_on_the_host_marks_a_changed_an_inserted_and_a_deleted_line)
{
    Doc a("one\ntwo\nthree\nfour\nfive\nsix\naA\n"), b("one\nTWO\nthree\nnew\nfour\nsix\nb \n");
    REQUIRE(CompareStart(&a.w, &b.w, 0));
    const std::vector<Diff> d = diffs();
    REQUIRE(d.size() == 4);
    CHECK(d[0].a == 1 && d[0].na == 1 && d[0].b == 1 && d[0].nb == 1); // two / TWO: changed
    CHECK(d[1].a == 3 && d[1].na == 0 && d[1].b == 3 && d[1].nb == 1); // new: only on the right
    CHECK(d[2].a == 4 && d[2].na == 1 && d[2].b == 5 && d[2].nb == 0); // five: only on the left
    CHECK(d[3].a == 6 && d[3].na == 1 && d[3].b == 6 && d[3].nb == 1); // aA / "b ": the same hash, not the same line
    CompareStop();
    // Ignore case: TWO matches two; ignore blanks too: "b " is "b", still not "aA".
    REQUIRE(CompareStart(&a.w, &b.w, CF_CASE | CF_BLANKS));
    CHECK(check_diffs(lines_of(a.text()), lines_of(b.text()), CF_CASE | CF_BLANKS).empty());
    CHECK(CompareCount() == 3);
    CompareStop();
    Doc c(a.text());
    REQUIRE(CompareStart(&a.w, &c.w, 0));
    CHECK(CompareCount() == 0);
    CompareStop();
}

// Guards the matching against a reference on seeded random texts: lines from a small stock (so many repeat), in
// mixed case and spacing, the second text the first with random lines changed, put in and taken out. Every result
// is valid (every line not marked is the same as its partner, in step); when the fewest differing lines are 128 or
// under (Myers's reach), compare.c finds exactly the fewest; past that (the anchors), it may mark more, and how many
// more is said. Each choice of blanks and case is run.
TEST(compare_on_the_host_matches_seeded_random_texts_validly_and_fewest_when_it_can)
{
    const unsigned seed = undo_seed();
    std::mt19937 rng(seed);
    auto r = [&](unsigned n) { return n ? static_cast<unsigned>(rng() % n) : 0u; };
    const char *stock[] = {"10 PRINT X", "20 GOTO 10", "RETURN", "", "  indented", "\tTabbed", "next  word",
                           "NEXT WORD", "a b c", "abc", "END", "rem comment"};
    unsigned exact = 0, over = 0, extra = 0;
    for (int run = 0; run < 60; ++run)
    {
        const unsigned n = r(run < 40 ? 120 : 600), flags = r(4);
        const bool unique = r(2); // most lines distinct, as a program's nearly are, or many alike
        std::vector<std::string> A;
        for (unsigned i = 0; i < n; ++i)
            A.push_back(unique && r(4) ? "line " + std::to_string(r(100000)) : std::string(stock[r(12)]));
        std::vector<std::string> B = A;
        const unsigned edits = r(run % 3 == 0 ? 300 : 20);
        for (unsigned e = 0; e < edits; ++e)
        {
            const unsigned k = r(3), at = r(static_cast<unsigned>(B.size()) + 1);
            const std::string l = unique && r(2) ? "new " + std::to_string(r(100000)) : std::string(stock[r(12)]);
            if (k == 0 || B.empty())
                B.insert(B.begin() + at, l);
            else if (k == 1 && at < B.size())
                B.erase(B.begin() + at);
            else if (at < B.size())
                B[at] = l;
        }
        Doc a(join(A)), b(join(B));
        REQUIRE(CompareStart(&a.w, &b.w, flags));
        unsigned moved = 0;
        const std::string why = check_diffs(A, B, flags, &moved);
        if (!why.empty())
            std::printf("  run %d (%u and %zu lines, flags %u): %s\n", run, n, B.size(), flags, why.c_str());
        CHECK(why.empty());
        const unsigned best = fewest(A, B, flags);
        if (best <= 128)
        {
            if (moved != best)
                std::printf("  run %d: %u lines marked, the fewest %u\n", run, moved, best);
            CHECK(moved == best);
            ++exact;
        }
        else
        {
            CHECK(moved >= best);
            ++over;
            extra += moved - best;
        }
        CompareStop();
    }
    std::printf("  %u runs within Myers's reach, all the fewest; %u past it, %u lines marked more than the fewest\n",
                exact, over, extra);
}

// Guards the marks following edits: seeded random changes to either text, made as the edit box makes them (undo.c
// tells compare.c), then Undo and Redo of some, and new whole texts; after each event the region is matched again and
// the differences must still be valid for the texts as they are. The region's matching may mark more than a whole
// compare would (it can't see a better match far away); how often is said.
TEST(compare_on_the_host_follows_seeded_random_edits_to_either_side)
{
    const unsigned seed = undo_seed();
    std::mt19937 rng(seed);
    auto r = [&](unsigned n) { return n ? static_cast<unsigned>(rng() % n) : 0u; };
    auto text = [&](unsigned n) {
        std::string s;
        for (unsigned i = 0; i < n; ++i)
            s += "abAB  \n\n"[r(8)];
        return s;
    };
    unsigned events = 0, worse = 0;
    for (int run = 0; run < 25; ++run)
    {
        const std::string t = text(r(400));
        std::string u = t;
        for (unsigned i = 0, n = r(6); i < n && !u.empty(); ++i)
            u.replace(r(static_cast<unsigned>(u.size())), r(10), text(r(10)));
        Doc a(t), b(u);
        const unsigned flags = r(4);
        REQUIRE(CompareStart(&a.w, &b.w, flags));
        bool ok = true;
        for (int op = 0; op < 80 && ok; ++op)
        {
            Doc &d = r(2) ? a : b;
            ++UndoSerial;
            const unsigned k = r(100), len = static_cast<unsigned>(d.text().size());
            if (k < 40)
                d.type(r(len + 1), text(1 + r(3)));
            else if (k < 70 && len)
            {
                const unsigned at = r(len);
                d.change(at, std::min(r(20), len - at), text(r(12)), UK_OTHER);
            }
            else if (k < 80)
                d.undo();
            else if (k < 88)
                d.redo();
            else if (k < 92)
            {
                // a new whole text, as SETTEXT gives it
                const std::string nt = text(r(300));
                d.put(nt);
                UndoClear(&d.w);
            }
            else
            {
                // several changes in one event
                for (unsigned i = 0, n = 1 + r(4); i < n; ++i)
                {
                    const unsigned l2 = static_cast<unsigned>(d.text().size()), at = r(l2 + 1);
                    d.change(at, std::min(r(5), l2 - at), text(r(5)), UK_OTHER);
                }
            }
            ++events;
            const int changed = CompareSync();
            REQUIRE(changed >= 0);
            unsigned moved = 0;
            const std::string why = check_diffs(lines_of(a.text()), lines_of(b.text()), flags, &moved);
            if (!why.empty())
            {
                std::printf("  run %d, op %d: %s\n", run, op, why.c_str());
                ok = false;
            }
            if (moved > fewest(lines_of(a.text()), lines_of(b.text()), flags))
                ++worse;
        }
        CHECK(ok);
        CompareStop();
    }
    std::printf("  %u events; after %u of them more lines were marked than the fewest\n", events, worse);
}

// Guards the anchors on two texts of 2,000 distinct lines with every other line changed (Myers alone would take
// minutes on the OO-2): each changed line is a difference of its own, against its partner.
TEST(compare_on_the_host_matches_every_other_line_changed_line_for_line)
{
    std::string t, u;
    for (unsigned i = 0; i < 2000; ++i)
    {
        t += "Line " + std::to_string(i) + "\n";
        u += (i % 2 ? "Changed " : "Line ") + std::to_string(i) + "\n";
    }
    Doc a(t), b(u);
    REQUIRE(CompareStart(&a.w, &b.w, 0));
    CHECK(CompareCount() == 1000);
    unsigned moved = 0;
    CHECK(check_diffs(lines_of(t), lines_of(u), 0, &moved).empty());
    CHECK(moved == 2000);
    CompareStop();
}

// ---- Compare by a program's key (hw/future/dflat-compare.md, milestone D): Basic's line numbers ---------------------
//
// A key as Basic gives it: the digits a line starts with (blanks before them allowed), up to 65529, and the blanks
// after them its characters; none otherwise.

namespace
{
    unsigned basic_key(const char *line, unsigned *skip)
    {
        unsigned i = 0, n = 0, d = 0;
        while (line[i] == ' ')
            ++i;
        while (line[i] >= '0' && line[i] <= '9' && n <= 65529)
            n = n * 10 + static_cast<unsigned>(line[i++] - '0'), ++d;
        if (d == 0 || n > 65529)
            return CK_NONE;
        while (line[i] == ' ')
            ++i;
        *skip = i;
        return n;
    }
    unsigned number_of(const std::string &l)
    {
        unsigned skip = 0;
        return basic_key(l.c_str(), &skip);
    }
    /// A tidy program: n lines numbered in order from a random start and step, their statements from a small stock.
    std::vector<std::string> program(std::mt19937 &rng, unsigned n)
    {
        const char *stmt[] = {"PRINT X", "GOTO 10", "RETURN", "X = X + 1", "NEXT I", "END", "REM", "GOSUB 1000"};
        std::vector<std::string> v;
        unsigned at = 1 + rng() % 20;
        for (unsigned i = 0; i < n; ++i, at += 1 + rng() % 15)
            v.push_back(std::to_string(at) + " " + stmt[rng() % 8]);
        return v;
    }
} // namespace

// Guards what a Basic user reads from the marks: line 120 edited is one changed line against 120, a line put in only
// on its side, one taken out only on the other, and lines without a number between numbered ones matched by text.
TEST(compare_by_key_on_the_host_pairs_lines_by_their_numbers)
{
    CompareKeyed(basic_key, "Match lines by ~number:");
    Doc a("100 PRINT A\n110 GOSUB 200\n120 PRINT B\n130 END\n140 REM\n150 STOP\n"),
        b("100 PRINT A\n110 GOSUB 200\n120 PRINT C\n130 END\n135 REM NEW\n140 REM\n150 STOP\n");
    REQUIRE(CompareStart(&a.w, &b.w, CF_KEY));
    std::vector<Diff> d = diffs();
    REQUIRE(d.size() == 2);
    CHECK(d[0].a == 2 && d[0].na == 1 && d[0].b == 2 && d[0].nb == 1); // 120: changed, against 120
    CHECK(d[1].a == 4 && d[1].na == 0 && d[1].b == 4 && d[1].nb == 1); // 135: only on the right
    CompareStop();
    // By number, a line whose text is the same as another number's isn't paired with it: 120 PRINT A, put in, is only
    // on its side, and 100's partner is 100.
    Doc c("100 PRINT A\n110 END\n"), e("100 PRINT B\n110 END\n120 PRINT A\n");
    REQUIRE(CompareStart(&c.w, &e.w, CF_KEY));
    d = diffs();
    REQUIRE(d.size() == 2);
    CHECK(d[0].a == 0 && d[0].na == 1 && d[0].b == 0 && d[0].nb == 1);
    CHECK(d[1].a == 2 && d[1].na == 0 && d[1].b == 2 && d[1].nb == 1);
    CompareStop();
    // Unnumbered lines in the gaps, matched by text; a number twice on one side is no pair, its lines by text too.
    Doc f("10 A\nplain\nother\n20 B\n20 B\n30 C\n"), g("10 A\nplain\nnew\n20 B\n30 C\n");
    REQUIRE(CompareStart(&f.w, &g.w, CF_KEY));
    unsigned moved = 0;
    CHECK(check_diffs(lines_of(f.text()), lines_of(g.text()), 0, &moved).empty());
    CHECK(moved == 3); // other / new, and one 20 B
    CompareStop();
    CompareKeyed(nullptr, nullptr);
}

// Guards the renumbered copy: by text with the numbers set aside (CF_SKIPKEY) it matches line for line, only the
// lines whose GOTO's target moved marked; by number nearly every line is changed; with no key given, CF_SKIPKEY
// changes nothing.
TEST(compare_by_text_on_the_host_sets_the_numbers_aside_for_a_renumbered_copy)
{
    CompareKeyed(basic_key, "Match lines by ~number:");
    Doc a("5 PRINT 1\n7 PRINT 2\n9 GOTO 5\n11 END\n"), b("10 PRINT 1\n20 PRINT 2\n30 GOTO 10\n40 END\n");
    REQUIRE(CompareStart(&a.w, &b.w, CF_SKIPKEY));
    std::vector<Diff> d = diffs();
    REQUIRE(d.size() == 1);
    CHECK(d[0].a == 2 && d[0].na == 1 && d[0].b == 2 && d[0].nb == 1);
    CompareStop();
    REQUIRE(CompareStart(&a.w, &b.w, CF_KEY));
    d = diffs();
    REQUIRE(d.size() == 1);
    CHECK(d[0].na == 4 && d[0].nb == 4);
    CompareStop();
    // ignore case and blanks after the number too: "5 print  1" is "10 PRINT 1"
    Doc c("5 print  1\n"), e("10 PRINT 1\n");
    REQUIRE(CompareStart(&c.w, &e.w, CF_SKIPKEY | CF_CASE | CF_BLANKS));
    CHECK(CompareCount() == 0);
    CompareStop();
    CompareKeyed(nullptr, nullptr);
    REQUIRE(CompareStart(&a.w, &b.w, CF_SKIPKEY));
    CHECK(CompareCount() == 1);
    CHECK(diffs()[0].na == 4);
    CompareStop();
}

// Guards the pairing by number on seeded random tidy programs, edited as a user would (a line's statement changed, a
// line taken out, a new number put in), whole and then as the edits are made one by one (the region matched again
// each time): every line unmarked is the same as its partner, in step; every number on both sides with the same
// statement is unmarked, its partner the same number; every number on both sides with another statement is marked
// on both.
TEST(compare_by_key_on_the_host_pairs_seeded_random_programs_by_number)
{
    const unsigned seed = undo_seed();
    std::mt19937 rng(seed);
    CompareKeyed(basic_key, "Match lines by ~number:");
    auto holds = [](const std::vector<std::string> &A, const std::vector<std::string> &B) -> std::string {
        std::string why = check_diffs(A, B, 0);
        if (!why.empty())
            return why;
        const std::vector<Diff> d = diffs();
        std::map<unsigned, unsigned> inb;
        for (unsigned j = 0; j < B.size(); ++j)
            inb[number_of(B[j])] = j;
        // each line's partner, or -1 if it is in a difference
        std::vector<int> partner(A.size(), -1);
        std::vector<bool> markedb(B.size(), false);
        unsigned i = 0, j = 0;
        for (const Diff &k : d)
        {
            for (; i < k.a; ++i, ++j)
                partner[i] = static_cast<int>(j);
            for (unsigned x = 0; x < k.nb; ++x)
                markedb[k.b + x] = true;
            i = k.a + k.na;
            j = k.b + k.nb;
        }
        for (; i < A.size(); ++i, ++j)
            partner[i] = static_cast<int>(j);
        for (unsigned x = 0; x < A.size(); ++x)
        {
            const auto it = inb.find(number_of(A[x]));
            if (it == inb.end())
                continue;
            if (A[x] == B[it->second] && partner[x] != static_cast<int>(it->second))
                return "line " + A[x] + " isn't paired with its number";
            if (A[x] != B[it->second] && (partner[x] >= 0 || !markedb[it->second]))
                return "line " + A[x] + " against " + B[it->second] + " isn't marked on both sides";
        }
        return "";
    };
    for (int run = 0; run < 40; ++run)
    {
        const std::vector<std::string> A = program(rng, 1 + rng() % (run < 30 ? 80 : 400));
        std::vector<std::string> B = A;
        Doc a(join(A)), b(join(B));
        REQUIRE(CompareStart(&a.w, &b.w, CF_KEY));
        REQUIRE(CompareCount() == 0);
        const unsigned edits = 1 + rng() % (run % 4 == 0 ? 200 : 12);
        for (unsigned e = 0; e < edits; ++e)
        {
            const unsigned k = rng() % 3, at = static_cast<unsigned>(rng() % B.size());
            if (k == 0)
            {
                // a statement changed, its number kept
                const unsigned n = number_of(B[at]);
                B[at] = std::to_string(n) + " PRINT " + std::to_string(rng() % 1000);
            }
            else if (k == 1 && B.size() > 1)
                B.erase(B.begin() + at);
            else
            {
                // a new number between two, if there is one
                const unsigned lo = at ? number_of(B[at - 1]) : 0, hi = number_of(B[at]);
                if (hi - lo > 1)
                    B.insert(B.begin() + at, std::to_string(lo + 1 + rng() % (hi - lo - 1)) + " REM " +
                                                 std::to_string(rng() % 1000));
            }
            // made in b as the edit box makes it: the whole line put in place of the old text's
            ++UndoSerial;
            const std::string old = b.text(), now = join(B);
            size_t p = 0;
            while (p < old.size() && p < now.size() && old[p] == now[p])
                ++p;
            size_t q = 0;
            while (q < old.size() - p && q < now.size() - p && old[old.size() - 1 - q] == now[now.size() - 1 - q])
                ++q;
            b.change(static_cast<unsigned>(p), static_cast<unsigned>(old.size() - p - q),
                     now.substr(p, now.size() - p - q), UK_OTHER);
            REQUIRE(b.text() == now);
            REQUIRE(CompareSync() >= 0);
            const std::string why = holds(A, B);
            if (!why.empty())
                std::printf("  run %d, edit %u, after the region's match: %s\n", run, e, why.c_str());
            CHECK(why.empty());
        }
        CompareStop();
        REQUIRE(CompareStart(&a.w, &b.w, CF_KEY));
        const std::string why = holds(A, B);
        if (!why.empty())
            std::printf("  run %d, whole: %s\n", run, why.c_str());
        CHECK(why.empty());
        CompareStop();
    }
    CompareKeyed(nullptr, nullptr);
}

// ---- EDIT's Compare (hw/future/dflat-compare.md, milestone B) ------------------------------------------------------
//
// Docs/Cmp's files (dflat_cmpfiles.py): cmpb.txt is cmpa.txt with line 5 changed, a line put in after line 20, line 40
// taken out and line 50 in other case and spacing. Compared from cmpb.txt's window, cmpb.txt is on the left (its frame
// in column 1, its text from 2), cmpa.txt on the right (40, 41). A repaint of both windows takes the machine some
// hundreds of milliseconds, so each check waits for what it looks for.

namespace
{
    constexpr uint8_t U_M = 0x10, U_B = 0x05, U_ALTUP = 0x52, U_ALTDN = 0x51;

    /// EDIT with `files` (the last one's window in front, its title `front`), Window, Compare: the dialog's first row.
    unsigned compare_dialog(Demo &m, const std::string &files, const std::string &front, unsigned &first,
                            unsigned &status)
    {
        edit_up(m, "EDIT " + files, first, status, "Line ");
        m.find(front, 2, 15000);
        REQUIRE(m.calm());
        m.alt(U_W);
        m.find("Tile side by side", 2);
        m.key(U_M);
        return m.find("Compare " + front + " with:", 2);
    }
    /// The status bar's count is n: "n differences", or "Difference i of n" with the cursor in one.
    bool count_is(Demo &m, unsigned status, unsigned n, unsigned limit_ms = 5000)
    {
        const std::string a = " " + std::to_string(n) + " difference", b = " of " + std::to_string(n) + " ";
        const bool ok = m.wait([&] {
            const std::string r = m.row(status);
            return r.find(a) != std::string::npos || r.find(b) != std::string::npos;
        }, limit_ms);
        if (!ok)
        {
            std::printf("  the status bar never said %u differences:\n", n);
            m.dump();
        }
        return ok;
    }
    /// The two files compared as they are: the dialog's OK (Enter, its choice preselected), and the count shown.
    void compare_ok(Demo &m, unsigned status, unsigned count, unsigned limit_ms = 5000)
    {
        m.find("Ignore case:", 2);
        REQUIRE(m.calm());
        m.key(U_ENTER);
        REQUIRE(count_is(m, status, count, limit_ms));
    }
    /// Cell (x, y)'s colour: its ground (the attribute's high four bits).
    unsigned ground(Demo &m, unsigned x, unsigned y) { return (m.cell(x, y) >> 12) & 15; }
    /// The character at (x, y): a window's left frame there, or the mark in it.
    char mark(Demo &m, unsigned x, unsigned y) { return static_cast<char>(m.cell(x, y) & 0xFF); }
    bool marked(char c) { return c == '*' || c == '+' || c == '^'; }
    /// `ok()` holds within 5 s; the screen and `what` said if it never does.
    template <typename F> bool until(Demo &m, const char *what, F ok)
    {
        const bool got = m.wait(ok);
        if (!got)
        {
            std::printf("  never: %s\n", what);
            m.dump();
        }
        return got;
    }
} // namespace

// Guards what Compare marks and where: the two windows side by side, the one it was chosen from on the left; a
// changed line marked '*' in both, cyan; a line put in marked '+' and green on its side, '^' at the place on the
// other; the count on the status bar; and lines alike left plain.
TEST(edit_compares_two_windows_side_by_side_and_marks_changed_and_put_in_lines)
{
    Demo m;
    unsigned first = 0, status = 0;
    const unsigned dlg = compare_dialog(m, "Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", "cmpb.txt", first, status);
    CHECK(m.row_has(dlg + 2, "cmpa.txt")); // the other window, chosen already
    compare_ok(m, status, 4);
    CHECK(title_in(m, 2, 1, 40, "cmpb.txt"));
    CHECK(title_in(m, 2, 40, 79, "cmpa.txt"));
    const unsigned l5 = first + 4, l21 = first + 20; // line 5's row; line 21's, cmpb's line put in
    CHECK(until(m, "line 5 marked changed on both sides", [&] {
        return m.row(l5).find("Line 5 was changed here.") == 2 && m.row(l5).find("Line 5 of the first") == 41 &&
               mark(m, 1, l5) == '*' && mark(m, 40, l5) == '*';
    }));
    CHECK(ground(m, 3, l5) == 3 && ground(m, 42, l5) == 3); // cyan: changed
    CHECK(until(m, "the line put in marked on the left, its place on the right", [&] {
        return m.row(l21).find("A line put in after line 20.") == 2 && mark(m, 1, l21) == '+' &&
               mark(m, 40, l21) == '^';
    }));
    CHECK(ground(m, 3, l21) == 2);                             // green: only on the left
    CHECK(ground(m, 42, l21) == ground(m, 42, first));         // its partner's line is alike, plain
    for (unsigned y : {first, first + 3, first + 5, l21 - 1, l21 + 1})
    {
        CHECK(!marked(mark(m, 1, y)) && !marked(mark(m, 40, y)));
        CHECK(ground(m, 3, y) == ground(m, 3, first));
    }
    CHECK(ground(m, 3, first) != 3 && ground(m, 3, first) != 2);
    edit_quit(m, false);
}

// Guards Next and Previous difference (Alt+Down, Alt+Up): each difference in turn, none skipped, the cursor on its
// first line, the second window scrolled with the first so the two are level, its mark reversed; at the last, Next
// stays; Previous goes back the same way. And the windows scroll together: Page Down in one moves the other to the
// matching lines, past the line put in.
TEST(edit_compare_steps_through_every_difference_and_scrolls_the_windows_together)
{
    Demo m;
    unsigned first = 0, status = 0;
    compare_dialog(m, "Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", "cmpb.txt", first, status);
    compare_ok(m, status, 4);
    // each difference's first line, left (cmpb) and right (cmpa), and the left's line number
    const char *left[] = {"Line 5 was changed here.", "A line put in after line 20.", "Line 41 of the first text.",
                          "LINE  50 OF THE  FIRST TEXT."};
    const char *right[] = {"Line 5 of the first text.", "Line 21 of the first text.", "Line 41 of the first text.",
                           "Line 50 of the first text."}; // (the third: line 40, only on the right, is just above)
    const char marks[] = {'*', '+', '^', '*'};
    const unsigned lline[] = {5, 21, 41, 50};
    auto at = [&](int d, unsigned long since) {
        char want[40];
        std::snprintf(want, sizeof want, "Li:%u Co:1  Difference %d of 4", lline[d], d + 1);
        CHECK(m.row_has(status, want));
        // level: its first line on the left beside its partner, the mark reversed (the frame's colours swapped)
        const bool level = until(m, left[d], [&] {
            for (unsigned y = 3; y < 28; ++y)
                if (m.row(y).find(left[d]) == 2)
                {
                    const uint8_t a = static_cast<uint8_t>(m.cell(1, y) >> 8),
                                  p = static_cast<uint8_t>(m.cell(1, 28) >> 8);
                    return m.row(y).find(right[d], 41) == 41 && mark(m, 1, y) == marks[d] &&
                           a == static_cast<uint8_t>((p >> 4) | (p << 4));
                }
            return false;
        });
        CHECK(level);
        if (since)
            m.took("Next difference, the two windows level", since);
    };
    for (int d = 0; d < 4; ++d)
    {
        const unsigned long t = m.now();
        m.alt(U_ALTDN);
        at(d, d == 3 ? t : 0);
    }
    m.alt(U_ALTDN); // past the last: it stays
    REQUIRE(m.calm());
    at(3, 0);
    for (int d = 2; d >= 0; --d)
    {
        m.alt(U_ALTUP);
        at(d, 0);
    }
    // Page Down in the left window: the right one follows, its lines level with their partners
    m.with(U_LCTRL, U_HOME);
    m.key(U_PGDN);
    CHECK(until(m, "line 30 level on both sides after Page Down", [&] {
        for (unsigned y = 3; y < 28; ++y)
            if (m.row(y).find("Line 30 of the first text.") == 2)
                return m.row(y).find("Line 30 of the first text.", 41) == 41;
        return false;
    }));
    edit_quit(m, false);
}

// Guards the marks following an edit: a line typed into on either side becomes a difference at once, and Undo puts
// the count back; the line put in, deleted, ends its difference and the lines below are level again; and Ignore case
// and Ignore blanks, by Compare again, leave line 50 unmarked.
TEST(edit_compare_marks_follow_edits_and_the_options_leave_case_and_blanks_out)
{
    Demo m;
    unsigned first = 0, status = 0;
    compare_dialog(m, "Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", "cmpb.txt", first, status);
    compare_ok(m, status, 4);
    cursor_to(m, 1, 0); // line 2, alike, on the left
    m.type("X");
    CHECK(count_is(m, status, 5));
    CHECK(until(m, "line 2 marked changed", [&] {
        return m.row(first + 1).find("XLine 2") == 2 && mark(m, 1, first + 1) == '*' && mark(m, 40, first + 1) == '*' &&
               ground(m, 42, first + 1) == 3;
    }));
    undo(m);
    CHECK(count_is(m, status, 4));
    CHECK(until(m, "line 2 plain again", [&] {
        return m.row(first + 1).find("Line 2") == 2 && !marked(mark(m, 1, first + 1)) &&
               !marked(mark(m, 40, first + 1));
    }));
    // the line put in (line 21 on the left) deleted: its difference goes, line 21 level with its partner
    cursor_to(m, 20, 0);
    shifted(m, U_DOWN, 1);
    m.key(U_DEL);
    CHECK(count_is(m, status, 3));
    CHECK(until(m, "line 21 level after the line put in is deleted", [&] {
        const std::string r = m.row(first + 20);
        return r.find("Line 21 of the first text.") == 2 && r.find("Line 21 of the first text.", 41) == 41 &&
               !marked(mark(m, 1, first + 20)) && !marked(mark(m, 40, first + 20));
    }));
    undo(m);
    CHECK(count_is(m, status, 4));
    // Compare again, Ignore blanks and Ignore case: line 50 alike
    m.alt(U_W);
    m.find("Compare again...", 2);
    m.key(U_M);
    const unsigned blanks = m.find("Ignore blanks:", 2);
    REQUIRE(m.calm());
    m.alt(U_B);
    m.alt(U_A);
    CHECK(m.row_has(blanks, "[X]"));
    CHECK(m.row_has(blanks + 1, "[X]"));
    compare_ok(m, status, 3);
    edit_quit(m, false);
}

// Guards the ends of a compare: End compare takes the marks and the count away and leaves the windows as they are;
// closing either window of a compare ends it too, and the other's marks go.
TEST(edit_compare_ends_by_end_compare_and_by_closing_either_window)
{
    Demo m;
    unsigned first = 0, status = 0;
    compare_dialog(m, "Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", "cmpb.txt", first, status);
    compare_ok(m, status, 4);
    const unsigned l5 = first + 4;
    CHECK(until(m, "line 5 marked", [&] { return mark(m, 1, l5) == '*' && mark(m, 40, l5) == '*'; }));
    m.alt(U_W);
    m.find("End compare", 2);
    m.key(U_E);
    CHECK(m.row_lacks(status, "ifference"));
    CHECK(until(m, "line 5 plain after End compare", [&] {
        return !marked(mark(m, 1, l5)) && !marked(mark(m, 40, l5)) && ground(m, 3, l5) == ground(m, 3, first) &&
               ground(m, 42, l5) == ground(m, 42, first);
    }));
    CHECK(title_in(m, 2, 40, 79, "cmpa.txt")); // still side by side
    m.alt(U_W);
    m.find("Compare...", 2);
    m.key(U_M);
    m.find("Compare cmpb.txt with:", 2);
    compare_ok(m, status, 4);
    CHECK(until(m, "line 5 marked again", [&] { return mark(m, 1, l5) == '*' && mark(m, 40, l5) == '*'; }));
    m.with(U_LCTRL, U_F4); // the left window closed
    REQUIRE(m.gone("cmpb.txt", 2));
    CHECK(m.row_lacks(status, "ifference"));
    CHECK(until(m, "cmpa.txt's line 5 plain after the other window closed", [&] {
        for (unsigned y = 3; y < 28; ++y)
        {
            const size_t x = m.row(y).find("Line 5 of the first text.");
            if (x != std::string::npos && x > 0)
                return !marked(mark(m, static_cast<unsigned>(x) - 1, y)) &&
                       ground(m, static_cast<unsigned>(x) + 1, y) == ground(m, static_cast<unsigned>(x) + 1, y - 1);
        }
        return false;
    }));
    edit_quit(m, false);
}

// Guards Compare with one window: its File... opens another file, and the two are compared at once, the one Compare
// was chosen from on the left. And F1 in the dialog shows its help.
TEST(edit_compare_file_opens_the_other_and_compares)
{
    Demo m;
    unsigned first = 0, status = 0;
    const unsigned dlg = compare_dialog(m, "Docs/Cmp/cmpa.txt", "cmpa.txt", first, status);
    m.find("Ignore case:", dlg);
    REQUIRE(m.calm());
    m.key(0x3A); // F1: the list's help, from EDIT.HLP
    const unsigned help = m.find("The List of Documents", 2);
    CHECK(m.find("Select the one to compare", help) > help);
    m.key(U_ESC);
    REQUIRE(m.gone("The List of Documents", 2));
    m.alt(U_F);
    m.find("Open File", 2);
    m.name("Docs/Cmp/cmpb.txt");
    CHECK(count_is(m, status, 4));
    CHECK(title_in(m, 2, 1, 40, "cmpa.txt"));
    CHECK(title_in(m, 2, 40, 79, "cmpb.txt"));
    CHECK(until(m, "line 5 marked", [&] { return mark(m, 1, first + 4) == '*' && mark(m, 40, first + 4) == '*'; }));
    edit_quit(m, false);
}

// ---- EDIT's Copy to the right and to the left (hw/future/dflat-compare.md, milestone C) -----------------------------

namespace
{
    /// Alt and Shift held with a key: Copy to the right (Right) or to the left (Left).
    void alt_shift(Demo &m, uint8_t usage)
    {
        REQUIRE(m.rig.usb_key(U_LALT, true));
        m.with(U_LSHIFT, usage);
        REQUIRE(m.rig.usb_key(U_LALT, false));
        REQUIRE(m.calm());
    }
    /// The screen's rows that have `s` at column `x`.
    unsigned rows_with(Demo &m, const std::string &s, unsigned x)
    {
        unsigned n = 0;
        for (unsigned y = 2; y < 29; ++y)
            n += m.row(y).find(s) == x;
        return n;
    }
    /// The row with `s` at column 2 (the left window) and at 41 (the right), unmarked on both: level and alike.
    bool level_alike(Demo &m, const std::string &s)
    {
        for (unsigned y = 2; y < 29; ++y)
            if (m.row(y).find(s) == 2)
                return m.row(y).find(s, 41) == 41 && !marked(mark(m, 1, y)) && !marked(mark(m, 40, y));
        return false;
    }
    /// EDIT ended without saving: Alt+X, and No to each window it asks about.
    void edit_quit_unsaved(Demo &m)
    {
        m.alt(U_X);
        for (int i = 0; i < 3; ++i)
        {
            bool asks = false;
            m.wait([&] {
                if ((m.card().peek(0x11) | m.card().peek(0x12) << 8) != m.text)
                    return true; // EDIT's screen gone: it ended
                for (unsigned y = 0; y < 30 && !asks; ++y)
                    asks = m.row(y).find("has not been saved yet") != std::string::npos;
                return asks;
            }, 3000);
            if (!asks)
                break;
            m.key(U_N);
            REQUIRE(m.calm());
        }
        REQUIRE(prompt(m));
    }
} // namespace

// Guards copying a difference across: Alt+Shift+Right puts the left window's changed line in place of the right's, and
// the two are alike there; Undo in the left window, which didn't change, takes nothing back, and in the right one takes
// the copy back in one step. Alt+Shift+Left with no lines on the right deletes the left's line put in, and with lines
// only on the right puts them in on the left. Stacked, Right is down: the copy goes from the upper window to the lower.
TEST(edit_compare_copies_a_difference_across_each_way_and_undo_takes_it_back)
{
    Demo m;
    unsigned first = 0, status = 0;
    compare_dialog(m, "Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", "cmpb.txt", first, status);
    compare_ok(m, status, 4);
    const unsigned l5 = first + 4;
    // line 5, changed: the left's (cmpb) copied to the right (cmpa)
    cursor_to(m, 4, 0);
    alt_shift(m, U_RIGHT);
    CHECK(count_is(m, status, 3));
    CHECK(until(m, "line 5 copied to the right, alike", [&] { return level_alike(m, "Line 5 was changed here."); }));
    CHECK(m.row(l5).find("Line 5 was changed here.") == 2);
    // Undo in the left window: nothing of the copy's there
    undo(m);
    REQUIRE(m.calm());
    CHECK(count_is(m, status, 3));
    // in the right one, the copy taken back whole
    m.alt(0x3F); // Alt+F6
    REQUIRE(m.calm());
    undo(m);
    CHECK(count_is(m, status, 4));
    CHECK(until(m, "line 5 changed again after Undo", [&] {
        return m.row(l5).find("Line 5 was changed here.") == 2 && m.row(l5).find("Line 5 of the first text.") == 41 &&
               mark(m, 1, l5) == '*' && mark(m, 40, l5) == '*';
    }));
    // the line put in after line 20 on the left: the right has none there (its ^), so Copy to the left deletes it
    cursor_to(m, 20, 0); // the right window's line 21, the ^ above it
    alt_shift(m, U_LEFT);
    CHECK(count_is(m, status, 3));
    CHECK(until(m, "line 21 level after the line put in was copied over", [&] {
        return level_alike(m, "Line 21 of the first text.");
    }));
    CHECK(rows_with(m, "A line put in after line 20.", 2) == 0);
    // line 40, only on the right: Copy to the left puts it in on the left
    cursor_to(m, 39, 0);
    alt_shift(m, U_LEFT);
    CHECK(count_is(m, status, 2));
    CHECK(until(m, "line 40 put in on the left", [&] { return level_alike(m, "Line 40 of the first text."); }));
    // stacked, the right window (cmpa, the active one) on top: Right copies down, its line 5 over cmpb's
    m.alt(U_W);
    m.find("Tile stacked", 2);
    m.key(U_T);
    REQUIRE(m.calm());
    m.with(U_LCTRL, U_HOME);
    m.alt(U_ALTDN);
    CHECK(m.row_has(status, "Difference 1 of 2"));
    alt_shift(m, U_RIGHT);
    CHECK(count_is(m, status, 1));
    CHECK(until(m, "line 5 the upper window's in both", [&] {
        return rows_with(m, "Line 5 of the first text.", 2) == 2 && rows_with(m, "Line 5 was changed here.", 2) == 0;
    }));
    edit_quit_unsaved(m);
}

// Guards Copy to the right into a window opened read-only (EDIT -R): it changes nothing, and the difference stays; the
// menu's item does the same as its key.
TEST(edit_compare_copies_nothing_into_a_read_only_window)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT -R Docs/Cmp/cmpa.txt Docs/Cmp/cmpb.txt", first, status, "Line ");
    m.find("cmpb.txt", 2, 15000);
    REQUIRE(m.calm());
    m.alt(U_W);
    m.find("Tile side by side", 2);
    m.key(U_M);
    m.find("Compare cmpb.txt with:", 2);
    compare_ok(m, status, 4);
    const unsigned l5 = first + 4;
    cursor_to(m, 4, 0);
    alt_shift(m, U_RIGHT);
    m.alt(U_W);
    m.find("Copy to the right", 2);
    m.key(U_R);
    REQUIRE(m.calm());
    CHECK(count_is(m, status, 4));
    CHECK(m.row(l5).find("Line 5 of the first text.") == 41 && mark(m, 40, l5) == '*');
    edit_quit(m, false);
}

// A measurement (OODOS_MEASURE=1): the time Compare takes, from Enter on OK to the count shown (the lines matched, the
// two windows tiled and drawn), on 2,000-line texts with 10, 100 and every other line changed, and on two of 61,440
// bytes (the most EDIT loads) with 96 changed; each count it finds is checked too, when it runs.
MEASURE(edit_compare_times_on_two_thousand_line_texts_said)
{
    struct Case
    {
        const char *other;
        unsigned count;
    } cases[] = {{"c10.txt", 10}, {"c100.txt", 100}, {"alt.txt", 1000}, {"big2.txt", 96}};
    for (const Case &c : cases)
    {
        Demo m;
        unsigned first = 0, status = 0;
        const std::string one = c.other[0] == 'b' ? "big1.txt" : "base.txt";
        compare_dialog(m, "Docs/Cmp/" + std::string(c.other) + " Docs/Cmp/" + one, one, first, status);
        m.find("Ignore case:", 2);
        REQUIRE(m.calm());
        const unsigned long t = m.now();
        m.key(U_ENTER);
        REQUIRE(count_is(m, status, c.count, 120000));
        char what[64];
        std::snprintf(what, sizeof what, "%s and %s compared", one.c_str(), c.other);
        m.took(what, t);
        edit_quit(m, false);
    }
}

// ---- EDIT's Wrap (oodos#11) ----------------------------------------------------------------------------------------
//
// Options, Wrap: Off, Soft or Hard. Soft folds a long line over rows at the window's width less its last column
// (EDIT's maximized window: 75 columns, from 2; side by side: 36, from 2 and from 41), breaking after the last blank
// that fits (a word longer than a row cut at the edge); each row that goes on below has » (CP437 $AF) in that last
// column, beside the row and clear of the right frame and its scroll bar (oodos#70: in the frame, the scroll bar's
// box and arrows drew over it). Docs/NOTICE.TXT is the card's notice, NOTICE.BAK it with line 2 changed and longer.

namespace
{
    constexpr unsigned SOFT_W = 75, HALF_W = 36;

    /// Options, Wrap, and its item by its letter (O, S or H).
    void wrap(Demo &m, uint8_t letter)
    {
        m.alt(U_O);
        m.find("Save options", 2);
        m.key(U_W);
        m.find("Hard (as you type)", 2);
        m.key(letter);
        REQUIRE(m.gone("Hard (as you type)", 2));
    }
    /// A line's rows as soft wrap folds it at width w: each up to w characters, the blank it breaks after with it.
    std::vector<std::string> fold(const std::string &l, unsigned w)
    {
        std::vector<std::string> rows;
        size_t s = 0;
        for (;;)
        {
            if (l.size() - s < w)
            {
                rows.push_back(l.substr(s));
                return rows;
            }
            size_t e = s + w;
            for (size_t i = s + w; i-- > s;)
                if (l[i] == ' ' || l[i] == '\t')
                {
                    e = i + 1;
                    break;
                }
            rows.push_back(l.substr(s, e - s));
            s = e;
        }
    }
    std::string rtrim(std::string s)
    {
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
        return s;
    }
    /// A text file's lines (LF or CR LF ended).
    std::vector<std::string> lines_of(const std::vector<uint8_t> &b)
    {
        std::vector<std::string> l;
        std::string cur;
        for (uint8_t c : b)
            if (c == '\n')
            {
                l.push_back(cur);
                cur.clear();
            }
            else if (c != '\r')
                cur += static_cast<char>(c);
        if (!cur.empty())
            l.push_back(cur);
        return l;
    }
    std::string crlf(const std::vector<std::string> &l)
    {
        std::string s;
        for (const std::string &x : l)
            s += x + "\r\n";
        return s;
    }
    /// The status bar's position, as EDIT writes it.
    std::string pos(unsigned line, unsigned col)
    {
        char b[32];
        std::snprintf(b, sizeof b, "Line: %4u  Col: %3u", line, col);
        return b;
    }
    bool is_mark(uint8_t c) { return c == 0xAF; }
    /// `L` shown folded from row `y`, text at column x0, w wide: why not, or empty. With `pads`, after each line the
    /// rows of padding pads[i] says, blank and unmarked.
    std::string folded(Demo &m, const std::vector<std::string> &L, unsigned y, unsigned x0, unsigned w,
                       const std::vector<unsigned> &pads = {})
    {
        for (size_t i = 0; i < L.size() && y < 28; ++i)
        {
            const std::vector<std::string> rows = fold(L[i], w);
            for (size_t k = 0; k < rows.size() && y < 28; ++k, ++y)
            {
                const std::string got = rtrim(m.row(y).substr(x0, w));
                const uint8_t c = static_cast<uint8_t>(m.cell(x0 + w, y) & 0xFF);
                if (got != rtrim(rows[k]))
                    return "row " + std::to_string(y) + " is \"" + got + "\", not \"" + rtrim(rows[k]) + "\"";
                if (k + 1 < rows.size() ? !is_mark(c) : is_mark(c))
                    return "row " + std::to_string(y) + "'s mark is wrong";
                if (is_mark(static_cast<uint8_t>(m.cell(x0 + w + 1, y) & 0xFF)))
                    return "row " + std::to_string(y) + "'s mark is in the frame";
            }
            for (unsigned p = 0; i < pads.size() && p < pads[i] && y < 28; ++p, ++y)
                if (!rtrim(m.row(y).substr(x0, w)).empty() || is_mark(static_cast<uint8_t>(m.cell(x0 + w, y))) ||
                    marked(mark(m, x0 - 1, y)))
                    return "row " + std::to_string(y) + " isn't a blank padding row";
        }
        return "";
    }
    bool shows(Demo &m, const char *what, const std::vector<std::string> &L, unsigned y, unsigned x0, unsigned w,
               const std::vector<unsigned> &pads = {})
    {
        std::string why;
        const bool ok = m.wait([&] { return (why = folded(m, L, y, x0, w, pads)).empty(); });
        if (!ok)
        {
            std::printf("  %s: %s\n", what, why.c_str());
            m.dump();
        }
        return ok;
    }
} // namespace

// Guards soft wrap's folding and its cursor: Off at first (a long line one row, nothing on the status bar); Soft folds
// every line at the last blank that fits, marked », the status bar's right end "Wrap: soft"; Line and Col the file's;
// Down and Up by a row; End to the row's end, again to the line's; Home to the row's start, again to the line's; a key
// typed into a folded line folds it again; and the file saved holds only what was typed, no line ends of the folds.
TEST(edit_soft_wrap_folds_long_lines_moves_by_rows_and_saves_the_lines_as_they_were)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/NOTICE.TXT", first, status, "Third-party");
    std::vector<std::string> L = lines_of(m.system_file("Docs/NOTICE.TXT"));
    REQUIRE(L.size() == 5);
    CHECK(m.row_lacks(status, "Wrap:", 0));
    CHECK(m.row_has(first + 1, L[1].substr(0, 30))); // off: line 2 on the next row
    CHECK(m.row(first + 1).find(L[1].substr(0, 30)) == 2);

    wrap(m, U_S);
    CHECK(m.row_has(status, "Wrap: soft"));
    CHECK(shows(m, "the notice folded", L, first, 2, SOFT_W));
    const std::vector<std::string> r1 = fold(L[0], SOFT_W), r2 = fold(L[1], SOFT_W);
    REQUIRE(r1.size() == 2);
    REQUIRE(r2.size() == 2);

    // the cursor: by rows, the status bar's the file's line and column
    m.with(U_LCTRL, U_HOME);
    m.key(U_DOWN);
    CHECK(m.row_has(status, pos(1, static_cast<unsigned>(r1[0].size()) + 1)));
    m.key(U_DOWN);
    CHECK(m.row_has(status, pos(2, 1)));
    m.key(U_END);
    CHECK(m.row_has(status, pos(2, static_cast<unsigned>(r2[0].size()))));
    m.key(U_END);
    CHECK(m.row_has(status, pos(2, static_cast<unsigned>(L[1].size()) + 1)));
    m.key(U_HOME);
    CHECK(m.row_has(status, pos(2, static_cast<unsigned>(r2[0].size()) + 1)));
    m.key(U_HOME);
    CHECK(m.row_has(status, pos(2, 1)));
    m.key(U_UP);
    CHECK(m.row_has(status, pos(1, static_cast<unsigned>(r1[0].size()) + 1)));

    // typed into line 1, folded again; at line 5's end
    m.with(U_LCTRL, U_HOME);
    for (int i = 0; i < 10; ++i)
        m.key(U_RIGHT);
    m.type("XYZ ");
    L[0].insert(10, "XYZ ");
    CHECK(shows(m, "line 1 folded again after typing", L, first, 2, SOFT_W));
    CHECK(m.row_has(status, pos(1, 15)));
    // Undo and Redo: the line as it was and back, the cursor with it
    std::vector<std::string> before = L;
    before[0].erase(10, 4);
    undo(m);
    CHECK(shows(m, "line 1 after Undo", before, first, 2, SOFT_W));
    CHECK(m.row_has(status, pos(1, 11)));
    redo(m);
    CHECK(shows(m, "line 1 after Redo", L, first, 2, SOFT_W));
    // Del at line 3's end: lines 3 and 4 one line, folded as one; Undo: two again
    m.with(U_LCTRL, U_HOME);
    for (size_t r = 0; r < fold(L[0], SOFT_W).size() + fold(L[1], SOFT_W).size(); ++r)
        m.key(U_DOWN);
    CHECK(m.row_has(status, pos(3, 1)));
    m.key(U_END);
    m.key(U_END);
    m.key(U_DEL);
    std::vector<std::string> joined = L;
    joined[2] += joined[3];
    joined.erase(joined.begin() + 3);
    CHECK(shows(m, "lines 3 and 4 joined", joined, first, 2, SOFT_W));
    undo(m);
    CHECK(shows(m, "lines 3 and 4 apart again", L, first, 2, SOFT_W));
    m.with(U_LCTRL, U_END);
    m.key(U_END);
    m.type(" (soft)");
    L[4] += " (soft)";
    CHECK(shows(m, "line 5 typed at", L, first, 2, SOFT_W));
    m.with(U_LCTRL, U_S);
    REQUIRE(m.row_lacks(status, "*"));
    edit_quit(m, false);
    const std::vector<uint8_t> got = m.system_file("Docs/NOTICE.TXT");
    CHECK(std::string(got.begin(), got.end()) == crlf(L));
}

// Guards a block marked across a fold: coloured on both rows, copied as the file's text (no line end at the fold) and
// pasted; and Find matching text across a fold.
TEST(edit_soft_wrap_marks_copies_and_finds_text_across_a_fold)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/NOTICE.TXT", first, status, "Third-party");
    std::vector<std::string> L = lines_of(m.system_file("Docs/NOTICE.TXT"));
    wrap(m, U_S);
    REQUIRE(shows(m, "the notice folded", L, first, 2, SOFT_W));
    const std::vector<std::string> r1 = fold(L[0], SOFT_W);
    const uint8_t plain = static_cast<uint8_t>(m.cell(2, first + 2) >> 8);

    // from 6 before line 1's first row's end, 12 to the right: over the fold
    m.with(U_LCTRL, U_HOME);
    m.key(U_END);
    for (int i = 0; i < 5; ++i)
        m.key(U_LEFT);
    const unsigned a = static_cast<unsigned>(r1[0].size()) - 6;
    CHECK(m.row_has(status, pos(1, a + 1)));
    shifted(m, U_RIGHT, 12);
    CHECK(m.row_has(status, pos(1, a + 13)));
    CHECK(m.attr(2 + a, first, static_cast<uint8_t>(m.cell(2, first + 1) >> 8)));
    CHECK(static_cast<uint8_t>(m.cell(2, first + 1) >> 8) != plain);
    CHECK(m.attr(2, first + 2, plain));
    m.with(U_LCTRL, U_C);
    m.with(U_LCTRL, U_END);
    m.key(U_END);
    m.key(U_ENTER);
    m.with(U_LCTRL, U_V);
    L.push_back(L[0].substr(a, 12));
    CHECK(shows(m, "the block pasted as a line of its own", L, first, 2, SOFT_W));

    // Find: text over line 2's fold, from the top
    m.with(U_LCTRL, U_HOME);
    const std::vector<std::string> r2 = fold(L[1], SOFT_W);
    const std::string over = r2[0].substr(r2[0].size() - 6) + r2[1].substr(0, 4);
    find_dialog(m);
    m.type(over + "\r");
    CHECK(m.row_has(status, "Line:    2"));
    CHECK(static_cast<uint8_t>(m.cell(2, first + 3) >> 8) != plain);  // the match's end, on line 2's second row
    m.with(U_LCTRL, U_S);
    REQUIRE(m.row_lacks(status, "*"));
    edit_quit(m, false);
    const std::vector<uint8_t> got = m.system_file("Docs/NOTICE.TXT");
    CHECK(std::string(got.begin(), got.end()) == crlf(L));
}

// Guards Hard, today's Word wrap renamed: a line typed past the window's edge broken at a blank, the break saved in
// the file; and Save options keeping each choice for the next time EDIT starts (Hard, the value Word wrap on had, so
// an Edit.cfg saved before Soft reads as Hard), the status bar saying which.
TEST(edit_hard_wrap_breaks_lines_as_typed_and_save_options_keeps_the_wrap)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
    wrap(m, U_H);
    CHECK(m.row_has(status, "Wrap: hard"));
    m.with(U_LCTRL, U_END);
    m.key(U_ENTER);
    const std::string typed = "Typing past the window's edge with Hard wrap on breaks the line at the last space, "
                              "and the break is saved.";
    m.type(typed);
    const unsigned y = m.find("Typing past", first);
    CHECK(m.row_has(y + 1, "and the break is saved."));
    m.with(U_LCTRL, U_S);
    REQUIRE(m.row_lacks(status, "*"));
    for (const char c : {'H', 'S', 'O'})
    {
        if (c != 'H')
            wrap(m, c == 'S' ? U_S : U_O);
        m.alt(U_O);
        m.find("Save options", 2);
        m.key(U_S);
        REQUIRE(m.gone("Save options", 2));
        edit_quit(m, false);
        edit_up(m, "EDIT Docs/hello.txt", first, status, "Hello from the OO-2.");
        if (c == 'O')
            CHECK(m.row_lacks(status, "Wrap:", 1000));
        else
            CHECK(m.row_has(status, c == 'S' ? "Wrap: soft" : "Wrap: hard"));
        m.alt(U_O);
        m.find("Save options", 2);
        m.key(U_W);
        const unsigned off = m.find("Off", 2), item = m.find(c == 'O' ? "Off" : c == 'S' ? "Soft (" : "Hard (", 2);
        CHECK(static_cast<uint8_t>(m.cell(m.col(item, c == 'O' ? "Off" : c == 'S' ? "Soft (" : "Hard (") - 2, item)) != ' ');
        (void) off;
        m.key(U_ESC);
        m.key(U_ESC);
        REQUIRE(m.calm());
    }
    edit_quit(m, false);
    const std::vector<std::string> L = lines_of(m.system_file("Docs/hello.txt"));
    CHECK(L.size() == 4); // the two lines, and the typed one broken in two
    if (L.size() == 4)
    {
        // (D-Flat's word wrap, as it was: the blank it broke at moved to the new line's end)
        const bool whole = rtrim(L[2]) + " " + rtrim(L[3]) == typed;
        if (!whole)
            std::printf("  [%s] [%s]\n", L[2].c_str(), L[3].c_str());
        CHECK(whole);
    }
}

// Guards Compare with soft wrap: lines kept level, the side whose line takes fewer rows padded with blank rows beside
// the other's (unmarked, no » ); the changed line marked on its first row only; Next difference; and Copy to the
// right, after which the two are alike and unpadded.
TEST(edit_compare_with_soft_wrap_pads_the_shorter_side_to_keep_lines_level)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/NOTICE.BAK Docs/NOTICE.TXT", first, status, "Third-party");
    m.find("NOTICE.TXT", 2, 15000);
    REQUIRE(m.calm());
    const std::vector<std::string> A = lines_of(m.system_file("Docs/NOTICE.TXT")),
                                   B = lines_of(m.system_file("Docs/NOTICE.BAK"));
    wrap(m, U_S);
    m.alt(U_W);
    m.find("Tile side by side", 2);
    m.key(U_M);
    m.find("Compare NOTICE.TXT with:", 2);
    compare_ok(m, status, 1);
    CHECK(m.row_has(status, "Wrap: soft"));
    std::vector<unsigned> pa(A.size()), pb(B.size());
    for (size_t i = 0; i < A.size(); ++i)
    {
        const size_t na = fold(A[i], HALF_W).size(), nb = fold(B[i], HALF_W).size();
        pa[i] = nb > na ? static_cast<unsigned>(nb - na) : 0;
        pb[i] = na > nb ? static_cast<unsigned>(na - nb) : 0;
    }
    REQUIRE(pa[1] > 0); // line 2 takes more rows on the right
    CHECK(shows(m, "the left, padded", A, first, 2, HALF_W, pa));
    CHECK(shows(m, "the right, padded", B, first, 41, HALF_W, pb));
    const unsigned l2 = first + static_cast<unsigned>(fold(A[0], HALF_W).size());
    // the changed line's rows marked on both sides, as the screens show; the padding row beside them not
    for (unsigned k = 0; k < fold(A[1], HALF_W).size(); ++k)
        CHECK(mark(m, 1, l2 + k) == '*');
    for (unsigned k = 0; k < fold(B[1], HALF_W).size(); ++k)
        CHECK(mark(m, 40, l2 + k) == '*');
    m.alt(U_ALTDN);
    CHECK(m.row_has(status, "Difference 1 of 1"));
    CHECK(m.row_has(status, "Li:2 Co:1"));
    alt_shift(m, U_RIGHT);
    CHECK(m.row_has(status, "No differences"));
    CHECK(shows(m, "the right, as the left", A, first, 41, HALF_W));
    CHECK(shows(m, "the left, unpadded", A, first, 2, HALF_W));
    edit_quit_unsaved(m);
}

// Guards Compare's stepping and scrolling together with soft wrap on long texts (Docs/Cmp/wrapa.txt and wrapb.txt):
// each difference's first rows level, and Page Down in one window bringing the other's matching line level beside it.
TEST(edit_compare_with_soft_wrap_steps_and_scrolls_the_windows_level)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/Cmp/wrapa.txt Docs/Cmp/wrapb.txt", first, status, "Line 1 is long");
    m.find("wrapb.txt", 2, 15000);
    REQUIRE(m.calm());
    wrap(m, U_S);
    m.alt(U_W);
    m.find("Tile side by side", 2);
    m.key(U_M);
    m.find("Compare wrapb.txt with:", 2);
    compare_ok(m, status, 2);
    auto level = [&](const char *left, const char *right) {
        return until(m, left, [&] {
            for (unsigned y = 3; y < 28; ++y)
                if (m.row(y).find(left) == 2)
                    return m.row(y).find(right, 41) == 41;
            return false;
        });
    };
    m.alt(U_ALTDN);
    CHECK(m.row_has(status, "Difference 1 of 2"));
    CHECK(level("Line 9 is long", "Line 9 is long"));
    m.alt(U_ALTDN);
    CHECK(m.row_has(status, "Difference 2 of 2"));
    CHECK(level("Line 30 was changed", "Line 30 of the wrap"));
    m.alt(U_ALTUP);
    CHECK(m.row_has(status, "Difference 1 of 2"));
    m.with(U_LCTRL, U_HOME);
    for (int i = 0; i < 3; ++i)
    {
        m.key(U_PGDN);
        REQUIRE(m.calm());
    }
    // whatever line starts the left window's top row now, its partner beside it
    bool ok = false;
    m.wait([&] {
        for (unsigned y = 3; y < 28 && !ok; ++y)
        {
            const std::string r = m.row(y);
            if (r.compare(2, 5, "Line ") == 0 && !marked(mark(m, 1, y)))
            {
                const std::string head = r.substr(2, r.find(' ', 7) - 2 + 1);
                ok = r.find(head, 41) == 41;
                if (!ok)
                    return false;
            }
        }
        return ok;
    });
    if (!ok)
        m.dump();
    CHECK(ok);
    edit_quit(m, false);
}

// A measurement, not a check (OODOS_MEASURE=1): Page Down over Docs/Cmp/long.txt (60 lines of some 200 bytes), a full
// screen drawn again, with wrapping off and with soft wrap (every row a fold).
MEASURE(edit_soft_wrap_redraw_time_said)
{
    Demo m;
    unsigned first = 0, status = 0;
    edit_up(m, "EDIT Docs/Cmp/long.txt", first, status, "Line 1 is long");
    for (const bool soft : {false, true})
    {
        if (soft)
            wrap(m, U_S);
        m.with(U_LCTRL, U_HOME);
        REQUIRE(m.row_has(status, pos(1, 1)));
        REQUIRE(m.calm());
        const unsigned long t = m.now();
        m.key(U_PGDN);
        REQUIRE(m.row_lacks(status, pos(1, 1)));
        REQUIRE(m.wait([&] { return m.row(first).find("Line 1 is") == std::string::npos; }));
        m.took(soft ? "Page Down, a screen of folded lines drawn (soft wrap)" : "Page Down, a screen drawn (wrap off)",
               t);
    }
    edit_quit(m, false);
}

// (2.13, oodos#95) EDIT on COM1 said it needed the main screen and didn't start. (2.14, oodos#159) It runs there now,
// on the terminal at COM1's far end: test_oo2_com1.

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
