/**
 * @file test_oo2_com1.cpp
 * @brief Full-screen programs on COM1 (OODOS 2.14, oodos issue 159; the design: the oocs wiki's
 * "oodos-com1-fullscreen"): a terminal at COM1's far end, the host's model of one (vt_model.h), which reads what OODOS
 * sends and answers what it asks. EDIT opens, edits and saves a file there at 80 x 24 and at a larger size; the keys,
 * Alt, the function keys and the mouse come from the terminal's bytes; the far end's screen is put back however the
 * program ends; HELP and Basic's IDE open there too; (2.14, oodos issue 189) the program's name is the terminal's
 * title. The keys' decoder (dflat/port/oo2vt.c) is compiled for the host as well and checked by itself.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Everything runs on the machine's time. The bytes a repaint and a keystroke send are said, a measurement, not a
 * check.
 */

#include "kernel_rig.h"

#include "fs_rig.h"
#include "serial_card.h"
#include "usb_card.h"
#include "vt_model.h"

extern "C"
{
#include "oo2vt.h"
}

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

using namespace oodos_rig;
using oodos_test::VtModel;

namespace
{
    const std::string DFCARD = OODOS_DFCARD, HELPCARD = OODOS_HELPCARD, OOFS = OODOS_OOFS, SCRATCH = OODOS_SCRATCH,
                      PROGCARD = OODOS_PROGCARD;

    // A terminal's keys, as it sends them
    const std::string ESC = "\x1b", ALT_F = "\x1b" "f", ALT_X = "\x1bx", CTRL_END = "\x1b[1;5F", DOWN = "\x1b[B",
                      F1 = "\x1bOP", CTRL_L = "\x0c";

    /// The kit with `card`, its shell's prompt on COM1, and a terminal of `cols` x `rows` at COM1's far end that sees
    /// every byte COM1 sends from the boot on.
    struct Far : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;
        VtModel vt;
        size_t mark = 0; // until()'s place in `out`
        uint64_t sent = 0, base = 0; // (oodos#207) the bytes typed on COM1 (send), and COM1's taken before (com1_rx)

        Far(const std::string &card, unsigned cols = 80, unsigned rows = 24) : Far(card_media(card), cols, rows) {}
        Far(std::shared_ptr<ooe::emu::MemoryMedia> m, unsigned cols, unsigned rows)
            : Boot(m), media(std::move(m)), vt(cols, rows)
        {
            REQUIRE(at_prompt());
            base = stream->com1_rx;
        }

        /// (oodos#207) Bytes typed on COM1, counted: settle() waits until the UART has given the CPU every one.
        void send(const std::string &k)
        {
            rig.type(k);
            sent += k.size();
        }

