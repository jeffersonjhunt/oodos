/**
 * @file test_oo2_font.cpp
 * @brief OODOS 2.9's font manager on the emulator (hw/future/font-manager.md, section 5): group $05, fonts loaded into
 * the video card's memory from /System/Fonts and kept there, by FNTT.816 (progs/fntt.c) and FONT from the shell.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * FNTT says each call's result on COM1 ("fntt: ..."); the test reads those lines, and the card's own state: its
 * handles, layer 0's TILE register (the console's font), and a font's bytes in card memory against its PSF2 file.
 * Each test boots progcard.img afresh, so the card holds the built-in font alone at its start.
 */

#include "kernel_rig.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

/// CHECK, and what was checked said when it fails.
#define CHECK_MSG(cond, what)                                                                                       \
    do                                                                                                              \
    {                                                                                                               \
        if (!(cond))                                                                                                \
            std::printf("  (%s)\n", std::string(what).c_str());                                                     \
        CHECK(cond);                                                                                                \
    } while (0)

#include "os.h"

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string FONTS = OODOS_FONTS_BUILD;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr unsigned W = 640;
    const std::string IN_USE = "  (the console's, a program's or the built-in); "; // FONT -R's and -I's second line

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    bool lacks(const std::string &o, const std::string &text)
    {
        const bool got = o.find(text) == std::string::npos;
        if (!got)
            std::printf("  \"%s\" should not be in:\n%s\n", text.c_str(), o.c_str());
        return got;
    }

    /// The n lines of o from the one that starts with `first`: each no wider than the 80-column screen.
    bool fit_80(const std::string &o, const std::string &first, unsigned n)
    {
        size_t at = o.find(first);
        if (at == std::string::npos)
        {
            std::printf("  no \"%s\" in:\n%s\n", first.c_str(), o.c_str());
            return false;
        }
        for (unsigned i = 0; i < n; ++i)
        {
            const size_t end = o.find("\r\n", at);
            if (end == std::string::npos || end - at > 80)
            {
                std::printf("  line %u from \"%s\" too wide or unended in:\n%s\n", i + 1, first.c_str(), o.c_str());
                return false;
            }
            at = end + 2;
        }
        return true;
    }

    /// FONT -L's line for a font: its number, family, cell and users.
    std::string listed(unsigned font, const std::string &name, const std::string &cell, unsigned users)
    {
        char n[8];
        std::snprintf(n, sizeof n, "$%04X  ", font);
        std::string s = n + name;
        s.resize(7 + 34, ' ');
        std::string c = cell;
        c.resize(6, ' ');
        return s + c + std::to_string(users);
    }

    /// The fonts the build put on the card (tools/mkfonts.py's folder, which mksyscard.py's --fonts copies): each
    /// family's cells, "WxH", from its files' names.
    std::map<std::string, std::set<std::string>> built_fonts()
    {
        std::map<std::string, std::set<std::string>> fonts;
        for (const auto &fam : std::filesystem::directory_iterator(FONTS))
        {
            if (!fam.is_directory())
                continue;
            for (const auto &f : std::filesystem::directory_iterator(fam.path()))
            {
                const std::string n = f.path().filename().string();
                if (n.size() > 4 && n.substr(n.size() - 4) == ".PSF")
                    fonts[fam.path().filename().string()].insert(n.substr(0, n.size() - 4));
            }
        }
        return fonts;
    }

    /// 1 if FONT -L's output o has a line for family at cell (the columns listed() makes).
    bool on_card(const std::string &o, const std::string &family, const std::string &cell)
    {
        std::string name = family, c = cell;
        name.resize(34, ' ');
        c.resize(6, ' ');
        for (size_t at = o.find(name); at != std::string::npos; at = o.find(name, at + 1))
            if (at >= 7 && o.compare(at - 7, 1, "$") == 0 && o.compare(at + 34, 6, c) == 0)
                return true;
        return false;
    }

    /// A PSF2 file's glyphs as a text layer's font: 256 of 16 bytes, the rows below its height 0.
    std::vector<uint8_t> card_font(const std::string &psf)
    {
        const std::vector<uint8_t> f = read_file(FONTS + "/" + psf);
        REQUIRE(f.size() > 32);
        const unsigned head = f[8] | f[9] << 8, size = f[20], h = f[24];
        std::vector<uint8_t> out(4096, 0);
        REQUIRE(f.size() >= head + 256u * size);
        for (unsigned g = 0; g < 256; ++g)
            for (unsigned r = 0; r < h && r < 16; ++r)
                out[g * 16 + r] = f[head + g * size + r];
        return out;
    }

    /// The kit booted from progcard.img to the shell's prompt: COM1's, or with `screen` (2.13, oodos#95) the main
    /// screen's, typed on the USB keyboard and read from the screen. (The console's font is the main screen's
    /// terminal's: CON_FONT and the display are refused on COM1's.)
    struct Apps : Boot
    {
        explicit Apps(bool screen = false) : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            if (screen)
            {
                main_screen = screen_log = true;
                REQUIRE(screen_ready(*this));
            }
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
        /// `line` at the prompt, and what it said until the prompt came again.
        std::string run(const std::string &line)
        {
            command(*this, line);
            REQUIRE(prompt(*this));
            return out;
        }
        /// (2.13) `line` typed at the main screen's prompt (FONT family: the console's font is its terminal's), from a
        /// test on COM1's: the screen cleared first, and what it shows until the prompt again.
        std::string screen_run(const std::string &line)
        {
            main_screen = true;
            if (!ready)
                REQUIRE(screen_ready(*this));
            ready = true;
            usb_command(*this, line);
            const std::string o = screen_prompt(*this);
            REQUIRE(!o.empty());
            main_screen = false;
            out.clear();
            seen = 0;
            rig.take_output();
            return o;
        }
        bool ready = false;
        /// A few frames on, so the frame shows what the last vertical blank latched.
        void frames()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
        }
        uint16_t tile(unsigned layer) const
        {
            const unsigned r = 0x13 + layer * 0x10;
            return static_cast<uint16_t>(card().peek(r) | card().peek(r + 1) << 8);
        }
        /// (OODOS 2.12) Layer 0's text registers: its cell's width and height, its columns and rows (+$A to +$D).
        unsigned cellw() const { return card().peek(0x1A); }
        unsigned cellh() const { return card().peek(0x1B); }
        unsigned cols() const { return card().peek(0x1C); }
        unsigned rows() const { return card().peek(0x1D); }
        /// Layer 0's text as it shows, a string a row from the top, the characters alone (a byte under ' ' as '.'),
        /// read from its MAP surface at its size (the test API's screen_text() knows 80 x 30 of 8 x 16 alone).
        std::vector<std::string> screen() const
        {
            const unsigned c = cols(), r = rows(), h = cellh();
            REQUIRE(c > 0);
            REQUIRE(r > 0);
            REQUIRE(h > 0);
            const uint16_t map = static_cast<uint16_t>(card().peek(0x11) | card().peek(0x12) << 8);
            const std::vector<uint8_t> m = card().handle_read(map, 0, size_t{c} * 2 * r);
            REQUIRE(m.size() == size_t{c} * 2 * r);
            const unsigned top = ((card().peek(0x17) | card().peek(0x18) << 8) & 0x3FF) / h;
            std::vector<std::string> v;
            for (unsigned y = 0; y < r; ++y)
            {
                std::string t;
                for (unsigned x = 0; x < c; ++x)
                {
                    const uint8_t ch = m[((top + y) % r) * c * 2 + x * 2];
                    t += ch >= 0x20 && ch < 0x7F ? static_cast<char>(ch) : '.';
                }
                v.push_back(t);
            }
            return v;
        }
    };
} // namespace

