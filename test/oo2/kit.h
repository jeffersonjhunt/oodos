#pragma once

/**
 * @file kit.h
 * @brief What the OO-2 kit the tests boot is: its ROM BIOS's version and its USB card's firmware.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The tests boot oo2/0.11 by default (test/oo2/CMakeLists.txt), and an earlier kit by OO2_KIT: a version line then
 * names that kit's ROM, and a case that needs the USB card's firmware 1.1 (Caps Lock, its feature bit 0) says it is
 * skipped. The including test defines OODOS_OO2_KIT. Kit oo2/N carries BIOS N (ooe-6502's oo2/N/MANIFEST), so the
 * version is the folder's name; the card's firmware is its `usb` line's `fw=` in the kit's oo-2.machine (none before
 * oo2/0.11: the unversioned card, whose firmware registers read $FF).
 */

#include <cstdio>
#include <fstream>
#include <string>

namespace oodos_kit
{
    /// The kit's ROM BIOS version, "0.11" for oo2/0.11.
    inline std::string bios()
    {
        std::string k = OODOS_OO2_KIT;
        while (!k.empty() && k.back() == '/')
            k.pop_back();
        return k.substr(k.find_last_of('/') + 1);
    }

    /// The USB card's firmware in the kit's machine file, major << 8 | minor (0 if its line names none).
    inline unsigned usb_fw()
    {
        std::ifstream in(std::string(OODOS_OO2_KIT) + "/oo-2.machine");
        for (std::string line; std::getline(in, line);)
            if (line.rfind("usb ", 0) == 0)
            {
                const size_t f = line.find("fw=");
                if (f == std::string::npos)
                    return 0;
                const size_t dot = line.find('.', f);
                return static_cast<unsigned>(std::stoul(line.substr(f + 3)) << 8 | std::stoul(line.substr(dot + 1)));
            }
        return 0;
    }

    /// True if the kit's USB card has firmware `major`.`minor` or later; otherwise says the case is skipped, and why.
    inline bool usb_fw_at_least(unsigned major, unsigned minor, const char *why)
    {
        if (usb_fw() >= (major << 8 | minor))
            return true;
        std::printf("  SKIP: %s needs the USB card's firmware %u.%u (kit %s's is %s)\n", why, major, minor,
                    bios().c_str(),
                    usb_fw() ? (std::to_string(usb_fw() >> 8) + "." + std::to_string(usb_fw() & 0xFF)).c_str()
                             : "unversioned");
        return false;
    }
} // namespace oodos_kit