        /// COM1's bytes since the last look given to the terminal, and what it answered typed back.
        void feed()
        {
            const std::string o = rig.take_output();
            out += o;
            vt.feed(o);
            if (!vt.replies.empty())
            {
                send(vt.replies);
                vt.replies.clear();
            }
        }
        /// The machine run `ms_` of its milliseconds, 2 at a time, the terminal fed.
        void run(unsigned ms_)
        {
            for (unsigned t = 0; t < ms_; t += 2)
            {
                rig.run_for(ms(2));
                feed();
            }
        }
        /// (oodos#207) Run until the far end is up to date (`limit_ms` at most), the terminal fed: every byte typed on
        /// COM1 and every answer the far terminal sent (send) taken by the CPU from the UART (the rig's count of its
        /// receive register's reads, com1_rx: at least as many as were sent; a break on the line the UART reports is read
        /// too), the receive FIFO empty and COM1's key queue empty, nothing on the run queue, no one asleep on a
        /// device, a lock or the console (kernel_rig.h's none_busy, quiet()'s), the CPU idle or in TM_SLEEP's wait
        /// (time.s's tm_sleep: EDIT waits a few milliseconds at a time, yielding, between its looks at the keys), and
        /// COM1's output all sent (its ring empty, console.s's c1_head and c1_tail, and the UART's transmitter empty):
        /// not a time with nothing sent.
        bool settle(unsigned limit_ms = 15000)
        {
            const auto at = [&](const char *name) {
                const auto a = rig.label_long(name);
                REQUIRE(a.has_value());
                return *a;
            };
            const uint32_t h = at("c1_head"), t = at("c1_tail"), rq = at("k_rqh"), idle = at("k_idle_loop"),
                           sleep0 = at("tm_sleep"), sleep1 = at("tm_info");
            constexpr uint16_t COM1_LSR = 0x6005; // (backplane.inc's SER + UART_LSR: DR $01, TEMT $40)
            return wait([&] {
                const auto &r = rig.regs816();
                const uint32_t pc = uint32_t{r.pbr} << 16 | r.pc;
                const uint8_t lsr = rig.session().peek_io(COM1_LSR);
                return stream->com1_rx - base >= sent && com1_keys() == 0 && !(lsr & 0x01) && word(rq) == 0 &&
                       none_busy(rig) &&
                       ((pc >= idle && pc < idle + 0x20) || (pc >= sleep0 && pc < sleep1)) && word(h) == word(t) &&
                       (lsr & 0x40);
            }, limit_ms);
        }
        /// (oodos#207) The keys waiting in COM1's terminal's key queue (kbd.s's kq_head and kq_tail, terminal
        /// T_COM1's: kernel.inc's K_VTS, 4).
        unsigned com1_keys() const
        {
            const auto h = rig.label_long("kq_head"), t = rig.label_long("kq_tail");
            REQUIRE(h.has_value() && t.has_value());
            return static_cast<uint8_t>(rig.peek_physical(*h + 4) - rig.peek_physical(*t + 4));
        }
        /// Run until `ok` (`limit_ms` of the machine's time at most).
        bool wait(const std::function<bool()> &ok, unsigned limit_ms = 15000)
        {
            for (unsigned t = 0; t < limit_ms; t += 2)
            {
                if (ok())
                    return true;
                rig.run_for(ms(2));
                feed();
            }
            return ok();
        }
        /// COM1 until it has said `text` past the last mark.
        bool until(const std::string &text, unsigned limit_ms = 15000)
        {
            const bool ok = wait([&] { return out.find(text, mark) != std::string::npos; }, limit_ms);
            if (!ok)
                std::printf("  no \"%s\" from COM1 in:\n%s\n", text.c_str(), out.substr(mark).c_str());
            else
                mark = out.find(text, mark) + text.size();
            return ok;
        }
        bool at_prompt(unsigned limit_ms = 30000) { return until(PROMPT, limit_ms); }
        /// `line` typed on COM1 at the shell's prompt.
        void command(const std::string &line)
        {
            feed();
            mark = out.size();
            send(line + "\r");
        }
        /// (oodos#222) A lone Esc typed on the terminal, and then nothing for ESC_GAP_MS of the machine's: more than
        /// D-Flat's VT_ESC_MS (oo2vt.h, 50), counted from when the program reads it, after which a lone Esc is a key.
        /// Time is the subject: nothing else tells a lone Esc from the start of a sequence. Other keys are sent with
        /// send(), back to back as a terminal sends them, and the test waits on what they do.
        static constexpr unsigned ESC_GAP_MS = 100;
        void esc()
        {
            send("\x1b");
            run(ESC_GAP_MS);
        }
        /// The first row of the terminal's screen that shows `text`, within `limit_ms` (rows if none).
        unsigned find(const std::string &text, unsigned limit_ms = 15000)
        {
            unsigned y = vt.rows;
            if (!wait([&] { return (y = vt.find(text)) < vt.rows; }, limit_ms))
                dump(("no \"" + text + "\"").c_str());
            return y;
        }
        bool shows(const std::string &text, unsigned limit_ms = 15000) { return find(text, limit_ms) < vt.rows; }
        bool gone(const std::string &text, unsigned limit_ms = 15000)
        {
            const bool ok = wait([&] { return vt.find(text) >= vt.rows; }, limit_ms);
            if (!ok)
                dump(("still \"" + text + "\"").c_str());
            return ok;
        }
        void dump(const char *why) const
        {
            std::printf("  %s on the terminal's screen (%ux%u):\n", why, vt.cols, vt.rows);
            for (unsigned y = 0; y < vt.rows; ++y)
                std::printf("  |%s\n", vt.row(y).c_str());
        }
        /// A file's bytes on SYSTEM.OOF, read by oofs from the card's bytes.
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
            if (std::system(cmd.c_str()) != 0)
                std::printf("  %s failed\n", cmd.c_str());
            std::ifstream f(got, std::ios::binary);
            return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
        }
        /// The mouse's left button pressed and let go at cell (x, y), as xterm's SGR reports (modes 1002 and 1006).
        void click(unsigned x, unsigned y)
        {
            const std::string at = std::to_string(x + 1) + ";" + std::to_string(y + 1);
            send("\x1b[<0;" + at + "M");
            send("\x1b[<0;" + at + "m");
        }
        /// (2.14, oodos issue 174) A break condition on COM1's line, as a terminal's "Send Break" makes one: the UART
        /// receives a 0 byte with LSR's break bit.
        void send_break()
        {
            auto *card = dynamic_cast<ooe::emu::SerialCard *>(rig.session().device("serial"));
            REQUIRE(card != nullptr);
            REQUIRE(card->com(0).receive(0, ooe::emu::UartChannel::LSR_BI));
        }
        /// The far end as it was before the program: the first screen, the cursor shown, the mouse's reports off.
        bool restored()
        {
            return wait([&] { return !vt.on_alt && vt.cursor_shown && !vt.mouse_buttons && !vt.mouse_sgr; }, 5000);
        }
    };

    /// EDIT typed on COM1 with `file`, up with it shown: the row of `first_text`.
    unsigned edit_up(Far &m, const std::string &file, const char *first_text)
    {
        m.command("EDIT " + file);
        REQUIRE(m.wait([&] { return m.vt.on_alt; }));
        REQUIRE(m.shows("Edit 1.0"));
        REQUIRE(m.find("Search") == 1);
        return m.find(first_text);
    }

    // ---- the keys' decoder, on the host --------------------------------------------------------------------------

    struct Key
    {
        unsigned usage, mods;
        int ch;
    };
    /// What the decoder makes of `bytes` sent together: the events, each its usage, its modifiers and its character.
    std::vector<Key> decode(const std::string &bytes, unsigned long gap_ms = 0)
    {
        struct vt v;
        vt_init(&v);
        std::vector<Key> got;
        in_event e[2];
        unsigned long now = 1000;
        for (unsigned char b : bytes)
        {
            const int n = vt_byte(&v, b, e, now);
            for (int i = 0; i < n; ++i)
                got.push_back({e[i].code, e[i].mods, (e[i].flags & IEF_CHAR) ? e[i].ch : -1});
            now += gap_ms;
        }
        now += VT_ESC_MS;
        const int n = vt_time(&v, e, now);
        for (int i = 0; i < n; ++i)
            got.push_back({e[i].code, e[i].mods, (e[i].flags & IEF_CHAR) ? e[i].ch : -1});
        return got;
    }
    bool one(const std::string &bytes, unsigned usage, unsigned mods)
    {
        const auto k = decode(bytes);
        const bool ok = k.size() == 1 && k[0].usage == usage && k[0].mods == mods;
        if (!ok)
        {
            std::printf("  ");
            for (unsigned char b : bytes)
                std::printf(b < 0x20 ? "^%c" : "%c", b < 0x20 ? b + 64 : b);
            std::printf(": %zu event(s)", k.size());
            for (const auto &e : k)
                std::printf(" (usage %02X mods %02X)", e.usage, e.mods);
            std::printf(", not usage %02X mods %02X\n", usage, mods);
        }
        return ok;
    }
} // namespace

