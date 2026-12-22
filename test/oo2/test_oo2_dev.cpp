/**
 * @file test_oo2_dev.cpp
 * @brief OODOS 2.x's device groups of stage S12a (hw/future/s12a-devices.md): $12 input, $13 timing and $14 serial,
 * and the rules they share (hw/future/oodos2.md, D10): a device opened, owned by its program, exclusive, and put back
 * at its close or the program's end, a fault's and Break's included.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * Booted to the shell as the earlier stages' tests are (kernel_rig.h); the program, progs/devt.c, is a .816 the shell
 * runs as DEVT with a script on its command line, and says what each call did. The machine is driven by the test API:
 * the USB keyboard by usb_key() and type_usb(), a gamepad by pad(); and through session(), what the Rig doesn't wrap:
 * the USB card's mouse and game port (UsbCard's mouse_move(), set_game_buttons() and the rest) and COM2's far end
 * (the serial card's UartChannel: send_paced(), receive(), on_transmit(), its CTS). The card's registers are read by
 * peek_io(), with no side effect.
 *
 * Proportional: no figure is pinned that the design doesn't fix. The queue's size isn't (the overflow case counts
 * what was kept and what was lost against what was typed); the timer's and the sleep's times are held to the
 * machine's own clock, with the slack of the program's own calls.
 */

#include "kernel_rig.h"
#include "kit.h"

#include "os.h"

