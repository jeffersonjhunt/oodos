/**
 * @file test_oo2_sixel.cpp
 * @brief OODOS 2.14's sixel images (oodos issue 96; the plan: the oocs wiki's "oodos-terminals", T5): an image from a
 * standard sixel tool shown on the main screen's terminals, scrolled with the text and erased by it; kept on a terminal
 * while another is shown; on COM1, passed through to a far end that says it draws sixel and kept from one that
 * doesn't; ESC [ c's answer saying so; the card memory an image takes, taken at the first and freed by a clear; and
 * (oodos issue 195) every pixel of an image with repeats, empty sixels and transparent pixels; (oodos issue 181) colour
 * registers given in HLS.
 * (OODOS 2.14, oodos issue 186) The boot's plates: the shell's row of OO-2 plates above the boot's text, on
 * logocard.img (the card's LOGO.SIX); none with LOGO OFF in Startup (logooff.img); on COM1 only to a sixel far end.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * progcard.img carries BLOCKS.SIX, a 64 x 48 image made by libsixel's img2sixel (sixel/README.md says how): four
 * blocks of 32 x 24, red, green, blue and yellow, which the shell's TYPE writes to the terminal. What the screen shows
 * is read from the card's last finished frame (640 x 480, R, G, B and A bytes a pixel), a few frames after a change so
 * that the vertical blank has latched it; the text from the terminal's cells (kernel_rig.h). Nothing here waits on the
 * clock: each wait is on what the screen or COM1 shows, with the machine's time as its limit.
 */

#include "kernel_rig.h"