// Guards a terminal's key read as another key, a modifier lost, or a key dropped: each sequence of the kinds the
// decoder takes, made the USB keyboard's usage and modifiers, which oo2input.c turns into D-Flat's codes for both.
TEST(the_decoder_makes_a_terminals_keys_the_usb_keyboards)
{
    constexpr unsigned CTRL = 0x01, SHIFT = 0x02, ALT = 0x04;
    CHECK(one("\x1b[A", 0x52, 0));
    CHECK(one("\x1bOB", 0x51, 0));
    CHECK(one("\x1b[C", 0x4F, 0));
    CHECK(one("\x1b[D", 0x50, 0));
    CHECK(one("\x1b[H", 0x4A, 0));
    CHECK(one("\x1bOF", 0x4D, 0));
    CHECK(one("\x1b[1~", 0x4A, 0));
    CHECK(one("\x1b[4~", 0x4D, 0));
    CHECK(one("\x1b[2~", 0x49, 0));
    CHECK(one("\x1b[3~", 0x4C, 0));
    CHECK(one("\x1b[5~", 0x4B, 0));
    CHECK(one("\x1b[6~", 0x4E, 0));
    CHECK(one("\x1bOP", 0x3A, 0));
    CHECK(one("\x1bOS", 0x3D, 0));
    CHECK(one("\x1b[11~", 0x3A, 0));
    CHECK(one("\x1b[15~", 0x3E, 0));
    CHECK(one("\x1b[21~", 0x43, 0));
    CHECK(one("\x1b[23~", 0x44, 0));
    CHECK(one("\x1b[24~", 0x45, 0));
    CHECK(one("\x1b[Z", 0x2B, SHIFT));
    CHECK(one("\x1b[1;5C", 0x4F, CTRL));
    CHECK(one("\x1b[1;2A", 0x52, SHIFT));
    CHECK(one("\x1b[1;3D", 0x50, ALT));
    CHECK(one("\x1b[3;5~", 0x4C, CTRL));
    CHECK(one("\x1b[15;2~", 0x3E, SHIFT));
    CHECK(one("\x1bx", 0x1B, ALT));
    CHECK(one("\x1b" "5", 0x22, ALT));
    CHECK(one("\x1b-", 0x2D, ALT));
    CHECK(one("\x1b\x7f", 0x2A, ALT));
    CHECK(one("\x1b", 0x29, 0));
    CHECK(one("\r", 0x28, 0));
    CHECK(one("\t", 0x2B, 0));
    CHECK(one("\x7f", 0x2A, 0));
    CHECK(one("\x08", 0x2A, 0));
    CHECK(one("\x13", 0x16, CTRL));
    CHECK(one("a", 0x04, 0));
    CHECK(one("Z", 0x1D, SHIFT));
    CHECK(one("0", 0x27, 0));

    // Esc, then x after more than VT_ESC_MS: Esc, then x. Sent together: Alt+X.
    auto k = decode("\x1bx", VT_ESC_MS + 10);
    REQUIRE(k.size() == 2);
    CHECK(k[0].usage == 0x29);
    CHECK(k[1].usage == 0x1B && k[1].mods == 0 && k[1].ch == 'x');
    // Esc twice, then an arrow: Esc, then the arrow.
    k = decode("\x1b\x1b[A");
    REQUIRE(k.size() == 2);
    CHECK(k[0].usage == 0x29);
    CHECK(k[1].usage == 0x52);

    // The mouse, SGR: a press, a move with it held, the release; the wheel dropped. Its place a cell from 0.
    struct vt v;
    vt_init(&v);
    in_event e[2];
    int n = 0;
    for (char c : std::string("\x1b[<0;10;5M"))
        n += vt_byte(&v, c, e, 0);
    REQUIRE(n == 1);
    CHECK(e[0].kind == IEK_MOUSE);
    CHECK(e[0].code == 1);
    CHECK(e[0].x == 9);
    CHECK(e[0].y == 4);
    n = 0;
    for (char c : std::string("\x1b[<32;12;6M"))
        n += vt_byte(&v, c, e, 0);
    REQUIRE(n == 1);
    CHECK(e[0].code == 1);
    CHECK(e[0].x == 11);
    n = 0;
    for (char c : std::string("\x1b[<0;12;6m"))
        n += vt_byte(&v, c, e, 0);
    REQUIRE(n == 1);
    CHECK(e[0].code == 0);
    n = 0;
    for (char c : std::string("\x1b[<64;12;6M"))
        n += vt_byte(&v, c, e, 0);
    CHECK(n == 0);
}