#include "serial_card.h"
#include "usb_card.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace oodos_rig;
using ooe::emu::SerialCard;
using ooe::emu::UartChannel;
using ooe::emu::UsbCard;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string DEVT = "SYSTEM:/System/Commands/DEVT.816";
    constexpr uint8_t LEFT_SHIFT = 0xE1, PAUSE = 0x48, KEY_A = 0x04, KEY_Z = 0x1D;
    // The USB card's five kinds (INK_ALL less S12e's INK_SOUND, which is no USB card's bit).
    constexpr unsigned USB_KINDS = INK_KEY | INK_MOUSE | INK_GAME | INK_DEVICE | INK_PAD;
    // The I/O offsets of the registers the cases read back ($F80000 + offset): the USB card's, the VIA's, COM2's.
    constexpr uint16_t USB = 0xB000, VIA = 0x6040, COM2 = 0x6008;
    constexpr uint16_t U_LEDS = 0x05, U_REPEAT = 0x06, U_KBCFG = 0x07, U_MCTRL = 0x10, U_MAXX = 0x17, U_MAXY = 0x19,
                       U_IEN = 0x30;
    constexpr uint16_t V_T1LL = 0x6, V_T1LH = 0x7, V_ACR = 0xB, V_IER = 0xE;

    /// A line's fields "k=v" (hex), and its words.
    struct Line
    {
        std::string text;
        unsigned long operator[](const std::string &k) const
        {
            const size_t at = text.find(" " + k + "=") != std::string::npos ? text.find(" " + k + "=") + 1
                                                                             : text.find(k + "=");
            if (at == std::string::npos)
            {
                std::printf("  no %s= in \"%s\"\n", k.c_str(), text.c_str());
                REQUIRE(false);
            }
            return std::strtoul(text.c_str() + at + k.size() + 1, nullptr, 16);
        }
        std::string str(const std::string &k) const
        {
            const size_t at = text.find(" " + k + "=") + 1 + k.size() + 1;
            return text.substr(at, text.find(' ', at) - at);
        }
    };

    /// An event's line, "ev KIND FLAGS UNIT MODS TIME CODE X Y Z CHAR", each in hex.
    struct Event
    {
        unsigned kind, flags, unit, mods;
        uint32_t time;
        unsigned code;
        int16_t x, y;
        int8_t z;
        unsigned ch;
    };

    /// (oodos#207) The bank of the code of the live program named `name` (its record's PR_ENTRY, kernel.inc's): where
    /// the CPU is while it runs its own code. (Its data, and so the addresses it says, may be in another bank.)
    uint8_t code_bank(const Boot &m, const std::string &name)
    {
        constexpr unsigned PR_STATE = 3, PR_ENTRY = 20, PR_NAME = 30, PS_FREE = 0, PS_ZOMBIE = 5;
        for (unsigned id = 1; id <= 32; ++id)
        {
            const uint32_t r = record(m, id);
            const unsigned st = m.rig.peek_physical(r + PR_STATE);
            std::string n;
            for (unsigned i = 0; i < name.size(); ++i)
                n += static_cast<char>(m.rig.peek_physical(r + PR_NAME + i));
            if (st != PS_FREE && st != PS_ZOMBIE && n == name)
                return m.rig.peek_physical(r + PR_ENTRY + 2);
        }
        std::printf("  no live program %s\n", name.c_str());
        REQUIRE(false);
        return 0;
    }

    struct Dev : Boot
    {
        uint32_t go = 0;

        /// (2.13, oodos#95) DEVT on the main screen's terminal, whose input device it is: typed on the USB keyboard,
        /// what it says read from the screen. With `screen` false, on COM1's (a test of no input device whose lines
        /// are longer than the screen's rows).
        explicit Dev(bool screen = true) : Boot(card_media(PROGCARD))
        {
            REQUIRE(prompt(*this));
            if (!screen)
                return;
            main_screen = screen_log = true;
            REQUIRE(screen_ready(*this));
        }

        /// DEVT run with `script`; its `go` byte's address noted.
        void start(const std::string &script)
        {
            const auto a = start_at(*this, "DEVT " + script, "devt");
            REQUIRE(a.count("go"));
            go = a.at("go");
            code = code_bank(*this, "DEVT");
        }
        /// "sync n" said: the program waits for it.
        void sync(unsigned n)
        {
            char b[16];
            std::snprintf(b, sizeof b, "sync %X\r\n", n);
            REQUIRE(until(b));
        }
        void release(unsigned n) { rig.poke_physical(go, static_cast<uint8_t>(n)); }
        /// The next line starting `tag` (what it said since the last), whole.
        Line line(const std::string &tag, unsigned limit_ms = 15000)
        {
            REQUIRE(until(tag, limit_ms));
            const size_t from = seen - tag.size();
            const size_t to = out.find("\r\n", from);
            if (to == std::string::npos)
            {
                REQUIRE(until("\r\n"));
                return {out.substr(from, out.find("\r\n", from) - from)};
            }
            seen = to;
            return {out.substr(from, to - from)};
        }
        /// IN_READ's line and the events after it.
        std::vector<Event> events(unsigned long *e = nullptr)
        {
            const Line r = line("ir: ");
            if (e)
                *e = r["e"];
            std::vector<Event> v;
            for (unsigned long i = 0; i < r["n"]; ++i)
            {
                const Line l = line("ev ");
                std::istringstream s(l.text.substr(3));
                unsigned long f[10];
                for (auto &x : f)
                    s >> std::hex >> x;
                v.push_back({static_cast<unsigned>(f[0]), static_cast<unsigned>(f[1]), static_cast<unsigned>(f[2]),
                             static_cast<unsigned>(f[3]), static_cast<uint32_t>(f[4]), static_cast<unsigned>(f[5]),
                             static_cast<int16_t>(f[6]), static_cast<int16_t>(f[7]), static_cast<int8_t>(f[8]),
                             static_cast<unsigned>(f[9])});
            }
            return v;
        }
        /// "devt: end" and the shell's prompt after it.
        void end()
        {
            REQUIRE(until("devt: end\r\n"));
            REQUIRE(prompt(*this));
        }
        /// The kernel's millisecond mirror (k_ms), as the program's TM_MS reads it.
        uint32_t mirror() const
        {
            const auto k = rig.label_long("k_ms");
            REQUIRE(k.has_value());
            return word(*k) | static_cast<uint32_t>(word(*k + 2)) << 16;
        }
        uint8_t io(uint16_t offset) const { return rig.session().peek_io(offset); }
        uint16_t io16(uint16_t offset) const { return static_cast<uint16_t>(io(offset) | io(offset + 1) << 8); }
        UsbCard &usb()
        {
            REQUIRE(rig.session().usb() != nullptr);
            return *rig.session().usb();
        }
        UartChannel &com2()
        {
            auto *s = dynamic_cast<SerialCard *>(rig.session().device("serial"));
            REQUIRE(s != nullptr);
            return s->com(1);
        }
        /// A key's press and release on the USB keyboard, at its pace.
        void key(uint8_t usage)
        {
            REQUIRE(rig.usb_key(usage, true));
            REQUIRE(rig.usb_key(usage, false));
        }
        /// (oodos#207) DEVT back in its own code (its bank, `go`'s): out of the kernel and its handlers.
        bool in_own_code() const { return rig.regs816().pbr == code; }
        uint8_t code = 0; // (oodos#207) DEVT's code's bank (its record's PR_ENTRY's)
        /// (oodos#207) Run until what was done on the USB card has reached the kernel, in place of a fixed time: the
        /// card's key and button queues empty, its FIFO taken, its interrupt served, and DEVT, spinning at a sync,
        /// back in its own code.
        void usb_taken(unsigned limit_ms = 15000)
        {
            REQUIRE(run_until(*this, [&] {
                const UsbCard &u = usb();
                return u.queued() == 0 && u.buttons_queued() == 0 && !u.drq() && !u.irq() && in_own_code();
            }, limit_ms));
        }
        /// (oodos#207) The records asleep on WQ_ tag `tag` (sched.s's k_nslp).
        unsigned sleepers(unsigned tag) const
        {
            const auto k = rig.label_long("k_nslp");
            REQUIRE(k.has_value());
            return word(*k + tag * 2);
        }
        /// (oodos#207) Run until a process sleeps on `tag` (WQ_TIME 3, WQ_INPUT 8): the program got to its wait.
        void asleep_on(unsigned tag) { REQUIRE(run_until(*this, [&] { return sleepers(tag) != 0; }, 15000)); }
        /// (oodos#207) COM2's transmit done: OODOS's ring empty (serial.s's so_th, so_tt) and the UART's transmitter
        /// empty (LSR's TEMT).
        void com2_sent()
        {
            const auto th = rig.label_long("so_th"), tt = rig.label_long("so_tt");
            REQUIRE(th.has_value() && tt.has_value());
            REQUIRE(run_until(*this, [&] { return word(*th) == word(*tt) && (io(COM2_LSR) & 0x40); }, 15000));
        }
        /// (oodos#207) What COM2 received taken by OODOS: the UART's receive FIFO empty (LSR's DR clear) and DEVT,
        /// at a sync, back in its own code.
        void com2_taken()
        {
            REQUIRE(run_until(*this, [&] { return !(io(COM2_LSR) & 0x01) && in_own_code(); }, 15000));
        }
        static constexpr uint16_t COM2_LSR = 0x600D; // (backplane.inc's SER + $08 + UART_LSR)
    };

    /// The registers the device groups' owners may change, as a snapshot.
    struct Regs
    {
        uint8_t ien, repeat, kbcfg, mctrl, leds, acr, via_ier, lcr, mcr, com2_ier;
        uint16_t maxx, maxy, t1latch, divisor;
        explicit Regs(Dev &m)
            : ien(m.io(USB + U_IEN)), repeat(m.io(USB + U_REPEAT)), kbcfg(m.io(USB + U_KBCFG)),
              mctrl(m.io(USB + U_MCTRL)), leds(m.io(USB + U_LEDS)), acr(m.io(VIA + V_ACR)), via_ier(m.io(VIA + V_IER)),
              lcr(m.com2().lcr()), mcr(m.com2().mcr()), com2_ier(m.com2().ier()), maxx(m.io16(USB + U_MAXX)),
              maxy(m.io16(USB + U_MAXY)), t1latch(static_cast<uint16_t>(m.io(VIA + V_T1LL) | m.io(VIA + V_T1LH) << 8)),
              divisor(m.com2().divisor())
        {
        }
        void same_as(const Regs &b) const
        {
            CHECK(ien == b.ien);
            CHECK(repeat == b.repeat);
            CHECK(kbcfg == b.kbcfg);
            CHECK(mctrl == b.mctrl);
            CHECK(leds == b.leds);
            CHECK(maxx == b.maxx);
            CHECK(maxy == b.maxy);
            CHECK((acr & 0xC0) == (b.acr & 0xC0));
            CHECK(t1latch == b.t1latch);
            CHECK((via_ier & 0x40) == 0);
            CHECK(lcr == b.lcr);
            CHECK(mcr == b.mcr);
            CHECK(com2_ier == b.com2_ier);
            CHECK(divisor == b.divisor);
        }
    };
} // namespace