#include "usb_card.h"
#include "vt_model.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;
using oodos_test::VtModel;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string LOGOCARD = OODOS_LOGOCARD, LOGOOFF = OODOS_LOGOOFF, LOGOAPPS = OODOS_LOGOAPPS;
    /// (2.14) Three of the plate's pixels (oodos2/card/logo.six, img2sixel's of the livery's 48-pixel OO-2 plate), in
    /// the colours the decoder makes of its percents: the orange band, the red band under it, and the cream face.
    constexpr uint16_t PLATE_ORANGE = 0x0E50, PLATE_RED = 0x0C12, PLATE_CREAM = 0x0FFE;
    constexpr uint8_t VIDEO_MODULE = 9;
    constexpr unsigned W = 640, CELL_H = 16;
    constexpr uint16_t K_H_SIX = 0x4F, K_H_SIXB = 0x50, K_H_VT = 0x1000; // kernel.inc's
    constexpr uint16_t RED = 0x0F00, GREEN = 0x00F0, BLUE = 0x000F, YELLOW = 0x0FF0;
    constexpr uint8_t U_LCTRL = 0xE0, U_LALT = 0xE2, U_F1 = 0x3A, U_F4 = 0x3D;
    /// The image's bytes as img2sixel wrote them: its start (ESC P q and the raster attributes) and its end.
    const std::string SIX_START = "\x1bPq\"1;1;64;48#0;2;97;0;0", SIX_END = "#3!32~\x1b\\";

    /// A $0RGB colour as a frame's pixel: each 4 bits times 17, R in the low byte, A all ones.
    uint32_t rgba(uint16_t c)
    {
        const uint32_t r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
        return 0xFF000000u | (b * 17) << 16 | (g * 17) << 8 | r * 17;
    }

    /// The kit booted from progcard.img, the main screen's shell at its prompt.
    struct Screen : Boot
    {
        /// (2.14.1) `sprites`: the card's text cursor and pointer left unused, as on a card without their feature
        /// bits: TERM.BIN's h_cur and h_ptr cleared as its start has just set them (te_init, at t_size0), as
        /// test_oo2_dflat's Demo does, so that the terminal draws its pointer as a sprite (CTRL's bit 3, p_ctl).
        explicit Screen(const std::string &card = PROGCARD, bool sprites = false) : Boot(card_media(card))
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
            main_screen = true;
            REQUIRE(screen_ready(*this));
        }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }
        /// A few frames on, so the last one shows what the last vertical blank latched.
        void frames()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
        }
        uint32_t at(unsigned x, unsigned y) const
        {
            const uint32_t *f = rig.session().video_frame();
            REQUIRE(f != nullptr);
            return f[y * W + x];
        }
        /// The pixel at (x, y) of the last frame is `c`.
        bool pixel(unsigned x, unsigned y, uint16_t c) const
        {
            const uint32_t got = at(x, y);
            if (got != rgba(c))
                std::printf("  pixel (%u, %u) is %08X, not %08X ($%04X)\n", x, y, got, rgba(c), c);
            return got == rgba(c);
        }
        /// The pixel at (x, y) of the last frame isn't `c`.
        bool not_pixel(unsigned x, unsigned y, uint16_t c) const
        {
            const uint32_t got = at(x, y);
            if (got == rgba(c))
                std::printf("  pixel (%u, %u) is still $%04X\n", x, y, c);
            return got != rgba(c);
        }
        /// The image's four blocks, with its top left at the screen's row `row` (column 0): each block's middle, or
        /// only those whose middle is on the screen.
        bool image_at(int row)
        {
            bool ok = true;
            const int top = row * static_cast<int>(CELL_H);
            const struct
            {
                unsigned x;
                int y;
                uint16_t c;
            } blocks[] = {{16, 12, RED}, {48, 12, GREEN}, {16, 36, BLUE}, {48, 36, YELLOW}};
            for (const auto &b : blocks)
                if (top + b.y >= 0 && top + b.y < 480)
                    ok = pixel(b.x, static_cast<unsigned>(top + b.y), b.c) && ok;
            return ok;
        }
        /// None of the image's colours at the four blocks' middles, its top left at row `row`.
        bool no_image_at(int row)
        {
            bool ok = true;
            const unsigned top = static_cast<unsigned>(row) * CELL_H;
            ok = not_pixel(16, top + 12, RED) && ok;
            ok = not_pixel(48, top + 12, GREEN) && ok;
            ok = not_pixel(16, top + 36, BLUE) && ok;
            ok = not_pixel(48, top + 36, YELLOW) && ok;
            return ok;
        }
        /// The row whose text starts with `text`, from the top, or -1.
        int row_of(const std::string &text) const
        {
            const auto rows = screen_rows(rig);
            for (size_t i = 0; i < rows.size(); ++i)
                if (rows[i].compare(0, text.size(), text) == 0)
                    return static_cast<int>(i);
            return -1;
        }
        /// `line` typed on the USB keyboard at the prompt as it is (the screen not cleared first), and the prompt
        /// waited for again: the line sent to the screen, Return, then the prompt after it (oodos#207: the screen's
        /// output stream); then the screen's layout, the line's row with the prompt alone on the last row below it.
        void type(const std::string &line)
        {
            screen_mark(*this);
            REQUIRE(rig.type_usb(line));
            REQUIRE(screen_until(*this, line));
            REQUIRE(rig.type_usb("\r"));
            if (!run_until(*this, [&] { return line_and_prompt(scr, PROMPT); }, 30000))
            {
                std::printf("  no prompt after \"%s\" sent to the screen:\n%s\n", line.c_str(), scr.c_str());
                REQUIRE(false);
            }
            std::string bare = PROMPT;
            bare.erase(bare.find_last_not_of(' ') + 1);
            const auto rows = screen_rows(rig);
            const int at = row_of(PROMPT + line);
            const bool laid = at >= 0 && !rows.empty() && rows.back() == bare && rows.size() - 1 > static_cast<size_t>(at);
            if (!laid)
                std::printf("  no prompt below \"%s\" on the screen:\n%s\n", line.c_str(), console_text(rig).c_str());
            REQUIRE(laid);
        }
        /// On a screen cleared first (usb_command's CLS), BLOCKS.SIX typed: the image on rows 1-3, under the line.
        void blocks()
        {
            usb_command(*this, "TYPE BLOCKS.SIX");
            REQUIRE(!screen_prompt(*this).empty());
            frames();
        }
        /// (2.14.1, oodos issue 246) `line` typed at the prompt as it is, with no CLS before it (a clear drops the
        /// terminal's picture state, as the issue's fault needs it kept), what the screen is sent from it on marked.
        void start(const std::string &line)
        {
            screen_mark(*this);
            REQUIRE(rig.type_usb(line + "\r"));
        }
        /// (2.14.1) The shell at its prompt again after start()'s line, and the machine quiet.
        void back()
        {
            if (!run_until(*this, [&] { return line_and_prompt(scr, PROMPT); }, 30000))
            {
                std::printf("  no prompt again sent to the screen:\n%s\n", scr.c_str());
                REQUIRE(false);
            }
            REQUIRE(settle(*this));
        }
        /// (2.14.1) The card's plate (LOGO.SIX) viewed at the prompt as it is: its three colours on layer 1 at its
        /// place, column 0 of the row under the line, and the prompt on a row below its 48 lines.
        bool plate_viewed()
        {
            const std::string line = "VIEW /System/LOGO.SIX";
            type(line);
            frames();
            const int r = row_of(PROMPT + line);
            REQUIRE(r >= 0);
            const unsigned top = static_cast<unsigned>(r + 1) * CELL_H;
            bool ok = (card().peek(0x00) & 0x04) != 0; // CTRL: layer 1 on
            if (!ok)
                std::printf("  CTRL is $%02X: layer 1 off\n", card().peek(0x00));
            ok = pixel(24, top + 8, PLATE_ORANGE) && ok;
            ok = pixel(24, top + 12, PLATE_RED) && ok;
            ok = pixel(10, top + 24, PLATE_CREAM) && ok;
            const auto rows = screen_rows(rig);
            if ((rows.size() - 1) * CELL_H < top + 48)
            {
                std::printf("  the prompt on row %zu, over the plate's lines from %u:\n%s\n", rows.size() - 1, top,
                            console_text(rig).c_str());
                ok = false;
            }
            return ok;
        }
        /// Ctrl+Alt+F`n`, and until terminal n is shown with a prompt on its last row.
        void show(unsigned n)
        {
            for (uint8_t k : {U_LCTRL, U_LALT})
                REQUIRE(rig.usb_key(k, true));
            REQUIRE(rig.usb_key(static_cast<uint8_t>(U_F1 + n - 1), true));
            REQUIRE(rig.usb_key(static_cast<uint8_t>(U_F1 + n - 1), false));
            REQUIRE(rig.usb_key(U_LALT, false));
            REQUIRE(rig.usb_key(U_LCTRL, false));
            const auto a = rig.label_long("vt_show");
            REQUIRE(a.has_value());
            bool shown = false;
            for (unsigned t = 0; t <= 5000 && !shown; t += 10)
            {
                shown = rig.peek_physical(*a) == n - 1;
                rig.run_for(ms(10));
            }
            REQUIRE(shown);
            // (oodos#207) Its shell's prompt sent to it (a new terminal's first, or one from before), and the
            // machine quiet: te_show's drawing of its cells done.
            REQUIRE(run_until(*this, [&] { return stream->term[n - 1].find(PROMPT) != std::string::npos; }, 30000));
            REQUIRE(settle(*this));
            frames();
        }
    };

    /// The kit booted from progcard.img with a terminal (vt_model.h) at COM1's far end that sees every byte COM1
    /// sends from the boot on, its answers typed back; its shell at the prompt on COM1.
    struct Far : Boot
    {
        VtModel vt;
        size_t mark = 0;

        explicit Far(bool sixel, const std::string &card = PROGCARD) : Boot(card_media(card)), vt(80, 24)
        {
            vt.sixel = sixel;
            REQUIRE(until_far(PROMPT, 30000));
        }
        /// COM1's bytes since the last look given to the terminal, and what it answered typed back.
        void feed()
        {
            const std::string o = rig.take_output();
            out += o;
            vt.feed(o);
            if (!vt.replies.empty())
            {
                rig.type(vt.replies);
                vt.replies.clear();
            }
        }
        /// COM1 until it has said `text` past the last mark (`limit_ms` of the machine's time at most).
        bool until_far(const std::string &text, unsigned limit_ms = 15000)
        {
            for (unsigned t = 0; t <= limit_ms; t += 2)
            {
                const size_t f = out.find(text, mark);
                if (f != std::string::npos)
                {
                    mark = f + text.size();
                    return true;
                }
                rig.run_for(ms(2));
                feed();
            }
            std::printf("  no \"%s\" from COM1 in:\n%s\n", text.c_str(), out.substr(mark).c_str());
            return false;
        }
        /// `line` typed on COM1 at the shell's prompt, and the prompt waited for again: what COM1 sent meanwhile.
        std::string run(const std::string &line)
        {
            const size_t from = out.size();
            rig.type(line + "\r");
            REQUIRE(until_far(line));
            REQUIRE(until_far(PROMPT, 30000));
            return out.substr(from);
        }
    };
} // namespace