// ---- the ask ---------------------------------------------------------------------------------------------------

// Guards the size not asked, an answer misread or left in the keys, or a terminal that doesn't answer hanging MODE:
// MODE alone on COM1 asks the far end; it answers 100 x 40 (all three answers), then the cursor's place only (its
// size from the probe at 999;999), then nothing (the size known before, after the wait). Keys typed while it asks come
// after, in order.
TEST(mode_asks_com1s_terminal_its_size_and_keys_typed_meanwhile_come_after_in_order)
{
    Far m(DFCARD, 100, 40);
    m.command("MODE");
    REQUIRE(m.until("COM1's terminal: 100 x 40, UTF-8\r\n"));
    REQUIRE(m.at_prompt());

    m.vt.answers_size = false;
    m.vt.resize(90, 33);
    m.command("MODE");
    REQUIRE(m.until("COM1's terminal: 90 x 33, UTF-8\r\n"));
    REQUIRE(m.at_prompt());

    m.vt.utf8 = false;
    m.command("MODE");
    REQUIRE(m.until("COM1's terminal: 90 x 33, ASCII\r\n"));
    REQUIRE(m.at_prompt());

    // Nothing answers: the size known before (the last asked), said as unanswered.
    m.vt.answers_cursor = m.vt.answers_what = false;
    m.command("MODE");
    REQUIRE(m.until("\x1b[c")); // (the probe's last question)
    m.send("abc");
    REQUIRE(m.until("COM1's terminal: 90 x 33 (it didn't answer)\r\n", 5000));
    REQUIRE(m.until(PROMPT + "abc"));
}