// ---- input ($12) ---------------------------------------------------------------------------------------------------

TEST(key_events_come_down_and_up_with_their_modifiers_characters_and_times_and_the_console_is_still_fed)
{
    Dev m;
    m.start("io 1 0;sync 1;ir 16 0;cs;cg;ic");
    CHECK(m.line("io: ")["e"] == 0);
    m.sync(1);
    const uint32_t t0 = m.mirror();
    REQUIRE(m.rig.usb_key(LEFT_SHIFT, true));
    m.key(KEY_A);
    REQUIRE(m.rig.usb_key(LEFT_SHIFT, false));
    m.usb_taken();
    const uint32_t t1 = m.mirror();
    m.release(1);
    const std::vector<Event> ev = m.events();
    REQUIRE(ev.size() == 4);
    // Shift down, A down (Shift makes it 'A', the card keeping no Caps Lock on firmware 1.2: the card's character, in
    // the press), A up, Shift up: each with the modifiers as they stood after it.
    const struct
    {
        unsigned code, flags, mods, ch;
    } want[] = {{LEFT_SHIFT, 0, 0x02, 0}, {KEY_A, IEF_CHAR, 0x02, 'A'}, {KEY_A, IEF_UP, 0x02, 0},
                {LEFT_SHIFT, IEF_UP, 0x00, 0}};
    for (size_t i = 0; i < 4; ++i)
    {
        CHECK(ev[i].kind == IEK_KEY);
        CHECK(ev[i].code == want[i].code);
        CHECK(ev[i].flags == want[i].flags);
        CHECK(ev[i].mods == want[i].mods);
        CHECK(ev[i].ch == want[i].ch);
        CHECK(ev[i].time >= t0 && ev[i].time <= t1);
        if (i)
            CHECK(ev[i].time > ev[i - 1].time); // (the keyboard's changes come a poll apart)
    }
    // Without INO_TAKE the console has the character too.
    CHECK(m.line("cs: ")["n"] != 0);
    CHECK(m.line("cg: ")["c"] == 'A');
    CHECK(m.line("ic: ")["e"] == 0);
    m.end();
}

TEST(a_key_held_repeats_and_ino_take_keeps_the_owners_keys_from_the_console_until_it_closes)
{
    Dev m;
    m.start("io 1 256;is;sync 1;ir 64 0;cs;ic;sync 2;cs;cg");
    CHECK(m.line("io: ")["e"] == 0);
    CHECK(m.line("is: ")["fl"] == ISF_TAKEN);
    m.sync(1);
    REQUIRE(m.rig.usb_key(KEY_A, true));
    m.rig.run_for(ms(800)); // past the card's delay (500 ms at its reset): repeats
    REQUIRE(m.rig.usb_key(KEY_A, false));
    m.usb_taken();
    m.release(1);
    const std::vector<Event> ev = m.events();
    REQUIRE(ev.size() >= 3);
    CHECK(ev.front().code == KEY_A && ev.front().flags == IEF_CHAR && ev.front().ch == 'a'); // unshifted: no Caps Lock
    for (size_t i = 1; i + 1 < ev.size(); ++i)
        CHECK(ev[i].kind == IEK_KEY && ev[i].code == KEY_A && ev[i].flags == (IEF_REPEAT | IEF_CHAR) &&
              ev[i].ch == 'a');
    CHECK(ev.back().code == KEY_A && ev.back().flags == IEF_UP);
    CHECK(m.line("cs: ")["n"] == 0); // taken: none of them reached the console
    CHECK(m.line("ic: ")["e"] == 0);
    m.sync(2);
    m.key(KEY_Z);
    m.usb_taken();
    m.release(2);
    CHECK(m.line("cs: ")["n"] != 0); // closed: the console has the keyboard again
    CHECK(m.line("cg: ")["c"] == 'z');
    m.end();
}

