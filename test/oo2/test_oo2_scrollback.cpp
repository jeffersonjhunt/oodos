/**
 * @file test_oo2_scrollback.cpp
 * @brief OODOS 2.10's console scrollback (oodos issue 28, console.s): the lines that scroll off the screen kept on the
 * video card, looked back at with the USB keyboard's Shift+PgUp, Shift+PgDn, Shift+Up and Shift+Down, Esc or any
 * other key back to the end; on the console only, never while a program holds the display.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted from progcard.img to the shell's prompt (kernel_rig.h); keys typed on the USB card's keyboard by the test
 * API's usb_key(). What the screen shows is the rig's screen_text(), which reads layer 0's text through its MAP and
 * VSCROLL: the screen's text surface at the end, the view while looking back. The bar is layer 1's top row, read from
 * its handle. Lines come from LINES.816 (progs/lines.c: a line is 207 characters, so three rows on the screen, the
 * third ending in its number) and from the shell's DIR.
 *
 * (oodos issue 74) The mouse's wheel moves the view too, a line a step, by the same rule: turned by the USB card's
 * mouse_wheel() (less than 0 up, toward the top, as the Mac app and the web page send it); DEVT (progs/devt.c) holds
 * the display or reads the mouse's events, for the cases where the wheel is a program's.
 *
 * With OODOS_SHOTS set to a folder, the cases also write the frames of the four states there as PPM files (the end,
 * a page back, the oldest line kept, new lines below while looking back), for a person to look at; nothing is
 * checked against them.
 */

#include "kernel_rig.h"

