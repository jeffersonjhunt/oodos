/**
 * @file test_oo2_gwgfx.cpp
 * @brief GW-BASIC on OODOS 2.x, stage GW4 (hw/future/gwbasic2.md, sections 3 and 7): the graphics, SCREEN 1, 2 and
 * 10-13, on the video group; DEF SEG's graphics pages; BLOAD and BSAVE, of the screen's pages and of the workspace.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is GW2's (gwcard.img), the rig GW3's (test_oo2_gwscreen.cpp): GWBASIC typed at the shell's prompt on COM1,
 * then everything on the USB keyboard, and read back from the card. The pixels are read from the surfaces layer 0's
 * registers name (its MAP, and SCREEN 1's TILE), by the card's memory, as the layer shows them: SCREEN 1's map
 * entries to its tiles, SCREEN 2's mono rows both of each pair, SCREEN 10-13's bitmaps at the surface's pitch. The
 * text is read from the layer that shows it: layer 1, over the graphics, in a graphics mode. The palette from the
 * card's palette surface (its PAL register).
 *
 * The cases are T3's (the plan's section 6): 1.x's emulator suite for the graphics (6502's
 * emulator/test/host/test_gwbasic_gfx.cpp), each re-expressed against the 2.x rig, what it checks and why kept; the
 * programs it typed, with PC-BASIC's dumps (NAME.out, lines from 9000 on dumping the screen there), brought here
 * (gw/gfx/). Left out: the timed cases (cycles are measurements, never guards), the OO-1's block 1 and W1 cases (2.x
 * has no W1: the aperture holds the page), and the ones the drawing's own code decides alone, unchanged from 1.x and
 * proven there (CIRCLE's ring against the source's model, the errors' codes, LINE's styles and PAINT's tiles): the
 * drawing is 1.x's code, so what 2.x can break is where its bytes go and what the card shows, which these cases read.
 * 2.x's own: the surfaces a mode makes and frees, SCREEN 13's rows of 640 (the card's pitch; 1.x's had 1,024), DEF
 * SEG's pages through the aperture, and BLOAD and BSAVE (the screen's pages, and the workspace by segment 0).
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
    const std::string GFX = OODOS_GW_GFX;

    constexpr uint8_t SHIFT = 0xE1;

    /// A character's key on a US keyboard: its usage and whether it needs Shift; 0 none (test_oo2_gwscreen's).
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

    /// NAME.bas's lines, those from 9000 on left out (they dump the screen in PC-BASIC).
    std::vector<std::string> program(const std::string &name)
    {
        std::vector<std::string> out;
        std::istringstream bas(text_of(GFX + "/" + name + ".bas"));
        std::string l;
        while (std::getline(bas, l))
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (!l.empty() && std::atoi(l.c_str()) < 9000)
                out.push_back(l);
        }
        return out;
    }

    /// NAME.out's rows after its " 640  200" line: PC-BASIC's screen, GET's bytes in hex, 80 a row.
    std::vector<std::string> expected(const std::string &name)
    {
        std::vector<std::string> rows;
        std::istringstream o(text_of(GFX + "/" + name + ".out"));
        std::string l;
        bool on = false;
        while (std::getline(o, l))
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (on && !l.empty())
                rows.push_back(l);
            if (l.find(" 640  200") != std::string::npos)
                on = true;
        }
        return rows;
    }

    /// The kit booted from gwcard.img to the shell's prompt; `volume` mounts GWV.IMG as GW: for the file cases.
    struct Gfx : Boot
    {
        explicit Gfx(bool volume = false) : Boot(card_media(GWCARD))
        {
            REQUIRE(prompt(*this));
            if (volume)
            {
                command(*this, "MOUNT GW: GWV.IMG");
                REQUIRE(prompt(*this));
            }
        }

        const DpVideo &card() { return *rig.session().dp_video(); }
        unsigned reg(uint8_t at) { return card().peek(at); }
        unsigned reg16(uint8_t at) { return card().peek(at) | card().peek(static_cast<uint8_t>(at + 1)) << 8; }
        unsigned l0(uint8_t r) { return reg(static_cast<uint8_t>(DpVideo::LAYER0 + r)); }
        unsigned l1(uint8_t r) { return reg(static_cast<uint8_t>(DpVideo::LAYER1 + r)); }
        unsigned l0w(uint8_t r) { return reg16(static_cast<uint8_t>(DpVideo::LAYER0 + r)); }
        unsigned l1w(uint8_t r) { return reg16(static_cast<uint8_t>(DpVideo::LAYER1 + r)); }
        std::vector<uint8_t> surf(unsigned h, uint32_t at, size_t n)
        {
            return card().handle_read(static_cast<uint16_t>(h), at, n);
        }
        /// Palette entry e (the card's palette surface).
        unsigned pentry(unsigned e)
        {
            const std::vector<uint8_t> p = surf(reg16(DpVideo::PAL), 2 * e, 2);
            return p.size() == 2 ? static_cast<unsigned>(p[0] | p[1] << 8) : 0x10000u;
        }

        /// The text's layer: 1 over the graphics when it is shown, else 0.
        uint8_t tlayer() { return (reg(DpVideo::CTRL) & DpVideo::LAYER1_ON) ? DpVideo::LAYER1 : DpVideo::LAYER0; }
        unsigned columns() { return (reg(static_cast<uint8_t>(tlayer() + DpVideo::CONFIG)) & 7) == DpVideo::TEXT40 ? 40 : 80; }
        std::vector<uint8_t> cells()
        {
            return surf(reg16(static_cast<uint8_t>(tlayer() + DpVideo::MAP)), 0, size_t{columns()} * 2 * 30);
        }
        std::string line(unsigned row)
        {
            const unsigned cols = columns();
            const std::vector<uint8_t> m = cells();
            std::string s;
            for (unsigned c = 0; c < cols && m.size() >= (row + 1) * cols * 2; ++c)
                s += m[(row * cols + c) * 2] == 0xFF ? ' ' : static_cast<char>(m[(row * cols + c) * 2]);
            while (!s.empty() && s.back() == ' ')
                s.pop_back();
            return s;
        }
        uint8_t attr(unsigned row, unsigned col)
        {
            const unsigned cols = columns();
            const std::vector<uint8_t> m = cells();
            return m.size() > (row * cols + col) * 2 + 1 ? m[(row * cols + col) * 2 + 1] : 0;
        }
        std::string screen(unsigned rows = 25)
        {
            std::string s;
            for (unsigned i = 0; i < rows; ++i)
                s += line(i) + "|";
            return s;
        }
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
        int last_row(const std::string &text)
        {
            for (int i = 29; i >= 0; --i)
                if (line(static_cast<unsigned>(i)).find(text) != std::string::npos)
                    return i;
            return -1;
        }
        void press(uint8_t use, uint8_t mod = 0)
        {
            if (mod)
            {
                REQUIRE(rig.usb_key(mod, true));
                rig.run_for(ms(8));
            }
            REQUIRE(rig.usb_key(use, true));
            rig.run_for(ms(12));
            rig.usb_key(use, false);
            rig.run_for(ms(12));
            if (mod)
            {
                rig.usb_key(mod, false);
                rig.run_for(ms(8));
            }
        }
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
        void enter(const std::string &text, unsigned settle_ms = 300)
        {
            keys(text + "\r");
            rig.run_for(ms(settle_ms));
        }
        int start()
        {
            command(*this, "GWBASIC");
            const int ok = until_row("Ok", 60000);
            rig.run_for(ms(100));
            return ok;
        }
        /// NAME's lines typed (NEW first, the key line off), then RUN, until Ok (or `fin`, for a program that leaves
        /// its last statement to the test).
        bool run_program(const std::string &name, unsigned limit_ms = 60000)
        {
            enter("NEW", 200);
            enter("KEY OFF:CLS", 200);
            for (const std::string &l : program(name))
                enter(l, 60);
            keys("CLS:RUN\r"); // (one line: no Ok on the screen till the program's)
            rig.run_for(ms(300));
            return until_row("Ok", limit_ms) >= 0;
        }
        /// `stmt` typed, then run until the text shows FIN (the statement ends PRINT CHR$(70)+"IN", so the line typed
        /// never matches).
        bool run_fin(const std::string &stmt, unsigned limit_ms = 60000)
        {
            enter("CLS 2", 200);
            enter(stmt + ":PRINT CHR$(70)+\"IN\"", 200);
            return until_row("FIN", limit_ms) >= 0;
        }
    };

    /// Layer 0's picture, read once: a pixel's colour by the layer's type (-1 one the layer can't show: a map entry
    /// past the tiles, a mono pair unequal; -2 no layer it knows).
    struct Pic
    {
        unsigned type = 0, mono2 = 0;
        std::vector<uint8_t> map, tiles;
        explicit Pic(Gfx &m)
        {
            type = m.l0(DpVideo::CONFIG) & 7;
            const unsigned h = m.l0w(DpVideo::MAP);
            static const size_t bytes[] = {0, 0, 128 * 32, 256 * 240, 256 * 480, 80 * 480, 640 * 480};
            map = m.surf(h, 0, type <= 6 ? bytes[type] : 0);
            if (type == DpVideo::TILE_T)
                tiles = m.surf(m.l0w(DpVideo::TILE), 0, 1001 * 32);
            mono2 = type == DpVideo::MONO && m.l0w(DpVideo::VSCROLL) == 440;
        }
        int at(unsigned x, unsigned y) const
        {
            auto b = [](const std::vector<uint8_t> &v, size_t i) { return i < v.size() ? int{v[i]} : -1000; };
            switch (type)
            {
            case DpVideo::TILE_T:
            {
                const size_t e = ((y / 8) * 64 + x / 8) * 2;
                const int lo = b(map, e), hi = b(map, e + 1);
                if (lo < 0 || hi < 0 || (hi & 0xFC))
                    return -1;
                const int v = b(tiles, static_cast<size_t>(lo | (hi & 3) << 8) * 32 + (y % 8) * 4 + (x % 8) / 2);
                return v < 0 ? -1 : (x % 2 ? v & 15 : v >> 4);
            }
            case DpVideo::MONO:
            {
                const unsigned bit = 7 - x % 8;
                if (!mono2)
                    return b(map, size_t{y} * 80 + x / 8) >> bit & 1;
                const int a = b(map, size_t{2 * y} * 80 + x / 8) >> bit & 1, c = b(map, size_t{2 * y + 1} * 80 + x / 8) >> bit & 1;
                return a == c ? a : -1;
            }
            case DpVideo::BITMAP256:
                return b(map, size_t{y} * 256 + x);
            case DpVideo::BITMAP512:
            {
                const int v = b(map, size_t{y} * 256 + x / 2);
                return x % 2 ? v & 15 : v >> 4;
            }
            case DpVideo::BITMAP640:
                return b(map, size_t{y} * 640 + x);
            default:
                return -2;
            }
        }
        std::vector<int> snap(unsigned w, unsigned h) const
        {
            std::vector<int> v(size_t{w} * h);
            for (unsigned y = 0; y < h; ++y)
                for (unsigned x = 0; x < w; ++x)
                    v[size_t{y} * w + x] = at(x, y);
            return v;
        }
    };

    /// The card's screen in PC-BASIC's dump's rows (GET's bytes, 80 a row: 4 pixels a byte in SCREEN 1, the left in
    /// bits 7-6; 8 in SCREEN 2), against NAME.out's: each row that differs printed (the first 8), and the count.
    unsigned compare(Gfx &m, const std::string &name)
    {
        const Pic p(m);
        const bool mono = p.type == DpVideo::MONO;
        const unsigned per = mono ? 8 : 4, bits = mono ? 1 : 2;
        const std::vector<std::string> want = expected(name);
        CHECK(want.size() == 200u);
        unsigned bad = 0;
        for (unsigned y = 0; y < 200 && y < want.size(); ++y)
        {
            std::string s;
            for (unsigned k = 0; k < 80; ++k)
            {
                int v = 0;
                bool odd = false;
                for (unsigned i = 0; i < per; ++i)
                {
                    const int px = p.at(k * per + i, y);
                    odd = odd || px < 0 || px >= (1 << bits);
                    v = v << bits | (px & ((1 << bits) - 1));
                }
                char h[3];
                std::snprintf(h, sizeof h, "%02X", v);
                s += odd ? "??" : h;
            }
            if (s != want[y] && ++bad <= 8)
                std::printf("  row %u:\n    want %s\n    got  %s\n", y, want[y].c_str(), s.c_str());
        }
        if (bad)
            std::printf("  %s: %u rows of 200 differ; the text: %s\n", name.c_str(), bad, m.screen().c_str());
        return bad;
    }

    /// The points of LINE's walk (1.x's test's own reference: from the smaller y, the sum from half the major delta).
    std::vector<std::pair<int, int>> walk(int x1, int y1, int x2, int y2)
    {
        if (y2 < y1)
            std::swap(x1, x2), std::swap(y1, y2);
        const int dy = y2 - y1, xs = x2 >= x1 ? 1 : -1, dx = std::abs(x2 - x1);
        const bool ymaj = dy >= dx;
        const int maj = ymaj ? dy : dx, mn = ymaj ? dx : dy;
        int sum = maj / 2, x = x1, y = y1;
        std::vector<std::pair<int, int>> out;
        for (int i = 0; i <= maj; ++i)
        {
            out.push_back({x, y});
            sum += mn;
            if (sum >= maj)
            {
                sum -= maj;
                if (ymaj)
                    x += xs;
                else
                    ++y;
            }
            if (ymaj)
                ++y;
            else
                x += xs;
        }
        return out;
    }
} // namespace

// SCREEN 1's and 2's pixels against PC-BASIC's (gw/gfx/gfx1, gfx2: PSET and PRESET with and without an attribute,
// STEP, LINE in all eight octants, B and BF off every edge, PSET off the screen; SCREEN 2's rows past its first 16 KB)
// and their layers as the PC's screen shows them: SCREEN 1 a tile frame (CONFIG $22: 4-bit 8 x 8 tiles, a map 64
// wide; VSCROLL 236, 200 lines centred in 240), SCREEN 2 the mono layer (CONFIG $05) with each row drawn twice,
// VSCROLL 440. Guards a picture drawn in the wrong place or colour on 2.x's surfaces: the tile frame's map or tiles
// misplaced, a row shown once, the cursor's long pointer carried wrong. T3's screen_1_pixels_match_pc_basic and
// screen_2_pixels_match_pc_basic.
TEST(screen_1_and_2_pixels_match_pc_basic)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    REQUIRE(m.run_program("gfx1"));
    CHECK(m.l0(DpVideo::CONFIG) == 0x22);
    CHECK(m.l0w(DpVideo::VSCROLL) == 236);
    CHECK(compare(m, "gfx1") == 0u);
    REQUIRE(m.run_program("gfx2"));
    CHECK(m.l0(DpVideo::CONFIG) == 0x05);
    CHECK(m.l0w(DpVideo::VSCROLL) == 440);
    CHECK(compare(m, "gfx2") == 0u);
}

// The text over the graphics (the owner's answer 5 of 7e1, 1.x's TXMODE overlay): in SCREEN 1 layer 1 shown over layer
// 0, TEXT40 with BLINK ($81), 25 rows centred (VSCROLL 440), in layer 0's palette group (PALOFS 2: SCREEN 1's palette
// 1), the text in colour 3; in SCREEN 2 TEXT80 ($80), PALOFS 3 on both, colour 1; the pixels under the text the
// graphics' still; the key line on row 25. Guards a program's PRINT hidden under its picture, or hiding it. T3's
// text_is_over_the_graphics.
TEST(text_is_over_the_graphics)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    m.enter("SCREEN 1:LINE (0,0)-(319,199),2,BF:LOCATE 10,5:PRINT \"HI\"", 2000);
    constexpr unsigned both = DpVideo::DISPLAY | DpVideo::LAYER0_ON | DpVideo::LAYER1_ON;
    CHECK((m.reg(DpVideo::CTRL) & both) == both);
    CHECK(m.l0(DpVideo::CONFIG) == 0x22);
    CHECK(m.l1(DpVideo::CONFIG) == 0x81);
    CHECK(m.l1w(DpVideo::VSCROLL) == 440);
    CHECK(m.l0(DpVideo::PALOFS) == 2);
    CHECK(m.l1(DpVideo::PALOFS) == 2);
    CHECK(m.line(9) == "    HI");
    CHECK(m.attr(9, 4) == 0x03);
    CHECK(Pic(m).at(36, 75) == 2);
    CHECK(Pic(m).at(44, 79) == 2);
    CHECK(m.line(24).rfind("1LIST", 0) == 0);
    m.enter("SCREEN 2:LINE (0,0)-(639,199),1,BF:LOCATE 10,5:PRINT \"HI\"", 2000);
    CHECK((m.reg(DpVideo::CTRL) & both) == both);
    CHECK(m.l0(DpVideo::CONFIG) == 0x05);
    CHECK(m.l1(DpVideo::CONFIG) == 0x80);
    CHECK(m.l0(DpVideo::PALOFS) == 3);
    CHECK(m.l1(DpVideo::PALOFS) == 3);
    CHECK(m.line(9) == "    HI");
    CHECK(m.attr(9, 4) == 0x01);
    CHECK(Pic(m).at(36, 75) == 1);
}

// SCREEN 0 -> 1 -> 2 -> 1 -> 13 -> 0: each change of mode makes the new mode's surfaces zeroed (a PSET before it gone)
// and frees the old's (the surface layer 0 showed is gone from the card: its handle reads nothing, or names the
// new mode's); SCREEN 13 straight after SCREEN 11 (300 KB and 120 KB of the aperture); WIDTH 80 in SCREEN
// 1 is SCREEN 2 and WIDTH 40 in SCREEN 2 SCREEN 1; SCREEN 1,,1 Illegal function call; SCREEN 0 shows the text on
// layer 0 again, layer 1 off, the console's colours in entries 0-15, the graphics' surfaces all freed, and a program
// typed before lists as it was. Twenty changes round all the modes leave no surface behind (the 32 every program
// shares: the last SCREEN 13 is still made). Guards a program ending in SCREEN 0 with graphics over its text, or one
// whose changes of mode use up the card's surfaces. T3's screen_modes_switch_and_come_back, and 2.x's surfaces.
TEST(screen_modes_switch_and_come_back_and_free_their_surfaces)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    const unsigned text0 = m.l0w(DpVideo::MAP);
    m.enter("10 PRINT \"KEPT\"");
    m.enter("SCREEN 1:PSET (5,5),3", 800);
    CHECK(m.l0(DpVideo::CONFIG) == 0x22);
    CHECK(m.columns() == 40u);
    CHECK(Pic(m).at(5, 5) == 3);
    const unsigned s1 = m.l0w(DpVideo::MAP), t1 = m.l0w(DpVideo::TILE);
    m.enter("SCREEN 2:PSET (5,5)", 800);
    CHECK(m.l0(DpVideo::CONFIG) == 0x05);
    CHECK(m.columns() == 80u);
    CHECK(Pic(m).at(5, 5) == 1);
    const unsigned s2 = m.l0w(DpVideo::MAP); // SCREEN 1's map and tiles freed (a handle free again, or SCREEN 2's)
    CHECK(s1 == s2 || m.surf(s1, 0, 1).empty());
    CHECK(t1 == s2 || m.surf(t1, 0, 1).empty());
    m.enter("SCREEN 1", 800);
    CHECK(Pic(m).at(5, 5) == 0);
    m.enter("PSET (6,6),2:WIDTH 40", 600);
    CHECK(Pic(m).at(6, 6) == 2);
    m.enter("WIDTH 80", 800);
    CHECK(m.l0(DpVideo::CONFIG) == 0x05);
    m.enter("WIDTH 40", 800);
    CHECK(m.l0(DpVideo::CONFIG) == 0x22);
    m.enter("SCREEN 1,,1", 400);
    CHECK(m.last_row("Illegal function call") >= 0);
    for (int round = 0; round < 4; ++round)
        for (const char *n : {"2", "10", "12", "11", "13"})
            m.enter(std::string("SCREEN ") + n, 1500);
    CHECK((m.l0(DpVideo::CONFIG) & 7) == DpVideo::BITMAP640);
    const unsigned s13 = m.l0w(DpVideo::MAP);
    CHECK(m.surf(s13, 0, 1).size() == 1u);
    m.enter("SCREEN 0", 800);
    CHECK((m.reg(DpVideo::CTRL) & DpVideo::LAYER1_ON) == 0);
    CHECK(m.l0(DpVideo::CONFIG) == 0x80); // (80 columns, as SCREEN 13 left it)
    CHECK(m.surf(s13, 0, 1).empty());
    CHECK(m.pentry(1) == 0x000Au);
    CHECK(m.pentry(15) == 0x0FFFu);
    m.enter("LIST", 1000);
    CHECK(m.last_row("10 PRINT \"KEPT\"") >= 0);
    m.enter("WIDTH 40", 1000);
    CHECK(m.l0(DpVideo::CONFIG) == 0x81);
    CHECK(m.l0w(DpVideo::MAP) == text0); // SCREEN 0's page 0 again
}

// COLOR on a graphics screen: SCREEN 1's palette GW-BASIC's own (entries 0-15 the console's colours, its groups the
// console's CGA colours: 17-19 green, red, brown; 33-35 cyan, magenta, light grey; 49 white); COLOR 1,0 makes entry 0
// (the backdrop) the console's blue and both layers' PALOFS group 1, COLOR ,1 group 2, COLOR 15 the backdrop white; a
// third parameter Illegal function call; SCREEN 10's palette its own cube (16 + 40r + 5g + b, 16 black, 255 white);
// SCREEN 0's entries 0-15 the console's again. Guards a program's background or palette in the wrong colours. T3's
// color_on_a_graphics_screen and oo1_modes_set_up_their_layers' palette.
TEST(color_on_a_graphics_screen)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    m.enter("SCREEN 1", 800);
    CHECK(m.pentry(0) == 0x0000u);
    CHECK(m.pentry(17) == 0x00A0u);
    CHECK(m.pentry(18) == 0x0A00u);
    CHECK(m.pentry(19) == 0x0A50u);
    CHECK(m.pentry(33) == 0x00AAu);
    CHECK(m.pentry(34) == 0x0A0Au);
    CHECK(m.pentry(35) == 0x0AAAu);
    CHECK(m.pentry(49) == 0x0FFFu);
    m.enter("COLOR 1,0", 400);
    CHECK(m.pentry(0) == 0x000Au);
    CHECK(m.l0(DpVideo::PALOFS) == 1);
    CHECK(m.l1(DpVideo::PALOFS) == 1);
    m.enter("COLOR ,1", 400);
    CHECK(m.l0(DpVideo::PALOFS) == 2);
    CHECK(m.l1(DpVideo::PALOFS) == 2);
    m.enter("COLOR 15", 400);
    CHECK(m.pentry(0) == 0x0FFFu);
    m.enter("CLS:COLOR 1,1,1", 400);
    CHECK(m.last_row("Illegal function call") == 0);
    m.enter("SCREEN 10", 1500);
    auto level = [](unsigned v, unsigned n) { return (v * 15 + n / 2) / n; };
    unsigned bad = 0;
    for (unsigned e = 16; e < 256; ++e)
    {
        const unsigned k = e - 16, rr = k / 40, g = k % 40 / 5, b = k % 5;
        const unsigned want = (level(g, 7) << 4 | level(b, 4)) | level(rr, 5) << 8;
        if (m.pentry(e) != want && ++bad <= 4)
            std::printf("  SCREEN 10's entry %u: %04X, want %04X\n", e, m.pentry(e), want);
    }
    CHECK(bad == 0u);
    CHECK(m.pentry(255) == 0x0FFFu);
    m.enter("SCREEN 0", 800);
    CHECK(m.pentry(0) == 0x0000u);
    CHECK(m.pentry(1) == 0x000Au);
    CHECK(m.pentry(14) == 0x0FF5u);
}

// POINT reads what was drawn (gw/gfx/gfx7, against PC-BASIC's printed values): both pixels of a SCREEN 1 byte, -1 off
// every edge, SCREEN 2's bits. And PAINT, DRAW, GET and PUT against PC-BASIC's pixels: gfx15 (PAINT in SCREEN 1),
// gfx19 (DRAW in SCREEN 1), gfx21 (DRAW's TA and P), gfx25 and gfx28 (PUT's actions in SCREEN 1 and 2, rows across
// 16 KB). Guards the pixel engine's reads (POINT, PAINT's border scans, GET) and writes meeting the wrong byte of the
// page in the aperture. T3's point_reads_what_was_drawn, paint_matches_pc_basic, draw_matches_pc_basic,
// draw_turns_and_paints and put_actions_match_pc_basic.
TEST(point_paint_draw_get_and_put_match_pc_basic)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    REQUIRE(m.run_program("gfx7"));
    std::istringstream o(text_of(GFX + "/gfx7.out"));
    std::string l;
    for (unsigned i = 0; i < 4 && std::getline(o, l); ++i)
    {
        while (!l.empty() && (l.back() == ' ' || l.back() == '\r'))
            l.pop_back();
        CHECK(m.line(i) == l);
    }
    for (const char *name : {"gfx15", "gfx19", "gfx21", "gfx25", "gfx28"})
    {
        REQUIRE(m.run_program(name, 120000));
        CHECK(compare(m, name) == 0u);
    }
}

// The OO-1's modes, and SCREEN 13, draw as SCREEN 1 and 2 do (gw/gfx/gfx40: one subroutine of PSET, PRESET, LINE,
// B, BF, a styled LINE, CIRCLE, PAINT, DRAW, GET and PUT, VIEW with WINDOW): drawn in SCREEN 1, 10, 11 and 13 in
// colours 1-3, and in SCREEN 2 and 12 in 1, every pixel of the shared region the same, the rest of the new modes'
// pages 0; each mode's layer 0 type, layer 1's text over it (PALOFS 15, 0, 3 and 15). Guards a pixel off by one, or in
// the wrong colour, in a mode whose rows 2.x lays out (SCREEN 13's 640 a row). T3's oo1_modes_set_up_their_layers,
// oo1_modes_draw_as_screen_1_and_2_do and screen_13_draws_as_screen_10_does.
TEST(oo1_modes_and_screen_13_draw_as_screen_1_and_2_do)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    REQUIRE(m.run_program("gfx40"));
    const std::string k3 = "K1=1:K2=2:K3=3:GOSUB 1000", k1 = "K1=1:K2=1:K3=1:GOSUB 1000:GOSUB 2000";
    auto differ = [](const std::vector<int> &a, unsigned aw, const std::vector<int> &b, unsigned bw, unsigned w,
                     unsigned h, const char *what) {
        unsigned n = 0;
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x)
                if (a[y * aw + x] != b[y * bw + x] && ++n <= 4)
                    std::printf("  %s (%u,%u): %d, want %d\n", what, x, y, b[y * bw + x], a[y * aw + x]);
        return n;
    };
    REQUIRE(m.run_fin("SCREEN 1:" + k3));
    const std::vector<int> s1 = Pic(m).snap(256, 200);
    unsigned lit = 0;
    for (const int v : s1)
        lit += v != 0;
    CHECK(lit > 2000);
    unsigned extra = 0;
    const struct
    {
        const char *n;
        unsigned type, w, h, palofs;
    } modes[] = {{"10", DpVideo::BITMAP256, 256, 240, 15}, {"11", DpVideo::BITMAP512, 512, 480, 0},
                 {"13", DpVideo::BITMAP640, 640, 480, 15}};
    for (const auto &md : modes)
    {
        REQUIRE(m.run_fin(std::string("SCREEN ") + md.n + ":" + k3, 120000));
        CHECK((m.l0(DpVideo::CONFIG) & 7) == md.type);
        CHECK(m.l1(DpVideo::PALOFS) == md.palofs);
        const std::vector<int> s = Pic(m).snap(md.w, md.h);
        CHECK(differ(s1, 256, s, md.w, 256, 200, md.n) == 0u);
        for (unsigned y = 0; y < md.h; ++y)
            for (unsigned x = 0; x < md.w; ++x)
                extra += (y >= 200 || x >= 256) && s[y * md.w + x] != 0;
    }
    REQUIRE(m.run_fin("SCREEN 2:" + k1));
    const std::vector<int> s2 = Pic(m).snap(640, 200);
    REQUIRE(m.run_fin("SCREEN 12:" + k1));
    CHECK((m.l0(DpVideo::CONFIG) & 7) == DpVideo::MONO);
    CHECK(m.l1(DpVideo::PALOFS) == 3u);
    const std::vector<int> s12 = Pic(m).snap(640, 480);
    CHECK(differ(s2, 640, s12, 640, 640, 200, "12") == 0u);
    for (unsigned i = 640 * 200; i < s12.size(); ++i)
        extra += s12[i] != 0;
    CHECK(extra == 0u);
}

// SCREEN 11, 12 and 13 draw past row 255 (gw/gfx/gfx42): a figure at y 120 and again 256 rows down, the same pixels;
// LINE (0,0)-(last,479) and (200,300)-(last,700) on the test's own walk (the second clipped on its own slope); a BF
// across row 256 filled, one below the screen nothing. And SCREEN 13's points by their bytes, y x 640 + x of the
// surface: (639,479) its last, (0,256), (383,255), and nothing else lit. Guards the lower rows drawn over the upper,
// or a carry into the long pointer's bank byte lost (SCREEN 13's page crosses three of the aperture's banks). T3's
// oo1_modes_draw_past_row_255 and screen_13_draws_past_row_255_and_bank_15.
TEST(the_big_modes_draw_past_row_255)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    REQUIRE(m.run_program("gfx42"));
    for (const auto &[scr, mx, w] : {std::tuple<const char *, int, unsigned>{"11", 511, 512}, {"12", 639, 640},
                                     {"13", 639, 640}})
    {
        REQUIRE(m.run_fin(std::string("SCREEN ") + scr + ":MX=" + std::to_string(mx) + ":K=1:P=2:GOSUB 1000", 120000));
        const std::vector<int> a = Pic(m).snap(w, 480);
        auto at = [&](int x, int y) { return a[static_cast<size_t>(y) * w + static_cast<size_t>(x)]; };
        unsigned bad = 0, lit = 0;
        for (int y = 120; y <= 215; ++y)
            for (int x = 0; x <= 120; ++x)
            {
                lit += at(x, y) != 0;
                if (at(x, y) != at(x, y + 256) && ++bad <= 4)
                    std::printf("  SCREEN %s (%d,%d) %d, 256 down %d\n", scr, x, y, at(x, y), at(x, y + 256));
            }
        CHECK(lit > 300);
        for (const auto &[px, py] : walk(0, 0, mx, 479))
            bad += at(px, py) != 1;
        for (const auto &[px, py] : walk(200, 300, mx, 700))
            if (py <= 479)
                bad += at(px, py) != 1;
        for (int y = 250; y <= 262; ++y)
            for (int x = 300; x <= 320; ++x)
                bad += at(x, y) != 1;
        for (int x = 10; x <= 50; ++x)
            bad += at(x, 479) != 0;
        if (bad)
            std::printf("  SCREEN %s: %u bad\n", scr, bad);
        CHECK(bad == 0u);
    }
    REQUIRE(m.run_fin("CLS:PSET (639,479),29:PSET (0,256),16:PSET (383,255),15", 20000));
    const std::vector<uint8_t> page = m.surf(m.l0w(DpVideo::MAP), 0, 640 * 480);
    REQUIRE(page.size() == 640u * 480);
    CHECK(page[479 * 640 + 639] == 29);
    CHECK(page[256 * 640] == 16);
    CHECK(page[255 * 640 + 383] == 15);
    unsigned others = 0;
    for (const uint8_t v : page)
        others += v != 0;
    CHECK(others == 3u);
}

// GET and PUT in SCREEN 13 (gw/gfx/gfx47: whole rows of 640 pixels through TXBUF in pieces, PUT's five actions, a
// tile's PAINT): every pixel the actions' result. Guards a sprite's row split wrong across the pieces in 2.x's
// SCREEN 13. T3's screen_13_get_put_and_tiles.
TEST(screen_13_get_put_and_tiles)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    REQUIRE(m.run_program("gfx47"));
    const int mx = 639, mc = 255;
    REQUIRE(m.run_fin("SCREEN 13:MX=639:MC=255:T$=CHR$(1)+CHR$(2):GOSUB 1000", 120000));
    CHECK(m.until_row("H 80 10 C 20 1 201 403 R 200", 500) >= 0);
    const unsigned w = 640;
    const std::vector<int> s = Pic(m).snap(w, 210);
    auto at = [&](int x, int y) { return s[static_cast<size_t>(y) * w + static_cast<size_t>(x)]; };
    const int pat = 85 & mc;
    unsigned bad = 0;
    for (int x = 0; x <= mx; ++x)
    {
        const int v0 = x % (mc + 1), v1 = mc - v0;
        const int want[][2] = {{v0, v1}, {v0, v1}, {pat | v0, pat | v1}, {pat & v0, pat & v1},
                               {mc - v0, mc - v1}, {pat ^ v0, pat ^ v1}};
        const int rows[] = {0, 100, 110, 120, 130, 140};
        for (int k = 0; k < 6; ++k)
            for (int j = 0; j < 2; ++j)
                if (at(x, rows[k] + j) != want[k][j] && ++bad <= 6)
                    std::printf("  row %d x %d: %d, want %d\n", rows[k] + j, x, at(x, rows[k] + j), want[k][j]);
        for (int j = 0; j < 2; ++j)
            bad += at(x, 150 + j) != (x == 0 || x == mx ? 0 : (j ? v1 : v0));
    }
    for (int y = 161; y <= 199; ++y)
        for (int x = 11; x <= 59; ++x)
            if (at(x, y) != 1 + y % 2 && ++bad <= 6)
                std::printf("  the tile (%d,%d): %d, want %d\n", x, y, at(x, y), 1 + y % 2);
    CHECK(bad == 0u);
}

// DEF SEG's graphics pages (the plan's section 3; 1.x's 7e3 and 7e5 maps, through the aperture): in SCREEN 1 and 2
// &HB800:k is the PC's CGA byte k (the even rows from 0, the odd from &H2000, 80 bytes a row, the left pixel high), a
// POKE shown as pixels and a PSET read by PEEK; the gaps (&H1F40-&H1FFF, &H3F40-&H3FFF) bytes of their own that keep
// a POKE; &H4000 on Illegal function call. In SCREEN 10, 12 and 13 &H8000:k the page's own byte k (13's rows 640
// bytes: byte 640 is (0,1)), past the reach (61,440; 38,400; 13's 65,536 all) Illegal function call. Guards a
// program's PEEK and POKE of the picture meeting the wrong pixel. T3's oo1_modes_def_seg_page and
// screen_13_def_seg_page, and 7e3's CGA page.
TEST(def_seg_reaches_the_graphics_pages)
{
    Gfx m;
    REQUIRE(m.start() > 0);
    m.enter("KEY OFF:SCREEN 1:DEF SEG=&HB800:POKE 0,&HE4:POKE &H2000+81,&HC0:PSET (319,199),2:POKE &H1F40,77:"
            "LOCATE 5,1:PRINT PEEK(&H3F3F);PEEK(&H1F40);PEEK(0)",
            2000);
    {
        const Pic p(m);
        CHECK(p.at(0, 0) == 3);
        CHECK(p.at(1, 0) == 2);
        CHECK(p.at(2, 0) == 1);
        CHECK(p.at(3, 0) == 0);
        CHECK(p.at(4, 3) == 3); // the odd rows' byte 81: row 3's x 4-7
    }
    CHECK(m.line(4) == " 2  77  228");
    m.enter("CLS:A=PEEK(&H4000)", 600);
    CHECK(m.until_row("Illegal function call", 500) >= 0);
    m.enter("SCREEN 2:CLS:POKE 80,&H81:LOCATE 5,1:PSET (639,199):PRINT PEEK(&H3F3F);PEEK(&H1F40)", 2000);
    {
        const Pic p(m);
        CHECK(p.at(0, 2) == 1);
        CHECK(p.at(7, 2) == 1);
        CHECK(p.at(1, 2) == 0);
    }
    CHECK(m.line(4) == " 1  77"); // the gap's byte kept across the change of mode
    auto lin = [&](uint32_t k) {
        const std::vector<uint8_t> b = m.surf(m.l0w(DpVideo::MAP), k, 1);
        return b.empty() ? -1 : int{b[0]};
    };
    m.enter("SCREEN 10:DEF SEG=&H8000:POKE 0,7:POKE 61439,200:PSET (1,0),9:LOCATE 5,1:PRINT PEEK(1);PEEK(61439)", 2000);
    CHECK(lin(0) == 7);
    CHECK(lin(61439) == 200);
    CHECK(m.line(4) == " 9  200");
    m.enter("CLS:POKE 61440,1", 600);
    CHECK(m.until_row("Illegal function call", 500) >= 0);
    m.enter("SCREEN 12:POKE 0,&HFF:POKE 38399,&H81:PSET (8,0):LOCATE 5,1:PRINT PEEK(1);PEEK(38399)", 2000);
    CHECK(lin(0) == 0xFF);
    CHECK(lin(38399) == 0x81);
    CHECK(m.line(4) == " 128  129");
    m.enter("CLS:A=PEEK(38400)", 600);
    CHECK(m.until_row("Illegal function call", 500) >= 0);
    m.enter("SCREEN 13:POKE 640,33:POKE 65535,200:PSET (1,0),77:LOCATE 5,1:PRINT PEEK(1);POINT(0,1);POINT(255,102)", 3000);
    CHECK(lin(640) == 33);
    CHECK(lin(65535) == 200);
    CHECK(m.line(4) == " 77  33  200");
}

// BSAVE and BLOAD of the workspace (segment 0: GW4's leftover from GW2, the .816 build's never run): an integer
// array BSAVEd by VARPTR (200 bytes: the file 207, its last record part filled) to GW: and BLOADed back after it is
// cleared, at the file's own offset and at another array's (BLOAD's offset), every element back and the element past
// the run untouched (BLOAD writes no byte past the header's length); BRUN-less, DEF SEG alone. And segments the 2.x
// map has no page for (&H9000) Illegal function call. Guards a program's saved data not coming back, or a BLOAD
// writing past its run. 1.x's file cases (test_gwbasic_files), for the .816 build.
TEST(bsave_and_bload_round_trip_the_workspace)
{
    Gfx m(true);
    REQUIRE(m.start() > 0);
    m.enter("NEW", 200);
    for (const std::string l : {"10 DEFINT A-Z:DIM A(99),B(120):FOR I=0 TO 99:A(I)=I*7-300:NEXT:B(100)=-1",
                                "20 DEF SEG:BSAVE \"GW:ARR.BIN\",VARPTR(A(0)),200",
                                "30 FOR I=0 TO 99:A(I)=0:NEXT:BLOAD \"GW:ARR.BIN\"",
                                "40 BLOAD \"GW:ARR.BIN\",VARPTR(B(0))",
                                "50 N=0:FOR I=0 TO 99:IF A(I)<>I*7-300 OR B(I)<>A(I) THEN N=N+1",
                                "60 NEXT:PRINT \"BAD\";N;A(99);B(99);B(100);\"END\""})
        m.enter(l, 100);
    m.enter("CLS:RUN", 300);
    const int at = m.until_row("END", 20000); // (the line whole: "BAD" alone may be on the screen before the rest)
    CHECK(at >= 0);
    if (at >= 0)
    {
        const std::string got = m.line(static_cast<unsigned>(at));
        if (got != "BAD 0  393  393 -1 END")
            std::printf("  the line: '%s'\n", got.c_str());
        CHECK(got == "BAD 0  393  393 -1 END");
    }
    m.enter("CLS:DEF SEG=&H9000:BSAVE \"GW:X\",0,10", 1000);
    CHECK(m.until_row("Illegal function call", 1000) >= 0);
}

// BSAVE and BLOAD of the screen's pages (GW4's leftover from GW3; 1.x's 7d3 and 7e3): SCREEN 0's active page
// (&HB800, 4,000 bytes: the cells and attributes) saved, the screen cleared, loaded back: the text as it was. SCREEN
// 1's CGA page (&H4000 bytes, the gaps' bytes with it) saved and loaded after CLS: the pixels and the gap's POKE back;
// past &H4000 Illegal function call. SCREEN 13's page, the whole 65,535 bytes reached, saved and loaded after CLS:
// every byte as it was, the text over the picture not in it; a 10-byte file BLOADed over a picture changes only its
// 10 bytes. Guards a BSAVEd picture that doesn't BLOAD back. T3's oo1_modes_def_seg_page's and
// screen_13_def_seg_page's BSAVE and BLOAD, and 7d3's.
TEST(bsave_and_bload_the_screen_pages)
{
    Gfx m(true);
    REQUIRE(m.start() > 0);
    // Each line ends by printing its tag ("D 1" from PRINT "D";1, which the line's echo doesn't hold), waited for: a
    // file's records go to the card one by one, seconds a page.
    auto run = [&](const std::string &line, int tag, unsigned limit_ms = 60000) {
        m.enter(line + ":PRINT \"D\";" + std::to_string(tag), 10);
        return m.until_row("D " + std::to_string(tag), limit_ms) >= 0;
    };
    REQUIRE(run("KEY OFF:CLS:COLOR 14,1:PRINT \"SAVED TEXT\":COLOR 7,0:DEF SEG=&HB800:BSAVE \"GW:T.SCR\",0,4000:CLS",
                1));
    REQUIRE(run("CLS:BLOAD \"GW:T.SCR\":LOCATE 5,1", 2));
    CHECK(m.line(0) == "SAVED TEXT");
    CHECK(m.attr(0, 0) == 0x1E);
    REQUIRE(run("SCREEN 1:CLS:LINE (0,0)-(319,199),3:CIRCLE (160,100),50,2:POKE &H1F41,99:BSAVE \"GW:C.PIC\",0,&H4000",
                3));
    const std::vector<int> c1 = Pic(m).snap(320, 200);
    REQUIRE(run("CLS:POKE &H1F41,0:BLOAD \"GW:C.PIC\",0:LOCATE 2,1:PRINT PEEK(&H1F41)", 4));
    CHECK(Pic(m).snap(320, 200) == c1);
    CHECK(m.line(1) == " 99");
    m.enter("CLS:BSAVE \"GW:X\",&H3FFF,2", 10);
    CHECK(m.until_row("Illegal function call", 4000) >= 0);
    REQUIRE(run("SCREEN 13:FOR I=0 TO 101:LINE (0,I)-(639,I),I+1:NEXT:CIRCLE (320,50),30,250:LOCATE 2,1:"
                "PRINT CHR$(84)+\"XQ\":DEF SEG=&H8000:BSAVE \"GW:P13\",0,&HFFFF:LOCATE 20,1",
                5, 300000));
    auto page = [&] { return m.surf(m.l0w(DpVideo::MAP), 0, 65535); };
    const std::vector<uint8_t> pic = page();
    REQUIRE(pic.size() == 65535u);
    CHECK(pic[5 * 640 + 7] == 6);
    REQUIRE(run("CLS:BLOAD \"GW:P13\",0:LOCATE 20,1", 6, 300000));
    CHECK(page() == pic);
    CHECK(m.last_row("TXQ") == -1);
    REQUIRE(run("CLS:PSET (0,0),9:PSET (20,0),9:BSAVE \"GW:S13\",0,10:CLS:LINE (0,0)-(639,0),5:BLOAD \"GW:S13\",0:"
                "LOCATE 20,1",
                7));
    const std::vector<uint8_t> row = m.surf(m.l0w(DpVideo::MAP), 0, 21);
    REQUIRE(row.size() == 21u);
    CHECK(row[0] == 9);
    CHECK(row[1] == 0);
    CHECK(row[9] == 0);
    CHECK(row[10] == 5);
    CHECK(row[20] == 5);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