// ---- EDIT, the done-when ---------------------------------------------------------------------------------------

// The far end's screen after EDIT: its frame's corners, characters from Unicode's box drawing (UTF-8) or ASCII.
static bool any_above(const VtModel &vt, uint32_t cp)
{
    for (unsigned y = 0; y < vt.rows; ++y)
        for (unsigned x = 0; x < vt.cols; ++x)
            if (vt.at(x, y).cp >= cp)
                return true;
    return false;
}

static void edit_saves(unsigned cols, unsigned rows)
{
    Far m(DFCARD, cols, rows);
    const unsigned first = edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    REQUIRE(first < m.vt.rows);
    REQUIRE(m.settle());
    CHECK(m.vt.row(first + 1).find("D-Flat's editor read this.") != std::string::npos);
    // The status line at the foot of the terminal's screen, whatever its size.
    const unsigned status = m.find("Line:    1  Col:   1");
    CHECK(status + 2 >= m.vt.rows);
    CHECK(any_above(m.vt, 0x2500)); // (UTF-8: the frames' lines)
    CHECK(m.vt.unknown == 0);
    CHECK(m.vt.mouse_buttons && m.vt.mouse_sgr);

    // Ctrl+End, a line typed; Alt+F, S: saved where it came from.
    m.send(CTRL_END);
    m.send("\rTyped on COM1.");
    REQUIRE(m.find("Typed on COM1.") == first + 2);
    REQUIRE(m.vt.row(status).find('*') != std::string::npos);
    m.send(ALT_F);
    REQUIRE(m.shows("Save as"));
    m.send("s");
    REQUIRE(m.gone("Save as"));
    REQUIRE(m.wait([&] { return m.vt.row(status).find('*') == std::string::npos; }));

    // Alt+X: EDIT ends, the far end as it was, the shell's prompt.
    m.send(ALT_X);
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());

    const std::string want = "Hello from the OO-2.\r\nD-Flat's editor read this.\r\nTyped on COM1.\r\n";
    const std::vector<uint8_t> got = m.system_file("Docs/hello.txt");
    if (std::string(got.begin(), got.end()) != want)
        std::printf("  hello.txt holds \"%s\"\n", std::string(got.begin(), got.end()).c_str());
    CHECK(std::string(got.begin(), got.end()) == want);
}

// Guards EDIT not starting on COM1, its screen not the terminal's size, a key lost, the file not written, or the far
// end left on the second screen with the mouse's reports on: the done-when, at 80 x 24.
TEST(edit_on_com1_opens_edits_and_saves_a_file_at_80x24)
{
    edit_saves(80, 24);
}

// The same at a larger terminal, 132 x 43: EDIT's screen its size.
TEST(edit_on_com1_opens_edits_and_saves_a_file_on_a_larger_terminal)
{
    edit_saves(132, 43);
}

