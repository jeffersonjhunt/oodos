#pragma once

/**
 * @file kit.h
 * @brief What the OO-2 kit the tests boot is: its ROM BIOS's version and its USB card's revision.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The tests boot oo2/0.10 by default (test/oo2/CMakeLists.txt), and an earlier kit by OO2_KIT: a version line then
 * names that kit's ROM, and a case that needs the USB card's revision 3 (Caps Lock) says it is skipped. The including
 * test defines OODOS_OO2_KIT. Kit oo2/N carries BIOS N (ooe-6502's oo2/N/MANIFEST), so the version is the folder's
 * name; the card's revision is its `usb` line's `rev=` in the kit's oo-2.machine.
 */

#include <cstdio>
#include <fstream>
#include <string>

namespace oodos_kit
{
    /// The kit's ROM BIOS version, "0.10" for oo2/0.10.
    inline std::string bios()
    {
        std::string k = OODOS_OO2_KIT;
        while (!k.empty() && k.back() == '/')
            k.pop_back();
        return k.substr(k.find_last_of('/') + 1);
    }

    /// The USB card's revision in the kit's machine file (0 if it names none).
    inline unsigned usb_rev()
    {
        std::ifstream in(std::string(OODOS_OO2_KIT) + "/oo-2.machine");
        for (std::string line; std::getline(in, line);)
            if (line.rfind("usb ", 0) == 0)
            {
                const size_t r = line.find("rev=");
                return r == std::string::npos ? 0 : static_cast<unsigned>(std::stoul(line.substr(r + 4)));
            }
        return 0;
    }

    /// True if the kit's USB card is at `rev` or later; otherwise says the case is skipped, and why.
    inline bool usb_at_least(unsigned rev, const char *why)
    {
        if (usb_rev() >= rev)
            return true;
        std::printf("  SKIP: %s needs the USB card's revision %u (kit %s's is %u)\n", why, rev, bios().c_str(),
                    usb_rev());
        return false;
    }
} // namespace oodos_kit