#include "os.h"
#include "usb_card.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    constexpr uint8_t VIDEO_MODULE = 9;
    // HID usages (the keyboard page): left Shift, Esc, the page keys and the arrows, Pause (Break).
    constexpr uint8_t LEFT_SHIFT = 0xE1, ESC = 0x29, PAGE_UP = 0x4B, PAGE_DOWN = 0x4E, UP = 0x52, DOWN = 0x51,
                      LEFT = 0x50;
    constexpr uint8_t PAUSE = 0x48;
    constexpr uint16_t K_H_TEXT = 0x42, K_H_VIEW = 0x46, K_H_BAR = 0x47; // kernel.inc's
    constexpr unsigned ROWS = 30, COLS = 80, W = 640, H = 480;
    // The card's registers (oo-2's hw/design.md): CTRL, and layer 0's MAP.
    constexpr uint16_t CTRL = 0x00, L0_MAP = 0x11;
    constexpr uint8_t CTRL_L1 = 0x04;


    std::vector<std::string> rows_of(const std::string &s)
    {
        std::vector<std::string> v;
        size_t at = 0;
        for (size_t nl; (nl = s.find('\n', at)) != std::string::npos; at = nl + 1)
            v.push_back(s.substr(at, nl - at));
        return v;
    }

    /// The kit booted from progcard.img to the shell's prompt: (2.13, oodos#95) the main screen's, whose terminal the
    /// scrollback is, typed on the USB keyboard and read from the screen's text (its lines, not the view's).
    struct Console : Boot
    {
        Console() : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(VIDEO_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }
        /// A few frames on, so the frame and the registers show what the last vertical blank latched.
        void frames()
        {
            const uint64_t f = rig.session().video_frames();
            while (rig.session().video_frames() < f + 3)
                rig.run_for(ms(5));
        }
        /// (oodos#207) What the keyboard and the mouse sent acted on: every key change reported (the USB card's queue
        /// empty, its interrupt served), terminal 0's key queue read, the scrollback's asking (kbd.s's sb_req and
        /// sb_end) done, and no one inside a console call on terminal 0 (its lock, cl_own, free): the view drawn.
        /// Whether or not a program goes on printing meanwhile.
        bool acted() const
        {
            const auto at = [&](const char *name) {
                const auto a = rig.label_long(name);
                REQUIRE(a.has_value());
                return *a;
            };
            const auto *usb = const_cast<Rig &>(rig).session().machine().find<ooe::emu::UsbCard>();
            REQUIRE(usb != nullptr);
            return usb->queued() == 0 && !usb->irq() && word(at("sb_req")) == 0 &&
                   rig.peek_physical(at("sb_end")) == 0 && word(at("cl_own")) == 0 &&
                   rig.peek_physical(at("kq_head")) == rig.peek_physical(at("kq_tail"));
        }
        /// Until acted(), then a few frames so the frame shows it.
        void act()
        {
            const bool got = run_until(*this, [&] { return acted(); }, 5000);
            if (!got)
                std::printf("  the keys or the wheel not acted on\n");
            REQUIRE(got);
            frames();
        }
        /// A key pressed and let go on the USB keyboard, Shift held round it if `shift`, then the console until it
        /// has acted on it (act) and a frame to show it.
        void key(uint8_t usage, bool shift = false)
        {
            REQUIRE((!shift || rig.usb_key(LEFT_SHIFT, true)) && rig.usb_key(usage, true) &&
                    rig.usb_key(usage, false) && (!shift || rig.usb_key(LEFT_SHIFT, false)));
            act();
        }
        /// The screen's rows as layer 0 shows them.
        std::vector<std::string> screen() const { return rows_of(rig.screen_text()); }
        /// Layer 0 shows the view (looking back), and layer 1 the bar.
        bool looking() const
        {
            const ooe::emu::DpCard &c = card();
            return (c.peek(L0_MAP) | c.peek(L0_MAP + 1) << 8) == K_H_VIEW && (c.peek(CTRL) & CTRL_L1);
        }
        /// Layer 0 shows the screen's text surface, layer 1 off: the end, as before 2.10.
        bool at_end() const
        {
            const ooe::emu::DpCard &c = card();
            return (c.peek(L0_MAP) | c.peek(L0_MAP + 1) << 8) == K_H_TEXT && c.peek(CTRL) == 0x03;
        }
        /// The bar's words: layer 1's top row.
        std::string bar() const
        {
            const std::vector<uint8_t> b = card().handle_read(K_H_BAR, 0, COLS * 2);
            std::string s;
            for (size_t i = 0; i < b.size(); i += 2)
                s += b[i] >= 0x20 && b[i] < 0x7F ? static_cast<char>(b[i]) : '.';
            s.erase(s.find_last_not_of(' ') + 1);
            return s;
        }
        /// With OODOS_SHOTS set: the last frame as <folder>/<name>.ppm.
        void shot(const char *name)
        {
            const char *dir = std::getenv("OODOS_SHOTS");
            if (!dir || !*dir)
                return;
            const uint32_t *f = rig.session().video_frame();
            REQUIRE(f != nullptr);
            const std::string path = std::string(dir) + "/" + name + ".ppm";
            FILE *o = std::fopen(path.c_str(), "wb");
            REQUIRE(o != nullptr);
            std::fprintf(o, "P6\n%u %u\n255\n", W, H);
            for (unsigned i = 0; i < W * H; ++i)
            {
                const uint8_t px[3] = {static_cast<uint8_t>(f[i]), static_cast<uint8_t>(f[i] >> 8),
                                       static_cast<uint8_t>(f[i] >> 16)};
                std::fwrite(px, 1, 3, o);
            }
            std::fclose(o);
        }
        /// The mouse's wheel turned `steps` (less than 0 up), then the console until it has acted (act) and a frame.
        void wheel(int steps)
        {
            REQUIRE(rig.session().usb() != nullptr);
            rig.session().usb()->mouse_wheel(steps);
            act();
        }
        /// The wheel turned `steps` for a program reading the mouse: until the card's report is served and its event
        /// is in terminal 0's input queue, waiting for the program (whose next console call does the scrollback's
        /// asking, if any).
        void wheel_queued(int steps)
        {
            REQUIRE(rig.session().usb() != nullptr);
            rig.session().usb()->mouse_wheel(steps);
            const auto head = rig.label_long("iq_head"), tail = rig.label_long("iq_tail");
            REQUIRE(head.has_value() && tail.has_value());
            const bool got = run_until(*this, [&] {
                return !rig.session().usb()->irq() && rig.peek_physical(*head) != rig.peek_physical(*tail);
            }, 5000);
            if (!got)
                std::printf("  no wheel event queued\n");
            REQUIRE(got);
        }
        /// DEVT run with `script`, its "sync 1" waited for: its `go` byte's address.
        uint32_t devt(const std::string &script)
        {
            const auto a = start_at(*this, "DEVT " + script, "devt");
            REQUIRE(a.count("go"));
            REQUIRE(until("sync 1\r\n"));
            return a.at("go");
        }
        /// IN_READ's line ("ir: e=0 n=N"), its events' lines and IN_CLOSE's after them: IE_Z of each IEK_MOUSE event,
        /// summed (the card may latch the steps in one event or several).
        int wheel_read()
        {
            REQUIRE(until("ic: "));
            const size_t from = out.rfind("ir: e=0 n=");
            REQUIRE(from != std::string::npos);
            std::vector<std::string> lines = rows_of(out.substr(from, out.rfind("ic: ") - from));
            REQUIRE(!lines.empty());
            const unsigned long n = std::strtoul(lines[0].c_str() + 10, nullptr, 16);
            int z = 0;
            unsigned long seen_ev = 0;
            for (const std::string &l : lines)
            {
                unsigned long f[10] = {};
                if (std::sscanf(l.c_str(), "ev %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx", &f[0], &f[1], &f[2], &f[3],
                                &f[4], &f[5], &f[6], &f[7], &f[8], &f[9]) != 10)
                    continue;
                ++seen_ev;
                if (f[0] == IEK_MOUSE)
                    z += static_cast<int8_t>(f[8]);
            }
            CHECK(seen_ev == n);
            return z;
        }
        /// `line` run at the prompt and the prompt waited for.
        void run(const std::string &line)
        {
            command(*this, line);
            REQUIRE(prompt(*this));
            frames();
        }
    };

    bool has(const std::string &s, const std::string &what)
    {
        const bool got = s.find(what) != std::string::npos;
        if (!got)
            std::printf("  no \"%s\" in \"%s\"\n", what.c_str(), s.c_str());
        return got;
    }
} // namespace