// Open, a second open found on the card, close, list, forget and the refusals, each as FNTT says it; then the end of
// a program with fonts still open: the kernel closes them, and they stay on the card, unused. Guards a font loaded
// twice, a number or cell wrong, a pair (a program's use) lost or kept, and a refusal that changes something.
TEST(open_find_close_list_and_forget_and_a_programs_end_closes_its_fonts)
{
    Apps m;
    const std::string o = m.run("FNTT calls");
    // At the start: the built-in font alone, the console's, $0200; the budget 512 KB.
    CHECK(has(o, "fntt: info 0 20 1 1 1 512 524288 4096 128"));
    CHECK(has(o, "fntt: open Gohufont 0 513 8 14 1"));
    CHECK(has(o, "fntt: open Gohufont 0 513 8 14 0"));
    CHECK(has(o, "fntt: open gohufont 0 513 8 14 0"));
    CHECK(has(o, "fntt: held 512 8 16 0 3 OO Term"));
    CHECK(has(o, "fntt: held 513 8 14 1 0 Gohufont"));
    CHECK(has(o, "fntt: held end 2 4"));
    CHECK(has(o, "fntt: info 0 20 1 2 2 512 524288 8192 128"));
    CHECK(has(o, "fntt: open Gohufont 4 0 0 0 0")); // no 8x16
    CHECK(has(o, "fntt: open Nope 4 0 0 0 0"));
    CHECK(has(o, "fntt: open SYSTEM:/System/Fonts/Spleen/8x16.PSF 0 514 8 16 1"));
    CHECK(has(o, "fntt: open Gohufont 0 515 6 11 1"));
    CHECK(has(o, "fntt: console narrow 2"));
    CHECK(has(o, "fntt: forget busy 6"));
    CHECK(has(o, "fntt: close 0"));
    CHECK(has(o, "fntt: close again 4"));
    CHECK(has(o, "fntt: close never 4"));
    CHECK(has(o, "fntt: forget 0"));
    // After the forget: Gohufont's copies gone; the path's font by its path, cut to 31 characters.
    CHECK(has(o, "fntt: held 514 8 16 1 4 SYSTEM:/System/Fonts/Spleen/8x1"));
    CHECK(has(o, "fntt: held end 2 4"));
    CHECK(has(o, "fntt: open Gohufont 0 513 8 14 1")); // read from its file again
    CHECK(has(o, "fntt: cache ask 0"));
    CHECK(has(o, "fntt: cache was 512"));
    CHECK(has(o, "fntt: cache top 2"));
    CHECK(has(o, "fntt: close path 0"));
    CHECK(has(o, "fntt: done"));
    // Its end closed Gohufont 8x14; the card keeps it, and Spleen's path, unused; three fonts on the card.
    const std::string l = m.run("FONT -L");
    CHECK(has(l, listed(0x200, "OO Term", "8x16", 0) + " console built-in"));
    CHECK(has(l, listed(0x201, "Gohufont", "8x14", 0)));
    CHECK(has(l, "3 fonts, 12 KB of card memory; 1 in use; the cache keeps 512 KB unused"));
    CHECK(m.card().handles() == m.kernel_handles + 2);
    // The bytes on the card are the file's glyphs, each spread to 16 rows.
    CHECK(m.card().handle_read(0x201, 0, 4096) == card_font("Gohufont/8x14.PSF"));
}

