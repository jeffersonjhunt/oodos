/**
 * @file test_oo2_kbd.cpp
 * @brief OODOS 2.x's console input (S4's P9, hw/future/s-usbkbd.md): the USB keyboard's keys and COM1's, each on its
 * interrupt, in one key queue that CON_IN, CON_STATUS and the kernel's console read.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted as S4's test boots (kernel_rig.h); keys typed on the USB card's keyboard by the test API's type_usb() and
 * usb_key() (a HID usage at a time, at the keyboard's pace), and on COM1 by type(). The program, progs/keys.s, is a
 * .816 the shell runs as KEYS, its name typed at the prompt (build 9: until then an OO2P image at $020000, started
 * by a debugging kernel's ^R); it says each key it reads in hex, after CON_STATUS said one was waiting.
 *
 * The cases: keys on the USB keyboard reach the shell and a program's CON_STATUS and CON_IN, ^C among them as on
 * COM1; COM1's and the USB keyboard's keys interleaved, in the order typed; a full queue drops the newest keys and
 * counts them, the count said by ^T; ^T and the echo at the kernel's console from the USB keyboard; Break (the
 * keyboard's Pause, still the NMI) ending a program waiting in CON_IN, not queued as a key. Nothing here is sized: the queue's room isn't
 * pinned (the overflow case types more keys than any byte-counted queue holds and checks that none goes unaccounted).
 */

#include "kernel_rig.h"

#include "serial_card.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    // HID usages (the USB HID usage tables' keyboard page): the letters from 'a' at 4, left Ctrl, Pause.
    constexpr uint8_t LEFT_CTRL = 0xE0, LEFT_SHIFT = 0xE1, PAUSE = 0x48;
    // (2.8) the editing keys
    constexpr uint8_t UP = 0x52, DOWN = 0x51, RIGHT = 0x4F, LEFT = 0x50, HOME = 0x4A, END = 0x4D, INSERT = 0x49,
                      DELETE = 0x4C, PAGE_UP = 0x4B, PAGE_DOWN = 0x4E;
    constexpr uint8_t letter(char c) { return static_cast<uint8_t>(0x04 + (c - 'a')); }

    uint32_t label(const Boot &m, const std::string &name)
    {
        const auto a = m.rig.label_long(name);
        if (!a)
            std::printf("  no label %s\n", name.c_str());
        REQUIRE(a.has_value());
        return *a;
    }

    /// The serial card (COM1's UART is its com(0)).
    ooe::emu::SerialCard &card1(Boot &m)
    {
        auto *card = dynamic_cast<ooe::emu::SerialCard *>(m.rig.session().device("serial"));
        REQUIRE(card != nullptr);
        return *card;
    }

    /// Ctrl and a letter on the USB keyboard: the card cooks it to $01-$1A.
    bool ctrl(Boot &m, char c)
    {
        return m.rig.usb_key(LEFT_CTRL, true) && m.rig.usb_key(letter(c), true) && m.rig.usb_key(letter(c), false) &&
               m.rig.usb_key(LEFT_CTRL, false);
    }

    /// A key pressed and let go on the USB keyboard, with a modifier held round it if `mod` isn't 0.
    bool press(Boot &m, uint8_t usage, uint8_t mod = 0)
    {
        return (!mod || m.rig.usb_key(mod, true)) && m.rig.usb_key(usage, true) && m.rig.usb_key(usage, false) &&
               (!mod || m.rig.usb_key(mod, false));
    }

    /// The kit booted to the shell's prompt (COM1's). With `screen`, (2.13, oodos#95) at the main screen's shell, whose
    /// terminal the USB keyboard's keys are: typed there, what it says read from the screen.
    struct Keys : Boot
    {
        explicit Keys(bool screen = false) : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            if (screen)
            {
                main_screen = screen_log = true;
                REQUIRE(screen_ready(*this));
            }
            out.clear();
            rig.take_output();
        }
    };
} // namespace