// The keys move the view and come back: Shift+PgUp shows the page before the screen (its last row the screen's first,
// the bar saying how far back), Shift+Up and Shift+Down a line, Shift+PgDn back to the end; at the oldest line kept the
// bar says so; Esc goes back to the end from anywhere. Guards a view off by a row or a page, the ring read in the wrong
// place, and a way back that leaves the view or the bar showing.
TEST(the_keys_move_the_view_and_come_back_to_the_end)
{
    Console m;
    m.run("DIR /System/Commands");
    m.run("LINES A 12");
    CHECK(m.at_end());
    m.shot("1-the-end");
    const std::vector<std::string> live = m.screen();
    REQUIRE(live.size() == ROWS);

    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    m.shot("2-a-page-back");
    const std::vector<std::string> page = m.screen();
    REQUIRE(page.size() == ROWS);
    CHECK(page[ROWS - 1] == live[0]);          // a page back: 29 rows, the screen's first row last
    CHECK(page[ROWS - 2] != live[0]);
    CHECK(has(m.bar(), " 29 of "));
    CHECK(has(m.bar(), " lines back"));
    CHECK(has(m.bar(), "Esc the end"));

    m.key(UP, true);
    REQUIRE(m.looking());
    const std::vector<std::string> up = m.screen();
    for (unsigned r = 0; r + 1 < ROWS; ++r)
        CHECK(up[r + 1] == page[r]);           // a line further back: every row one down
    CHECK(has(m.bar(), " 30 of "));
    m.key(DOWN, true);
    CHECK(m.screen() == page);

    m.key(PAGE_DOWN, true);                    // forward a page: the end
    CHECK(m.at_end());
    CHECK(m.screen() == live);

    // Back as far as it goes: the oldest line kept, the boot's first on the screen.
    for (unsigned i = 0; i < 40 && m.bar().find("the oldest line kept") == std::string::npos; ++i)
        m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    CHECK(has(m.bar(), "the oldest line kept (up to 1,000)"));
    m.shot("3-the-oldest-line");
    const std::vector<std::string> oldest = m.screen();
    m.key(UP, true);
    CHECK(m.screen() == oldest);               // no further back
    CHECK(has(oldest[0] + oldest[1], "OODOS"));

    m.key(ESC);                                // Esc: the end, from anywhere
    CHECK(m.at_end());
    CHECK(m.screen() == live);
}

// Esc and Shift's keys are the scrollback's while it looks back and while a program reads the console: KEYS (CON_IN)
// gets neither Esc nor Shift+Up's character; any other key goes back to the end and still reaches the program. Guards
// the keys leaking to the program, or a key lost on the way back.
TEST(esc_is_taken_and_any_other_key_goes_back_and_reaches_the_program)
{
    Console m;
    m.run("LINES A 12");
    command(m, "KEYS");
    REQUIRE(m.until("keys: ready\r\n"));
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    m.key(UP, true);                           // (the card's character for Up, $0B, taken with it)
    m.key(ESC);
    CHECK(m.at_end());
    REQUIRE(m.rig.type_usb("A"));
    REQUIRE(m.until("41 "));
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    REQUIRE(m.rig.type_usb("B"));              // any other key: the end, and the key the program's
    REQUIRE(m.until("42 "));
    m.frames();
    CHECK(m.at_end());
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    CHECK(m.said("keys: ready\r\n41 42 2E \r\nkeys: end\r\n")); // no 1B, no 0B
}