// Guards the function keys, the arrows, a lone Esc, Alt and the mouse not reaching EDIT from the terminal: F1 opens
// help, Down moves the cursor, Esc (alone, then 100 ms) closes a menu and a key after it is typed, a click on File
// opens its menu, and Ctrl+L after the terminal is made larger asks again and redraws at the new size.
TEST(edit_on_com1_takes_function_keys_arrows_esc_alt_the_mouse_and_ctrl_l)
{
    Far m(DFCARD);
    const unsigned first = edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    const unsigned status = m.find("Line:    1  Col:   1");
    m.send(DOWN);
    REQUIRE(m.wait([&] { return m.vt.row(status).find("Line:    2") != std::string::npos; }));

    m.send(F1);
    REQUIRE(m.shows("The Edit Document Window"));
    m.esc();
    REQUIRE(m.gone("The Edit Document Window"));
    REQUIRE(m.find("D-Flat's editor read this.") == first + 1);

    // Alt+F, then Esc alone: the menu closed; x after it, typed into the text.
    m.send(ALT_F);
    REQUIRE(m.shows("Save as"));
    m.esc();
    REQUIRE(m.gone("Save as"));
    m.esc();
    m.send("x");
    REQUIRE(m.wait([&] { return m.vt.row(first + 1).find("xD-Flat") != std::string::npos; }));

    // The mouse: a click on the menu bar's File.
    const unsigned file = m.vt.column(1, "File");
    REQUIRE(file < m.vt.cols);
    m.click(file + 1, 1);
    REQUIRE(m.shows("Save as"));
    m.esc();
    REQUIRE(m.gone("Save as"));

    // The terminal's window made 100 x 30; Ctrl+L: asked again, the whole screen sent at the new size.
    m.vt.resize(100, 30);
    m.send(CTRL_L);
    REQUIRE(m.shows("Edit 1.0"));
    REQUIRE(m.wait([&] { return m.vt.find("Line:") + 2 >= m.vt.rows && m.vt.find("Line:") > 24; }));
    CHECK(m.find("xD-Flat's editor read this.") == first + 1);

    // Alt+X; changed: the question, N.
    m.send(ALT_X);
    REQUIRE(m.shows("Save it now?"));
    m.send("n");
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
}

// Guards a drag on the scroll bar not reaching EDIT: a file longer than the screen, its scroll bar's thumb dragged to
// the foot, the text moved on.
TEST(edit_on_com1_scrolls_by_a_drag_on_the_scroll_bar)
{
    Far m(DFCARD);
    edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    for (int i = 0; i < 40; ++i)
        m.send("\rline " + std::to_string(i));
    // (oodos#222) Until every key is read and acted on and COM1 has sent all EDIT wrote (settle: its ring empty, the
    // UART's transmitter empty), then the screen read. The limit is a failure bound only: EDIT writes some 40 KB to
    // the terminal for these 40 lines, about 42 s of the machine's at 9,600 baud (EDIT's output volume is an oodos
    // issue of its own).
    REQUIRE(m.settle(120000));
    REQUIRE(m.shows("line 39"));
    m.send("\x1b[1;5H"); // Ctrl+Home: the top
    REQUIRE(m.shows("Hello from the OO-2."));
    // The scroll bar: the right frame's column, from below the title to above the foot; its thumb at the top.
    const unsigned x = m.vt.cols - 1;
    unsigned top = 3, foot = m.vt.rows - 3;
    m.send("\x1b[<0;" + std::to_string(x + 1) + ";" + std::to_string(top + 1) + "M");
    m.send("\x1b[<32;" + std::to_string(x + 1) + ";" + std::to_string(foot + 1) + "M");
    m.send("\x1b[<0;" + std::to_string(x + 1) + ";" + std::to_string(foot + 1) + "m");
    REQUIRE(m.gone("Hello from the OO-2."));
    m.send(ALT_X);
    REQUIRE(m.shows("Save it now?"));
    m.send("n");
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
}

// Guards a terminal that reads no UTF-8 sent it: with the probe's character answered as three cells, EDIT's frames
// come in ASCII, nothing past 0x7F.
TEST(edit_on_an_ascii_terminal_draws_its_frames_in_ascii)
{
    Far m(DFCARD);
    m.vt.utf8 = false;
    edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    CHECK(!any_above(m.vt, 0x80));
    CHECK(m.vt.unknown == 0);
    m.send(ALT_X);
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
}