TEST(keys_on_the_usb_keyboard_reach_con_status_and_con_in)
{
    Keys m(true);
    // Its name typed on the USB keyboard runs it, at the main screen's shell.
    REQUIRE(m.rig.type_usb("KEYS\r"));
    REQUIRE(m.until("keys: ready\r\n"));
    // Letters, a capital and a small one, a digit and a space, as the card cooks them: typed text comes out exactly
    // as written, whatever the card's Caps Lock is (ooe-6502#66). Then ^C, which OODOS leaves to the program as
    // COM1's is.
    // (Read as the screen is sent it: KEYS's space after each key's digits too, oodos#207.)
    REQUIRE(m.rig.type_usb("Az9 "));
    REQUIRE(m.until("41 7A 39 20"));
    REQUIRE(ctrl(m, 'c'));
    REQUIRE(m.until(" 03"));
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    CHECK(m.said("41 7A 39 20 03 2E \r\nkeys: end\r\n"));
    REQUIRE(prompt(m)); // exit code 0: the shell says nothing
}

// (2.13, oodos#95) The done-when of T4: two shells at once, the main screen's and COM1's, each with its own keys, its
// own foreground program and its own output. (To 2.12 one queue took both sources' keys, in the order typed.)
TEST(two_shells_at_once_each_terminal_with_its_own_keys_foreground_program_and_output)
{
    Keys m;
    REQUIRE(screen_ready(m)); // (COM1's prompt the constructor's)
    // KEYS on each, each its terminal's foreground: a key typed on one reaches its own alone.
    command(m, "KEYS");
    REQUIRE(m.until("keys: ready\r\n"));
    usb_command(m, "KEYS");
    REQUIRE(screen_until(m, "keys: ready"));
    REQUIRE(m.rig.type_usb("AB"));
    m.rig.type("xy");
    REQUIRE(m.until("78 79 "));
    REQUIRE(screen_until(m, "41 42"));
    m.rig.type(".");
    REQUIRE(m.until("keys: end\r\n"));
    REQUIRE(prompt(m));
    CHECK(!m.said("41 ")); // the USB keys never reached COM1's program,
    CHECK(m.scr.find("keys: end") == std::string::npos); // nor its end the screen's, still reading
    CHECK(m.scr.find("78 ") == std::string::npos);
    // COM1's shell answers while the screen's program still runs; then the screen's ends.
    command(m, "ECHO from com1");
    REQUIRE(m.until("from com1\r\n"));
    REQUIRE(prompt(m));
    REQUIRE(m.rig.type_usb("."));
    const std::string o = screen_prompt(m);
    CHECK(o.find("41 42 2E \r\nkeys: end\r\n") != std::string::npos);
    CHECK(o.find("from com1") == std::string::npos);
    // Each shell's output is its own terminal's.
    usb_command(m, "ECHO from the screen");
    CHECK(screen_prompt(m).find("from the screen\r\n") != std::string::npos);
    CHECK(!m.said("from the screen"));
}