// With the budget at two fonts, four opened and closed in turn: the two opened least recently given up, the newest
// two kept. Guards the cache growing past its budget, and the wrong font given up.
TEST(the_cache_keeps_its_budget_giving_up_the_font_opened_least_recently)
{
    Apps m;
    const std::string o = m.run("FNTT lru");
    CHECK(has(o, "fntt: cache 0"));
    CHECK(has(o, "fntt: held 512 8 16 0 3 OO Term"));
    CHECK(has(o, "fntt: held 513 8 14 0 0 Gohufont")); // (Spleen's entry, given up, taken again)
    CHECK(has(o, "fntt: held 515 8 13 0 0 Fixed"));
    CHECK(has(o, "fntt: held end 3 4"));
    CHECK(lacks(o, "fntt: held 514 "));
    CHECK(m.card().handles() == m.kernel_handles + 2);
}

// A program fills the card's memory by VID_ALLOC: the unused font is given up for it, the font still open is not,
// and nothing is refused while an unused font's room is there. Guards the cache holding memory a program needs.
TEST(the_cache_gives_way_to_a_programs_vid_alloc_but_not_a_font_in_use)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    const std::string o = m.run("FNTT room");
    CHECK(has(o, "fntt: held 513 8 16 0 0 Spleen"));
    CHECK(has(o, "fntt: held 514 8 16 1 0 VGA"));
    CHECK(has(o, "fntt: held end 3 4"));
    CHECK(has(o, "fntt: vid open 0"));
    CHECK(lacks(o, "fntt: alloc "));
    // Once full: the built-in and VGA, open, alone.
    const size_t full = o.find("fntt: surfaces ");
    REQUIRE(full != std::string::npos);
    const std::string after = o.substr(full);
    CHECK(has(after, "fntt: held 512 8 16 0 3 OO Term"));
    CHECK(has(after, "fntt: held 514 8 16 1 0 VGA"));
    CHECK(has(after, "fntt: held end 2 4"));
    CHECK(has(o, "fntt: vid close 0"));
    CHECK(has(o, "fntt: done"));
    // Its end: the surfaces freed, VGA closed and kept.
    CHECK(m.card().handles() == m.kernel_handles + 1);
}

// Files that aren't fonts OODOS loads are refused, and nothing is left on the card. Guards a bad header read as a
// font, a short file loaded part way, and a font wider than a cell loaded at all.
TEST(a_bad_font_file_is_refused_with_e_badfont_and_a_wide_one_with_e_unsupp)
{
    Apps m;
    const std::string o = m.run("FNTT bad");
    CHECK(has(o, "fntt: open Bad 26 0 0 0 0"));
    CHECK(has(o, "fntt: open Short 26 0 0 0 0"));
    CHECK(has(o, "fntt: open Wide 23 0 0 0 0"));
    CHECK(has(o, "fntt: open Spleen 23 0 0 0 0"));
    CHECK(has(o, "fntt: held end 1 4"));
    CHECK(m.card().handles() == m.kernel_handles);
    // The shell's word for it.
    const std::string f = m.run("FONT -P Spleen 4x4");
    CHECK(has(f, "FONT: Spleen 4x4: not installed (FONT lists the fonts)"));
}

// FONT family: the console's font, shown at once (layer 0's TILE), its glyphs on the card and on the screen; a program
// that takes the display and ends without giving it back leaves the console in that font; FONT OO Term puts the
// built-in back. Guards the console's font lost at a program's end, and a cell's rows misplaced.
TEST(font_sets_the_consoles_font_and_a_programs_end_restores_it)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    std::string o = m.run("FONT Gohufont"); // its tallest 8 wide: 8x14
    CHECK(lacks(o, "FONT: "));
    m.frames();
    CHECK(m.tile(0) == 0x201);
    const std::vector<uint8_t> font = card_font("Gohufont/8x14.PSF");
    CHECK(m.card().handle_read(0x201, 0, 4096) == font);
    // The prompt's 'S', at its row's first cell, drawn in it, (2.12) its rows 14 high now.
    CHECK(m.cellh() == 14);
    const std::vector<std::string> screen = m.screen();
    size_t row = 999;
    for (size_t r = 0; r < screen.size(); ++r)
        if (screen[r].compare(0, 9, "SYSTEM:/>") == 0)
            row = r;
    REQUIRE(row < screen.size());
    const uint32_t *f = m.rig.session().video_frame();
    REQUIRE(f != nullptr);
    unsigned wrong = 0;
    for (unsigned y = 0; y < 14; ++y)
        for (unsigned x = 0; x < 8; ++x)
        {
            const bool on = font['S' * 16 + y] & (0x80 >> x);
            wrong += ((f[(row * 14 + y) * W + x] & 0xFFFFFF) != 0) != on;
        }
    CHECK(wrong == 0);
    o = m.run("FONT");
    CHECK(o.find("Gohufont  6x11  8x14 (console)*") != std::string::npos);

    command(m, "VIDT exit");
    REQUIRE(m.until("vidt: held "));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("VIDT: exit code 5\r\n"));
    REQUIRE(prompt(m));
    m.frames();
    CHECK(m.tile(0) == 0x201);

    // A program's own font made the console's: kept when it ends.
    o = m.run("FNTT console");
    CHECK(has(o, "fntt: console 0"));
    CHECK(has(o, "fntt: console was 513"));
    CHECK(has(o, "fntt: console now 514"));
    m.frames();
    CHECK(m.tile(0) == 0x202);
    o = m.run("FONT -L");
    CHECK(has(o, listed(0x202, "Spleen", "8x16", 0) + " console"));

    o = m.run("FONT OO Term");
    m.frames();
    CHECK(m.tile(0) == 0x200);
    o = m.run("FONT -L");
    CHECK(has(o, listed(0x200, "OO Term", "8x16", 0) + " console built-in"));
}

