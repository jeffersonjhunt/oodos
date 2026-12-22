/**
 * @file test_oo2_view.cpp
 * @brief OODOS 2.14's VIEW (oodos issue 179): a picture shown on terminal 0 as a sixel image, a .SIX file as it is and
 * a BMP converted on the OO-2 by oocc's encoder, each checked pixel for pixel against what the host makes of the same
 * file; a BMP wider than the screen scaled down to fit; a BMP written to a file as a sixel image; the errors; and COM1,
 * whose far end gets the image only if it draws sixel.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * viewcard.img carries in SYSTEM.OOF's root the pictures view/mkview.py makes at the build (it says what each is), and
 * the build keeps beside them each one's NAME.REF: its size and its pixels as the host decodes it, 8 bits a channel.
 * What a line is answered with is read from the terminal's output stream (kernel_rig.h's TermStream, oodos#207), up to
 * the prompt after it; the screen's pixels from the card's last finished frame (640 x 480, R, G, B and A bytes a
 * pixel), once the machine is quiet (settle) and a few frames have latched what it drew. The screen keeps 4 bits a channel, so a pixel is right when each channel is
 * within one of its 16 levels (17) of the reference's: the card's rounding. The pictures' colours differ from one
 * another by three levels or more, so a pixel from the wrong place never passes. Nothing here waits on the clock.
 */

#include "kernel_rig.h"

#include "vt_model.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace oodos_rig;
using oodos_test::VtModel;

namespace
{
    const std::string VIEWCARD = OODOS_VIEWCARD, VIEW_DIR = OODOS_VIEW_DIR;
    constexpr unsigned W = 640, H = 480, CELL_H = 16, ROWS = 30;

    /// A picture as the host decodes it: its size and its pixels, R, G and B, row by row from the top.
    struct Picture
    {
        unsigned w = 0, h = 0;
        std::vector<uint8_t> rgb;
        const uint8_t *at(unsigned x, unsigned y) const { return &rgb[(static_cast<size_t>(y) * w + x) * 3]; }
    };

    /// NAME.REF, made by mkview.py at the build.
    Picture reference(const std::string &name)
    {
        Picture p;
        std::ifstream f(VIEW_DIR + "/" + name + ".REF", std::ios::binary);
        REQUIRE(f.good());
        f >> p.w >> p.h;
        f.get();
        p.rgb.resize(static_cast<size_t>(p.w) * p.h * 3);
        f.read(reinterpret_cast<char *>(p.rgb.data()), static_cast<std::streamsize>(p.rgb.size()));
        REQUIRE(p.w && p.h && f.gcount() == static_cast<std::streamsize>(p.rgb.size()));
        return p;
    }

    /// The kit booted from viewcard.img, the main screen's shell at its prompt.
    struct Screen : Boot
    {
        Screen() : Boot(card_media(VIEWCARD))
        {
            REQUIRE(prompt(*this));
            main_screen = true;
            REQUIRE(screen_ready(*this));
        }
        /// A few frames on, so the last one shows what the last vertical blank latched.
        void frames()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
        }
        /// On a screen cleared first, `line` typed, its prompt sent after it, the machine quiet and the frames after:
        /// what the terminal was sent from the line on (its output stream).
        std::string view(const std::string &line)
        {
            usb_command(*this, line);
            const std::string o = screen_prompt(*this, 120000);
            REQUIRE(!o.empty());
            REQUIRE(settle(*this));
            frames();
            return o;
        }
        /// The picture `p` on the screen with its top left at (0, `top`): each pixel within the card's rounding. Says
        /// the first few that aren't.
        bool shows(const Picture &p, unsigned top)
        {
            const uint32_t *f = rig.session().video_frame();
            REQUIRE(f != nullptr);
            REQUIRE(p.w <= W && top + p.h <= H);
            unsigned wrong = 0;
            for (unsigned y = 0; y < p.h; ++y)
                for (unsigned x = 0; x < p.w; ++x)
                {
                    const uint32_t got = f[(top + y) * W + x];
                    const uint8_t *want = p.at(x, y);
                    bool ok = true;
                    for (unsigned c = 0; c < 3; ++c)
                        ok = ok && std::abs(static_cast<int>(got >> (8 * c) & 0xFF) - want[c]) < 17;
                    if (!ok && ++wrong <= 6)
                        std::printf("  pixel (%u, %u) is %06X, not about %02X%02X%02X\n", x, y,
                                    static_cast<unsigned>(got & 0xFFFFFF), want[2], want[1], want[0]);
                }
            if (wrong)
                std::printf("  %u of %u pixels wrong\n", wrong, p.w * p.h);
            return wrong == 0;
        }
        /// `line` (VIEW of a picture) on a cleared screen: the picture `name` on the rows under the line's, from
        /// pixel row 16 on, and the prompt below it.
        bool viewed(const std::string &line, const Picture &p)
        {
            view(line);
            const auto rows = screen_rows(rig);
            const bool below = (rows.size() - 1) * CELL_H >= CELL_H + p.h;
            if (!below)
                std::printf("  the prompt on row %zu, over the picture's %u lines\n", rows.size() - 1, p.h);
            return shows(p, CELL_H) && below;
        }
    };

    /// The kit booted from viewcard.img with a terminal (vt_model.h) at COM1's far end, drawing sixel or not, its
    /// answers typed back; its shell at the prompt on COM1.
    struct Far : Boot
    {
        VtModel vt;
        size_t mark = 0;

        explicit Far(bool sixel) : Boot(card_media(VIEWCARD)), vt(80, 24)
        {
            vt.sixel = sixel;
            REQUIRE(until_far(PROMPT, 30000));
        }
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
            REQUIRE(until_far(PROMPT, 60000));
            return out.substr(from);
        }
    };

    /// The terminal's output `o` says `text` as a line of its own.
    bool said(const std::string &o, const std::string &text)
    {
        if (o.find("\r\n" + text + "\r\n") != std::string::npos)
            return true;
        std::printf("  no line \"%s\" in:\n%s\n", text.c_str(), o.c_str());
        return false;
    }
} // namespace