// The issue's own case: an image from a standard sixel tool shows on terminal 1 at the cursor's cell, its four blocks
// in their colours, on layer 1, and the prompt comes on the row below it. Guards a decoder that loses a colour, a
// repeat or a band, or an image put anywhere but where the cursor was.
TEST(an_image_from_a_sixel_tool_shows_on_terminal_1)
{
    Screen m;
    m.blocks();
    CHECK(m.image_at(1));
    CHECK((m.card().peek(0x00) & 0x04) != 0); // CTRL: layer 1 on
    CHECK(screen_rows(m.rig).size() >= 5); // (the prompt below the image's three rows)
    CHECK(m.not_pixel(16 + 64, 16 + 12, RED)); // (nothing past its right edge)
}

// (oodos issue 195) Every pixel the decoder draws: REPS.SIX (sixel/README.md), with P2 1, its pixels in runs of 1 to 40
// columns across six colours, written as an encoder writes them (a pass per colour with $, repeats, runs of empty
// sixels), and one repeat that goes on past the screen's right edge. Each pixel of the image's rows, and of the row
// below it, across the whole screen, is the colour REPS.SIX's own rule gives it, or the screen's background where no
// sixel set it. Guards a decoder that draws a repeat's bits in the wrong columns or lines, draws a bit that isn't set,
// skips one that is, or carries a repeat past the screen's edge onto the next line.
TEST(a_picture_with_repeats_and_transparency_is_drawn_pixel_for_pixel)
{
    Screen m;
    usb_command(m, "TYPE REPS.SIX");
    REQUIRE(!screen_prompt(m).empty());
    m.frames();
    // sixel/README.md's rule: 0 transparent, else colour register 1-6
    static const unsigned RUNS[] = {1, 2, 3, 4, 7, 16, 40, 1, 1, 5, 24, 2, 9};
    static const uint16_t COLOURS[] = {0, RED, GREEN, BLUE, YELLOW, 0x0F0F, 0x00FF};
    const auto colour = [](unsigned x, unsigned y) -> unsigned {
        if (y >= 30 && x >= 200)
            return x < 700 ? 1 : 0;
        if (x >= 200)
            return 0;
        unsigned i = 0;
        while (x >= RUNS[i % 13])
            x -= RUNS[i % 13], ++i;
        return (i * 3 + y / 2 + y / 6) % 7;
    };
    const uint32_t bg = m.at(W - 1, 8); // (row 0, past the line typed: the screen's background)
    for (uint16_t c : COLOURS)
        if (c)
            REQUIRE(bg != rgba(c));
    unsigned wrong = 0;
    for (unsigned y = 0; y < 3 * CELL_H; ++y) // (the image's 36 lines on rows 1-3, and the rest of row 3)
        for (unsigned x = 0; x < W; ++x)
        {
            const unsigned c = y < 36 ? colour(x, y) : 0;
            const uint32_t want = c ? rgba(COLOURS[c]) : bg;
            const uint32_t got = m.at(x, CELL_H + y);
            if (got != want && ++wrong <= 8)
                std::printf("  image pixel (%u, %u) is %08X, not %08X\n", x, y, got, want);
        }
    if (wrong)
        std::printf("  %u pixels wrong\n", wrong);
    CHECK(wrong == 0);
}