// A program at the console that asked for CON_MODE's CNM_KEYS doesn't get Shift with Page Up, Page Down, Up or Down:
// the console keeps them for looking back (the owner's change to 2.8's freeze, 2026-12-15), as a terminal window
// keeps Shift+PgUp; Shift with another key still comes as its sequence. Guards a scrollback key reaching the program
// as well as moving the view, or the console taking more than those four.
TEST(a_program_with_cnm_keys_at_the_console_doesnt_get_the_scrollbacks_keys)
{
    Console m;
    m.run("LINES A 12");
    command(m, "KEYS M");
    REQUIRE(m.until("keys: ready\r\n"));
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    m.key(UP, true);
    m.key(DOWN, true);
    m.key(PAGE_DOWN, true);
    CHECK(m.at_end());
    m.key(LEFT, true);                         // Shift+Left: the program's, ESC [ 1 ; 2 D
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    CHECK(m.said("keys: ready\r\n1B 5B 31 3B 32 44 2E \r\nkeys: end\r\n"));
}

// A program that holds the display gets Shift's keys as it always did: VIDT, waiting for a key at each step, takes
// Shift+Up's character and goes on, and no view or bar is put on its screen; given back, the console is at its end.
// Guards the scrollback taking EDIT's or BASIC's keys, or drawing over a program's screen.
TEST(a_program_holding_the_display_gets_the_keys_as_ever)
{
    Console m;
    m.run("LINES A 12");
    command(m, "VIDT draw");
    REQUIRE(m.until("vidt: filled\r\n"));
    m.frames();
    const uint8_t ctrl = m.card().peek(CTRL);
    m.key(PAGE_UP, true);                      // (no character: VIDT sees nothing, as before)
    CHECK(m.card().peek(CTRL) == ctrl);
    CHECK((m.card().peek(L0_MAP) | m.card().peek(L0_MAP + 1) << 8) != K_H_VIEW);
    m.key(UP, true);                           // Shift+Up's character: VIDT's key
    REQUIRE(m.until("vidt: palette\r\n"));
    CHECK(m.card().peek(CTRL) == ctrl);
    REQUIRE(m.rig.usb_key(PAUSE, true) && m.rig.usb_key(PAUSE, false)); // Break: the display given back
    REQUIRE(prompt(m));
    m.frames();
    CHECK(m.at_end());
    m.key(PAGE_UP, true);                      // the console's again: its scrollback works
    CHECK(m.looking());
    m.key(ESC);
    CHECK(m.at_end());
}

// CLS clears the screen and keeps the scrollback, what the screen showed among it; CLEAR and ^L empty it. Guards the
// lines kept thrown away by CLS, or kept by CLEAR.
TEST(cls_keeps_the_scrollback_and_clear_and_ctrl_l_empty_it)
{
    Console m;
    m.run("LINES A 12");
    REQUIRE(usb_clear(m, "CLS"));
    m.frames();
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    std::string back;
    for (const std::string &r : m.screen())
        back += r + "\n";
    CHECK(has(back, "lines A: done"));         // the screen's last lines, kept by CLS
    m.key(ESC);
    CHECK(m.at_end());

    REQUIRE(usb_clear(m, "CLEAR"));
    m.frames();
    m.key(PAGE_UP, true);
    CHECK(m.at_end());                         // nothing kept: nothing to look back at

    m.run("LINES A 12");
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    m.key(ESC);
    REQUIRE(m.rig.usb_key(0xE0, true) && m.rig.usb_key(0x0F, true) && m.rig.usb_key(0x0F, false) &&
            m.rig.usb_key(0xE0, false)); // ^L at the prompt: Left Ctrl and L's usage
    REQUIRE(settle(m)); // (the shell has taken it and is waiting for the next key)
    m.frames();
    m.key(PAGE_UP, true);
    CHECK(m.at_end());
}

// Output while looking back doesn't move the view: LINES prints without end, the view stays as it was, and the bar
// says new lines came below; Esc shows the screen, the newest lines on it. Guards the view following the output, or
// the screen's own scroll moving the view.
TEST(output_while_looking_back_keeps_the_view)
{
    Console m;
    m.run("DIR /System/Commands");
    command(m, "LINES B 0");
    REQUIRE(m.until("BBBB 0040"));
    m.key(PAGE_UP, true);
    REQUIRE(m.looking());
    const std::vector<std::string> view = m.screen();
    REQUIRE(m.until("BBBB 0080"));             // more lines printed behind the view
    m.frames();
    CHECK(m.looking());
    CHECK(m.screen() == view);
    CHECK(has(m.bar(), "new lines below"));
    CHECK(has(m.bar(), "Esc the end"));        // the words whole on the row, however many lines back
    m.shot("4-new-lines-below");
    m.key(ESC);
    CHECK(m.at_end());
    std::string now;
    for (const std::string &r : m.screen())
        now += r;
    CHECK(now != std::string());
    CHECK(m.screen() != view);
    REQUIRE(m.rig.usb_key(PAUSE, true) && m.rig.usb_key(PAUSE, false)); // Break ends LINES
    REQUIRE(prompt(m));
}