// The issue's case for BMP: each kind VIEW converts (1, 4 and 8 bits with their palettes, 24 and 32 bits through the
// quantizer, bottom-up and top-down, rows padded, the 12-, 40- and 124-byte headers) shows on terminal 1 at the
// cursor, under the line typed, as the host decodes the same file, and the prompt comes below it. Guards a row taken
// from the wrong end, a pixel unpacked from the wrong bits, a palette's colours in the wrong order, padding read as
// pixels, or a colour the quantizer changed.
TEST(each_kind_of_bmp_shows_as_the_host_decodes_it)
{
    Screen m;
    for (const char *name : {"P1", "P4", "P8", "P24", "P24T", "P32", "OS2"})
    {
        std::printf("  %s.BMP\n", name);
        CHECK(m.viewed(std::string("VIEW ") + name + ".BMP", reference(name)));
    }
}

// The issue's case for SIX: a sixel file VIEW sends as it is shows as the host decodes it. Guards VIEW changing the
// file's bytes on their way.
TEST(a_sixel_file_shows_as_the_host_decodes_it)
{
    Screen m;
    CHECK(m.viewed("VIEW PIC.SIX", reference("PIC")));
}

// A BMP wider than the screen (1300 x 100) is scaled down to fit it, its shape kept: 640 pixels across and 100 x 640 /
// 1300 = 49 down, each pixel the nearest of the BMP's, as the User's Guide says (column x the BMP's x * 1300 / 640,
// row y its y * 100 / 49). Guards a picture cut off at the screen's edge, or one squashed.
TEST(a_bmp_wider_than_the_screen_is_scaled_down_to_fit)
{
    Screen m;
    const Picture src = reference("WIDE");
    Picture p;
    p.w = W;
    p.h = static_cast<unsigned>(static_cast<unsigned long>(src.h) * W / src.w);
    REQUIRE(src.w * (ROWS - 1) * CELL_H > src.h * W); // (the width the limit, as VIEW finds it)
    for (unsigned y = 0; y < p.h; ++y)
        for (unsigned x = 0; x < p.w; ++x)
        {
            const uint8_t *c = src.at(static_cast<unsigned>(static_cast<unsigned long>(x) * src.w / p.w),
                                      static_cast<unsigned>(static_cast<unsigned long>(y) * src.h / p.h));
            p.rgb.insert(p.rgb.end(), c, c + 3);
        }
    CHECK(m.viewed("VIEW WIDE.BMP", p));
}

// VIEW's output sent to a file is the sixel image, and VIEW of that file shows the BMP's picture. Guards a conversion
// that only works on the screen, or text mixed into the image.
TEST(a_bmp_sent_to_a_file_is_a_sixel_image_of_it)
{
    Screen m;
    const std::string o = m.view("VIEW P24T.BMP > OUT.SIX");
    CHECK(o.find("VIEW:") == std::string::npos); // (nothing said: the image went to the file, viewed below)
    CHECK(m.viewed("VIEW OUT.SIX", reference("P24T")));
}

// The errors, each a line in the shell's style, and nothing drawn: a file that isn't a picture, a compressed BMP, one
// cut short, one not there, no word, two words. Guards a bad file shown as rubbish, or VIEW stopping without a word.
TEST(a_file_view_cannot_show_is_said_in_a_line)
{
    Screen m;
    CHECK(said(m.view("VIEW NOTE.TXT"), "VIEW: NOTE.TXT: not a picture VIEW shows (a sixel image or a BMP)"));
    CHECK(said(m.view("VIEW RLE.BMP"), "VIEW: RLE.BMP: a kind of BMP VIEW doesn't show (it shows 1, 4, 8, 24 and 32 "
                                         "bits a pixel, not compressed)"));
    CHECK(said(m.view("VIEW SHORT.BMP"), "VIEW: SHORT.BMP: a damaged picture (it ends too soon)"));
    CHECK(said(m.view("VIEW NONE.BMP"), "VIEW: NONE.BMP: not found"));
    CHECK(said(m.view("VIEW"), "VIEW: what? (HELP says how)"));
    CHECK(said(m.view("VIEW P1.BMP P4.BMP"), "VIEW: P4.BMP? (VIEW path)"));
}

// On COM1 with a far end that doesn't draw sixel: VIEW says so, and sends no image. Guards a far end sent a picture
// it can't draw, or VIEW silent there.
TEST(com1_without_sixel_is_told_so)
{
    Far m(false);
    const std::string o = m.run("VIEW P8.BMP");
    CHECK(o.find("VIEW: this terminal doesn't draw sixel images\r\n") != std::string::npos);
    CHECK(o.find("\x1bP") == std::string::npos);
    CHECK(m.vt.unknown == 0);
}

// On COM1 with a far end that draws sixel: the BMP goes to it as a sixel image, its size the BMP's. Guards VIEW
// refusing a far end that said it draws them.
TEST(com1_with_sixel_gets_the_picture)
{
    Far m(true);
    const std::string o = m.run("VIEW P8.BMP");
    CHECK(o.find("\x1bP0;1q\"1;1;50;26") != std::string::npos);
    CHECK(o.find("\x1b\\") != std::string::npos);
    CHECK(o.find("VIEW:") == std::string::npos);
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