// (oodos issue 181) Colour registers given in HLS draw as the colours they name: HLS.SIX's twelve blocks, each a
// register defined in HLS, and HLSRGB.SIX's, the same colours defined in RGB percent (sixel/README.md), each typed on
// a cleared screen; every pixel of the image's rows (rows 1 and 2, the screen's width) is the same in both. Guards
// HLS registers drawn as greys, in the wrong hue, or rounded otherwise than RGB's.
TEST(hls_colour_registers_draw_as_their_rgb_equivalents)
{
    Screen m;
    const auto grab = [&m](const char *line) {
        usb_command(m, line);
        REQUIRE(!screen_prompt(m).empty());
        m.frames();
        std::vector<uint32_t> px;
        for (unsigned y = CELL_H; y < 3 * CELL_H; ++y)
            for (unsigned x = 0; x < W; ++x)
                px.push_back(m.at(x, y));
        return px;
    };
    const std::vector<uint32_t> hls = grab("TYPE HLS.SIX"), rgb = grab("TYPE HLSRGB.SIX");
    REQUIRE(rgb.size() == hls.size());
    unsigned wrong = 0;
    for (size_t i = 0; i < hls.size(); ++i)
        if (hls[i] != rgb[i] && ++wrong <= 8)
            std::printf("  pixel (%u, %u) is %08X in HLS, %08X in RGB\n", static_cast<unsigned>(i % W),
                        static_cast<unsigned>(CELL_H + i / W), hls[i], rgb[i]);
    if (wrong)
        std::printf("  %u pixels differ\n", wrong);
    CHECK(wrong == 0);
}