// Guards a key typed while the owner is asleep, so not on the CPU, reaching the console too, and so the shell.
TEST(ino_take_keeps_the_owners_keys_from_the_shell_while_it_sleeps)
{
    Dev m;
    m.start("io 1 256;sl 2000;ir 1 1;ir 1 1;if;ir 1 1;cs;ic");
    CHECK(m.line("io: ")["e"] == 0);
    m.asleep_on(3); // (WQ_TIME)
    m.key(KEY_A); // in TM_SLEEP
    const std::vector<Event> a = m.events(), up = m.events();
    REQUIRE(a.size() == 1 && up.size() == 1);
    CHECK(a[0].ch == 'a'); // (unshifted, and no Caps Lock on firmware 1.2)
    CHECK(m.line("if: ")["e"] == 0);
    m.asleep_on(8); // (WQ_INPUT)
    m.key(KEY_Z); // in IN_READ
    const std::vector<Event> z = m.events();
    REQUIRE(z.size() == 1);
    CHECK(z[0].ch == 'z');
    CHECK(m.line("cs: ")["n"] == 0);
    m.end();
    REQUIRE(settle(m)); // (every key read: a key the shell had would be echoed by now)
    CHECK(m.rig.take_output().empty()); // nothing echoed at the prompt
}

TEST(the_mouse_a_gamepad_and_the_game_port_make_events_of_their_kinds)
{
    Dev m;
    m.start("io 31 0;sync 1;ir 64 0;is;ic");
    CHECK(m.line("io: ")["e"] == 0);
    m.sync(1);
    m.usb().mouse_move(5, -3);
    m.usb_taken();
    m.usb().mouse_buttons(1);
    m.usb_taken();
    REQUIRE(m.rig.pad(0, UsbCard::PAD_A)); // plugged in as pad 0, A held
    m.usb_taken();
    m.usb().set_paddle(0, 100);
    m.usb().set_game_buttons(2);
    m.usb_taken();
    m.release(1);
    const std::vector<Event> ev = m.events();
    int dx = 0, dy = 0;
    unsigned buttons = 0, mice = 0, pads = 0, games = 0, devices = 0;
    for (const Event &e : ev)
        switch (e.kind)
        {
        case IEK_MOUSE:
            ++mice;
            dx += e.x;
            dy += e.y;
            buttons = e.code;
            break;
        case IEK_PAD:
            ++pads;
            CHECK(e.unit == 0 && e.code == UsbCard::PAD_A && static_cast<uint16_t>(e.x) == UsbCard::PAD_A);
            break;
        case IEK_GAME:
            ++games;
            CHECK(e.code == 2 && (static_cast<uint16_t>(e.x) & 0xFF) == 100);
            break;
        case IEK_DEVICE:
            ++devices;
            CHECK((e.code & UsbCard::DEV_PAD) && (e.code >> 8) == 1); // DEVICES, then PADS: pad 0
            break;
        default:
            std::printf("  an event of kind %u\n", e.kind);
            CHECK(false);
        }
    CHECK(mice >= 1 && dx == 5 && dy == -3 && buttons == 1);
    CHECK(pads == 1);
    CHECK(games == 1);
    CHECK(devices == 1);
    const Line s = m.line("is: ");
    CHECK(s["k"] == USB_KINDS && s["pads"] == 1 && s["mb"] == 1 && s["game"] == 2 && s["pd"] == 100);
    CHECK(m.line("ic: ")["e"] == 0);
    m.end();
}

TEST(a_full_queue_drops_the_newest_events_counts_them_and_marks_the_next)
{
    Dev m;
    m.start("io 1 256;sync 1;is;ir 64 0;is;sync 2;ir 4 0;ic");
    CHECK(m.line("io: ")["e"] == 0);
    m.sync(1);
    const unsigned keys = 40; // 80 events: more than IN_QUEUE
    for (unsigned i = 0; i < keys; ++i)
        m.key(static_cast<uint8_t>(KEY_A + i % 26));
    m.usb_taken();
    m.release(1);
    const Line s = m.line("is: ");
    const std::vector<Event> ev = m.events();
    CHECK(s["lost"] > 0);
    CHECK(ev.size() == s["w"]);
    CHECK(ev.size() + s["lost"] == 2 * keys);
    for (size_t i = 0; i < ev.size(); ++i) // the oldest kept, in order: the newest dropped
        CHECK(ev[i].code == KEY_A + (i / 2) % 26 && (ev[i].flags & IEF_UP) == (i % 2 ? IEF_UP : 0));
    CHECK(m.line("is: ")["w"] == 0);
    m.sync(2);
    m.key(KEY_Z);
    m.usb_taken();
    m.release(2);
    const std::vector<Event> after = m.events();
    REQUIRE(after.size() == 2);
    CHECK(after[0].code == KEY_Z && (after[0].flags & IEF_LOST)); // the first put after a loss says so
    CHECK(!(after[1].flags & IEF_LOST));
    CHECK(m.line("ic: ")["e"] == 0);
    m.end();
}

TEST(the_keyboards_settings_are_the_owners_and_go_back_at_its_close)
{
    Dev m;
    const Regs before(m);
    m.start("io 3 0;ik 15 63 1 5 1 100 200;sync 1;ik 0 0 0 0 0 0 0;ik 1 64 0 0 0 0 0;ic;sync 2;ik 1 1 0 0 0 0 0");
    CHECK(m.line("io: ")["e"] == 0);
    const Line k = m.line("ik: ");
    CHECK(k["e"] == 0 && k["r"] == 63 && k["l"] == 1 && k["leds"] == 5 && k["m"] == 1 && k["mx"] == 100 &&
          k["my"] == 200);
    m.sync(1);
    CHECK(m.io(USB + U_REPEAT) == 63);
    CHECK((m.io(USB + U_KBCFG) & 0x0F) == 1);
    CHECK((m.io(USB + U_KBCFG) & 0x80) == (before.kbcfg & 0x80)); // Pause's NMI kept
    CHECK(m.io(USB + U_LEDS) == 5);
    CHECK(m.io(USB + U_MCTRL) == 1);
    CHECK(m.io16(USB + U_MAXX) == 100 && m.io16(USB + U_MAXY) == 200);
    CHECK(m.io(USB + U_IEN) == (INK_KEY | INK_MOUSE));
    m.release(1);
    const Line r = m.line("ik: "); // nothing set: the settings read back
    CHECK(r["e"] == 0 && r["r"] == 63 && r["l"] == 1 && r["leds"] == 5);
    CHECK(m.line("ik: ")["e"] == E_BADARG); // a repeat past bits 0-5
    CHECK(m.line("ic: ")["e"] == 0);
    m.sync(2);
    Regs(m).same_as(before);
    m.release(2);
    CHECK(m.line("ik: ")["e"] == E_NOTFOUND); // not open
    m.end();
}