// (OODOS 2.12, oodos#93) FONT with a smaller font: the screen's rows follow its cell, and the shell uses them all,
// its prompt on every row once enough lines are typed. Guards a size left at 80 x 30, a row's place or the scroll
// worked out at 16 lines, and the card's registers left at the old cell. (oodos#123) Straight after boot the re-layout
// keeps every row, the top one too, with the prompt on the row after FONT's line: guards the rows copied from one too
// far down, which lost the top row and left a blank row above the prompt.
TEST(font_with_a_smaller_font_gives_the_screen_more_rows_at_the_prompt)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    m.frames();
    const std::vector<std::string> before = m.screen();
    size_t at = before.size(); // the prompt's row, FONT's line once it is typed
    while (at > 0 && before[at - 1].compare(0, 10, "SYSTEM:/> ") != 0)
        --at;
    REQUIRE(at > 0);
    std::string o = m.run("FONT Fixed 8x13");
    CHECK(lacks(o, "FONT: "));
    m.frames();
    const unsigned rows = 480 / 13;
    CHECK(m.cellw() == 8);
    CHECK(m.cellh() == 13);
    CHECK(m.cols() == 80);
    CHECK(m.rows() == rows);
    const std::vector<std::string> after = m.screen();
    REQUIRE(after.size() == rows);
    for (size_t i = 0; i + 1 < at; ++i)
        CHECK_MSG(after[i] == before[i], "row " + std::to_string(i) + " kept: \"" + after[i] + "\"");
    const std::string font = "SYSTEM:/> FONT Fixed 8x13";
    CHECK(after[at - 1] == font + std::string(80 - font.size(), ' '));
    CHECK(after[at] == "SYSTEM:/> " + std::string(70, ' '));
    for (unsigned i = 0; i < rows + 2; ++i) // ((2.13) Return on the screen, a prompt a row; (oodos#207) each prompt
    {                                        // waited for as it is sent to the screen)
        usb_command(m, "");
        REQUIRE(prompt(m));
    }
    m.frames();
    const std::vector<std::string> screen = m.screen();
    REQUIRE(screen.size() == rows);
    unsigned prompts = 0;
    for (const std::string &r : screen)
        prompts += r.compare(0, 10, "SYSTEM:/> ") == 0;
    CHECK_MSG(prompts == rows, "the prompt on each of the " + std::to_string(rows) + " rows: " + std::to_string(prompts));
}

// (OODOS 2.12, oodos#93) CON_FONT takes a font of any cell the screen shows: the size follows it (CON_SIZE, the card's
// registers), a program that asked (CNM_SIZE) reads the size report ahead of its keys, FNT_CONSOLE's ask still gives
// a font 8 wide (the built-in, here) for the programs that draw in it, and CON_CELLS writes past the 80th column.
// Guards the report lost or garbled, the old size given, FNT_CONSOLE handing a 6-wide font to a program that draws
// it in 8 x 16 cells, and cells written at the old pitch.
TEST(con_font_sets_a_font_of_any_cell_and_a_program_is_told_the_new_size)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    const std::string o = m.run("FNTT size");
    const unsigned cols = 640 / 6, rows = 480 / 11;
    const std::string now = std::to_string(cols) + " " + std::to_string(rows);
    CHECK(has(o, "fntt: size 0 12 80 30 8 16 512"));
    CHECK(has(o, "fntt: mode 0"));
    CHECK(has(o, "fntt: open Gohufont 0 513 6 11 1"));
    CHECK(has(o, "fntt: con font 0 512"));
    CHECK(has(o, "fntt: report ^[8;" + std::to_string(rows) + ";" + std::to_string(cols) + "t"));
    CHECK(has(o, "fntt: size now 0 12 " + now + " 6 11 513"));
    CHECK(has(o, "fntt: console ask 0 512"));
    CHECK(has(o, "fntt: con font ask 0 513"));
    CHECK(has(o, "fntt: cells 0"));
    CHECK(has(o, "fntt: done"));
    m.frames();
    CHECK(m.tile(0) == 0x201);
    CHECK(m.cellw() == 6);
    CHECK(m.cellh() == 11);
    CHECK(m.cols() == cols);
    CHECK(m.rows() == rows);
    unsigned found = 0;
    for (const std::string &r : m.screen())
        found += r.size() == cols && r.compare(100, 2, "HI") == 0;
    CHECK(found == 1);
    // The terminal keeps its use of the font when the program ends: FONT lists it as the console's.
    const std::string l = m.run("FONT -L");
    CHECK(has(l, listed(0x201, "Gohufont", "6x11", 0) + " console"));
}