// (oodos issue 181) Seven of HLS.SIX's registers checked against their colours worked out here, from the HLS numbers,
// by the usual HSL's chroma formula with the sixel standard's hue (0 blue, 120 red, 240 green): red, green, blue,
// white, black, a grey and a mid hue (90, red with half blue). Each of red, green and blue in the block's middle is
// within one 4-bit step of that. Guards the hue's origin (red drawn as blue) and a conversion that HLSRGB.SIX's
// own numbers would hide by being wrong the same way.
TEST(hls_colour_registers_are_the_colours_their_numbers_name)
{
    Screen m;
    usb_command(m, "TYPE HLS.SIX");
    REQUIRE(!screen_prompt(m).empty());
    m.frames();
    const struct
    {
        unsigned block, h, l, s;
    } regs[] = {{0, 120, 50, 100}, {1, 240, 50, 100}, {2, 0, 50, 100}, {3, 0, 100, 0},
                {4, 0, 0, 0},      {5, 200, 40, 0},   {6, 90, 50, 100}};
    for (const auto &r : regs)
    {
        const double l = r.l / 100.0, s = r.s / 100.0, hp = ((r.h + 240) % 360) / 60.0;
        const double c = (1 - std::fabs(2 * l - 1)) * s, x = c * (1 - std::fabs(std::fmod(hp, 2.0) - 1));
        double rgb[3] = {0, 0, 0};
        const int sector = static_cast<int>(hp);
        const int big[] = {0, 1, 1, 2, 2, 0}, mid[] = {1, 0, 2, 1, 0, 2};
        rgb[big[sector]] = c;
        rgb[mid[sector]] = x;
        const uint32_t got = m.at(16 * r.block + 8, CELL_H + 6);
        bool ok = true;
        for (int k = 0; k < 3; ++k)
        {
            const int want = static_cast<int>((rgb[k] + l - c / 2) * 15 + 0.5);
            const int have = static_cast<int>((got >> (8 * k)) & 0xFF) / 17;
            ok = ok && std::abs(have - want) <= 1;
        }
        if (!ok)
            std::printf("  HLS %u;%u;%u is %08X\n", r.h, r.l, r.s, got);
        CHECK(ok);
    }
}

// The image scrolls with the text: lines printed below it until the screen scrolls, the image is found again a row
// above the line typed after it, for each row the screen moved; the rows that went off the top don't come back at the
// foot (the ring's row is cleared as it goes). Guards an image left where it was while the text moves, or one that
// wraps round.
TEST(an_image_scrolls_with_the_text)
{
    Screen m;
    m.blocks();
    const int before = static_cast<int>(screen_rows(m.rig).size()) - 1; // (the prompt's row, below the image)
    REQUIRE(before >= 4);
    m.type("LINES A 8");
    const int after = m.row_of("SYSTEM:/> LINES A 8");
    REQUIRE(after >= 0);
    const int moved = before - after;
    REQUIRE(moved >= 1);
    REQUIRE(moved <= 3);
    m.frames();
    CHECK(m.image_at(1 - moved));
    for (unsigned y = 480 - CELL_H; y < 480; y += 4) // the last row: no part of the image wrapped round
        CHECK(m.not_pixel(16, y, RED) && m.not_pixel(16, y, BLUE));
}