// ---- (interface 3) Caps Lock: the USB card's firmware 1.1 (feature bit 0, LOCKS) -------------------------------------
//
// Firmware 1.1 (kits oo2/0.11-0.13) kept Caps Lock in the card; firmware 1.2 (kit oo2/0.14 on, oo-2 issue 34) keeps
// none. The cases about 1.1's Caps Lock boot the kit's ROM with fw=1.1 in its machine file; 1.2 is refused as 1.0 is.

namespace
{
    constexpr uint16_t U_LOCKS = 0x08; // firmware 1.1's Caps Lock: bit 0

    /// The kit's machine file with the USB card's firmware `fw` ("" for the unversioned card, "1.0", "1.1", "1.2").
    std::string machine_usb_fw(const std::string &fw)
    {
        const std::string machine = oodos_kit::machine_usb_fw(fw, OODOS_SCRATCH);
        REQUIRE(!machine.empty());
        return machine;
    }

    /// Dev booted on the kit's ROM with `machine` (machine_usb_fw's).
    void boot_on(Dev &m, const std::string &machine)
    {
        namespace fs = std::filesystem;
        REQUIRE(m.rig.load(machine, (fs::path(OODOS_OO2_KIT) / "bios.rom").string(),
                           (fs::path(OODOS_OO2_KIT) / "bios.rom.lbl").string()));
        REQUIRE(m.rig.insert_sd(card_media(PROGCARD)));
        REQUIRE(m.rig.add_labels(LABELS));
        m.out.clear();
        m.seen = 0;
        REQUIRE(prompt(m));
    }
} // namespace

TEST(caps_lock_is_the_owners_to_set_and_read_and_goes_back_at_its_close)
{
    if (!oodos_kit::usb_fw_at_least(1, 1, "Caps Lock"))
        return;
    Dev m;
    boot_on(m, machine_usb_fw("1.1"));
    const UsbCard *usb = m.rig.session().machine().find<UsbCard>();
    REQUIRE(usb != nullptr);
    REQUIRE(usb->firmware() == UsbCard::FW_1_1);
    REQUIRE(usb->caps_lock()); // on from power-up, through the ROM's boot and OODOS's
    const Regs before(m);
    CHECK(m.io(USB + U_LOCKS) == 0x01);
    m.start("io 1 0;kc 16 0;sync 1;cg;kc 0 0;k12 16 1;sync 3;kc 16 2;ic;sync 2;io 1 0;kc 16 0");
    CHECK(m.line("io: ")["e"] == 0);
    const Line off = m.line("kc: ");
    CHECK(off["e"] == 0 && off["caps"] == 0);
    m.sync(1);
    CHECK(!usb->caps_lock());
    CHECK(!(usb->leds() & UsbCard::LED_CAPS)); // the card's light with it
    CHECK(m.io(USB + U_LOCKS) == 0x00);
    CHECK(m.io(USB + U_KBCFG) == before.kbcfg); // KBCFG untouched: Caps Lock isn't in it
    m.release(1);
    m.key(KEY_A); // unshifted, Caps Lock off: lower case
    CHECK(m.line("cg: ")["c"] == 'a');
    const Line read = m.line("kc: "); // nothing set: read back
    CHECK(read["e"] == 0 && read["caps"] == 0);
    CHECK(m.line("k12: ")["e"] == E_BADARG); // ICW_CAPS in 2.0's 12-byte block: no ICB_CAPS
    // (P6b) Looked at while the program waits: COM1's lines now go through its ring, so the program may be past its
    // IN_CLOSE when its "k12:" line reaches the rig.
    m.sync(3);
    CHECK(!usb->caps_lock());
    m.release(3);
    CHECK(m.line("kc: ")["e"] == E_BADARG); // ICB_CAPS out of range: nothing set
    CHECK(m.line("ic: ")["e"] == 0);
    m.sync(2);
    CHECK(usb->caps_lock()); // the close put the open's back
    CHECK((usb->leds() & UsbCard::LED_CAPS) != 0);
    Regs(m).same_as(before);
    m.release(2);
    CHECK(m.line("kc: ")["caps"] == 0); // off again, and the program ends without IN_CLOSE
    m.end();
    CHECK(usb->caps_lock()); // put back at its end
    CHECK(m.io(USB + U_LOCKS) == 0x01);
    Regs(m).same_as(before);
}

TEST(a_programs_2_0_settings_leave_caps_lock_alone)
{
    // A program built for 2.0 (the 12-byte block) sets the layout and the lights, LEDS's bit 1 off among them, and
    // closes: KBCFG and LEDS are written whole, and on firmware 1.1 Caps Lock and its light stay as they were.
    if (!oodos_kit::usb_fw_at_least(1, 1, "Caps Lock"))
        return;
    Dev m;
    boot_on(m, machine_usb_fw("1.1"));
    const UsbCard *usb = m.rig.session().machine().find<UsbCard>();
    REQUIRE(usb != nullptr);
    REQUIRE(usb->caps_lock());
    m.start("io 1 0;k12 6 0;ic");
    CHECK(m.line("io: ")["e"] == 0);
    const Line k = m.line("k12: ");
    CHECK(k["e"] == 0 && (k["leds"] & 0x02) == 0);
    CHECK(m.line("ic: ")["e"] == 0);
    m.end();
    CHECK(usb->caps_lock());
    CHECK((usb->leds() & UsbCard::LED_CAPS) != 0);
}