// (Video interface 3) A font the program has open is VOP_TEXT's font and a text layer's TILE; one it hasn't is refused,
// and so is a font as a tile layer's tiles.
TEST(an_open_font_draws_text_and_is_a_layers_tile_and_one_not_open_is_refused)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    command(m, "FNTT text");
    REQUIRE(m.until("fntt: drawn\r\n"));
    CHECK(has(m.out, "fntt: draw 0"));
    CHECK(has(m.out, "fntt: layer 0"));
    CHECK(has(m.out, "fntt: layer tiles 2")); // a tile layer: E_BADARG, and nothing changed
    CHECK(m.tile(1) == 0x201);
    CHECK((m.card().peek(0x20) & 7) == VLT_TEXT80);
    // 'A' at (16, 32), 14 rows of Gohufont 8x14 in entry 1 on 0.
    const std::vector<uint8_t> font = card_font("Gohufont/8x14.PSF");
    unsigned wrong = 0;
    for (unsigned y = 0; y < 14; ++y)
    {
        const std::vector<uint8_t> px = m.card().handle_read(VID_SURF_FIRST, (32 + y) * W + 16, 8);
        REQUIRE(px.size() == 8);
        for (unsigned x = 0; x < 8; ++x)
            wrong += px[x] != ((font['A' * 16 + y] & (0x80 >> x)) ? 1 : 0);
    }
    CHECK(wrong == 0);
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("fntt: done\r\n"));
    CHECK(has(m.out, "fntt: draw closed 4"));
    CHECK(has(m.out, "fntt: layer closed 4"));
    CHECK(has(m.out, "fntt: vid close 0"));
    REQUIRE(prompt(m));
}

// FONT -P puts a font on the card unused; FONT -C sets the budget, 0 keeping none; FONT's list marks what is there.
TEST(font_p_preloads_font_c_sets_the_budget_and_the_list_marks_the_card)
{
    Apps m;
    std::string o = m.run("FONT -C");
    CHECK(has(o, "Font cache: 512 KB"));
    o = m.run("FONT -P Spleen");
    CHECK(lacks(o, "FONT: "));
    o = m.run("FONT");
    CHECK(o.find("Spleen    8x16*") != std::string::npos);
    o = m.run("FONT -L");
    CHECK(has(o, listed(0x201, "Spleen", "8x16", 0)));
    o = m.run("FONT -C 0");
    CHECK(has(o, "Font cache: 0 KB"));
    o = m.run("FONT -L");
    CHECK(lacks(o, "Spleen"));
    CHECK(has(o, "1 font, 4 KB of card memory; 1 in use; the cache keeps 0 KB unused"));
    o = m.run("FONT -C 4096");
    CHECK(has(o, "FONT: -C takes a size in KB, 0-2048"));
}

// FONTS, the demonstration: every installed font drawn, a page at a time (each cleared first), a key for the next,
// then the display given back at a key after the last, and the fonts it drew kept on the card, unused: every font the
// build put on the card. Guards the demonstration failing to run, stopping at the first page, or leaving the page
// before's fonts under a shorter last page.
TEST(fonts_draws_every_installed_font_and_gives_the_display_back)
{
    Apps m(true); // ((2.13) the main screen's terminal: its font and its display)
    command(m, "FONTS");
    for (int i = 0; i < 400 && m.card().peek(0x10) != VLT_BITMAP640; ++i)
        m.rig.run_for(ms(10));
    m.frames();
    CHECK(m.card().peek(0x10) == VLT_BITMAP640);
    // FONTS's pages, laid out as it lays them (a family's sizes narrowest first, the families in name order): each
    // font its label's 16 rows, its own height and 6 more, from row 40 until the next would reach row 456.
    std::vector<std::pair<std::string, std::vector<std::pair<unsigned, unsigned>>>> order;
    for (const auto &[family, cells] : built_fonts())
    {
        std::vector<std::pair<unsigned, unsigned>> wh;
        for (const std::string &c : cells)
            wh.emplace_back(std::stoul(c), std::stoul(c.substr(c.find('x') + 1)));
        std::sort(wh.begin(), wh.end());
        order.emplace_back(family, wh);
    }
    auto upper = [](std::string t) {
        for (char &c : t)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return t;
    };
    std::sort(order.begin(), order.end(), [&](const auto &a, const auto &b) { return upper(a.first) < upper(b.first); });
    unsigned pages = 1, y = 40;
    for (const auto &f : order)
        for (const auto &[w, h] : f.second)
        {
            if (y + 16 + h + 6 > 480 - 24)
                pages++, y = 40;
            y += 16 + h + 6;
        }
    // A key a page; the last page blank below its last font down to its last line (nothing of the page before left
    // there), and a key after it ends FONTS.
    bool back = false;
    for (unsigned page = 1; page <= pages + 1 && !back; ++page)
    {
        REQUIRE(settle(m, 30000)); // (oodos#207: the page drawn, FONTS waiting for its key)
        if (page == pages)
        {
            const std::vector<uint8_t> below = m.card().handle_read(VID_SURF_FIRST, y * W, (480 - 24 - y) * W);
            CHECK(below == std::vector<uint8_t>(below.size(), 0));
        }
        REQUIRE(m.rig.type_usb("X"));
        REQUIRE(settle(m, 30000)); // (the next page drawn, or FONTS ended and the shell at its prompt)
        back = line_and_prompt(m.out, PROMPT);
        CHECK(back == (page == pages));
    }
    REQUIRE(back);
    CHECK(lacks(m.out, "FONTS: "));
    m.frames();
    CHECK(m.tile(0) == 0x200);
    const std::string o = m.run("FONT -L");
    unsigned fonts = 0;
    for (const auto &[family, cells] : built_fonts())
    {
        for (const std::string &cell : cells)
            CHECK_MSG(on_card(o, family, cell), family + " " + cell);
        fonts += static_cast<unsigned>(cells.size());
    }
    // Every font the build made is on the card (OO Term 8x16 the built-in), one in use: the console's.
    CHECK(has(o, std::to_string(fonts) + " fonts, " + std::to_string(4 * fonts) +
                     " KB of card memory; 1 in use; the cache keeps 512 KB unused"));
}