TEST(a_full_queue_drops_the_usb_keyboards_newest_keys_and_counts_them_and_holds_com1s)
{
    // (2.13, oodos#95) Each terminal has its own queue: the USB keyboard's filled by a program on the main screen that
    // reads nothing, then COM1's by one on COM1's.
    Keys m(true);
    const auto held = start_at(m, "KEYS H", "keys"); // holding: reading nothing until `go`
    REQUIRE(m.until("keys: holding\r\n"));
    // USB keys, a burst at a time at the keyboard's pace, until the kernel counts one lost (the queue's room isn't
    // the test's to know; a byte-counted queue holds fewer than 300). Lower case: two key changes a key, no Shift
    // (firmware 1.2 keeps no Caps Lock, so a capital would take Shift's two more).
    const uint32_t klost = label(m, "k_klost");
    unsigned typed = 0;
    while (m.word(klost) == 0 && typed < 300)
    {
        REQUIRE(m.rig.type_usb("abcdefghijklmnopqrst"));
        typed += 20;
        REQUIRE(keys_sent(m)); // (oodos#207: the burst reported, its last key's interrupt with it)
    }
    const unsigned lost = m.word(klost);
    REQUIRE(lost > 0);
    for (unsigned i = 0; i < 100 && m.rig.regs816().pbr != held.at("go") >> 16; ++i)
        m.rig.run_for(us(50)); // (P3: out of an interrupt's handler, which may take longer now)
    CHECK(m.rig.regs816().pbr == held.at("go") >> 16); // still spinning in its own code: the keys came by the interrupt
    m.rig.poke_physical(held.at("go"), 1);
    const std::string o = screen_prompt(m); // exit code 0: the shell says nothing
    const size_t at = o.find("drained ");
    REQUIRE(at != std::string::npos);
    const unsigned long kept = std::strtoul(o.c_str() + at + 8, nullptr, 10);
    if (kept + lost != typed)
        std::printf("  %lu kept and %u lost, of %u typed\n", kept, lost, typed);
    CHECK(kept + lost == typed);
    CHECK(m.word(klost) == lost);

    // COM1 typed into its own queue until the kernel holds COM1 (its interrupt off: kb_held's KB_COM1), and three
    // more: held in its FIFO, not lost.
    m.main_screen = m.screen_log = false;
    m.out.clear();
    m.seen = 0;
    m.rig.take_output();
    const auto held1 = start_at(m, "KEYS H", "keys");
    REQUIRE(m.until("keys: holding\r\n"));
    constexpr uint8_t KB_COM1 = 0x80; // kernel.inc's
    unsigned sent = 0;
    const auto com1_held = [&] { return (m.rig.peek_physical(label(m, "kb_held")) & KB_COM1) != 0; };
    while (!com1_held() && sent < 300)
    {
        const uint64_t took = m.stream->com1_rx;
        m.rig.type("1");
        ++sent;
        // ((oodos#222) Until the CPU has taken it from the UART, or the kernel holds COM1 and leaves it in the FIFO;
        // not a byte's time guessed.)
        REQUIRE(com1_took(m, took, 1, com1_held));
    }
    REQUIRE((m.rig.peek_physical(label(m, "kb_held")) & KB_COM1) != 0);
    const unsigned fifo = card1(m).com(0).rx_count();
    m.rig.type("123");
    sent += 3;
    REQUIRE(run_until(m, [&] { return card1(m).com(0).rx_count() == fifo + 3; }, 1000)); // (oodos#207: in the FIFO)
    CHECK(m.word(klost) == lost);
    m.rig.poke_physical(held1.at("go"), 1);
    REQUIRE(prompt(m));
    const size_t at1 = m.out.find("drained ");
    REQUIRE(at1 != std::string::npos);
    const unsigned long kept1 = std::strtoul(m.out.c_str() + at1 + 8, nullptr, 10);
    if (kept1 != sent)
        std::printf("  COM1: %lu kept of %u typed\n", kept1, sent);
    CHECK(kept1 == sent);
    CHECK(m.word(klost) == lost);
    // STATUS -v at the shell's prompt says the count (OOShell 12: -v's line, no longer ^T's), typed on COM1: the queue
    // takes keys again, and the shell echoes them.
    m.rig.take_output();
    m.rig.type("STATUS -v\r");
    REQUIRE(m.until("Keys:      " + std::to_string(lost) + " lost to a full queue\r\n"));
}

// Guards COM1's own bytes taken for an interrupt with no driver (reported, then the machine halted): each comes after the
// serial card's handler has emptied COM1, before it looks whether the card still interrupts.
TEST(a_byte_that_comes_while_com1s_handler_runs_is_a_key_like_another)
{
    Keys m;
    command(m, "KEYS");
    REQUIRE(m.until("keys: ready\r\n"));
    auto *card = dynamic_cast<ooe::emu::SerialCard *>(m.rig.session().device("serial"));
    REQUIRE(card != nullptr);
    m.rig.type("1");
    for (const char c : {'2', '3'})
    {
        REQUIRE(m.rig.break_at_long("k_polled", ms(1000)));
        REQUIRE(card->com(0).receive(static_cast<uint8_t>(c)));
        // (Past the break: (oodos#222) an instruction at a time until the CPU has left k_polled's first, so the
        // next break_at_long catches its next entry; not 2 us.)
        const auto polled = m.rig.label_long("k_polled");
        REQUIRE(polled.has_value());
        const auto at_polled = [&] {
            const auto &r = m.rig.regs816();
            return (uint32_t{r.pbr} << 16 | r.pc) == *polled;
        };
        for (unsigned i = 0; i < 100 && at_polled(); ++i)
            m.rig.run(1);
        REQUIRE(!at_polled());
    }
    REQUIRE(m.until("31 32 33 "));
    CHECK(m.word(label(m, "k_unc_total")) == 0);
    m.rig.type(".");
    REQUIRE(m.until("keys: end\r\n"));
    REQUIRE(prompt(m));
}