// (oodos issue 74) The wheel moves the view a line a step, as Shift+Up and Shift+Down do: up a step is a line back,
// down forward, down at the end nothing. Guards the wheel not reaching the console (its interrupt off with no program
// reading the mouse), its way turned round, or a step taken as more than a line.
TEST(the_wheel_moves_the_view_a_line_a_step)
{
    Console m;
    m.run("DIR /System/Commands");
    m.run("LINES A 12");
    CHECK(m.at_end());
    const std::vector<std::string> live = m.screen();
    REQUIRE(live.size() == ROWS);

    m.wheel(-1);
    REQUIRE(m.looking());
    const std::vector<std::string> one = m.screen();
    REQUIRE(one.size() == ROWS);
    for (unsigned r = 0; r + 1 < ROWS; ++r)
        CHECK(one[r + 1] == live[r]);          // a line back: every row one down
    CHECK(has(m.bar(), " 1 of "));
    CHECK(has(m.bar(), " lines back"));

    m.wheel(-3);
    CHECK(has(m.bar(), " 4 of "));
    m.wheel(3);
    CHECK(m.screen() == one);
    m.wheel(1);                                // down to the end
    CHECK(m.at_end());
    CHECK(m.screen() == live);
    m.wheel(1);                                // and no further
    CHECK(m.at_end());
    CHECK(m.screen() == live);
}

// A program that holds the display gets the wheel as ever, in its mouse events' IE_Z, and no view or bar is put on its
// screen; given back, the console is at its end, nothing left asked for. Guards the scrollback taking EDIT's or a
// game's wheel, or drawing over a program's screen.
TEST(a_program_holding_the_display_gets_the_wheel_and_the_view_stays)
{
    Console m;
    m.run("LINES A 12");
    const uint32_t go = m.devt("vo;io " + std::to_string(INK_MOUSE) + " 0;sync 1;ir 64 0;ic;vc");
    m.frames();
    const uint8_t ctrl = m.card().peek(CTRL);
    m.wheel(-2);
    m.wheel(-1);
    CHECK(m.card().peek(CTRL) == ctrl);
    CHECK((m.card().peek(L0_MAP) | m.card().peek(L0_MAP + 1) << 8) != K_H_VIEW);
    m.rig.poke_physical(go, 1);
    CHECK(m.wheel_read() == -3);
    REQUIRE(m.until("devt: end\r\n"));
    REQUIRE(prompt(m));
    m.frames();
    CHECK(m.at_end());
}

// A program at the console that reads the mouse (IN_OPEN with INK_MOUSE, not INO_TAKE) still gets the wheel in IE_Z,
// and the console looks back too, as with Shift's keys, whose events it gets as well; one that took the keys with
// INO_TAKE, the foreground, gets the wheel alone. Guards a wheel taken from a program that asked for it, or the
// console moving under a program that took the input.
TEST(a_program_reading_the_mouse_gets_the_wheel_and_ino_take_keeps_it)
{
    Console m;
    m.run("DIR /System/Commands");
    m.run("LINES A 12");
    char script[64];
    std::snprintf(script, sizeof script, "io %u 0;sync 1;ir 64 0;ic", static_cast<unsigned>(INK_MOUSE));
    uint32_t go = m.devt(script);
    m.wheel_queued(-1);
    m.rig.poke_physical(go, 1);
    CHECK(m.wheel_read() == -1);
    REQUIRE(m.until("devt: end\r\n"));
    REQUIRE(prompt(m));
    m.frames();
    CHECK(m.looking());                        // (asked at the wheel, done at DEVT's next line)
    m.key(ESC);
    REQUIRE(m.at_end());

    std::snprintf(script, sizeof script, "io %u %u;sync 1;ir 64 0;ic", static_cast<unsigned>(INK_MOUSE),
                  static_cast<unsigned>(INO_TAKE));
    go = m.devt(script);
    m.wheel_queued(-1);
    m.rig.poke_physical(go, 1);
    CHECK(m.wheel_read() == -1);
    REQUIRE(m.until("devt: end\r\n"));
    REQUIRE(prompt(m));
    m.frames();
    CHECK(m.at_end());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
