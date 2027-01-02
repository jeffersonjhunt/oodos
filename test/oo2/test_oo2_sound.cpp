/**
 * @file test_oo2_sound.cpp
 * @brief OODOS 2.x's S12c on the emulator (hw/future/s12c-sound.md): the kernel's own start of the sound card (RESET,
 * FREEALL, no handles of its own), the console's bell, and group $11, the sound calls, from C: what a program plays is
 * heard on the card's output, and the card is put back however the program ends.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * SNDT.816 (progs/sndt.c) is on progcard.img's /System/Commands, run from the shell by name. It says each step on the
 * console ("sndt: ..."), and waits for a key where the test listens. The card's output is the test API's tap
 * (SoundFw::set_tap): signed 16-bit frames at 48 kHz, after the EQ and the volumes, or one source's alone. The music
 * is the program's own, made at run time: a one-pattern MOD of a looped 32-byte square wave.
 *
 * S12e (hw/future/s12e-loads-events.md): the same MOD, and a sample of 80 KB (BIG.SMP: sndt.c's big()), written by
 * SNDT to an OOFS volume and a CP/M one and loaded from there by SND_FLOAD; its refusals; and the card's events in
 * the input queue for a program that asked for them.
 * A read error part way through such a load: one of BIG.SMP's sectors failed on the card by the test API's
 * fault_sd_read(unit, lba) (0.12.0).
 *
 * (OODOS 2.18, oodos issues 284 and 285) STREAM_OPEN's stream by the C wrapper snd_stream_open (SNDT checks), and
 * SND_FLOAD that returns at once (SLF_NOWAIT, snd_fstart) with its end as SEV_LOADED: each of those tests holds the
 * load's transfer still in the middle by the card's DRQ cleared through the test API (as test_oo2_ooap's call_held
 * does), looks at what a call made meanwhile does, and lets it go by setting DRQ again; each waits on a condition:
 * the program's line, the card's state, a record asleep on the kernel's loader (sound.s's sn_bgrec).
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "dp_sound.h"
#include "kit.h"
#include "os.h"

using namespace oodos_rig;

namespace
{
    const std::string PROGCARD = OODOS_PROGCARD;
    const std::string SCRATCH = OODOS_SCRATCH;
    constexpr uint8_t SOUND_MODULE = 0xA;
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break
    constexpr uint8_t SRC_BEEP = ooe::emu::SoundFw::SRC_BEEP;
    constexpr unsigned LOUD = 1000; // a sample this far from 0: heard (the square is +-64 of 127, at unity)
    constexpr uint8_t SRC_MOD = ooe::emu::SoundFw::SRC_MOD, SRC_EFFECTS = ooe::emu::SoundFw::SRC_EFFECTS;
    constexpr uint32_t DP_IEN = 0x0A3; // the protocol's IEN: its EVT bit (1) on while a program listens (S12e)
    constexpr unsigned HEARD = 100; // an effect's voice heard at all (the loop's silence, had it not come, is 0)
    constexpr uint32_t BIG = 81920, BIG_LOOP = 65536;

    constexpr uint32_t DP_CTRL = 0x0A0, DP_CMDHEAD = 0x0B0; // (2.18) the protocol's CTRL and command ring's head
    constexpr uint32_t DP_STATUS = 0x0A1;
    constexpr uint8_t DP_CTRL_DRQ = 0x01, DP_ST_XFER = 0x04;

    /// sndt.c's big(): BIG.SMP's byte i.
    uint8_t big(uint32_t i)
    {
        if (i >= BIG_LOOP)
            return (i & 16) ? 0x40 : 0xC0;
        return static_cast<uint8_t>(i ^ (i >> 8) ^ (i >> 16));
    }

    bool has(const std::string &o, const std::string &line)
    {
        const bool got = o.find(line + "\r\n") != std::string::npos;
        if (!got)
            std::printf("  no line \"%s\" in:\n%s\n", line.c_str(), o.c_str());
        return got;
    }
    std::string n(unsigned v) { return std::to_string(v); }

    /// The kit's machine file less its sound card's line, for the boot with no card (its ROM given by its path).
    std::string machine_without_sound()
    {
        namespace fs = std::filesystem;
        const fs::path out = fs::path(SCRATCH) / "nosound.machine";
        std::ifstream in(fs::path(KIT) / "oo-2.machine");
        std::ofstream o(out);
        unsigned dropped = 0;
        for (std::string line; std::getline(in, line);)
        {
            if (line.rfind("dpsound", 0) == 0)
            {
                ++dropped;
                continue;
            }
            o << line << '\n';
        }
        REQUIRE(dropped == 1);
        return out.string();
    }

    /// The kit booted from progcard.img to the shell's prompt; or, `card` false, the kit with no sound card. With
    /// `screen`, (2.13, oodos#95) at the main screen's shell, typed on the USB keyboard and read from the screen: its
    /// terminal's BEL rings the card's bell, and its programs may ask for the card's events (IN_OPEN), which COM1's
    /// may not.
    struct Apps : Boot
    {
        explicit Apps(bool card = true, bool screen = false) : Boot(card_media(PROGCARD))
        {
            if (!card)
            {
                const std::string m = machine_without_sound();
                namespace fs = std::filesystem;
                if (!rig.load(m, (fs::path(KIT) / "bios.rom").string(), (fs::path(KIT) / "bios.rom.lbl").string()) ||
                    !rig.insert_sd(card_media(PROGCARD)) || !rig.add_labels(LABELS))
                {
                    std::printf("  %s\n", rig.error().c_str());
                    REQUIRE(false);
                }
            }
            REQUIRE(prompt(*this));
            if (screen)
            {
                main_screen = screen_log = true;
                REQUIRE(screen_ready(*this));
            }
        }

        ooe::emu::DpCard &card() const
        {
            ooe::emu::DpCard *c = rig.dp_card(SOUND_MODULE);
            REQUIRE(c != nullptr);
            return *c;
        }
        ooe::emu::SoundFw &fw() const
        {
            auto *s = dynamic_cast<ooe::emu::DpSound *>(&card());
            REQUIRE(s != nullptr);
            return s->firmware();
        }
        /// The card's output (or `source`'s alone) for `span` ms of the machine's: its loudest sample.
        unsigned loudest(unsigned span, uint8_t source = ooe::emu::SoundFw::TAP_OUT)
        {
            fw().set_tap(true, source);
            rig.run_for(ms(span));
            const std::vector<int16_t> t = fw().take_tap();
            fw().set_tap(false);
            unsigned peak = 0;
            for (int16_t s : t)
                peak = std::max<unsigned>(peak, s < 0 ? -s : s);
            if (t.empty())
                std::printf("  the tap took nothing in %u ms\n", span);
            return peak;
        }
        void key_then(const std::string &next, unsigned limit_ms = 15000)
        {
            if (main_screen)
            {
                REQUIRE(rig.type_usb("X"));
            }
            else
                rig.type("x");
            REQUIRE(until(next, limit_ms));
        }
        /// The number SNDT said last after `what` ("sndt: what N").
        unsigned said_n(const std::string &what) const
        {
            const size_t at = out.rfind("sndt: " + what + " ");
            REQUIRE(at != std::string::npos);
            return static_cast<unsigned>(std::stoul(out.substr(at + 7 + what.size())));
        }
        /// (2.18) The load's transfer held still: run until the kernel has turned the card's DRQ on (its loader's
        /// fl_feed), then DRQ off, so the card asks for no byte. let_go: DRQ on again.
        void hold()
        {
            ooe::emu::DpCard &c = card();
            REQUIRE(rig.run_until([&](const Rig &) { return (c.peek(DP_CTRL) & DP_CTRL_DRQ) != 0; }, ms(10000),
                                  us(1)));
            c.write(DP_CTRL, 0);
        }
        void let_go() { card().write(DP_CTRL, DP_CTRL_DRQ); }
        /// (2.18) The card's transfer open (its STATUS's XFER).
        bool xfer() { return (card().peek(DP_STATUS) & DP_ST_XFER) != 0; }
        unsigned head() { return unsigned{card().peek(DP_CMDHEAD)} | unsigned{card().peek(DP_CMDHEAD + 1)} << 8; }
        uint32_t lbl(const char *name) const
        {
            const auto a = rig.label_long(name);
            REQUIRE(a.has_value());
            return *a;
        }
        /// (2.18) SNDT's main record (not a thread's: PF_THREAD clear), live; 0 if there is none.
        uint32_t sndt() const
        {
            constexpr unsigned PR_STATE = 3, PR_FLAGS = 5, PR_NAME = 30, PF_THREAD = 0x08; // kernel.inc's
            for (unsigned id = 1; id <= 32; ++id)
            {
                const uint32_t r = record(*this, id);
                const unsigned st = rig.peek_physical(r + PR_STATE);
                std::string nm;
                for (unsigned i = 0; i < 4; ++i)
                    nm += static_cast<char>(rig.peek_physical(r + PR_NAME + i));
                if (st != 0 && st != 5 && nm == "SNDT" && !(rig.peek_physical(r + PR_FLAGS) & PF_THREAD))
                    return r;
            }
            return 0;
        }
        /// (2.18) SNDT's main record asleep on `on` (a record's address, as PR_WAITQ holds it).
        bool asleep_on(uint32_t rec, unsigned on) const
        {
            constexpr unsigned PR_STATE = 3, PR_WAITQ = 58, PS_SLEEP = 4; // kernel.inc's
            return rec && on && rig.peek_physical(rec + PR_STATE) == PS_SLEEP && word(rec + PR_WAITQ) == on;
        }
        /// (2.18) SNDT asleep on the kernel's loader (a call that would meet its load, waiting for its end).
        bool on_loader() const { return asleep_on(sndt(), word(lbl("sn_bgrec"))); }
        /// The card as the kernel's start left it: no handles, nothing playing, the volumes at unity, the EQ off.
        void card_back()
        {
            ooe::emu::SoundFw &f = fw();
            CHECK(card().handles() == 0);
            CHECK(f.mod_player().state() != ooe::emu::ModPlayer::PLAYING);
            CHECK(f.volume_left() == 255);
            CHECK(f.volume_right() == 255);
            CHECK(!f.eq_enabled());
            CHECK(card().peek(DP_IEN) == 0); // (S12e) no one listening: the card's interrupt off
            CHECK(loudest(100) == 0);
        }
        /// SNDT play: a MOD loaded, played and heard, its status advancing, the volume set, then stopped and closed.
        void plays()
        {
            command(*this, "SNDT play");
            REQUIRE(until("sndt: playing\r\n"));
            CHECK(card().handles() == 1);
            CHECK(fw().mod_player().state() == ooe::emu::ModPlayer::PLAYING);
            CHECK(loudest(100) > LOUD);
            key_then("sndt: volume\r\n");
            CHECK(fw().volume_left() == 100);
            CHECK(fw().volume_right() == 50);
            key_then("sndt: closed\r\n");
            REQUIRE(prompt(*this));
            CHECK(has(out, "sndt: mod samples 31"));
            CHECK(has(out, "sndt: mod positions 1"));
            CHECK(has(out, "sndt: mod patterns 1"));
            CHECK(has(out, "sndt: mod handle " + n(SND_OBJ_FIRST)));
            CHECK(has(out, "sndt: state 1")); // playing
            CHECK(has(out, "sndt: advancing yes"));
            CHECK(has(out, "sndt: levels " + n(SNR_LEVELS)));
            CHECK(has(out, "sndt: stopped 0"));
            card_back();
        }
    };
} // namespace

// ---- the kernel's own start of the card, and the bell ---------------------------------------------------------------

TEST(the_kernel_starts_the_card_with_freeall_and_holds_nothing_on_it)
{
    Apps m;
    CHECK(m.kernel().find("sound: ") == std::string::npos);
    m.card_back(); // the ROM's boot sound (its handle 1) freed, the splash's sound cut
}

TEST(bel_rings_the_cards_bell)
{
    Apps m(true, true); // ((2.13) the main screen's terminal's BEL: COM1's goes to COM1 alone)
    m.fw().set_tap(true, SRC_BEEP);
    command(m, "SNDT bell");
    REQUIRE(m.until("sndt: rang\r\n"));
    // (oodos#209) Until the bell is heard: the tap's loudest frame so far over LOUD (5 s at most, the failure's stop).
    unsigned peak = 0;
    const bool heard = run_until(
        m,
        [&] {
            for (int16_t s : m.fw().take_tap())
                peak = std::max<unsigned>(peak, s < 0 ? -s : s);
            return peak > LOUD;
        },
        5000);
    if (!heard)
        std::printf("  the bell not heard: the tap's loudest %u\n", peak);
    CHECK(heard);
    REQUIRE(prompt(m));
}

TEST(identify_says_the_card_and_no_one_holds_it)
{
    Apps m;
    command(m, "SNDT info");
    REQUIRE(m.until("sndt: info done\r\n"));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: info length " + n(sizeof(struct snd_info))));
    CHECK(has(o, "sndt: flags " + n(SNF_CARD)));
    CHECK(has(o, "sndt: id " + n(0xA3)));
    CHECK(has(o, "sndt: memsize " + n(oodos_kit::card_mem_mb("dpsound") * 16))); // the kit's MB in 64 KB units
    CHECK(has(o, "sndt: store fits 1"));
    CHECK(has(o, "sndt: mod channels 4"));
    CHECK(has(o, "sndt: short length 4"));
    CHECK(has(o, "sndt: open 0"));
    REQUIRE(prompt(m));
}

TEST(with_no_sound_card_the_kernel_says_so_and_the_console_works)
{
    Apps m(false);
    CHECK(m.rig.dp_card(SOUND_MODULE) == nullptr);
    CHECK(m.kernel().find("sound: the boot record names no sound card; no sound, not even the bell\r\n") !=
          std::string::npos);
    command(m, "SNDT info");
    REQUIRE(m.until("sndt: info done\r\n"));
    CHECK(has(m.out, "sndt: flags 0"));
    CHECK(has(m.out, "sndt: info length " + n(sizeof(struct snd_info))));
    CHECK(has(m.out, "sndt: open " + n(E_NODEV)));
    REQUIRE(prompt(m));
    command(m, "SNDT bell"); // BEL with no card: COM1 alone
    REQUIRE(m.until("sndt: rang\r\n"));
    REQUIRE(prompt(m));
}

// ---- playing --------------------------------------------------------------------------------------------------------

TEST(a_mod_loaded_from_memory_plays_is_heard_advances_and_stops)
{
    Apps m;
    m.plays();
}

// ---- the rules ------------------------------------------------------------------------------------------------------

TEST(the_card_is_exclusive_and_the_calls_refuse_what_they_should)
{
    Apps m;
    command(m, "SNDT checks");
    REQUIRE(m.until("sndt: checks done\r\n", 30000));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: before cmd " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: before load " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: before close " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: before status 0")); // reading the card's state needs no open
    CHECK(has(o, "sndt: second open " + n(E_BUSY)));
    CHECK(has(o, "sndt: open flags " + n(SNF_CARD | SNF_OPEN)));
    CHECK(has(o, "sndt: child open " + n(E_BUSY)));
    CHECK(has(o, "sndt: child volume " + n(E_BUSY)));
    CHECK(has(o, "sndt: child status 0"));
    CHECK(has(o, "sndt: child flags " + n(SNF_CARD | SNF_OPEN)));
    CHECK(has(o, "sndt: child code 7"));
    CHECK(has(o, "sndt: bell op " + n(E_BADARG)));
    CHECK(has(o, "sndt: load op " + n(E_BADARG)));
    CHECK(has(o, "sndt: cmd as load " + n(E_BADARG)));
    CHECK(has(o, "sndt: load nothing " + n(E_BADARG)));
    CHECK(has(o, "sndt: load junk " + n(E_BADARG))); // the card's E_DATA
    CHECK(has(o, "sndt: free not mine " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: free not an object " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: play bad handle " + n(E_NOTFOUND))); // the card's E_HANDLE
    CHECK(has(o, "sndt: free playing 0"));
    CHECK(has(o, "sndt: free again " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: stream open 0"));
    CHECK(has(o, "sndt: stream handle " + n(SND_OBJ_FIRST))); // the MOD's slot and the junk's free again
    CHECK(has(o, "sndt: stream data 0"));
    CHECK(has(o, "sndt: stream end 0"));
    CHECK(has(o, "sndt: stream status 0"));
    CHECK(has(o, "sndt: stream status length " + n(SNR_SSTATUS)));
    CHECK(has(o, "sndt: stream close 0"));
    CHECK(has(o, "sndt: stream gone " + n(E_NOTFOUND))); // STREAM_CLOSE freed it
    CHECK(has(o, "sndt: closed cmd " + n(E_NOTFOUND)));
    REQUIRE(prompt(m));
    m.card_back();
}

TEST(a_program_holds_snd_objects_at_once_and_the_next_load_is_e_full)
{
    // (2.13, oodos#150) The objects' table is OODOS's, not the card's store: SNDT many loads small samples until one is
    // refused. SND_OBJECTS of them load, their handles SND_OBJ_FIRST up, and the next is E_FULL; the close frees them.
    Apps m;
    command(m, "SNDT many");
    REQUIRE(m.until("sndt: many done\r\n", 60000));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: many loaded " + n(SND_OBJECTS)));
    CHECK(has(o, "sndt: many first " + n(SND_OBJ_FIRST)));
    CHECK(has(o, "sndt: many last " + n(SND_OBJ_FIRST + SND_OBJECTS - 1)));
    CHECK(has(o, "sndt: many refused " + n(E_FULL)));
    REQUIRE(prompt(m));
    m.card_back();
}

// ---- the card put back, however the program ends -------------------------------------------------------------------

namespace
{
    /// SNDT `how` holding the card: volume 80, the MOD's source muted, the MOD playing. Then `end` ends it; the card
    /// is put back (the volumes, nothing playing, its objects freed), and a MOD played afterwards is heard: the mix
    /// is back too.
    template <typename End> void ends_holding(const std::string &how, End end)
    {
        Apps m(true, true); // ((2.13) its events asked for: on the main screen's terminal)
        command(m, "SNDT " + how);
        REQUIRE(m.until("sndt: held "));
        CHECK(m.card().handles() == 1);
        CHECK(m.fw().mod_player().state() == ooe::emu::ModPlayer::PLAYING);
        CHECK(m.fw().volume_left() == 80);
        CHECK(m.card().peek(DP_IEN) == 1); // (S12e) its events asked for: the card's EVT interrupt on
        CHECK(m.loudest(100) == 0); // MIX's MOD source at 0
        end(m);
        REQUIRE(prompt(m));
        m.card_back();
        m.plays();
    }
} // namespace

TEST(a_program_that_ends_holding_the_card_has_it_put_back)
{
    ends_holding("exit", [](Apps &m) { m.key_then("SNDT: exit code 5\r\n"); });
}

TEST(a_program_that_faults_holding_the_card_has_it_put_back)
{
    ends_holding("fault", [](Apps &m) { m.key_then("SNDT: ended by a fault (BRK or COP)\r\n"); });
}

TEST(break_in_a_program_holding_the_card_has_it_put_back)
{
    ends_holding("spin",
                 [](Apps &m)
                 {
                     REQUIRE(m.rig.usb_key(PAUSE, true));
                     m.rig.usb_key(PAUSE, false);
                     REQUIRE(m.until("SNDT: ended by Break\r\n", 10000));
                 });
}

// ---- (S12e) loads from files -------------------------------------------------------------------------------------

TEST(a_mod_and_a_large_sample_load_from_files_on_oofs_and_cpm_and_play)
{
    Apps m;
    command(m, "SNDT floads");
    std::vector<uint8_t> want(BIG);
    for (uint32_t i = 0; i < BIG; ++i)
        want[i] = big(i);
    for (const char *vol : {"LW", "LC"})
    {
        std::printf("  on %s\n", vol);
        REQUIRE(m.until(std::string("sndt: on ") + vol + "\r\n", 60000));
        REQUIRE(m.until("sndt: file mod playing\r\n", 120000));
        CHECK(m.card().handles() == 1);
        CHECK(m.loudest(100, SRC_MOD) > LOUD);
        m.key_then("sndt: file sample playing\r\n", 30000);
        const unsigned h = m.said_n("sample handle");
        CHECK(m.card().handle_read(static_cast<uint16_t>(h), 0, BIG) == want);
        CHECK(m.loudest(100, SRC_EFFECTS) > HEARD); // its loop, the last 16 KB: heard only if they came
        m.rig.type("x");
    }
    REQUIRE(m.until("sndt: floads done\r\n", 30000));
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: mount LW 0"));
    CHECK(has(o, "sndt: mount LC 0"));
    CHECK(has(o, "sndt: mod bytes " + n(1084 + 1024 + 32)));
    CHECK(has(o, "sndt: mod patterns 1"));
    CHECK(has(o, "sndt: sample kb 80"));
    CHECK(has(o, "sndt: position at the end yes"));
    CHECK(o.find("position at the end no") == std::string::npos);
    m.card_back();
}

TEST(a_load_from_a_file_refuses_what_it_should_and_frees_what_the_card_refuses)
{
    Apps m;
    command(m, "SNDT ferrors");
    REQUIRE(m.until("sndt: errors done\r\n", 60000));
    CHECK(m.card().handles() == 0); // the junk the card refused: freed
    m.key_then("sndt: after playing\r\n", 30000);
    CHECK(m.loudest(100, SRC_MOD) > LOUD);
    m.key_then("sndt: ferrors done\r\n");
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: past the end " + n(E_BADARG))); // refused before the card's command: nothing made
    CHECK(has(o, "sndt: at the end " + n(E_BADARG)));
    CHECK(has(o, "sndt: not open " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: not a load " + n(E_BADARG)));
    CHECK(has(o, "sndt: junk " + n(E_BADARG))); // the card's E_DATA after every byte came, its object freed
    CHECK(has(o, "sndt: after them 0"));
    m.card_back();
}

TEST(a_read_error_part_way_through_a_load_returns_it_frees_the_object_and_stops_the_channel)
{
    // The test API 0.12.0's fault_sd_read(unit, lba): BIG.SMP's sector at 41 KB (in its eleventh 4 KB piece) fails
    // on the card. SNDT wrote the file, then unmounted LW: and mounted it again, so the sector isn't cached: the load
    // reads it from the card. The call returns the file group's E_IO, the card holds nothing (the sample freed), its
    // transfer is ended and DMA channel 2 stopped; a MOD loaded from its file afterwards plays.
    Apps m;
    command(m, "SNDT rderr");
    REQUIRE(m.until("sndt: rderr ready\r\n", 120000));
    constexpr uint32_t AT = 41 * 1024;
    std::vector<uint8_t> sector(512);
    for (uint32_t i = 0; i < 512; ++i)
        sector[i] = big(AT + i);
    const auto [unit, lba] = unit_sector_of(m.rig, sector);
    const auto fault = m.rig.fault_sd_read(unit, lba);
    REQUIRE(fault != 0);
    m.key_then("sndt: rderr failed\r\n", 30000);
    CHECK(m.card().handles() == 0); // the sample the load made: freed
    CHECK(!m.fw().xfer_open());     // the card's transfer ended
    CHECK(!dma_enabled(m.rig, 2));  // the channel stopped
    m.key_then("sndt: rderr playing\r\n", 30000);
    CHECK(m.card().handles() == 1);
    CHECK(m.loudest(100, SRC_MOD) > LOUD);
    m.key_then("sndt: rderr done\r\n");
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: rderr load " + n(E_IO)));
    CHECK(has(o, "sndt: rderr after 0"));
    const unsigned kb = m.said_n("rderr position kb"); // where the reads stopped: the pieces before the bad one
    CHECK(kb >= 40 && kb <= 41);
    CHECK(m.rig.clear_fault(fault));
    m.card_back();
}

// ---- (S12e) the card's events ---------------------------------------------------------------------------------------

TEST(the_cards_events_come_to_the_program_that_asked_with_their_kind_and_time_and_not_otherwise)
{
    Apps m(true, true); // ((2.13) IN_OPEN: the main screen's terminal's)
    command(m, "SNDT events");
    REQUIRE(m.until("sndt: events done\r\n", 30000));
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: input open 0"));
    const unsigned after = m.said_n("mod ended after"); // MOD_PLAY's length, 400 ms, on the kernel's clock
    CHECK(after >= 390);
    CHECK(after <= 480);
    CHECK(has(o, "sndt: mod ended mod 1"));
    CHECK(has(o, "sndt: mod ended status 0"));
    CHECK(has(o, "sndt: music thresh 0")); // MUSIC_THRESH: allowed (S12e)
    CHECK(has(o, "sndt: need stream 1"));
    CHECK(has(o, "sndt: need time 1"));
    CHECK(has(o, "sndt: need room 1"));
    CHECK(has(o, "sndt: stream ended 1"));
    CHECK(has(o, "sndt: others 0")); // INK_SOUND alone: no other kind
    CHECK(has(o, "sndt: not opted waiting 0"));
    m.card_back();
}


// ---- (OODOS 2.18, oodos issue 285) SND_FLOAD that returns at once ---------------------------------------------------

namespace
{
    std::vector<uint8_t> big_bytes()
    {
        std::vector<uint8_t> want(BIG);
        for (uint32_t i = 0; i < BIG; ++i)
            want[i] = big(i);
        return want;
    }
    /// SNDT `step` to its ready line, then the key that starts its load, and the load held still.
    void nw_begin(Apps &m, const std::string &step)
    {
        command(m, "SNDT " + step);
        REQUIRE(m.until("sndt: " + step + " ready\r\n", 60000));
        REQUIRE(m.rig.type_usb("X"));
        m.hold();
    }
} // namespace

TEST(a_nowait_fload_returns_while_its_transfer_is_held_and_sev_loaded_comes_when_it_ends)
{
    // The failure it guards: SND_FLOAD's SLF_NOWAIT still waiting for the whole load (the gain lost), or its end not
    // told, or told with the wrong object or bytes. The call's answer comes while its transfer is held open; let go,
    // SEV_LOADED names its object with status 0 and every byte, and the object holds BIG.SMP and plays.
    Apps m(true, true);
    nw_begin(m, "nowait");
    REQUIRE(m.until("sndt: nowait returned\r\n", 5000));
    CHECK(m.xfer()); // back while its transfer is still open, held
    CHECK(has(m.out, "sndt: fstart 0"));
    CHECK(has(m.out, "sndt: fstart kb 80"));
    m.let_go();
    m.key_then("sndt: nowait playing\r\n", 30000);
    const unsigned h = m.said_n("fstart handle");
    CHECK(m.card().handle_read(static_cast<uint16_t>(h), 0, BIG) == big_bytes());
    CHECK(m.loudest(100, SRC_EFFECTS) > HEARD);
    m.key_then("sndt: nowait done\r\n");
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: loaded object 1"));
    CHECK(has(o, "sndt: loaded status 0"));
    CHECK(has(o, "sndt: loaded kb 80"));
    m.card_back();
}

TEST(a_command_during_a_nowait_load_runs_and_one_naming_its_object_waits)
{
    // The failure it guards: the card's lock held through the load, so every SND_CMD (a game's effects) stalls
    // behind it; or an SND_FREE of the loading object sent to the card mid-transfer, where the card holds it and the
    // reply's time-out puts the ring out of step. With the load held: VOLUME answered while the transfer is open;
    // SND_FREE of its object asleep on the loader, nothing sent to the card; let go, its SEV_LOADED queued before the
    // free's answer.
    Apps m(true, true);
    nw_begin(m, "nwcmd");
    REQUIRE(m.until("sndt: nwcmd held\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: free next\r\n", 5000));
    CHECK(m.xfer());
    CHECK(has(m.out, "sndt: volume during 0"));
    CHECK(m.fw().volume_left() == 90);
    const unsigned before = m.head();
    REQUIRE(run_until(m, [&] { return m.on_loader(); }, 500));
    CHECK(m.head() == before); // the free not sent while the load moves
    CHECK(m.xfer());
    m.let_go();
    REQUIRE(m.until("sndt: nwcmd done\r\n", 30000));
    REQUIRE(prompt(m));
    CHECK(has(m.out, "sndt: loaded before free 1"));
    CHECK(has(m.out, "sndt: free 0"));
    m.card_back();
}

TEST(a_second_load_while_a_nowait_load_moves_is_refused_or_waits)
{
    // The failure it guards: two loads' transfers, or their use of the kernel's one buffer, overlapping, so one
    // load's bytes go into the other's object. With the first held: a second no-wait load is E_BUSY; an SND_LOAD from
    // memory asleep on the loader, nothing sent; let go, it goes through, and each object holds its own bytes.
    Apps m(true, true);
    nw_begin(m, "nwsecond");
    REQUIRE(m.until("sndt: nwsecond held\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: load next\r\n", 5000));
    CHECK(has(m.out, "sndt: second fstart " + n(E_BUSY)));
    const unsigned before = m.head();
    REQUIRE(run_until(m, [&] { return m.on_loader(); }, 500));
    CHECK(m.head() == before);
    m.let_go();
    REQUIRE(m.until("sndt: nwsecond loaded\r\n", 30000));
    CHECK(has(m.out, "sndt: memory load 0"));
    std::vector<uint8_t> pcm(4096);
    for (unsigned i = 0; i < pcm.size(); ++i)
        pcm[i] = static_cast<uint8_t>(i * 7 + 3);
    CHECK(m.card().handle_read(static_cast<uint16_t>(m.said_n("memory handle")), 0, pcm.size()) == pcm);
    CHECK(m.card().handle_read(static_cast<uint16_t>(m.said_n("file handle")), 0, BIG) == big_bytes());
    m.key_then("sndt: nwsecond done\r\n");
    REQUIRE(prompt(m));
    m.card_back();
}

TEST(a_nowait_load_reads_at_its_own_place_and_fs_close_of_its_file_waits)
{
    // The failure it guards: the program's FS_SEEK and FS_READ on the file mid-load putting another part of the file
    // into the object; or FS_CLOSE freeing the handle while the load reads it (the next FS_OPEN's file then read). The
    // first load, held, with a seek to 0 and a read meanwhile: the object holds BIG.SMP as it is. The second, held:
    // FS_CLOSE asleep on the loader; let go, its SEV_LOADED queued before the close's answer.
    Apps m(true, true);
    nw_begin(m, "nwplace");
    REQUIRE(m.until("sndt: nwplace held\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: reads done\r\n", 5000));
    CHECK(m.xfer()); // (the reads made while the load is held)
    CHECK(has(m.out, "sndt: seek during 0"));
    CHECK(has(m.out, "sndt: read during 0"));
    m.let_go();
    REQUIRE(m.until("sndt: nwplace loaded\r\n", 30000));
    CHECK(has(m.out, "sndt: loaded status 0"));
    CHECK(m.card().handle_read(static_cast<uint16_t>(m.said_n("place handle")), 0, BIG) == big_bytes());
    REQUIRE(m.rig.type_usb("X"));
    m.hold();
    REQUIRE(m.until("sndt: nwplace held again\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: close next\r\n", 5000));
    REQUIRE(run_until(m, [&] { return m.on_loader(); }, 500));
    m.let_go();
    REQUIRE(m.until("sndt: nwplace done\r\n", 30000));
    REQUIRE(prompt(m));
    CHECK(has(m.out, "sndt: loaded before close 1"));
    CHECK(has(m.out, "sndt: file close 0"));
    m.card_back();
}

TEST(a_programs_seek_and_read_of_the_loading_file_stay_its_own)
{
    // The failure it guards (R311-2): the loader's seek to its own place moving the handle the program shares, so a
    // program that seeks its loading file and then reads it, in two calls, reads at the loader's place, and after the
    // load its position is the loader's. The program seeks to 1,000 while the load is held; the load is let go and
    // runs to its end (the loader seeking and reading every piece) before the program reads: its 16 bytes are the
    // file's from 1,000, its position then 1,016, and the load itself whole.
    Apps m(true, true);
    nw_begin(m, "nwseek");
    REQUIRE(m.until("sndt: nwseek held\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: nwseek seeked\r\n", 5000));
    CHECK(has(m.out, "sndt: seek during 0"));
    m.let_go();
    REQUIRE(run_until(m, [&] { return m.word(m.lbl("sn_bg")) == 0; }, 30000));
    m.key_then("sndt: nwseek done\r\n", 30000);
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: read after 0"));
    CHECK(has(o, "sndt: own bytes 1"));
    CHECK(has(o, "sndt: seek position 1016"));
    CHECK(has(o, "sndt: loaded status 0"));
    m.card_back();
}

TEST(a_read_error_in_a_nowait_load_comes_in_sev_loaded_and_frees_its_object)
{
    // The failure it guards: the loader's failure path, on a record with no caller to return to: the channel left
    // running, the object left taken, no event or status 0. BIG.SMP's sector at 41 KB fails on the card (as the
    // read-error test above): SEV_LOADED with E_IO and the bytes before it, the object freed (SND_FREE's
    // E_NOTFOUND), the transfer ended, channel 2 stopped; a MOD loaded from its file then plays.
    Apps m(true, true);
    command(m, "SNDT nwrderr");
    REQUIRE(m.until("sndt: nwrderr ready\r\n", 120000));
    constexpr uint32_t AT = 41 * 1024;
    std::vector<uint8_t> sector(512);
    for (uint32_t i = 0; i < 512; ++i)
        sector[i] = big(AT + i);
    const auto [unit, lba] = unit_sector_of(m.rig, sector);
    const auto fault = m.rig.fault_sd_read(unit, lba);
    REQUIRE(fault != 0);
    m.key_then("sndt: nwrderr failed\r\n", 30000);
    CHECK(m.card().handles() == 0);
    CHECK(!m.xfer());
    CHECK(!dma_enabled(m.rig, 2));
    m.key_then("sndt: nwrderr playing\r\n", 30000);
    CHECK(m.loudest(100, SRC_MOD) > LOUD);
    m.key_then("sndt: nwrderr done\r\n");
    REQUIRE(prompt(m));
    const std::string &o = m.out;
    CHECK(has(o, "sndt: fstart 0"));
    CHECK(has(o, "sndt: loaded status " + n(E_IO)));
    CHECK(has(o, "sndt: loaded object 1"));
    const unsigned kb = m.said_n("loaded kb");
    CHECK(kb >= 40);
    CHECK(kb <= 41);
    CHECK(has(o, "sndt: free after " + n(E_NOTFOUND)));
    CHECK(has(o, "sndt: nwrderr after 0"));
    CHECK(m.rig.clear_fault(fault));
    m.card_back();
}

TEST(a_nowait_load_stopped_by_snd_close_or_the_programs_end_leaves_the_card_as_the_start_did)
{
    // The failure it guards: the loader left running after SND_CLOSE or after its program has ended (DMA into a card
    // that was reset, a read of a closed file, its record never collected), or the end hanging. SND_CLOSE while the
    // load is held: asleep on the loader until it has stopped (the file not read to its end), its
    // answer 0, no SEV_LOADED. The program's end while held: its end waits for the loader (the main record asleep
    // on itself, prog_end's wait for its threads), then the shell. Each time: no load moving, no record of SNDT's
    // left, the card as the start left it, and the next program's SND_OPEN answered.
    Apps m(true, true);
    nw_begin(m, "nwclose");
    REQUIRE(m.until("sndt: nwclose held\r\n", 5000));
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(m.until("sndt: close next\r\n", 5000));
    REQUIRE(run_until(m, [&] { return m.on_loader(); }, 500));
    m.let_go();
    REQUIRE(m.until("sndt: nwclose done\r\n", 30000));
    REQUIRE(prompt(m));
    CHECK(has(m.out, "sndt: close 0"));
    CHECK(m.said_n("close position kb") < BIG / 1024); // stopped, not read to the end
    CHECK(has(m.out, "sndt: loaded after close 0"));
    CHECK(m.word(m.lbl("sn_bg")) == 0);
    CHECK(m.sndt() == 0);
    m.card_back();

    nw_begin(m, "nwexit");
    REQUIRE(m.until("sndt: nwexit held\r\n", 5000));
    const uint32_t r = m.sndt();
    REQUIRE(r != 0);
    REQUIRE(m.rig.type_usb("X"));
    REQUIRE(run_until(m, [&] { return m.asleep_on(r, static_cast<unsigned>(r & 0xFFFF)); }, 2000));
    m.let_go();
    REQUIRE(prompt(m));
    const uint32_t read_to = m.word(m.lbl("fl_at")) | uint32_t{m.word(m.lbl("fl_at") + 2)} << 16;
    CHECK(read_to < BIG); // stopped, not fed to the file's end
    CHECK(m.word(m.lbl("sn_bg")) == 0);
    CHECK(m.sndt() == 0);
    CHECK(program(m, "SNDT") == 0); // (the loader's record too)
    m.card_back();
    command(m, "SNDT info");
    REQUIRE(m.until("sndt: info done\r\n"));
    CHECK(has(m.out, "sndt: open 0"));
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
