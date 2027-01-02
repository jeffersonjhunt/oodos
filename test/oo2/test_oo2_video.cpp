/**
 * @file test_oo2_video.cpp
 * @brief OODOS 2.x's S12b on the emulator (hw/future/s12b-video.md): the kernel's own start of the video card (its
 * font, its palette, its text surface, from FREEALL), and group $10, the video calls, from C: what a program draws is
 * checked on the card's frames, and the console's screen comes back however the program ends.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * VIDT.816 (progs/vidt.c) is on progcard.img's /System/Commands, run from the shell by name. Each step it says on
 * COM1 ("vidt: ...", the console being COM1's alone while it holds the display), then waits for a key while the test
 * looks at the frame. A frame is the card's last finished one, 640 x 480 pixels, each R, G, B and A bytes; a state
 * shows in a frame drawn after the vertical blank that latches it, so the test lets a few frames pass first.
 *
 * (S12e) A read error part way through VID_FLOAD: one of the file's sectors failed on the card by the test API's
 * fault_sd_read(unit, lba) (0.12.0).
 *
 * (2.14, oodos issue 192) VSF_BANK and bitmap 256's WIDE boot kit oo2/0.15 (OODOS_OO2_KIT_15), whose video card has
 * firmware 1.1; the rest, and VSF_BANK refused on firmware 1.0, the kit the others boot.
 *
 * (2.14, oodos issue 198) VID_WRITE and VID_READ, a rectangle between the program's memory and a surface by DMA: VIDT
 * rect checks it through the aperture, and the test the card's memory (the test API's dp_read); VIDT rtime's frame
 * times are a measurement, printed with OODOS_MEASURE=1.
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "os.h"

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string FONT = OODOS_FONT;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr uint8_t PAUSE = 0x48;               // the USB keyboard's Pause/Break
    constexpr uint16_t K_H_FONT = 0x200, K_H_TEXT = 0x42; // (2.9: the font manager's FNT_BUILTIN)
    constexpr unsigned W = 640;
    // vidt.c's places and colours.
    constexpr unsigned RECT_X = 100, RECT_Y = 50, RECT_W = 64, ROW = 300, SCROLL = 100, SPR_X = 300, SPR_Y = 200;
    constexpr uint16_t RED = 0x0F00, GREEN = 0x00F0, BLUE = 0x000F, YELLOW = 0x0FF0, MAGENTA = 0x0F0F;

    /// A $0RGB colour as a frame's pixel: each 4 bits times 17, R in the low byte, A all ones.
    uint32_t rgba(uint16_t c)
    {
        const uint32_t r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
        return 0xFF000000u | (b * 17) << 16 | (g * 17) << 8 | r * 17;
    }

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }

    /// The kit booted from progcard.img to the shell's prompt.
    struct Apps : Boot
    {
        /// (2.13, oodos#95) VIDT on the main screen's terminal, whose display it is: typed on the USB keyboard, what
        /// it says read from the terminal's cells (written there while it holds the display too).
        /// (2.14) Or on another kit, `kit`: oo2/0.15's, its video card's firmware 1.1 (WIDE256 and BANK).
        explicit Apps(const std::string &kit = KIT) : Boot(card_media(PROGCARD), kit)
        {
            REQUIRE(prompt(*this));
            main_screen = screen_log = true;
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
        /// A few frames on, so the frame shows what the last vertical blank latched.
        void frames()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
        }
        /// The pixel at (x, y) of the last frame is `c`.
        bool pixel(unsigned x, unsigned y, uint16_t c) const
        {
            const uint32_t *f = rig.session().video_frame();
            REQUIRE(f != nullptr);
            const uint32_t got = f[y * W + x];
            if (got != rgba(c))
                std::printf("  pixel (%u, %u) is %08X, not %08X ($%04X)\n", x, y, got, rgba(c), c);
            return got == rgba(c);
        }
        /// A key typed (the USB keyboard's: the program's terminal's), and `next` waited for.
        void key_then(const std::string &next)
        {
            REQUIRE(rig.type_usb("X"));
            REQUIRE(until(next));
        }
        /// The console's screen as the kernel left it at boot: its registers (layer 0 the text over the font, the
        /// display and layer 0 on, nothing else), the kernel's handles alone, and the prompt on it.
        void console_back()
        {
            frames();
            ooe::emu::DpCard &c = card();
            CHECK(c.handles() == kernel_handles);
            CHECK(c.peek(0x00) == 0x03); // CTRL: the display and layer 0
            CHECK((c.peek(0x11) | c.peek(0x12) << 8) == K_H_TEXT);
            CHECK((c.peek(0x13) | c.peek(0x14) << 8) == K_H_FONT);
            CHECK(c.peek(0x10) == 0); // TEXT80
            CHECK(rig.screen_text().find(PROMPT) != std::string::npos);
        }
    };

    std::vector<std::string> lines_of(const std::string &s)
    {
        std::vector<std::string> v;
        size_t at = 0;
        for (size_t nl; (nl = s.find('\n', at)) != std::string::npos; at = nl + 1)
            v.push_back(s.substr(at, nl - at));
        v.push_back(s.substr(at));
        return v;
    }
} // namespace

// ---- the kernel's own start of the card ----------------------------------------------------------------------------

TEST(the_kernel_starts_the_card_from_freeall_with_its_own_font)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    CHECK(m.kernel().find("video: ") == std::string::npos);
    ooe::emu::DpCard *c = m.rig.dp_card(VIDEO_MODULE);
    REQUIRE(c != nullptr);
    // The ROM's handles (1-3) gone, FREEALL's work; the kernel's font the one its build chose.
    for (uint16_t h = 1; h <= 3; ++h)
        CHECK(c->handle(h) == nullptr);
    const std::vector<uint8_t> font = read_file(FONT);
    REQUIRE(font.size() == 4096);
    CHECK(c->handle_read(K_H_FONT, 0, font.size()) == font);
    // (The screen drawn in that font: the next case, every character of it.)
}

// Every one of code page 437's 256 characters is drawn from the kernel's font: each code put in a cell of the banner's
// row on the console's text surface (light grey on black), and its 8 x 16 pixels on the frame the font's glyph for it,
// as the build's font file (tools/oo2font.py's, from its BDF) has it. Guards a glyph lost or misplaced on its way to
// the screen: a font cut short, codes shifted, a row out of place.
TEST(every_code_page_437_character_is_drawn_from_the_kernels_font)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    ooe::emu::DpCard *c = m.rig.dp_card(VIDEO_MODULE);
    REQUIRE(c != nullptr);
    const std::vector<uint8_t> font = read_file(FONT);
    REQUIRE(font.size() == 4096);

    // The banner's row: on the screen (the frame's row), and on the text surface (80 cells of character and colour).
    const std::vector<std::string> rows = lines_of(m.rig.screen_text());
    size_t row = rows.size();
    for (size_t i = 0; i < rows.size() && row == rows.size(); ++i)
        if (rows[i].rfind("OODOS ", 0) == 0)
            row = i;
    REQUIRE(row < rows.size());
    constexpr unsigned COLS = 80, CELLS_ROWS = 30, ROW_BYTES = COLS * 2;
    const std::vector<uint8_t> text = c->handle_read(K_H_TEXT, 0, ROW_BYTES * CELLS_ROWS);
    REQUIRE(text.size() == ROW_BYTES * CELLS_ROWS);
    unsigned at = CELLS_ROWS;
    for (unsigned r = 0; r < CELLS_ROWS && at == CELLS_ROWS; ++r)
    {
        std::string s;
        for (unsigned x = 0; x < COLS; ++x)
            s += static_cast<char>(text[r * ROW_BYTES + x * 2]);
        if (s.rfind(rows[row].substr(0, 20), 0) == 0)
            at = r;
    }
    REQUIRE(at < CELLS_ROWS);

    // 64 codes at a time in the row's first 64 cells, each drawn and checked pixel by pixel.
    unsigned wrong = 0;
    for (unsigned first = 0; first < 256; first += 64)
    {
        std::vector<uint8_t> cells;
        for (unsigned k = 0; k < 64; ++k)
        {
            cells.push_back(static_cast<uint8_t>(first + k));
            cells.push_back(0x07);
        }
        REQUIRE(c->handle_write(K_H_TEXT, at * ROW_BYTES, cells));
        // (oodos#207) Frames on until the cells written are in one: a few vertical blanks, not a time.
        for (const uint64_t f0 = m.rig.session().video_frames(); m.rig.session().video_frames() < f0 + 3;)
            m.rig.run_for(ms(5));
        const uint32_t *f = m.rig.session().video_frame();
        REQUIRE(f != nullptr);
        for (unsigned k = 0; k < 64; ++k)
        {
            const unsigned code = first + k;
            unsigned bad = 0;
            for (unsigned y = 0; y < 16; ++y)
                for (unsigned x = 0; x < 8; ++x)
                {
                    const bool on = font[code * 16 + y] & (0x80 >> x);
                    bad += f[(row * 16 + y) * W + k * 8 + x] != rgba(on ? 0x0AAA : 0x0000);
                }
            if (bad)
                std::printf("  code %u: %u pixels differ from the font's glyph\n", code, bad);
            wrong += bad != 0;
        }
    }
    CHECK(wrong == 0);
}

// ---- drawing --------------------------------------------------------------------------------------------------------

TEST(a_program_draws_a_fill_a_palette_change_the_aperture_a_scroll_and_a_sprite)
{
    Apps m;
    command(m, "VIDT draw");
    REQUIRE(m.until("vidt: filled\r\n"));
    m.frames();
    // Its surface on layer 0, filled with entry 1 (red), its rectangle entry 2 (green); the screen text gone (no
    // text layer on), and the program's three handles with the kernel's (its surface, its palette, its sprites).
    CHECK(m.pixel(10, 10, RED));
    CHECK(m.pixel(RECT_X + 5, RECT_Y + 5, GREEN));
    CHECK(m.pixel(RECT_X + RECT_W + 5, RECT_Y + 5, RED));
    CHECK(m.rig.screen_text().find("VIDT draw") == std::string::npos);
    CHECK(m.card().handles() == m.kernel_handles + 3);
    CHECK(m.out.find("palget differs") == std::string::npos);

    m.key_then("vidt: palette\r\n");
    m.frames();
    CHECK(m.pixel(10, 10, MAGENTA)); // entry 1 changed: every pixel of it
    CHECK(m.pixel(RECT_X + 5, RECT_Y + 5, GREEN));

    m.key_then("vidt: aperture\r\n");
    m.frames();
    CHECK(m.pixel(0, ROW, BLUE)); // the row written through the aperture, entry 3
    CHECK(m.pixel(W - 1, ROW, BLUE));
    CHECK(m.pixel(10, ROW + 1, MAGENTA));

    m.key_then("vidt: scrolled\r\n");
    m.frames();
    CHECK(m.pixel(RECT_X - SCROLL + 5, RECT_Y + 5, GREEN)); // the rectangle SCROLL to the left
    CHECK(m.pixel(RECT_X + 5, RECT_Y + 5, MAGENTA));

    m.key_then("vidt: sprite\r\n");
    m.frames();
    CHECK(m.pixel(SPR_X + 3, SPR_Y + 3, YELLOW)); // 16 x 16 at full resolution, entry 4
    CHECK(m.pixel(SPR_X + 15, SPR_Y + 15, YELLOW));
    CHECK(m.pixel(SPR_X + 16, SPR_Y + 3, MAGENTA));

    m.key_then("vidt: closed\r\n");
    REQUIRE(prompt(m));
    m.console_back();
    // (2.13, oodos#95) The lines it said while it held the display were kept in the terminal's cells (to 2.12 they
    // went to COM1 alone): the screen has them, with what came before and after.
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("VIDT draw") != std::string::npos);
    CHECK(screen.find("vidt: filled") != std::string::npos);
    CHECK(m.com1.find("vidt:") == std::string::npos); // and COM1, a terminal of its own, none of them
    CHECK(m.out.find("VIDT: exit code") == std::string::npos); // 0: nothing said
}

// (2.12, oodos issue 92) The done-when of video modes: a program lists the card's modes, opens the display at 800 x 600,
// draws, changes to 640 x 480 and closes, and the console comes back as it was, in its own mode.
TEST(a_program_lists_the_modes_draws_at_800x600_changes_to_640x480_and_the_console_comes_back)
{
    Apps m;
    command(m, "VIDT modes");
    REQUIRE(m.until("vidt: big\r\n"));
    REQUIRE(settle(m)); // ((oodos#207) VIDT waiting for its key: then the screen read)
    const std::string before = console_text(m.rig); // ((2.13) the terminal's cells, the display held)
    CHECK(has(m.out, "vidt: mode 0 640x480")); // entry 0, the card's default; the others in the card's order
    const size_t big = m.out.find(" 800x600\r\n");
    REQUIRE(big != std::string::npos);
    const size_t line = m.out.rfind("vidt: mode ", big);
    REQUIRE(line != std::string::npos);
    const std::string index = m.out.substr(line + 11, big - line - 11);
    CHECK(has(m.out, "vidt: shown " + index)); // VID_MODE's VSM_CURRENT: the mode VID_OPEN took
    m.frames();
    auto at = [&](unsigned x, unsigned y, uint16_t c) {
        const unsigned w = m.rig.session().video_width();
        const uint32_t *f = m.rig.session().video_frame();
        REQUIRE(f != nullptr);
        if (f[y * w + x] != rgba(c))
            std::printf("  pixel (%u, %u) is %08X, not %08X ($%04X)\n", x, y, f[y * w + x], rgba(c), c);
        return f[y * w + x] == rgba(c);
    };
    CHECK(m.rig.session().video_width() == 800);
    CHECK(m.rig.session().video_height() == 600);
    CHECK(at(10, 10, RED));
    CHECK(at(800 - RECT_W + 2, 600 - 2, GREEN)); // past 640 x 480: drawn at 800 x 600

    m.key_then("vidt: small\r\n");
    CHECK(has(m.out, "vidt: was " + index)); // VID_SCREEN's A: the mode before
    m.frames();
    CHECK(m.rig.session().video_width() == 640);
    CHECK(m.rig.session().video_height() == 480);
    CHECK(at(10, 10, RED));
    CHECK(at(640 - RECT_W + 2, 480 - 2, BLUE));

    m.key_then("vidt: closed\r\n");
    REQUIRE(prompt(m));
    m.console_back();
    REQUIRE(settle(m)); // ((oodos#207) then the card read)
    CHECK((m.card().peek(0x46) | m.card().peek(0x47) << 8) == 0); // SCREEN: the console's entry 0
    CHECK(m.rig.session().video_width() == 640);
    CHECK(m.rig.session().video_height() == 480);
    // The screen as it was, with the command line and the prompt after it.
    const std::string screen = m.rig.screen_text();
    CHECK(screen.find("VIDT modes") != std::string::npos);
    CHECK(screen.find("vidt: big") != std::string::npos); // ((2.13) kept in the cells while it held the display)
    const std::string first = lines_of(before).front();
    CHECK(screen.find(first) != std::string::npos);
    CHECK(m.out.find("VIDT: exit code") == std::string::npos); // 0: nothing said
}

// ---- the rules ------------------------------------------------------------------------------------------------------

TEST(the_display_is_exclusive_and_the_calls_refuse_what_they_should)
{
    Apps m;
    command(m, "VIDT checks");
    REQUIRE(m.until("vidt: checks done\r\n", 30000));
    const std::string &o = m.out;
    CHECK(has(o, "vidt: flags " + std::to_string(VIF_CARD)));
    CHECK(has(o, "vidt: before alloc " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: before close " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: second open " + std::to_string(E_BUSY)));      // the holder's own second open too
    CHECK(has(o, "vidt: open flags " + std::to_string(VIF_CARD | VIF_OPEN)));
    CHECK(has(o, "vidt: child open " + std::to_string(E_BUSY)));       // another program, while it is held
    CHECK(has(o, "vidt: child alloc " + std::to_string(E_BUSY)));      // a call on the display another holds
    CHECK(has(o, "vidt: child code 7"));
    CHECK(has(o, "vidt: palette past 256 " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: palette none " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: free not mine " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: free not a surface " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: layer 2 " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: layer kernel's " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: map plain 0"));                                // the card moves it where the aperture reaches
    CHECK(has(o, "vidt: draw unknown " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: fill short " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: fill 0"));
    CHECK(has(o, "vidt: free again " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: closed alloc " + std::to_string(E_NOTFOUND)));
    REQUIRE(prompt(m));
    m.console_back();
}

// ---- (2.14, oodos issue 192) VSF_BANK, and DOOM's screen on bitmap 256's WIDE ------------------------------------------

namespace
{
    const std::string KIT_15 = OODOS_OO2_KIT_15;

    /// "vidt: WHAT BANK LOW"'s numbers: the aperture address VIDT said, its bank and its low 16 bits.
    bool said_at(const std::string &o, const std::string &what, unsigned &bank, unsigned &low)
    {
        const std::string key = "vidt: " + what + " ";
        const size_t at = o.find(key);
        if (at == std::string::npos)
        {
            std::printf("  no \"%s\" in:\n%s\n", key.c_str(), o.c_str());
            return false;
        }
        size_t used = 0;
        bank = static_cast<unsigned>(std::stoul(o.substr(at + key.size()), &used));
        low = static_cast<unsigned>(std::stoul(o.substr(at + key.size() + used + 1)));
        return true;
    }
} // namespace

TEST(a_bank_surface_starts_at_a_bank_stays_in_it_and_with_no_bank_free_is_refused)
{
    REQUIRE(std::filesystem::exists(KIT_15 + "/MANIFEST"));
    Apps m(KIT_15);
    command(m, "VIDT bank");
    REQUIRE(m.until("vidt: bank written\r\n"));
    const std::string &o = m.out;
    CHECK(has(o, "vidt: bank alloc 0"));
    CHECK(has(o, "vidt: bank pitch 320")); // the pitch promised: 320 x 8 bits, never padded
    unsigned bank = 0, low = 1;
    REQUIRE(said_at(o, "bank at", bank, low));
    CHECK(bank >= 0xF0);
    CHECK(bank <= 0xF7);
    CHECK(low == 0); // at a bank's start: its 64,000 bytes in that bank
    // Its first and last bytes, stored by a pointer's own sums from the address VID_MAP gave, are the surface's own.
    const size_t sat = o.find("vidt: bank surface ");
    REQUIRE(sat != std::string::npos);
    const uint16_t s = static_cast<uint16_t>(std::stoul(o.substr(sat + 19)));
    CHECK(m.card().handle_read(s, 0, 1) == std::vector<uint8_t>{0x5A});
    CHECK(m.card().handle_read(s, 63999, 1) == std::vector<uint8_t>{0xA5});
    m.key_then("vidt: closed\r\n");
    REQUIRE(said_at(o, "bank again", bank, low)); // mapped again after an unmap: still at a bank's start
    CHECK(low == 0);
    CHECK(o.find("vidt: bank misplaced") == std::string::npos);
    CHECK(has(o, "vidt: bank full " + std::to_string(E_APERTURE))); // no bank's start free: refused, not placed
    CHECK(has(o, "vidt: bank plain 0")); // though a plain surface still finds room
    REQUIRE(prompt(m));
    m.console_back();
}

TEST(a_bank_surface_on_a_card_without_bank_is_unsupported)
{
    const std::string kit_14 = OODOS_OO2_KIT_14; // (oodos issue 314) its video card's firmware 1.0, with no VSF_BANK
    REQUIRE(std::filesystem::exists(kit_14 + "/MANIFEST"));
    Apps m(kit_14);
    command(m, "VIDT bank");
    REQUIRE(m.until("vidt: closed\r\n"));
    CHECK(has(m.out, "vidt: bank alloc " + std::to_string(E_UNSUPP)));
    REQUIRE(prompt(m));
    m.console_back();
}

TEST(doom_s_screen_a_320_by_240_bank_surface_on_a_wide_bitmap_256_fills_the_screen)
{
    REQUIRE(std::filesystem::exists(KIT_15 + "/MANIFEST"));
    Apps m(KIT_15);
    command(m, "VIDT wide");
    REQUIRE(m.until("vidt: wide\r\n"));
    const std::string &o = m.out;
    CHECK(has(o, "vidt: wide features " + std::to_string(VFE_WIDE256 | VFE_BANK)));
    CHECK(has(o, "vidt: wide pitch 320")); // rows exactly 320 bytes apart
    unsigned bank = 0, low = 1;
    REQUIRE(said_at(o, "wide at", bank, low));
    CHECK(low == 0);
    m.frames();
    // Each of the surface's pixels is 2 x 2 of the screen's, across all 640: x 0 at 0-1, 160 at 320-321, 319 at
    // 638-639; the rows written (0-199) and those not (200-239, the fill's 4).
    for (unsigned y : {0u, 200u, 398u})
    {
        CHECK(m.pixel(0, y, RED));
        CHECK(m.pixel(1, y + 1, RED));
        CHECK(m.pixel(2, y, YELLOW));
        CHECK(m.pixel(318, y, YELLOW));
        CHECK(m.pixel(320, y, GREEN));
        CHECK(m.pixel(321, y + 1, GREEN));
        CHECK(m.pixel(322, y, YELLOW));
        CHECK(m.pixel(637, y, YELLOW));
        CHECK(m.pixel(638, y, BLUE));
        CHECK(m.pixel(639, y + 1, BLUE));
    }
    CHECK(m.pixel(0, 400, YELLOW));
    CHECK(m.pixel(639, 479, YELLOW));
    m.key_then("vidt: closed\r\n");
    REQUIRE(prompt(m));
    m.console_back();
}

// ---- (2.14, oodos issue 198) rectangles between a program's memory and a surface, by DMA -------------------------

TEST(a_rectangle_moves_between_the_programs_memory_and_a_surface_by_dma_and_the_refusals_are_said)
{
    Apps m;
    command(m, "VIDT rect");
    REQUIRE(m.until("vidt: rect done\r\n"));
    const std::string &o = m.out;
    CHECK(has(o, "vidt: rect write 0"));
    CHECK(has(o, "vidt: rect aperture same")); // what VID_WRITE moved, as the program sees it through the aperture
    // ... and as the card holds it: the pattern's rows at (100, 50), 640 bytes apart.
    const size_t at = o.find("vidt: rect surface ");
    REQUIRE(at != std::string::npos);
    const auto surface = static_cast<uint16_t>(std::stoul(o.substr(at + 19)));
    unsigned bad = 0;
    for (unsigned r = 0; r < 32; r++)
    {
        const std::vector<uint8_t> row = m.rig.dp_read(VIDEO_MODULE, surface, (RECT_Y + r) * W + RECT_X, 64);
        REQUIRE(row.size() == 64);
        for (unsigned c = 0; c < 64; c++)
            bad += row[c] != static_cast<uint8_t>(r * 37 + c * 5 + 1);
    }
    CHECK(bad == 0);
    CHECK(has(o, "vidt: rect read 0"));
    CHECK(has(o, "vidt: rect read same")); // what VID_READ moved into memory is what the aperture shows
    CHECK(has(o, "vidt: rect edge 0"));    // the surface's bottom right corner, written and read back
    CHECK(has(o, "vidt: rect edge read 0"));
    CHECK(has(o, "vidt: rect edge same 1"));
    CHECK(has(o, "vidt: rect past " + std::to_string(E_BADARG)));  // a column past the right edge
    CHECK(has(o, "vidt: rect below " + std::to_string(E_BADARG))); // a row past the bottom
    CHECK(has(o, "vidt: rect empty " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: rect not mine " + std::to_string(E_BADARG))); // the kernel's bank: never written
    CHECK(has(o, "vidt: rect aperture end " + std::to_string(E_BADARG)));
    m.key_then("vidt: closed\r\n");
    REQUIRE(prompt(m));
    m.console_back();
}

// The cycles to write a 320 x 200 I8 frame from a program's memory by VID_WRITE, and through the aperture by a C
// loop of word stores: a measurement (OODOS_MEASURE=1), the figure DOOM's port and OOGS need.
MEASURE(a_320_by_200_frame_by_vid_write_and_by_aperture_stores_measured)
{
    REQUIRE(std::filesystem::exists(KIT_15 + "/MANIFEST"));
    Apps m(KIT_15);
    command(m, "VIDT rtime");
    REQUIRE(m.until("vidt: closed\r\n"));
    for (const char *how : {"dma", "cpu"})
    {
        const std::string key = std::string("vidt: rtime ") + how + " ";
        const size_t at = m.out.find(key);
        REQUIRE(at != std::string::npos);
        size_t used = 0;
        const unsigned long n = std::stoul(m.out.substr(at + key.size()), &used);
        const unsigned long ms_total = std::stoul(m.out.substr(at + key.size() + used + 4));
        const double per = static_cast<double>(ms_total) / static_cast<double>(n);
        std::printf("  a 320 x 200 I8 frame by %s: %lu frames in %lu ms, %.2f ms a frame, about %.0f cycles at %u Hz\n",
                    how, n, ms_total, per, per * m.rig.cpu_hz() / 1000.0, static_cast<unsigned>(m.rig.cpu_hz()));
    }
    REQUIRE(prompt(m));
}

// ---- the console back, however the program ends --------------------------------------------------------------------

TEST(a_program_that_ends_without_closing_gives_the_screen_back_and_its_surfaces_are_freed)
{
    Apps m;
    command(m, "VIDT exit");
    REQUIRE(m.until("vidt: held "));
    m.frames();
    CHECK(m.pixel(10, 10, RED));
    CHECK(m.card().handles() == m.kernel_handles + 3);
    m.key_then("VIDT: exit code 5\r\n");
    REQUIRE(prompt(m));
    m.console_back();
    CHECK(m.card().handle(VID_SURF_FIRST) == nullptr);
}

TEST(a_program_that_faults_holding_the_display_gives_it_back)
{
    Apps m;
    command(m, "VIDT fault");
    REQUIRE(m.until("vidt: held "));
    m.frames();
    CHECK(m.pixel(10, 10, RED));
    m.key_then("VIDT: ended by a fault (BRK or COP)\r\n");
    REQUIRE(prompt(m));
    m.console_back();
}

TEST(break_in_a_program_holding_the_display_gives_it_back)
{
    Apps m;
    command(m, "VIDT spin");
    REQUIRE(m.until("vidt: held "));
    m.frames();
    CHECK(m.pixel(10, 10, RED));
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("VIDT: ended by Break\r\n", 10000));
    REQUIRE(prompt(m));
    m.console_back();
}

// ---- (S12e) a surface loaded from a file ---------------------------------------------------------------------------

TEST(a_surface_is_filled_from_a_file_and_the_refusals_are_said)
{
    Apps m;
    command(m, "VIDT fload");
    REQUIRE(m.until("vidt: bands\r\n", 120000));
    m.frames();
    CHECK(m.pixel(10, 10, RED)); // BANDS.BIN: entries 1-4, 120 rows each
    CHECK(m.pixel(600, 130, GREEN));
    CHECK(m.pixel(320, 250, BLUE));
    CHECK(m.pixel(10, 479, YELLOW));
    const std::string &o = m.out;
    const size_t at = o.find("vidt: surface ");
    REQUIRE(at != std::string::npos);
    const uint16_t s = static_cast<uint16_t>(std::stoul(o.substr(at + 14)));
    const std::vector<uint8_t> got = m.card().handle_read(s, 0, W * 480);
    std::vector<uint8_t> want(W * 480);
    for (size_t i = 0; i < want.size(); ++i)
        want[i] = static_cast<uint8_t>(1 + i / (W * 120));
    CHECK(got == want);
    m.key_then("vidt: fload done\r\n");
    REQUIRE(prompt(m));
    CHECK(has(o, "vidt: loaded kb 300"));
    CHECK(has(o, "vidt: past the file " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: not a surface " + std::to_string(E_NOTFOUND)));
    CHECK(has(o, "vidt: past the surface " + std::to_string(E_BADARG)));
    CHECK(has(o, "vidt: not open " + std::to_string(E_NOTFOUND)));
    m.console_back();
}

TEST(a_read_error_part_way_through_a_surface_load_returns_it_stops_the_channel_and_a_good_load_follows)
{
    // The test API 0.12.0's fault_sd_read(unit, lba): RDERR.BIN's sector at 41 KB (in its eleventh 4 KB piece)
    // fails on the card. VIDT wrote the file, then unmounted LW: and mounted it again, so the sector isn't cached:
    // the load reads it from the card. VID_FLOAD returns the file group's E_IO with DMA channel 1 stopped, the
    // surface holding the ten pieces that came and its fill after them, and the card no handle more; GOOD.BIN loaded
    // afterwards is seen.
    Apps m;
    command(m, "VIDT rderr");
    REQUIRE(m.until("vidt: rderr ready\r\n", 120000));
    const auto rderr = [](uint32_t i) { return static_cast<uint8_t>(i ^ (i >> 8)); };
    constexpr uint32_t AT = 41 * 1024, CAME = 40 * 1024, FILE = 65536;
    std::vector<uint8_t> sector(512);
    for (uint32_t i = 0; i < 512; ++i)
        sector[i] = rderr(AT + i);
    const auto [unit, lba] = unit_sector_of(m.rig, sector);
    const unsigned handles = m.card().handles(); // the kernel's and the surface
    const auto fault = m.rig.fault_sd_read(unit, lba);
    REQUIRE(fault != 0);
    m.key_then("vidt: rderr failed\r\n");
    CHECK(!dma_enabled(m.rig, 1));
    CHECK(m.card().handles() == handles);
    const std::string &o = m.out;
    const size_t at = o.find("vidt: surface ");
    REQUIRE(at != std::string::npos);
    const uint16_t s = static_cast<uint16_t>(std::stoul(o.substr(at + 14)));
    const std::vector<uint8_t> got = m.card().handle_read(s, 0, FILE);
    size_t wrong = 0;
    for (uint32_t i = 0; i < FILE; ++i)
        wrong += got[i] != (i < CAME ? rderr(i) : 1); // the pieces before the bad one; then the fill, untouched
    CHECK(wrong == 0);
    m.key_then("vidt: rderr good\r\n");
    m.frames();
    CHECK(m.pixel(10, 10, GREEN)); // GOOD.BIN: a band of entry 2
    CHECK(m.pixel(600, 119, GREEN));
    CHECK(m.pixel(10, 120, RED)); // the fill below it
    m.key_then("vidt: rderr done\r\n");
    REQUIRE(prompt(m));
    CHECK(has(o, "vidt: rderr load " + std::to_string(E_IO)));
    CHECK(has(o, "vidt: rderr after 0"));
    const size_t p = o.find("vidt: rderr position kb ");
    REQUIRE(p != std::string::npos);
    const unsigned kb = static_cast<unsigned>(std::stoul(o.substr(p + 24))); // where the reads stopped
    CHECK(kb >= 40 && kb <= 41);
    CHECK(m.rig.clear_fault(fault));
    m.console_back();
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