// (Milestone 4, the curated set) Every font on the card, found by reading SYSTEM:/System/Fonts on the machine (FNTT
// each), opens by FNT_OPEN with its family and cell, and its glyphs on the video card are its file's; the fonts found
// are those the build made (tools/mkfonts.py from oodos2/fonts/card.txt), and FONT's list has each family with each
// of its sizes. Guards a font of the set that the kernel refuses or loads wrong, one left off the card, and one FONT
// doesn't list.
TEST(every_font_on_the_card_opens_and_is_in_fonts_list)
{
    Apps m;
    const std::string o = m.run("FNTT each");
    CHECK(has(o, "fntt: done"));
    std::map<std::string, std::set<std::string>> found;
    std::istringstream lines(o);
    std::string line;
    while (std::getline(lines, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("fntt: each ", 0) != 0 || line.rfind("fntt: each end", 0) == 0)
            continue;
        std::istringstream w(line.substr(11));
        std::string cell, family;
        unsigned e = 99, font = 0, fw = 0, fh = 0;
        w >> cell >> e >> font >> fw >> fh;
        std::getline(w >> std::ws, family);
        const std::string what = family + " " + cell;
        CHECK_MSG(e == 0, what);
        CHECK_MSG(cell == std::to_string(fw) + "x" + std::to_string(fh), what);
        if (e == 0)
            CHECK_MSG(m.card().handle_read(font, 0, 4096) == card_font(family + "/" + cell + ".PSF"), what);
        found[family].insert(cell);
    }
    const std::map<std::string, std::set<std::string>> built = built_fonts();
    CHECK(!built.empty());
    CHECK(found == built);
    // FONT's list: a line a family, its sizes among the words after its name, and on the lines under it that go on
    // with them (begun by spaces).
    const std::string l = m.run("FONT");
    for (const auto &[family, cells] : built)
    {
        const size_t at = l.find("\r\n" + family + "  ");
        CHECK_MSG(at != std::string::npos, family);
        if (at == std::string::npos)
            continue;
        size_t end = l.find("\r\n", at + 2);
        while (end != std::string::npos && l.compare(end + 2, 1, " ") == 0)
            end = l.find("\r\n", end + 2);
        const std::string row = l.substr(at + 2, end - at - 2);
        for (const std::string &cell : cells)
            CHECK_MSG(row.find(" " + cell) != std::string::npos, family + " " + cell);
    }
}