TEST(without_the_firmwares_caps_lock_it_is_refused_and_filled_as_unknown)
{
    // An unversioned card (the kits before oo2/0.11, kit oo2/0.9's among them), firmware 1.0 and firmware 1.2 (kit
    // oo2/0.14's, which keeps no Caps Lock): the card's Caps Lock can be neither read nor set; OODOS drives the card as
    // before. (The unversioned card and 1.0 keep a Caps Lock of their own, on from power-up; 1.2's is always off.)
    for (const std::string fw : {"", "1.0", "1.2"})
    {
        Dev m;
        boot_on(m, machine_usb_fw(fw));
        const UsbCard *usb = m.rig.session().machine().find<UsbCard>();
        REQUIRE(usb != nullptr);
        REQUIRE(usb->firmware() == (fw == "1.2"   ? UsbCard::FW_1_2
                                    : fw == "1.0" ? UsbCard::FW_1_0
                                                  : UsbCard::FW_NONE));
        const bool caps = usb->caps_lock();
        m.start("io 1 0;kc 0 0;kc 16 0;kc 16 1;ic");
        CHECK(m.line("io: ")["e"] == 0); // the card is still OODOS's to drive
        const Line r = m.line("kc: ");
        CHECK(r["e"] == 0 && r["caps"] == ICC_NONE);
        CHECK(m.line("kc: ")["e"] == E_NODEV);
        CHECK(m.line("kc: ")["e"] == E_NODEV);
        CHECK(usb->caps_lock() == caps); // nothing set
        CHECK(m.line("ic: ")["e"] == 0);
        m.end();
    }
}

TEST(a_usb_card_of_a_later_revision_is_driven_as_the_one_it_extends)
{
    // OODOS 2.1 drives the USB card at revision 2 or any later one ($B2-$BF: a board revision only adds), and offers
    // Caps Lock by the firmware's feature bit, never by the revision. The emulator's card is $B2, so the ID kb_usbid
    // reads is patched in the kernel's image instead: its `lda f:USB_ID` becomes `lda #id` and two NOPs. Not covered
    // so: the boot's kbd_init with a later card (it runs before the patch); the boot's line for it is test_oo2_boot's.
    if (!oodos_kit::usb_fw_at_least(1, 1, "Caps Lock on a later revision"))
        return;
    Dev m;
    boot_on(m, machine_usb_fw("1.1"));
    const auto at = m.rig.label_long("kb_usbid");
    REQUIRE(at.has_value());
    REQUIRE(m.rig.peek_physical(*at) == 0xAF); // lda long
    auto card_id = [&](uint8_t id) {
        m.rig.poke_physical(*at, 0xA9); // lda #id (A 8 bits)
        m.rig.poke_physical(*at + 1, id);
        m.rig.poke_physical(*at + 2, 0xEA);
        m.rig.poke_physical(*at + 3, 0xEA);
    };
    const UsbCard *usb = m.rig.session().machine().find<UsbCard>();
    REQUIRE(usb != nullptr);
    REQUIRE(usb->caps_lock());

    // $B2, $B4 and $BF: driven, and Caps Lock offered, the firmware having it.
    for (const uint8_t id : {uint8_t{0xB2}, uint8_t{0xB4}, uint8_t{0xBF}})
    {
        card_id(id);
        m.start("io 1 0;kc 16 0;ic");
        CHECK(m.line("io: ")["e"] == 0);
        const Line off = m.line("kc: ");
        CHECK(off["e"] == 0 && off["caps"] == 0);
        CHECK(m.line("ic: ")["e"] == 0);
        m.end();
        CHECK(usb->caps_lock()); // put back at the close
    }
    // Revision 1 ($B1) and another module's ID ($C2): not a USB card OODOS drives.
    for (const uint8_t id : {uint8_t{0xB1}, uint8_t{0xC2}})
    {
        card_id(id);
        m.start("io 1 0");
        CHECK(m.line("io: ")["e"] == E_NODEV);
        m.end();
    }
    CHECK(usb->caps_lock());
}

// ---- the rules every device group shares ---------------------------------------------------------------------------

TEST(a_device_has_one_owner_and_a_call_on_one_not_held_is_refused)
{
    Dev m;
    m.start("ir 1 0;io 1 0;io 1 0;run " + DEVT + " io 1 0|ir 1 0|is|to 1|so 2;to 1;to 1;so 2;so 2;so 1;so 3;tc 2;ic;ir 1 0");
    CHECK(m.line("ir: ")["e"] == E_NOTFOUND); // no one holds it
    CHECK(m.line("io: ")["e"] == 0);
    CHECK(m.line("io: ")["e"] == E_BUSY); // its owner's second open too
    // The child: the parent (process 3: the shell is 2) holds input; its timer and COM2 are free to it.
    REQUIRE(m.until("devt: at go="));
    CHECK(m.line("io: ")["e"] == E_BUSY);
    CHECK(m.line("ir: ")["e"] == E_BUSY); // another holds it
    CHECK(m.line("is: ")["own"] == 3);
    CHECK(m.line("to: ")["e"] == 0);
    CHECK(m.line("so: ")["e"] == 0);
    REQUIRE(m.until("devt: end\r\n"));
    const Line run = m.line("run: ");
    CHECK(run["e"] == 0 && run["code"] == 0 && run["how"] == PW_EXIT);
    // The child's end gave back what it held: the parent may have them now.
    CHECK(m.line("to: ")["e"] == 0);
    CHECK(m.line("to: ")["e"] == E_BUSY);
    CHECK(m.line("so: ")["e"] == 0);
    CHECK(m.line("so: ")["e"] == E_BUSY);
    CHECK(m.line("so: ")["e"] == E_BUSY); // COM1: the console's
    CHECK(m.line("so: ")["e"] == E_BADARG);
    CHECK(m.line("tc: ")["e"] == E_BADARG); // no timer 2
    CHECK(m.line("ic: ")["e"] == 0);
    CHECK(m.line("ir: ")["e"] == E_NOTFOUND);
    m.end(); // (its timer and COM2 given back at its end)
    m.start("is;ti;ss 2");
    CHECK(m.line("is: ")["own"] == 0);
    CHECK(m.line("ti: ")["own"] == 0);
    CHECK(m.line("ss: ")["e"] == E_NOTFOUND);
    m.end();
}