// (oodos issue 188) An image typed with the prompt on the screen's last row: the screen scrolls until each band fits,
// so the whole image shows on the rows under the line typed, and the prompt comes on the row below it. Guards the
// band's fit (x_flush), which went wrong: assembled for an 8-bit A where A is 16 bits, so the CPU ran the next
// instruction's operand as code: here the terminal stopped with no prompt (and, the BSS laid out otherwise, the kernel
// halted on a BRK for any image).
TEST(an_image_at_the_foot_of_the_screen_scrolls_it_to_show_whole)
{
    Screen m;
    m.type("LINES A 9"); // (27 rows, "done" and the prompt: the prompt on the screen's last row)
    m.type("TYPE BLOCKS.SIX");
    const int line = m.row_of(PROMPT + "TYPE BLOCKS.SIX");
    REQUIRE(line >= 0);
    m.frames();
    CHECK(m.image_at(line + 1));
    CHECK(static_cast<int>(screen_rows(m.rig).size()) - 1 > line + 3); // (the prompt below the image's three rows)
}

// Text erases the image: four characters on its first row clear the cells they are written in, and an erase to the
// row's end on its second clears from its fifth column; the cells left alone keep their pixels. Guards an image that
// covers what is written over it.
TEST(text_written_over_an_image_erases_it)
{
    Screen m;
    m.blocks();
    m.type("TYPE OVER.TXT");
    m.frames();
    // Row 1 (the image's lines 0-15): "ABCD" in columns 0-3 (pixels 0-31): no red there; green still to its right.
    CHECK(m.not_pixel(4, 16 + 8, RED));
    CHECK(m.not_pixel(28, 16 + 8, RED));
    CHECK(m.pixel(48, 16 + 8, GREEN));
    // Row 2 (lines 16-31): erased from column 4 (pixel 32): green gone, red to its left kept.
    CHECK(m.pixel(16, 32 + 4, RED));
    CHECK(m.not_pixel(48, 32 + 4, GREEN));
    CHECK(m.not_pixel(48, 32 + 12, YELLOW)); // (the yellow block's top, on that row)
    // Row 3 untouched.
    CHECK(m.pixel(16, 48 + 8, BLUE));
    CHECK(m.pixel(48, 48 + 8, YELLOW));
}

// The same image on terminal 2, then terminal 1 shown (no image there: layer 1 off), then terminal 2 again: its image
// as it was. Guards one terminal's image shown on another, or lost while its terminal is hidden.
TEST(an_image_on_terminal_2_is_kept_while_it_is_hidden)
{
    Screen m;
    m.show(2);
    m.blocks();
    CHECK(m.image_at(1));
    m.show(1);
    CHECK(m.no_image_at(1));
    CHECK((m.card().peek(0x00) & 0x04) == 0); // CTRL: layer 1 off on terminal 1
    m.show(2);
    CHECK(m.image_at(1));
    CHECK(m.card().handle(K_H_SIX + K_H_VT) != nullptr); // (terminal 2's own surface)
    CHECK(m.card().handle(K_H_SIX) == nullptr);
}

// Card memory: none before the first image, the image's surface after it (the band's freed at its end), none after
// CLS. Guards memory taken at boot for images that may never come, or kept after the screen is cleared.
TEST(card_memory_is_taken_at_the_first_image_and_freed_by_a_clear)
{
    Screen m;
    CHECK(m.card().handle(K_H_SIX) == nullptr);
    m.blocks();
    CHECK(m.card().handle(K_H_SIX) != nullptr);
    CHECK(m.card().handle(K_H_SIXB) == nullptr);
    REQUIRE(usb_clear(m, "CLS"));
    m.frames();
    CHECK(m.card().handle(K_H_SIX) == nullptr);
    CHECK(m.no_image_at(1));
}