// Guards the far end left on the second screen, its mouse's reports on, when the program doesn't end by its menu:
// EDIT on COM1 killed by KILL from the main screen's shell.
TEST(edit_on_com1_killed_from_terminal_0_leaves_the_far_end_as_it_was)
{
    Far m(DFCARD);
    edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    REQUIRE(m.vt.on_alt && m.vt.mouse_sgr);
    m.main_screen = true;
    REQUIRE(screen_ready(m));
    m.feed();
    // (oodos#207) JOBS's lines as they are sent to the main screen (its output stream), its prompt after them.
    const size_t from = m.stream->term[0].size();
    REQUIRE(m.rig.type_usb("JOBS\r"));
    REQUIRE(m.wait([&] { return line_and_prompt(m.stream->term[0].substr(from), PROMPT); }));
    const std::string jobs = m.stream->term[0].substr(from);
    unsigned id = 0;
    for (size_t at = 0, e; (e = jobs.find("\r\n", at)) != std::string::npos && !id; at = e + 2)
    {
        const std::string r = jobs.substr(at, e - at);
        if (r.find("EDIT") == std::string::npos || std::sscanf(r.c_str(), "%u", &id) != 1)
            id = 0;
    }
    REQUIRE(id != 0);
    REQUIRE(m.rig.type_usb("KILL " + std::to_string(id) + "\r"));
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
}

// ---- Break on COM1 (OODOS 2.14, oodos issue 174) -------------------------------------------------------------------

// Guards a break on COM1's line not reaching COM1's program (a stuck one there ended only by KILL from another
// terminal), or the keys typed for it reaching the shell after: SPIN, in a loop in its own code on COM1, with a line
// typed ahead, is ended by a break, the shell says so and gives its prompt, and the line typed ahead is gone.
TEST(a_break_on_com1_ends_com1s_program_and_throws_away_the_keys_typed_ahead)
{
    Far m(PROGCARD);
    m.command("SPIN");
    REQUIRE(m.until("spin: going"));
    const std::string ahead = "ECHO typed ahead\r";
    m.send(ahead);
    REQUIRE(m.wait([&] { return m.com1_keys() == ahead.size(); })); // (oodos#207: the line in the key queue)
    m.send_break();
    REQUIRE(m.until("SPIN: ended by Break\r\n"));
    REQUIRE(m.at_prompt());
    REQUIRE(m.settle()); // (oodos#207: every key read and acted on, in place of a fixed time)
    CHECK(m.out.find("typed ahead", m.mark) == std::string::npos);
    m.command("ECHO after");
    REQUIRE(m.until("after\r\n"));
    CHECK(m.stream->term[0].find("Break") == std::string::npos); // (the main screen told nothing: its output)
}

// Guards a break at COM1's prompt doing nothing, running the line, or counting toward the main screen's Break twice for
// the ROM's monitor: COM1's shell ends and starts again at once, its prompt on a new line, saying nothing, the line
// typed dropped; a second break, sent once the new prompt has come (waited on, not a fixed time: oodos#214), leaves it
// at its prompt too. Time is this test's subject: a second Break counts toward the monitor only within the kernel's
// window (oscall.s's BREAK_MS, read from it by CMakeLists.txt), so the machine's own time between the two, by its
// cycles, is checked to be inside it; past it the test would pass without testing what it names.
TEST(a_break_at_com1s_prompt_gives_a_new_prompt_and_twice_never_the_monitor)
{
    Far m(PROGCARD);
    m.send("ECHO not run");
    REQUIRE(m.until("ECHO not run")); // (oodos#207: echoed, in place of a fixed time)
    m.feed();
    m.mark = m.out.size();
    const uint64_t first = m.rig.cycles();
    m.send_break();
    REQUIRE(m.at_prompt()); // (the new prompt, then the second break)
    const uint64_t gap = m.rig.cycles() - first;
    m.send_break();
    CHECK(gap * 1000u < static_cast<uint64_t>(OODOS_BREAK_MS) * m.rig.cpu_hz()); // (within the window: see above)
    REQUIRE(m.at_prompt());
    REQUIRE(m.settle()); // ((oodos#222) every byte read and acted on, the machine idle: in place of 1.5 s)
    const size_t typed = m.out.find("ECHO not run\r\n" + PROMPT); // (the new prompt on a line of its own)
    REQUIRE(typed != std::string::npos);
    CHECK(m.out.find("not run\r\n", typed + 6) == std::string::npos); // (the line not run)
    CHECK(m.out.find("OODOS: Break") == std::string::npos);
    CHECK(m.out.find(MONITOR) == std::string::npos);
    m.command("ECHO after");
    REQUIRE(m.until("after\r\n"));
}