TEST(a_program_that_ends_by_a_fault_or_by_break_has_its_devices_put_back)
{
    Dev m;
    const Regs before(m);
    // A fault: everything changed first, then BRK.
    m.start("io 31 256;ik 15 63 1 7 1 100 200;to 1;t1 5;so 2;sf 2 2400 7 2 2 1;sync 1;brk");
    CHECK(m.line("sf: ")["e"] == 0);
    m.sync(1);
    CHECK(m.io(USB + U_IEN) == USB_KINDS);
    CHECK(m.io(USB + U_REPEAT) == 63 && m.io(USB + U_LEDS) == 7 && m.io(USB + U_MCTRL) == 1);
    CHECK((m.io(VIA + V_ACR) & 0xC0) == 0x40);
    CHECK(m.com2().divisor() == 48 && m.com2().lcr() == 0x1E && m.com2().ier() == 0x01);
    m.release(1);
    REQUIRE(m.until("DEVT: ended by a fault"));
    REQUIRE(prompt(m));
    Regs(m).same_as(before);
    // The keyboard is the console's again: a key reaches the shell.
    REQUIRE(m.rig.type_usb("VER\r"));
    REQUIRE(m.until("Interfaces:"));
    REQUIRE(prompt(m));
    // Break, in the program's own code.
    m.start("io 1 256;to 1;so 2;spin");
    REQUIRE(m.until("spin\r\n"));
    REQUIRE(run_until(m, [&] { return m.in_own_code(); }, 5000)); // (spinning in its own code)
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("DEVT: ended by Break"));
    REQUIRE(prompt(m));
    Regs(m).same_as(before);
    m.start("is;ti");
    CHECK(m.line("is: ")["own"] == 0);
    CHECK(m.line("ti: ")["own"] == 0);
    m.end();
}

// ---- timing ($13) --------------------------------------------------------------------------------------------------

TEST(the_millisecond_clock_the_ticks_and_a_sleep_keep_the_machines_time)
{
    Dev m;
    m.start("ms;tk;sync 1;sl 500;sync 2;ms;tk;ti");
    const unsigned long ms0 = m.line("ms: ")["ms"], tk0 = m.line("tk: ")["tk"];
    m.sync(1);
    CHECK(ms0 <= m.mirror()); // TM_MS is the mirror's
    const uint64_t c0 = m.rig.cycles();
    m.release(1);
    const Line sl = m.line("sl: ");
    m.sync(2);
    const double took = static_cast<double>(m.rig.cycles() - c0) * 1000.0 / m.rig.cpu_hz();
    CHECK(sl["e"] == 0);
    CHECK(sl["ms"] >= 500 && sl["ms"] <= 520); // by TM_MS
    CHECK(took >= 500 && took <= 600);         // by the machine's own clock (the release and the line's printing too)
    m.release(2);
    const unsigned long ms1 = m.line("ms: ")["ms"], tk1 = m.line("tk: ")["tk"];
    const Line ti = m.line("ti: ");
    CHECK(ti["e"] == 0 && ti["hz"] == m.rig.cpu_hz()); // the VIA runs on PHI2
    const unsigned long tick = ti["tick"];
    REQUIRE(tick > 0);
    // The ticks kept pace with the milliseconds: one per tick's period, give or take the one under way at each end.
    const unsigned long want = (ms1 - ms0) / tick;
    CHECK(tk1 - tk0 + 2 >= want && tk1 - tk0 <= want + 2);
    m.end();
}

TEST(break_ends_a_program_asleep)
{
    Dev m;
    m.start("sl 60000;x 1");
    m.asleep_on(3); // (WQ_TIME: in its sleep)
    const uint64_t c0 = m.rig.cycles();
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    REQUIRE(m.until("DEVT: ended by Break", 2000));
    CHECK((m.rig.cycles() - c0) * 1000 / m.rig.cpu_hz() < 1000);
    CHECK(!m.said("sl: "));
    REQUIRE(prompt(m));
}

TEST(timer_1_is_the_owners_to_drive_and_is_put_back_at_its_close)
{
    Dev m;
    const Regs before(m);
    m.start("ti;to 1;ti;t1 200;sync 1;tc 1;ti;sync 2");
    CHECK(m.line("ti: ")["own"] == 0);
    CHECK(m.line("to: ")["e"] == 0);
    CHECK(m.line("ti: ")["own"] == 3);
    const Line t = m.line("t1: ");
    // 200 periods of a millisecond by the program's own latch, against the kernel's millisecond clock.
    CHECK(t["n"] == 200 && t["ms"] >= 195 && t["ms"] <= 205);
    m.sync(1);
    CHECK((m.io(VIA + V_ACR) & 0xC0) == 0x40); // the program's setting, while it holds the timer
    CHECK((m.io(VIA + V_IER) & 0x40) == 0);    // never its interrupt
    m.release(1);
    CHECK(m.line("tc: ")["e"] == 0);
    CHECK(m.line("ti: ")["own"] == 0);
    m.sync(2);
    Regs(m).same_as(before);
    m.release(2);
    m.end();
}