TEST(the_usb_keyboard_at_the_kernels_console_echoes_and_gives_the_status)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    CHECK(m.said("Keys: COM1 and the USB keyboard, by their interrupts, each to its terminal\r\n")); // ((2.13))
    m.out.clear();
    m.rig.take_output();
    REQUIRE(m.rig.type_usb("HELLO\r"));
    REQUIRE(m.until("HELLO\r\n"));
    CHECK(screen_until(m, "HELLO\r\n")); // (oodos#207: the kernel's echo sent to the screen too)
    REQUIRE(ctrl(m, 't'));
    REQUIRE(m.until(" bytes free\r\n"));
    CHECK(m.said("Status: up "));
    CHECK(m.said("Keys: 0 lost to a full queue\r\n"));
}

TEST(break_on_the_usb_keyboard_still_ends_a_program_waiting_in_con_in)
{
    Keys m(true); // ((2.13) the USB keyboard's keys: the main screen's terminal's)
    REQUIRE(m.rig.type_usb("KEYS\r"));
    REQUIRE(m.until("keys: ready\r\n"));
    REQUIRE(m.rig.type_usb("Q"));
    REQUIRE(m.until("51 "));
    // (oodos#207) The key read, and KEYS back in its own code, polling CON_STATUS for the next.
    REQUIRE(keys_sent(m));
    const uint8_t code = code_bank(m, "KEYS");
    REQUIRE(run_until(m, [&] { return m.rig.regs816().pbr == code; }, 5000));
    REQUIRE(m.rig.usb_key(PAUSE, true)); // Pause/Break: the NMI, never a key in the queue
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("KEYS: ended by Break\r\n"));
    // Nothing read after the "Q": Break isn't a key.
    const size_t q = m.out.find("ready\r\n51"), end = m.out.find("KEYS: ended by Break");
    REQUIRE(q != std::string::npos && end > q);
    const std::string between = m.out.substr(q + 9, end - q - 9);
    // (KEYS's space after "51"; then, from 2.17 (oodos issue 269), the shell's question of where the cursor is
    // (ESC [ 6 n) and the new line it starts before the Break message, the cursor not being at a line's start. A key
    // read would show as its two digits.)
    CHECK(between == " \x1b[6n\r\n");
    // The keyboard still types at the shell's prompt after.
    REQUIRE(prompt(m));
    REQUIRE(m.rig.type_usb("ON\r"));
    REQUIRE(m.until("ON\r\n"));
    CHECK(!m.rig.stopped());
}

// ---- (2.8) CON_MODE's CNM_KEYS: the USB keyboard's editing keys as a terminal's sequences --------------------------

// Guards the arrows reaching a program that asked as the card's Apple codes (down $0A, a line feed that runs a line;
// right $15, ^U), Home and the rest as nothing, a modifier lost, or the card's own character queued beside the
// sequence. (From 2.10, Shift alone with Page Up, Page Down, Up or Down is the console's scrollback's, the owner's
// change to 2.8's freeze, 2026-12-15, so Shift is shown on Left and Up's modifier by Ctrl; test_oo2_scrollback
// guards the keys the console keeps.)
TEST(a_program_that_asks_gets_the_editing_keys_as_a_terminals_sequences)
{
    Keys m(true); // ((2.13) the USB keyboard's keys: the main screen's terminal's)
    command(m, "KEYS M");
    REQUIRE(m.until("keys: ready\r\n"));
    for (const uint8_t k : {UP, DOWN, RIGHT, LEFT, HOME, END, INSERT, DELETE, PAGE_UP, PAGE_DOWN})
        REQUIRE(press(m, k));
    REQUIRE(m.rig.type_usb("A"));
    REQUIRE(press(m, LEFT, LEFT_CTRL));
    REQUIRE(press(m, RIGHT, LEFT_CTRL));
    REQUIRE(press(m, UP, LEFT_CTRL));
    REQUIRE(press(m, LEFT, LEFT_SHIFT));
    REQUIRE(press(m, PAGE_UP, LEFT_CTRL));
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    CHECK(m.said("1B 5B 41 1B 5B 42 1B 5B 43 1B 5B 44 1B 5B 48 1B 5B 46 1B 5B 32 7E 1B 5B 33 7E 1B 5B 35 7E "
                 "1B 5B 36 7E 41 1B 5B 31 3B 35 44 1B 5B 31 3B 35 43 1B 5B 31 3B 35 41 1B 5B 31 3B 32 44 "
                 "1B 5B 35 3B 35 7E 2E \r\n"));
    REQUIRE(prompt(m));
}

