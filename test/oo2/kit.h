#pragma once

/**
 * @file kit.h
 * @brief What the OO-2 kit the tests boot is: its ROM BIOS's version and its USB card's firmware.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The tests boot oo2/0.18 by default (test/oo2/CMakeLists.txt), and an earlier kit by OO2_KIT: a version line then
 * names that kit's ROM, and a case that needs a versioned USB card says it is skipped. The including test defines
 * OODOS_OO2_KIT. Kit oo2/N carries BIOS N (ooe-6502's oo2/N/MANIFEST), so the version is the folder's name; the card's
 * firmware is its `usb` line's `fw=` in the kit's oo-2.machine (none before oo2/0.11: the unversioned card, whose
 * firmware registers read $FF; 1.1, with Caps Lock in the card, in oo2/0.11-0.13; 1.2, with none, from oo2/0.14). A
 * case about one firmware boots the kit's ROM with that firmware in the machine file (machine_usb_fw()).
 */

#include <cstdio>
#include <filesystem>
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

    /// (oodos issue 314) A protocol card's memory in the kit's machine file, in MB: its line's `mem=` (the line the
    /// first that starts with `device`, "dpsound" or "dpvideo"), or 8 without one (the frozen kits' before oo2/0.18).
    inline unsigned card_mem_mb(const std::string &device)
    {
        std::ifstream in(std::string(OODOS_OO2_KIT) + "/oo-2.machine");
        for (std::string line; std::getline(in, line);)
            if (line.rfind(device + " ", 0) == 0)
            {
                const size_t f = line.find(" mem=");
                return f == std::string::npos ? 8 : static_cast<unsigned>(std::stoul(line.substr(f + 5)));
            }
        return 8;
    }

    /// (oodos issue 314) What the kit's machine file says of a card: the value of `key=` on the first line that starts
    /// with `device` ("dma", "northbridge", "dpvideo"), or `none` if that line hasn't the key (or there is no line).
    inline std::string machine_key(const std::string &device, const std::string &key, const std::string &none)
    {
        std::ifstream in(std::string(OODOS_OO2_KIT) + "/oo-2.machine");
        for (std::string line; std::getline(in, line);)
            if (line.rfind(device + " ", 0) == 0)
            {
                const size_t f = line.find(" " + key + "=");
                if (f == std::string::npos)
                    return none;
                const size_t at = f + key.size() + 2;
                return line.substr(at, line.find_first_of(" \t#", at) - at);
            }
        return none;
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

    /// The kit's machine file with the USB card's firmware `fw` ("" for the unversioned card, "1.0", "1.1", "1.2"),
    /// written into the folder `dir`: its path, or "" if the kit's machine file hasn't one revision 2 `usb` line.
    inline std::string machine_usb_fw(const std::string &fw, const std::string &dir)
    {
        namespace fs = std::filesystem;
        const fs::path out = fs::path(dir) / ("usbfw" + (fw.empty() ? std::string("none") : fw) + ".machine");
        std::ifstream in(fs::path(OODOS_OO2_KIT) / "oo-2.machine");
        std::ofstream o(out);
        unsigned changed = 0;
        for (std::string line; std::getline(in, line);)
        {
            if (line.rfind("usb ", 0) == 0)
            {
                if (const size_t f = line.find(" fw="); f != std::string::npos)
                    line.erase(f, line.find(' ', f + 1) - f);
                const size_t r = line.find("rev=2");
                if (r == std::string::npos)
                    return "";
                if (!fw.empty())
                    line.insert(r + 5, " fw=" + fw);
                ++changed;
            }
            o << line << '\n';
        }
        return changed == 1 && o.good() ? out.string() : "";
    }
} // namespace oodos_kit
