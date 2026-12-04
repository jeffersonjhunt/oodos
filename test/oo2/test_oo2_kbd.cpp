/**
 * @file test_oo2_kbd.cpp
 * @brief OODOS 2.x's console input (S4's P9, hw/future/s-usbkbd.md): the USB keyboard's keys and COM1's, each on its
 * interrupt, in one key queue that CON_IN, CON_STATUS and the kernel's idle loop read.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted as S4's test boots (kernel_rig.h); keys typed on the USB card's keyboard by the test API's type_usb() and
 * usb_key() (a HID usage at a time, at the keyboard's pace), and on COM1 by type(). The program, progs/keys.s, is put
 * at $020000 by write_physical and started by ^R; it says each key it reads in hex, after CON_STATUS said one was
 * waiting.
 *
 * The cases: keys on the USB keyboard reach a program's CON_STATUS and CON_IN, ^R and ^C among them as on COM1; COM1's
 * and the USB keyboard's keys interleaved, in the order typed; a full queue drops the newest keys and counts them,
 * the count said by ^T; ^T and the echo at the idle loop from the USB keyboard; Break (the keyboard's Pause, still
 * the NMI) ending a program waiting in CON_IN, not queued as a key. Nothing here is sized: the queue's room isn't
 * pinned (the overflow case types more keys than any byte-counted queue holds and checks that none goes unaccounted).
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace oodos_rig;

namespace
{
    const std::string KEYS = OODOS_KEYS_BIN, KEYS_LBL = OODOS_KEYS_LBL;
    constexpr uint32_t BASE = 0x020000;
    // HID usages (the USB HID usage tables' keyboard page): the letters from 'a' at 4, left Ctrl, Pause.
    constexpr uint8_t LEFT_CTRL = 0xE0, PAUSE = 0x48;
    constexpr uint8_t letter(char c) { return static_cast<uint8_t>(0x04 + (c - 'a')); }

    uint32_t label(const Boot &m, const std::string &name)
    {
        const auto a = m.rig.label_long(name);
        if (!a)
            std::printf("  no label %s\n", name.c_str());
        REQUIRE(a.has_value());
        return *a;
    }

    /// Ctrl and a letter on the USB keyboard: the card cooks it to $01-$1A.
    bool ctrl(Boot &m, char c)
    {
        return m.rig.usb_key(LEFT_CTRL, true) && m.rig.usb_key(letter(c), true) && m.rig.usb_key(letter(c), false) &&
               m.rig.usb_key(LEFT_CTRL, false);
    }

    /// The kit booted to the kernel's idle loop, keys.s at $020000 in `mode`.
    struct Keys : Boot
    {
        explicit Keys(uint8_t mode = 0)
        {
            REQUIRE(until(IDLE));
            const std::vector<uint8_t> img = read_file(KEYS);
            if (img.empty())
                std::printf("  no program at %s\n", KEYS.c_str());
            REQUIRE(!img.empty());
            rig.write_physical(BASE, img);
            REQUIRE(rig.add_labels(KEYS_LBL));
            rig.poke_physical(label(*this, "mode"), mode);
            out.clear();
            rig.take_output();
        }
    };
} // namespace

TEST(keys_on_the_usb_keyboard_reach_con_status_and_con_in)
{
    Keys m;
    // ^R on the USB keyboard starts the program, as on COM1.
    REQUIRE(ctrl(m, 'r'));
    REQUIRE(m.until("keys: ready\r\n"));
    // Letters, a shifted one, a digit and a space, as the card cooks them: Caps Lock is on from power-up (oo-2's
    // hw/design.md, "The USB card"), so a letter comes as a capital and Shift undoes it. Then ^C, which OODOS leaves
    // to the program as COM1's is.
    REQUIRE(m.rig.type_usb("aZ9 "));
    REQUIRE(m.until("41 7A 39 20 "));
    REQUIRE(ctrl(m, 'c'));
    REQUIRE(m.until("03 "));
    REQUIRE(m.rig.type_usb("."));
    REQUIRE(m.until("OODOS: program 2 ended, exit code 0\r\n"));
    CHECK(m.said("41 7A 39 20 03 2E \r\nkeys: end\r\n"));
}

TEST(keys_from_com1_and_the_usb_keyboard_interleave_in_the_order_typed)
{
    Keys m;
    m.rig.type("\x12");
    REQUIRE(m.until("keys: ready\r\n"));
    // One source at a time, each key waited for, so the order is the test's.
    const struct
    {
        bool usb;
        char c;
        const char *hex;
    } seq[] = {{true, 'a', "41 "}, {false, 'b', "62 "}, {false, 'c', "63 "}, {true, 'd', "44 "},
               {false, 'e', "65 "}, {true, 'f', "46 "}, {true, 'g', "47 "}, {false, '.', "2E "}}; // (Caps Lock)
    std::string want;
    for (const auto &k : seq)
    {
        if (k.usb)
            REQUIRE(m.rig.type_usb(std::string(1, k.c)));
        else
            m.rig.type(std::string(1, k.c));
        want += k.hex;
        REQUIRE(m.until(k.hex)); // (what COM1 said since the last wait)
    }
    REQUIRE(m.until("OODOS: program 2 ended, exit code 0\r\n"));
    CHECK(m.said("keys: ready\r\n" + want + "\r\nkeys: end\r\n"));
    // Both typed at once, nothing waited for: every key arrives, each source's in its own order.
    Keys n;
    n.rig.type("\x12");
    REQUIRE(n.until("keys: ready\r\n"));
    REQUIRE(n.rig.type_usb("xyz."));
    n.rig.type("123");
    REQUIRE(n.until("OODOS: program 2 ended, exit code 0\r\n"));
    const size_t from = n.out.find("keys: ready\r\n") + 13, to = n.out.find("\r\nkeys: end");
    REQUIRE(to != std::string::npos && to > from);
    std::string usb, com1;
    for (size_t i = from; i + 2 < to; i += 3)
    {
        const char c = static_cast<char>(std::strtoul(n.out.substr(i, 2).c_str(), nullptr, 16));
        (c >= '0' && c <= '9' ? com1 : usb) += c;
    }
    CHECK(com1 == "123");
    CHECK(usb == "XYZ."); // (Caps Lock) the end last: "." is the program's last key
}

TEST(a_full_queue_drops_the_usb_keyboards_newest_keys_and_counts_them_and_holds_com1s)
{
    Keys m(1); // holding: reading nothing until `go`
    m.rig.type("\x12");
    REQUIRE(m.until("keys: holding\r\n"));
    // USB keys, a burst at a time at the keyboard's pace, until the kernel counts one lost (the queue's room isn't
    // the test's to know; a byte-counted queue holds fewer than 300).
    const uint32_t klost = label(m, "k_klost");
    unsigned typed = 0;
    while (m.word(klost) == 0 && typed < 300)
    {
        REQUIRE(m.rig.type_usb("abcdefghijklmnopqrst"));
        typed += 20;
        m.rig.run_for(ms(20 * 16 + 40)); // two key changes a key, 8 ms each
    }
    const unsigned lost = m.word(klost);
    REQUIRE(lost > 0);
    CHECK(m.rig.regs816().pbr == 0x02); // still spinning in its own code: the keys came by the interrupt
    // COM1 typed into the full queue: held in its FIFO, not lost.
    m.rig.type("123");
    m.rig.run_for(ms(50));
    CHECK(m.word(klost) == lost);
    m.rig.poke_physical(label(m, "go"), 1);
    REQUIRE(m.until("OODOS: program 2 ended, exit code 0\r\n"));
    const size_t at = m.out.find("drained ");
    REQUIRE(at != std::string::npos);
    const unsigned long kept = std::strtoul(m.out.c_str() + at + 8, nullptr, 10);
    if (kept + lost != typed + 3)
        std::printf("  %lu kept and %u lost, of %u typed\n", kept, lost, typed + 3);
    CHECK(kept + lost == typed + 3);
    CHECK(m.word(klost) == lost);
    // ^T says the count.
    m.rig.take_output();
    m.rig.type("\x14");
    REQUIRE(m.until("Keys: " + std::to_string(lost) + " lost to a full queue\r\n"));
    // The queue takes keys again: the idle loop echoes.
    m.rig.type("on\r");
    REQUIRE(m.until("on\r\n"));
}

TEST(the_usb_keyboard_at_the_idle_loop_echoes_and_gives_the_status)
{
    Boot m;
    REQUIRE(m.until(IDLE));
    CHECK(m.said("Keys: COM1 and the USB keyboard, by their interrupts, into one queue\r\n"));
    m.out.clear();
    m.rig.take_output();
    REQUIRE(m.rig.type_usb("hello\r"));
    REQUIRE(m.until("HELLO\r\n")); // (Caps Lock)
    CHECK(m.rig.screen_text().find("HELLO\n") != std::string::npos);
    REQUIRE(ctrl(m, 't'));
    REQUIRE(m.until(" bytes free\r\n"));
    CHECK(m.said("Status: up "));
    CHECK(m.said("Keys: 0 lost to a full queue\r\n"));
}

TEST(break_on_the_usb_keyboard_still_ends_a_program_waiting_in_con_in)
{
    Keys m;
    REQUIRE(ctrl(m, 'r'));
    REQUIRE(m.until("keys: ready\r\n"));
    REQUIRE(m.rig.type_usb("q"));
    REQUIRE(m.until("51 ")); // (Caps Lock)
    m.rig.run_for(ms(50)); // waiting in CON_STATUS's loop and CON_IN
    REQUIRE(m.rig.usb_key(PAUSE, true)); // Pause/Break: the NMI, never a key in the queue
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("OODOS: program 2 ended by Break, exit code 7\r\n"));
    // Nothing read after the "Q": Break isn't a key.
    const size_t q = m.out.find("51 "), end = m.out.find("OODOS: program 2 ended by Break");
    REQUIRE(q != std::string::npos && end > q);
    CHECK(m.out.substr(q + 3, end - q - 3).find_first_not_of("\r\n") == std::string::npos);
    // The keyboard still types at the idle loop after.
    REQUIRE(m.rig.type_usb("on\r"));
    REQUIRE(m.until("ON\r\n"));
    CHECK(!m.rig.stopped());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