// ---- serial ($14) --------------------------------------------------------------------------------------------------

TEST(com2_is_configured_written_and_read_and_put_back_at_its_close)
{
    Dev m;
    const Regs before(m);
    std::string sent;
    m.com2().on_transmit([&sent](uint8_t b) { sent += static_cast<char>(b); });
    m.start("so 2;sync 1;sf 2 9600 8 0 1 0;sw hello;sync 2;sr 16 0;ss 2;sf 2 2400 7 2 2 1;sync 3;"
            "sf 2 1234 8 0 1 0;sf 2 9600 9 0 1 0;sf 2 9600 8 5 1 0;sync 4;sc 2;ss 2");
    CHECK(m.line("so: ")["e"] == 0);
    m.sync(1);
    CHECK(m.com2().ier() == 0x01 && m.com2().mcr() == 0x0B); // its receive interrupt; DTR, RTS, OUT2
    m.release(1);
    CHECK(m.line("sf: ")["e"] == 0);
    const Line w = m.line("sw: ");
    CHECK(w["e"] == 0 && w["n"] == 5);
    m.sync(2);
    CHECK(m.com2().divisor() == 12 && m.com2().lcr() == 0x03); // 9,600 8-N-1
    m.com2_sent();
    CHECK(sent == "hello");
    m.com2().send_paced("world");
    for (unsigned t = 0; t < 100 && m.com2().paced_waiting(); ++t)
        m.rig.run_for(ms(5));
    m.com2_taken();
    m.release(2);
    const Line r = m.line("sr: ");
    CHECK(r["e"] == 0 && r["n"] == 5 && r.str("d") == "776F726C64");
    const Line s = m.line("ss: ");
    CHECK(s["e"] == 0 && s["w"] == 0 && s["err"] == 0 && s["fl"] == 0);
    CHECK(m.line("sf: ")["e"] == 0);
    m.sync(3);
    CHECK(m.com2().divisor() == 48 && m.com2().lcr() == 0x1E); // 2,400, 7 bits, even parity, 2 stop bits
    m.release(3);
    CHECK(m.line("sf: ")["e"] == E_BADARG); // no such rate
    CHECK(m.line("sf: ")["e"] == E_BADARG); // 9 bits
    CHECK(m.line("sf: ")["e"] == E_BADARG); // no such parity
    m.sync(4);
    CHECK(m.com2().divisor() == 48 && m.com2().lcr() == 0x1E); // a refused one set nothing
    m.release(4);
    CHECK(m.line("sc: ")["e"] == 0);
    CHECK(m.line("ss: ")["e"] == E_NOTFOUND);
    m.end();
    Regs(m).same_as(before);
}

TEST(com2s_line_errors_flow_control_and_a_full_buffer_lose_nothing)
{
    Dev m(false); // (its received bytes said in hex: lines of 256 characters and more)
    std::string sent;
    m.com2().on_transmit([&sent](uint8_t b) { sent += static_cast<char>(b); });
    m.start("so 2;sf 2 9600 8 0 1 1;sync 1;ss 2;sr 1 0;ss 2;sw abc;sync 2;ss 2;sr 200 0;sync 3;sr 200 0;ss 2;sc 2");
    m.sync(1);
    REQUIRE(m.com2().receive('x', UartChannel::LSR_PE)); // a byte with its parity wrong
    m.com2().set_cts(false);
    m.com2_taken();
    m.release(1);
    const Line s1 = m.line("ss: ");
    CHECK(s1["w"] == 1 && s1["err"] == SSE_PARITY);
    CHECK(m.line("sr: ").str("d") == "78");
    CHECK(m.line("ss: ")["err"] == 0); // said once, then cleared
    // Flow control: nothing sent while CTS is low. (P6b, the owner's answer 8: SIO_WRITE returns once its bytes are
    // queued, so its "sw:" line may come before they go.)
    m.rig.run_for(ms(100));
    CHECK(sent.empty());
    m.com2().set_cts(true);
    CHECK(m.line("sw: ")["n"] == 3);
    m.sync(2);
    m.com2_sent();
    CHECK(sent == "abc");
    // More than OODOS's buffer and the UART's FIFO hold, from a sender that waits on RTS.
    std::string data;
    for (unsigned i = 0; i < 2 * SIO_BUFFER; ++i)
        data += static_cast<char>('0' + i % 43);
    m.com2().send_paced(data, 0, true);
    REQUIRE(run_until(m, [&] { return !m.com2().rts(); }, 5000)); // (oodos#207: until RTS drops, not a fixed time)
    CHECK(!m.com2().rts()); // the buffer full: RTS dropped
    CHECK(m.com2().paced_waiting() > 0);
    m.release(2);
    const Line s2 = m.line("ss: ");
    CHECK(s2["w"] == SIO_BUFFER && s2["fl"] == SSF_HELD && s2["err"] == 0);
    std::string got;
    auto bytes = [](const std::string &hex) {
        std::string b;
        for (size_t i = 0; i + 1 < hex.size(); i += 2)
            b += static_cast<char>(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
        return b;
    };
    got += bytes(m.line("sr: ").str("d"));
    m.sync(3);
    for (unsigned t = 0; t < 100 && m.com2().paced_waiting(); ++t)
        m.rig.run_for(ms(10));
    m.com2_taken();
    m.release(3);
    got += bytes(m.line("sr: ").str("d"));
    CHECK(got == data);
    CHECK(m.line("ss: ")["err"] == 0); // no overrun
    m.end();
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
