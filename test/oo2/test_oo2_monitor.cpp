/**
 * @file test_oo2_monitor.cpp
 * @brief OODOS 2.x's first test (hw/future/oodos2.md, S0): ooe-6502's OO-2 kit booted to its monitor.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The seed the later stages build on: the kit loaded on the test API's Rig (D11), the ROM BIOS's banner and the
 * monitor's prompt on COM1, a monitor command's answer, and bytes put in RAM behind the CPU's back by
 * poke_physical() read back through the monitor, as S1 and S4 will place a program by write_physical() and see it
 * run. Nothing of OODOS runs yet: the kit is oo-2's ROM, as built (OODOS_OO2_KIT, test/oo2/CMakeLists.txt), and
 * what it prints is oo-2's hw/bios.md, "The monitor".
 */

#include "check.h"
#include "kit.h"

#include "ooe/test_api.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using ooe::test_api::Rig;
using ooe::test_api::ms;

namespace
{
    const std::string KIT = OODOS_OO2_KIT;
    const std::string BANNER = "\r\nOO-2 BIOS " + oodos_kit::bios() + "\r\n"; // the kit's BIOS (oo2/0.10 by default)
    const std::string READY = "monitor: ? for its commands\r\n*"; // the monitor's first prompt
    const std::string PROMPT = "\r\n*";

    /// The kit loaded and booted to the monitor's first prompt; `boot` what it printed on COM1 to there.
    struct Oo2
    {
        Rig rig;
        std::string boot;

        Oo2()
        {
            if (!rig.load_kit(KIT))
            {
                std::printf("  %s: %s\n", KIT.c_str(), rig.error().c_str());
                REQUIRE(false);
            }
            REQUIRE(rig.wait_for(READY, ms(3000)));
            boot = rig.take_output();
        }

        /// `line` typed on COM1 and Return. @return what the monitor printed to its next prompt, "" if none came
        std::string command(const std::string &line)
        {
            rig.type(line + "\r");
            const bool got = rig.wait_for(PROMPT, ms(2000));
            const std::string said = rig.take_output();
            return got ? said : "";
        }
    };
} // namespace

TEST(the_kit_boots_to_the_monitor_with_its_banner_on_com1)
{
    Oo2 m;
    CHECK(m.boot.find(BANNER) != std::string::npos);
    CHECK(m.boot.find(BANNER) < m.boot.find(READY)); // the banner, then the card table, then the prompt
    CHECK(m.rig.cpu() == "w65c816s");
    CHECK(!m.rig.regs816().e); // the monitor runs in native mode
}

TEST(the_monitor_answers_a_command)
{
    Oo2 m;
    const std::string said = m.command("?");
    CHECK(said.find("hex addresses, 24 bits:") != std::string::npos);
    CHECK(said.find(" A          examine A\r\n") != std::string::npos);
    CHECK(said.find(" A.B        dump A to B") != std::string::npos);
}

TEST(bytes_poked_into_ram_read_back_through_the_monitor)
{
    Oo2 m;
    // Bank 1, clear of bank 0's system area and the BIOS's buffers; and near the top of the CPU's RAM, at 24 bits.
    const std::vector<uint8_t> bytes = {0x5A, 0xA5, 0x00, 0xFF, 0x4F, 0x4F, 0x44, 0x4F,
                                        0x53, 0x20, 0x32, 0x2E, 0x78, 0x0D, 0x7F, 0x80};
    for (size_t i = 0; i < bytes.size(); ++i)
        m.rig.poke_physical(0x012340 + i, bytes[i]);
    m.rig.poke_physical(0xEF1234, 0xC3);

    CHECK(m.command("12340") == "12340\r\n012340: 5A\r\n*");
    CHECK(m.command("12340.1234F") ==
          "12340.1234F\r\n012340: 5A A5 00 FF 4F 4F 44 4F 53 20 32 2E 78 0D 7F 80  Z...OODOS 2.x...\r\n*");
    CHECK(m.command("EF1234") == "EF1234\r\nEF1234: C3\r\n*");
    CHECK(m.rig.peek_physical(0x012340) == 0x5A); // the monitor read them, and changed nothing
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