// Guards ^C on COM1 taken for Break (it is EDIT's Copy and Basic's own break): KEYS on COM1 reads it as a key, 03, and
// runs on.
TEST(ctrl_c_on_com1_is_a_key_for_the_program)
{
    Far m(PROGCARD);
    m.command("KEYS");
    REQUIRE(m.until("keys: ready\r\n"));
    m.send("\x03");
    REQUIRE(m.until("03 "));
    m.send(".");
    REQUIRE(m.until("keys: end\r\n"));
    REQUIRE(m.at_prompt());
}

// ---- the far end's title (2.14, oodos issue 189) -----------------------------------------------------------------

// Guards the far end not told which program has COM1 (the apps' COM1 Terminal says it in its status bar), or told the
// wrong one after: EDIT's name as the terminal's title (OSC 2) once it has the screen, the shell's once it gives it
// back, and neither drawn on the screen.
TEST(edit_on_com1_names_itself_in_the_terminals_title_and_the_shell_after)
{
    Far m(DFCARD);
    edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    REQUIRE(m.wait([&] { return m.vt.title == "EDIT"; }));
    CHECK(m.vt.unknown == 0);
    m.send(ALT_X);
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
    CHECK(m.wait([&] { return m.vt.title == "SHELL"; }));
    if (m.vt.title != "SHELL")
        std::printf("  the title after EDIT: \"%s\"\n", m.vt.title.c_str());
    CHECK(m.vt.find("]2;") == m.vt.rows);
}

// ---- what a repaint and a keystroke cost -------------------------------------------------------------------------

// Guards OODOS sending the whole screen for each change, or sending on while nothing changes: a key typed sends far
// less than the screen, and a second idle less again. The bytes are said, a measurement, not a check.
TEST(edit_on_com1_sends_only_what_changed)
{
    Far m(DFCARD);
    const unsigned first = edit_up(m, "Docs/hello.txt", "Hello from the OO-2.");
    REQUIRE(m.settle());
    unsigned long b = m.vt.bytes;
    m.send(CTRL_L);
    REQUIRE(m.settle());
    const unsigned long repaint = m.vt.bytes - b;
    b = m.vt.bytes;
    m.send("y");
    REQUIRE(m.wait([&] { return m.vt.row(first).find("yHello") != std::string::npos; }));
    REQUIRE(m.settle());
    const unsigned long key = m.vt.bytes - b;
    std::printf("  80 x 24: a repaint (Ctrl+L, the ask with it) %lu bytes; a key typed %lu bytes\n", repaint, key);
    CHECK(key * 10 < repaint);
    b = m.vt.bytes;
    // (oodos#222) Kept as a span: what EDIT sends while idle, over IDLE_MS of the machine's (its status line's clock
    // may change meanwhile). The bytes over a time are the measure, so no condition ends it; settle() above has
    // already seen the key's answer all sent.
    constexpr unsigned IDLE_MS = 1000;
    m.run(IDLE_MS);
    CHECK((m.vt.bytes - b) * 10 < repaint); // (idle: next to nothing; the status line's clock may change meanwhile)
    m.send(ALT_X);
    REQUIRE(m.shows("Save it now?"));
    m.send("n");
    REQUIRE(m.restored());
}

// ---- HELP and Basic's IDE ----------------------------------------------------------------------------------------

// Guards HELP's full screen and Basic's IDE not opening on COM1 (they link the same port): each opens on the
// terminal's second screen, and Esc or Alt+X gives it back.
TEST(help_and_basics_ide_open_on_com1)
{
    Far m(HELPCARD);
    m.command("HELP");
    REQUIRE(m.wait([&] { return m.vt.on_alt; }));
    REQUIRE(m.shows("3 books"));
    CHECK(m.shows("OODOS  the system"));
    m.esc();
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());

    m.command("BASIC");
    REQUIRE(m.wait([&] { return m.vt.on_alt; }, 60000));
    REQUIRE(m.shows("Basic 2.0", 60000));
    m.send(ALT_X);
    REQUIRE(m.restored());
    REQUIRE(m.at_prompt());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