// ESC [ c answers that the terminal draws sixel images (4), on terminal 1 and on terminal 2: TERMT 4 (progs/termt.c)
// reads the answer back from the keys. Guards a program that asks before it sends an image being told no.
TEST(esc_c_answers_sixel_on_each_terminal_of_the_main_screen)
{
    Screen m;
    for (unsigned n : {1u, 2u})
    {
        if (n == 2)
            m.show(2);
        usb_command(m, "/System/Commands/TERMT.816 4");
        const std::string o = screen_prompt(m);
        if (o.find("termt: c ^[[?62;4;22c") == std::string::npos)
            std::printf("  terminal %u:\n%s\n", n, o.c_str());
        CHECK(o.find("termt: c ^[[?62;4;22c") != std::string::npos);
    }
}

// On COM1 with a far end whose answer to ESC [ c has 4: the far end is asked once, before the image (nothing had
// asked since the boot), and the image's string goes to it whole. Guards an image kept from a terminal that draws it.
TEST(com1_sends_an_image_to_a_far_end_that_draws_sixel)
{
    Far m(true);
    const std::string o = m.run("TYPE BLOCKS.SIX");
    CHECK(o.find("\x1b[c") != std::string::npos); // (the ask, its last question)
    CHECK(o.find(SIX_START) != std::string::npos);
    CHECK(o.find(SIX_END) != std::string::npos);
}

// On COM1 with a far end whose answer has no 4: the image's string isn't sent, from its ESC P to its ESC \, and the
// prompt after it is. Guards a far end sent bytes it would show as rubbish.
TEST(com1_keeps_an_image_from_a_far_end_without_sixel)
{
    Far m(false);
    const std::string o = m.run("TYPE BLOCKS.SIX");
    CHECK(o.find("\x1b[c") != std::string::npos);
    CHECK(o.find("\x1bP") == std::string::npos);
    CHECK(o.find("#0;2;97") == std::string::npos);
    CHECK(o.find("!32~") == std::string::npos);
    CHECK(m.vt.unknown == 0);
}

// ---- (OODOS 2.14, oodos issue 186) the boot's plates -------------------------------------------------------------

// At boot, with LOGO.SIX on the card, the main screen's shell draws a plate for each CPU OODOS brought up (one) at the
// top left once Startup has run, and the boot's text moves down under it: the plate's colours on layer 1 at its place,
// and the version line (saying its one CPU) on a row below the plate's 48 lines. Guards plates not drawn, drawn over
// the boot's text, or drawn somewhere else.
TEST(at_boot_a_plate_shows_above_the_version_line)
{
    Screen m(LOGOCARD);
    m.frames();
    CHECK(m.pixel(24, 8, PLATE_ORANGE));
    CHECK(m.pixel(24, 12, PLATE_RED));
    CHECK(m.pixel(10, 24, PLATE_CREAM));
    CHECK((m.card().peek(0x00) & 0x04) != 0); // CTRL: layer 1 on
    const int v = m.row_of(TITLE_START);
    if (v < 0 || v * static_cast<int>(CELL_H) < 48)
        std::printf("  the version line's row: %d\n%s\n", v, console_text(m.rig).c_str());
    CHECK(v >= 0 && v * static_cast<int>(CELL_H) >= 48);
    CHECK(m.row_of(BANNER.substr(0, BANNER.size() - 2)) == v);
}

// LOGO OFF in Startup: no picture at boot (layer 1 off, no image's card memory taken) and the boot's text where it is
// without one, the version line in the screen's top rows. Guards an off switch that doesn't hold, or that leaves the
// plates' empty rows.
TEST(logo_off_in_startup_gives_the_boot_text_alone)
{
    Screen m(LOGOOFF);
    m.frames();
    CHECK(m.card().handle(K_H_SIX) == nullptr);
    CHECK((m.card().peek(0x00) & 0x04) == 0); // CTRL: layer 1 off
    CHECK(m.not_pixel(24, 8, PLATE_ORANGE));
    CHECK(m.not_pixel(24, 12, PLATE_RED));
    const int v = m.row_of(TITLE_START);
    if (v < 0 || v * static_cast<int>(CELL_H) >= 48)
        std::printf("  the version line's row: %d\n%s\n", v, console_text(m.rig).c_str());
    CHECK(v >= 0 && v * static_cast<int>(CELL_H) < 48);
}

// ---- (OODOS 2.14.1, oodos issue 246) a picture after a full-screen program ----------------------------------------