// Guards the mode passed to a child, or kept by the kernel for every process: the shell asks for it, and KEYS, run
// by it without asking, still gets the card's characters as OODOS 2.7 gave them (Home none).
TEST(a_program_that_doesnt_ask_gets_the_cards_characters_though_the_shell_asked)
{
    Keys m(true); // ((2.13) the USB keyboard's keys: the main screen's terminal's)
    command(m, "KEYS");
    REQUIRE(m.until("keys: ready\r\n"));
    for (const uint8_t k : {UP, DOWN, RIGHT, LEFT, HOME, DELETE})
        REQUIRE(press(m, k));
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    CHECK(m.said("ready\r\n0B 0A 15 08 7F 2E \r\n"));
    REQUIRE(prompt(m));
}

// Guards the card's repeat of a held arrow coming as its Apple code, or not at all, to a program that asked.
TEST(a_held_arrow_repeats_its_sequence)
{
    Keys m(true); // ((2.13) the USB keyboard's keys: the main screen's terminal's)
    command(m, "KEYS M");
    REQUIRE(m.until("keys: ready\r\n"));
    REQUIRE(m.rig.usb_key(UP, true));
    m.rig.run_for(ms(1500)); // past the card's delay, then its repeats
    REQUIRE(m.rig.usb_key(UP, false));
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("keys: end\r\n"));
    unsigned n = 0;
    for (size_t at = m.out.find("1B 5B 41"); at != std::string::npos; at = m.out.find("1B 5B 41", at + 1))
        ++n;
    if (n < 3)
        std::printf("  %u up arrows in:\n%s\n", n, m.out.c_str());
    CHECK(n >= 3);
    CHECK(m.out.find("ready\r\n0B") == std::string::npos && m.out.find(" 0B") == std::string::npos);
    REQUIRE(prompt(m));
}

// Guards part of a sequence put in a queue with room for less than all of it (a reader would see ESC [ and lose the
// rest, or take what follows as its end): it goes whole, or not at all and counted as one key lost.
TEST(a_queue_without_room_for_a_whole_sequence_drops_all_of_it)
{
    Keys m(true); // ((2.13) the USB keyboard's keys: the main screen's terminal's)
    const auto held = start_at(m, "KEYS MH", "keys");
    REQUIRE(m.until("keys: holding\r\n"));
    const uint32_t klost = label(m, "k_klost"), head = label(m, "kq_head"), tail = label(m, "kq_tail");
    unsigned typed = 0;
    while (m.word(klost) == 0 && typed < 300)
    {
        REQUIRE(m.rig.type_usb("abcdefghijklmnopqrst"));
        typed += 20;
        REQUIRE(keys_sent(m)); // (oodos#207: the burst reported)
    }
    REQUIRE(m.word(klost) > 0);
    const unsigned lost = m.word(klost);
    const uint8_t h = m.rig.peek_physical(head), t = m.rig.peek_physical(tail);
    // Two keys taken, as a reader would: room for two bytes, not for ESC [ A.
    m.rig.poke_physical(tail, static_cast<uint8_t>(t + 2));
    REQUIRE(press(m, UP));
    REQUIRE(keys_sent(m)); // (oodos#207: Up's press and release reported)
    CHECK(m.word(klost) == lost + 1);
    CHECK(m.rig.peek_physical(head) == h);
    // A plain key still fits.
    REQUIRE(m.rig.type_usb("B"));
    REQUIRE(keys_sent(m));
    CHECK(m.word(klost) == lost + 1);
    CHECK(m.rig.peek_physical(head) == static_cast<uint8_t>(h + 1));
    m.rig.poke_physical(held.at("go"), 1);
    REQUIRE(prompt(m));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