// (Milestone 3) FONT -I installs a font file as a family's <W>x<H>.PSF, its size from its header, with the licence's file
// a new family needs, and the next open reads it (its glyphs on the card are the file's); FONT -R removes a size, or the
// family with its folder. Refused, and nothing changed: a file that isn't a font OODOS loads (E_BADFONT's words), a new
// family without its licence, removing the console's font or the built-in OO Term, replacing the console's. Guards a
// bad font installed, a font copied wrong, a font removed under the console, and a stale copy kept on the card.
TEST(font_i_installs_a_font_and_font_r_removes_it_but_not_the_consoles_or_a_bad_file)
{
    Apps m;
    // A file that isn't a font: refused with E_BADFONT's words, nothing made.
    std::string o = m.run("ECHO not a font at all > SYSTEM:/BAD.PSF");
    o = m.run("FONT -I SYSTEM:/BAD.PSF Mine SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
    CHECK(has(o, "FONT: SYSTEM:/BAD.PSF: not a font OODOS loads"));
    // A new family with no licence: refused.
    o = m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF Mine");
    CHECK(has(o, "FONT: Mine: a new family needs its licence (FONT -I file family licence-file)"));
    o = m.run("FONT");
    CHECK(lacks(o, "Mine"));

    // Installed, with its licence's file beside it; listed; and the console's font, its glyphs the file's.
    o = m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF My Font SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
    CHECK(has(o, "Installed My Font 8x16"));
    o = m.run("FONT");
    CHECK(o.find("My Font   8x16") != std::string::npos);
    o = m.screen_run("FONT My Font");
    CHECK(lacks(o, "FONT: "));
    m.frames();
    CHECK(m.tile(0) == 0x201);
    CHECK(m.card().handle_read(0x201, 0, 4096) == card_font("Spleen/8x16.PSF"));

    // The console's font: not removed, not replaced; nor the built-in.
    o = m.run("FONT -R My Font 8x16");
    CHECK(has(o, "FONT: My Font 8x16: in use"));
    CHECK(has(o, IN_USE + "not removed"));
    o = m.run("FONT -R My Font");
    CHECK(has(o, "FONT: My Font 8x16: in use"));
    CHECK(has(o, IN_USE + "not removed"));
    o = m.run("FONT -I SYSTEM:/System/Fonts/VGA/8x16.PSF My Font");
    CHECK(has(o, "FONT: My Font 8x16: in use"));
    CHECK(has(o, IN_USE + "not replaced"));
    o = m.run("FONT -R OO Term");
    CHECK(has(o, "FONT: OO Term 8x16: in use"));
    CHECK(has(o, IN_USE + "not removed"));

    // Once the console has another font: replaced by another file (the next open reads it, not the copy on the card),
    // then the size removed, then the family.
    o = m.screen_run("FONT OO Term");
    o = m.run("FONT -I SYSTEM:/System/Fonts/VGA/8x16.PSF My Font");
    CHECK(has(o, "Installed My Font 8x16"));
    o = m.screen_run("FONT My Font");
    m.frames();
    CHECK(m.card().handle_read(m.tile(0), 0, 4096) == card_font("VGA/8x16.PSF"));
    o = m.screen_run("FONT OO Term");
    o = m.run("FONT -R My Font 8x16");
    CHECK(has(o, "Removed My Font 8x16"));
    o = m.screen_run("FONT My Font");
    CHECK(has(o, "FONT: My Font 8x16: not installed (FONT lists the fonts)"));
    o = m.run("FONT -R My Font");
    CHECK(has(o, "Removed My Font"));
    o = m.run("FONT");
    CHECK(lacks(o, "My Font"));
    o = m.run("FONT -R My Font");
    CHECK(has(o, "FONT: My Font: not installed (FONT lists the fonts)"));
}

// (oodos#71) FONT's Licence column for a family with no ABOUT.TXT: one installed by FONT -I with its licence's file
// shows "see" and that file's name; one copied onto the card with no licence at all says "none given"; a family with an
// ABOUT.TXT shows its "Licence:" line as before. Guards the column left blank.
TEST(font_s_list_says_a_licence_for_every_family)
{
    Apps m;
    std::string o =
        m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF Licensed SYSTEM:/System/Fonts/Spleen/LICENSE.TXT");
    CHECK(has(o, "Installed Licensed 8x16"));
    o = m.run("MKDIR SYSTEM:/System/Fonts/Bare");
    o = m.run("COPY SYSTEM:/System/Fonts/Spleen/8x16.PSF SYSTEM:/System/Fonts/Bare");
    o = m.run("FONT");
    // a family's line: its name, its sizes, then its licence, the columns' blanks between
    auto row = [&](const std::string &family) {
        const size_t at = o.find("\r\n" + family + " ");
        if (at == std::string::npos)
            return std::string();
        return o.substr(at + 2, o.find("\r\n", at + 2) - at - 2);
    };
    auto ends = [](const std::string &l, const std::string &end) {
        const bool got = l.size() > end.size() && l.compare(l.size() - end.size(), end.size(), end) == 0 &&
                         l[l.size() - end.size() - 1] == ' ';
        if (!got)
            std::printf("  \"%s\" doesn't end \"%s\"\n", l.c_str(), end.c_str());
        return got;
    };
    CHECK(ends(row("Licensed"), "see LICENSE.TXT"));
    CHECK(ends(row("Bare"), "none given"));
    CHECK(ends(row("Spleen"), "BSD-2-Clause"));
    o = m.run("FONT -R Licensed");
    o = m.run("FONT -R Bare");
    CHECK(has(o, "Removed Bare"));
}

// FONT -R's refusal of a font in use (oodos#59) fits the 80-column screen with the longest family it can be said for:
// 31 characters, the most FONT -I takes and the most a font on the card keeps of its name (struct fnt_held's). Its
// words on two lines, neither wider than 80.
TEST(font_r_s_in_use_refusal_fits_80_columns_with_the_longest_family)
{
    Apps m;
    const std::string fam(31, 'W');
    std::string o = m.run("MKDIR SYSTEM:/System/Fonts/" + fam);
    o = m.run("COPY SYSTEM:/System/Fonts/Spleen/8x16.PSF SYSTEM:/System/Fonts/" + fam);
    o = m.screen_run("FONT " + fam);
    CHECK(lacks(o, "FONT: "));
    o = m.run("FONT -R " + fam);
    CHECK(has(o, "FONT: " + fam + " 8x16: in use"));
    CHECK(has(o, IN_USE + "not removed"));
    size_t at = o.find("FONT: " + fam);
    REQUIRE(at != std::string::npos);
    for (unsigned i = 0; i < 2; ++i)
    {
        const size_t end = o.find("\r\n", at);
        REQUIRE(end != std::string::npos);
        CHECK_MSG(end - at <= 80, o.substr(at, end - at));
        at = end + 2;
    }
    o = m.screen_run("FONT OO Term");
}

// (oodos#66) FONT -I's refusal of a name that isn't a family's fits the 80-column screen: a name of 32 characters or
// more, and one with a / in it, each refused on two lines, the name and what a family's name may be, neither wider
// than 80; nothing installed. Guards the refusal running past the screen's edge (it was one line of 89 or more).
TEST(font_i_s_refusal_of_a_family_s_name_fits_80_columns)
{
    Apps m;
    const std::string NAME_RULE = "  (a family's name is 1-31 characters, with no / or :)";
    const std::string fam = std::string(18, 'N') + " " + std::string(18, 'M'); // 37 characters
    std::string o =
        m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF " + fam + " SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
    CHECK(has(o, "FONT: " + fam.substr(0, 31) + "...: not a family's name"));
    CHECK(has(o, NAME_RULE));
    CHECK(fit_80(o, "FONT: ", 2));
    o = m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF A/B Font SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
    CHECK(has(o, "FONT: A/B Font: not a family's name"));
    CHECK(has(o, NAME_RULE));
    CHECK(fit_80(o, "FONT: ", 2));
    o = m.run("FONT");
    CHECK(lacks(o, "NNNN"));
    CHECK(lacks(o, "A/B"));
}

// (oodos#62, #64) A family longer than the 31 characters FONT takes and a font on the card keeps of its name (struct
// fnt_held's), made the console's by a program (FNTT console family): FONT -R doesn't take its name, so its folder
// stays. The family of its first 31 characters, which its held name is, isn't taken for it: installed by FONT -I and
// removed by FONT -R while the long one is the console's, which stays. Guards a font removed under the console because
// its name was cut, and a family refused, or removed, for another's.
TEST(font_r_never_removes_a_font_in_use_whatever_its_names_length)
{
    Apps m;
    const std::string stem(31, 'L');
    for (const std::string &fam : {stem + "A", stem + "ongFamA"})
    {
        const std::string dir = "SYSTEM:/System/Fonts/" + fam;
        std::string o = m.run("MKDIR " + dir);
        o = m.run("COPY SYSTEM:/System/Fonts/Spleen/8x16.PSF " + dir);
        o = m.run("FNTT console " + fam);
        CHECK(has(o, "fntt: console 0"));
        m.frames();
        const unsigned tile = m.tile(0);
        CHECK(tile != 0x200);
        o = m.run("FONT -R " + fam);
        CHECK(has(o, "FONT: " + stem + "...: not a family's name"));
        o = m.run("DIR " + dir);
        CHECK(o.find("8x16") != std::string::npos);

        // The family of its first 31 characters: not in use, so installed and removed; the console's stays.
        o = m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF " + stem + " SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
        CHECK(has(o, "Installed " + stem + " 8x16"));
        o = m.run("FONT -R " + stem);
        CHECK(has(o, "Removed " + stem));
        o = m.run("DIR " + dir);
        CHECK(o.find("8x16") != std::string::npos);
        m.frames();
        CHECK(m.tile(0) == tile);

        o = m.run("FONT OO Term");
        o = m.run("DELETE " + dir + "/8x16.PSF");
        o = m.run("DELETE " + dir);
        o = m.run("DIR SYSTEM:/System/Fonts");
        CHECK(lacks(o, stem));
    }
}

// (oodos#64) A family's name is 1-31 characters wherever FONT takes one: 31 installed by FONT -I, listed, made the
// console's and removed; 32 refused by FONT -I, FONT, FONT -P and FONT -R alike, on two lines within 80 columns, and a
// folder of 32 copied onto the card by hand said by FONT's list and left out of it. Guards the limits parting again
// (FONT took 38, its list 31, the headers 55).
TEST(font_takes_a_family_of_31_characters_and_refuses_32_everywhere)
{
    Apps m;
    const std::string NAME_RULE = "  (a family's name is 1-31 characters, with no / or :)";
    const std::string fam31 = std::string(15, 'K') + " " + std::string(15, 'Q');
    const std::string fam32 = fam31 + "Z";
    std::string o =
        m.run("FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF " + fam31 + " SYSTEM:/System/Fonts/Spleen/ABOUT.TXT");
    CHECK(has(o, "Installed " + fam31 + " 8x16"));
    o = m.run("FONT");
    CHECK(o.find("\r\n" + fam31 + "  8x16") != std::string::npos);
    o = m.screen_run("FONT " + fam31);
    CHECK(lacks(o, "FONT: "));
    o = m.run("FONT -L");
    CHECK(on_card(o, fam31, "8x16"));
    o = m.screen_run("FONT OO Term");

    for (const std::string &how : {"FONT -I SYSTEM:/System/Fonts/Spleen/8x16.PSF " + fam32 +
                                        " SYSTEM:/System/Fonts/Spleen/ABOUT.TXT",
                                    "FONT " + fam32, "FONT -P " + fam32, "FONT -R " + fam32})
    {
        o = m.run(how);
        CHECK_MSG(has(o, "FONT: " + fam31 + "...: not a family's name"), how);
        CHECK_MSG(has(o, NAME_RULE), how);
        CHECK_MSG(fit_80(o, "FONT: ", 2), how);
    }
    o = m.run("FONT -R " + fam31);
    CHECK(has(o, "Removed " + fam31));

    const std::string hand(32, 'H');
    o = m.run("MKDIR SYSTEM:/System/Fonts/" + hand);
    o = m.run("COPY SYSTEM:/System/Fonts/Spleen/8x16.PSF SYSTEM:/System/Fonts/" + hand);
    o = m.run("FONT");
    CHECK(has(o, "FONT: " + hand.substr(0, 31) + "...: not listed"));
    CHECK(has(o, NAME_RULE));
    CHECK(lacks(o, "\r\n" + hand.substr(0, 31) + "H"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