// The boot's plate on the screen, then VIDT holds the display and gives it back by VID_CLOSE; VIEW of the plate then
// draws it: layer 1 on, its colours under the line, and the prompt below it. Guards the picture state kept from before
// the program, which the next picture went on from: layer 1's rows left black and the screen scrolled away.
TEST(a_picture_shows_after_a_program_gives_the_display_back)
{
    Screen m(LOGOAPPS);
    m.start("VIDT draw");
    REQUIRE(screen_until(m, "vidt: filled"));
    for (const char *next : {"vidt: palette", "vidt: aperture", "vidt: scrolled", "vidt: sprite", "vidt: closed"})
    {
        REQUIRE(settle(m)); // (VIDT waiting for its key)
        REQUIRE(m.rig.type_usb("X"));
        REQUIRE(screen_until(m, next));
    }
    m.back();
    CHECK(m.plate_viewed());
}

// On a card whose pointer is a sprite, VIDT shows the terminal's pointer, opens the display and closes it at once:
// while it waits for its key, CTRL is the terminal's again, $03 with the sprites bit (P_CTL) and layer 1 off. Guards
// VID_CLOSE leaving the pointer off: its CTRL write (TC_L1's x_ctl) skipped while vd_owner still named the program,
// CTRL left the console's bare $03.
TEST(the_pointer_is_back_after_a_program_gives_the_display_back)
{
    Screen m(LOGOAPPS, true);
    m.start("VIDT pointer");
    REQUIRE(screen_until(m, "vidt: pointer back"));
    REQUIRE(settle(m)); // (VIDT waiting for its key)
    m.frames();
    constexpr uint8_t P_CTL = 0x08; // (term.s's: CTRL's bit 3, the sprites)
    const uint8_t ctrl = m.card().peek(0x00);
    if (ctrl != (0x03 | P_CTL))
        std::printf("  CTRL is $%02X, not $%02X: the display and layer 0, and the sprites\n", ctrl, 0x03 | P_CTL);
    CHECK(ctrl == (0x03 | P_CTL));
    REQUIRE(m.rig.type_usb("X"));
    m.back();
}

// The same after EDIT, which runs on the terminal's second screen (ESC [ ? 1049 h) and leaves it (ESC [ ? 1049 l) as it
// ends. Guards the picture state kept from before the second screen scrolling the screen away at the next picture.
TEST(a_picture_shows_after_edit)
{
    Screen m(LOGOAPPS);
    m.start("EDIT");
    REQUIRE(screen_until(m, "\x1b[?1049h"));
    REQUIRE(settle(m)); // (EDIT up, waiting for a key)
    REQUIRE(m.rig.usb_key(U_LALT, true));
    REQUIRE(m.rig.usb_key(U_F4, true));
    REQUIRE(m.rig.usb_key(U_F4, false));
    REQUIRE(m.rig.usb_key(U_LALT, false));
    m.back();
    CHECK(m.plate_viewed());
}

// COM1's shell, at its first prompt, sends its far end the plates when it says it draws sixel: the cursor kept, the
// top left, lines put in, the row's sixel string (as wide as one plate), and the cursor back. Guards a sixel terminal
// on COM1 left without the plates.
TEST(com1_gets_the_plates_from_a_far_end_that_draws_sixel)
{
    Far m(true, LOGOCARD);
    const size_t at = m.out.find("\x1b" "7\x1b[H\x1b[");
    if (at == std::string::npos)
        std::printf("  COM1 said:\n%s\n", m.out.c_str());
    REQUIRE(at != std::string::npos);
    const size_t six = m.out.find("L\x1bPq\"1;1;48;48#", at);
    CHECK(six != std::string::npos);
    CHECK(m.out.find("\x1b\\\x1b" "8\x1b[", six) != std::string::npos);
}

// COM1's shell sends nothing of the plates to a far end that doesn't draw sixel: no sixel string, no lines put in.
// Guards a far end sent bytes it would show as rubbish, or blank lines at its top.
TEST(com1_sends_no_plates_to_a_far_end_without_sixel)
{
    Far m(false, LOGOCARD);
    CHECK(m.out.find("\x1bP") == std::string::npos);
    CHECK(m.out.find("\x1b[H\x1b[") == std::string::npos);
    CHECK(m.vt.unknown == 0);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
