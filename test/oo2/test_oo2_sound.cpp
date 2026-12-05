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
 */

#include "kernel_rig.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "dp_sound.h"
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

    /// The kit booted from progcard.img to the shell's prompt; or, `card` false, the kit with no sound card.
    struct Apps : Boot
    {
        explicit Apps(bool card = true) : Boot(card_media(PROGCARD))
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
        void key_then(const std::string &next)
        {
            rig.type("x");
            REQUIRE(until(next));
        }
        /// The card as the kernel's start left it: no handles, nothing playing, the volumes at unity, the EQ off.
        void card_back()
        {
            ooe::emu::SoundFw &f = fw();
            CHECK(card().handles() == 0);
            CHECK(f.mod_player().state() != ooe::emu::ModPlayer::PLAYING);
            CHECK(f.volume_left() == 255);
            CHECK(f.volume_right() == 255);
            CHECK(!f.eq_enabled());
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
    Apps m;
    m.fw().set_tap(true, SRC_BEEP);
    command(m, "SNDT bell");
    REQUIRE(m.until("sndt: rang\r\n"));
    m.rig.run_for(ms(50));
    unsigned peak = 0;
    for (int16_t s : m.fw().take_tap())
        peak = std::max<unsigned>(peak, s < 0 ? -s : s);
    CHECK(peak > LOUD);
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
    CHECK(has(o, "sndt: memsize " + n(8 * 16))); // 8 MB in 64 KB units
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

// ---- the card put back, however the program ends -------------------------------------------------------------------

namespace
{
    /// SNDT `how` holding the card: volume 80, the MOD's source muted, the MOD playing. Then `end` ends it; the card
    /// is put back (the volumes, nothing playing, its objects freed), and a MOD played afterwards is heard: the mix
    /// is back too.
    template <typename End> void ends_holding(const std::string &how, End end)
    {
        Apps m;
        command(m, "SNDT " + how);
        REQUIRE(m.until("sndt: held "));
        CHECK(m.card().handles() == 1);
        CHECK(m.fw().mod_player().state() == ooe::emu::ModPlayer::PLAYING);
        CHECK(m.fw().volume_left() == 80);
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

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
