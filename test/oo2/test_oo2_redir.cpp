/**
 * @file test_oo2_redir.cpp
 * @brief OODOS 2.x's P8 on the emulator (hw/future/sched.md, section 7): redirection. The shell's `>`, `>>`, `<`,
 * `2>`, `2>>` and `2>&1`, a process's streams inherited by its children, and the console calls following them.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The card is progcard.img: the shell and, in SYSTEM:/System/Commands, STDT.816 (progs/stdt.c). Each case mounts
 * WORK.IMG as W: and, at its end, unmounts it, which FS_UNMOUNT refuses while any handle is open on it: so no handle
 * outlives the processes that used it. What a file holds is read back by TYPE. From build 38 output to a file gathers in
 * a buffer (hw/future/redir-buffer.md).
 */

#include "kernel_rig.h"
#include "fs_rig.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace oodos_rig;

namespace
{
    constexpr uint8_t PAUSE = 0x48; // the USB keyboard's Pause/Break: its NMI
    constexpr unsigned PR_STATE = 3;
    constexpr uint8_t PS_FREE = 0, PS_ZOMBIE = 5;

    struct Redir : Boot
    {
        std::shared_ptr<ooe::emu::MemoryMedia> media;

        Redir() : Redir(card_media(OODOS_PROGCARD)) {}
        explicit Redir(std::shared_ptr<ooe::emu::MemoryMedia> card) : Boot(card), media(std::move(card))
        {
            REQUIRE(prompt(*this));
            REQUIRE(has(cmd("MOUNT W: WORK.IMG"), "W: mounted"));
        }
        /// `line` typed at the prompt: what was said from the end of its echo to the next prompt.
        std::string cmd(const std::string &line, unsigned limit_ms = 60000)
        {
            command(*this, line);
            REQUIRE(until(line + "\r\n"));
            const size_t from = seen - 2; // (its CR LF, so a prompt straight after is found)
            seen = from;
            REQUIRE(until("\r\n" + PROMPT, limit_ms));
            return out.substr(from + 2, seen - PROMPT.size() - from - 2);
        }
        static bool has(const std::string &o, const std::string &text)
        {
            const bool got = o.find(text) != std::string::npos;
            if (!got)
                std::printf("  no \"%s\" in:\n%s\n", text.c_str(), o.c_str());
            return got;
        }
        /// What `line` says is `text`, all of it.
        bool says(const std::string &line, const std::string &text)
        {
            const std::string o = cmd(line);
            if (o != text)
                std::printf("  %s said:\n%s\n  not:\n%s\n", line.c_str(), o.c_str(), text.c_str());
            return o == text;
        }
        bool holds(const std::string &file, const std::string &text) { return says("TYPE W:/" + file, text); }
        bool unmounts() { return says("MOUNT W: -D", ""); }
        uint8_t state(unsigned id) const { return rig.peek_physical(record(*this, id) + PR_STATE); }
        /// Process `id` ended.
        bool ended(unsigned id, unsigned limit_ms = 60000)
        {
            for (unsigned t = 0; t < limit_ms && state(id) != PS_FREE && state(id) != PS_ZOMBIE; ++t)
                rig.run_for(ms(1));
            return state(id) == PS_FREE || state(id) == PS_ZOMBIE;
        }
        /// Run until process `id` holds the file lock: it is inside a file call.
        bool in_file_call(unsigned id)
        {
            const auto own = rig.label_long("fk_own");
            REQUIRE(own.has_value());
            for (unsigned t = 0; t < 200000; ++t)
            {
                if (word(*own) == (record(*this, id) & 0xFFFF))
                    return true;
                rig.run_for(us(20));
            }
            return false;
        }
        /// (oodos#222) Where STDT g's `go` byte is, from its "stdt: at go=" line in `o` (its errors stream's), once
        /// that line has come whole.
        uint32_t stdt_go(const std::string &o)
        {
            REQUIRE(run_until(*this, [&] { return addresses(o, "stdt").count("go") != 0; }, 15000));
            return addresses(o, "stdt").at("go");
        }
        /// (oodos#222) `line`, STDT g in the background, typed at the prompt: what was said from the end of its echo to
        /// the next prompt (cmd()'s), but for STDT's "stdt: at go=" line, which its errors stream sends to the console
        /// as the shell says the job's number and its prompt, before or after them; and where its go byte is.
        std::string cmd_go(const std::string &line, uint32_t &go)
        {
            command(*this, line);
            REQUIRE(until(line + "\r\n"));
            const size_t from = seen - 2; // (its CR LF, so a prompt straight after is found)
            go = stdt_go(out);
            REQUIRE(until("\r\n" + PROMPT));
            std::string o = out.substr(from);
            const size_t at = o.find("stdt: at go=");
            o.erase(at, o.find("\r\n", at) + 2 - at);
            return o.substr(2, o.find("\r\n" + PROMPT)); // (the CR LF before the prompt kept, as cmd() does)
        }
        /// How many changes W: has had.
        unsigned long changes()
        {
            const std::string o = cmd("STDT v W");
            REQUIRE(has(o, "change "));
            return std::strtoul(o.c_str() + o.find("change ") + 7, nullptr, 10);
        }
        /// Break, the program in the foreground.
        void press_break()
        {
            REQUIRE(rig.usb_key(PAUSE, true));
            rig.usb_key(PAUSE, false);
        }
        /// (2.13, oodos#95) `line` typed at the main screen's shell (Break, the USB keyboard's, is its terminal's
        /// foreground's), and the screen until it shows `text`.
        void on_screen(const std::string &line, const std::string &text)
        {
            main_screen = true;
            REQUIRE(screen_ready(*this));
            usb_command(*this, line);
            REQUIRE(screen_until(*this, text));
        }
        /// The screen until it shows `text` and its prompt after; then COM1's shell again.
        void back_to_com1(const std::string &text)
        {
            REQUIRE(screen_until(*this, text));
            REQUIRE(!screen_prompt(*this).empty());
            main_screen = false;
            out.clear();
            seen = 0;
            rig.take_output();
        }
        /// The length INFO gives for W:/`file`.
        unsigned long length(const std::string &file)
        {
            const std::string o = cmd("INFO W:/" + file);
            const size_t at = o.find("  Size:");
            REQUIRE(at != std::string::npos);
            return std::strtoul(o.c_str() + at + 7, nullptr, 10);
        }
    };

    const std::string OUT1 = "stdt: by CON_WRITE\r\n", ERR1 = "stdt: by CON_EWRITE\r\n", OUT2 = "stdt: by CON_OUT\r\n";

    std::string numbers(unsigned n)
    {
        std::string s;
        for (unsigned i = 1; i <= n; ++i)
            s += std::to_string(i) + "\r\n";
        return s;
    }
    /// stdt.c's fill().
    std::string pattern(unsigned n)
    {
        std::string s;
        for (unsigned i = 0; i < n; ++i)
            s += i % 100 == 98 ? '\r' : i % 100 == 99 ? '\n' : static_cast<char>('a' + i % 26);
        return s;
    }
} // namespace

TEST(the_shells_commands_write_to_a_file_and_add_to_it_and_their_errors_come_to_the_console)
{
    Redir m;
    const std::string dir = m.cmd("DIR SYSTEM:/");
    CHECK(Redir::has(dir, "System/\r\n"));
    CHECK(m.says("DIR SYSTEM:/ > W:/LIST.TXT", ""));
    CHECK(m.holds("LIST.TXT", dir));
    CHECK(m.says("ECHO one > W:/A.TXT", ""));
    CHECK(m.says("ECHO two>>W:/A.TXT", ""));
    CHECK(m.holds("A.TXT", "one\r\ntwo\r\n"));
    CHECK(m.says(">W:/A.TXT ECHO three", "")); // anywhere on the line, and emptied first
    CHECK(m.says("ECHO 4 >> \"W:/A.TXT\" four", ""));
    CHECK(m.holds("A.TXT", "three\r\n4 four\r\n"));
    // Errors.
    CHECK(m.says("TYPE W:/NONE > W:/E.TXT", "TYPE: W:/NONE: not found\r\n"));
    CHECK(m.holds("E.TXT", "\r\n")); // (empty: TYPE ends what it shows with a line's end)
    CHECK(m.says("TYPE W:/NONE 2> W:/E.TXT", ""));
    CHECK(m.holds("E.TXT", "TYPE: W:/NONE: not found\r\n"));
    CHECK(m.says("TYPE W:/NONE 2>> W:/E.TXT", ""));
    CHECK(m.holds("E.TXT", "TYPE: W:/NONE: not found\r\nTYPE: W:/NONE: not found\r\n"));
    CHECK(m.says("TYPE W:/NONE > W:/E.TXT 2>&1", ""));
    CHECK(m.holds("E.TXT", "TYPE: W:/NONE: not found\r\n"));
    // Not redirections, and ones refused.
    CHECK(m.says("ECHO \"a > b < c\"", "\"a > b < c\"\r\n"));
    CHECK(m.says("ECHO a2 2 & b", "a2 2 & b\r\n"));
    CHECK(m.says("ECHO a >", ">: what file?\r\n"));
    CHECK(m.says("ECHO a < W:/NONE", "W:/NONE: not found\r\n"));
    CHECK(m.says("ECHO a < W:/", "W:/: a folder\r\n"));
    CHECK(Redir::has(m.cmd("> W:/B.TXT"), "run what?"));
    CHECK(m.says("NOSUCH > W:/B.TXT", "NOSUCH: no such command or program\r\n"));
    CHECK(m.says("TYPE W:/B.TXT", "TYPE: W:/B.TXT: not found\r\n"));
    CHECK(m.unmounts());
}

TEST(a_programs_output_and_errors_go_where_each_is_sent_and_its_children_write_there_too)
{
    Redir m;
    CHECK(m.says("STDT w", OUT1 + ERR1 + OUT2));
    CHECK(m.says("STDT w > W:/O.TXT", ERR1));
    CHECK(m.holds("O.TXT", OUT1 + OUT2));
    CHECK(m.says("STDT w 2> W:/E.TXT", OUT1 + OUT2));
    CHECK(m.holds("E.TXT", ERR1));
    CHECK(m.says("STDT w >> W:/O.TXT 2>> W:/E.TXT", ""));
    CHECK(m.holds("O.TXT", OUT1 + OUT2 + OUT1 + OUT2));
    CHECK(m.holds("E.TXT", ERR1 + ERR1));
    CHECK(m.says("STDT w 2>&1 > W:/O.TXT", "")); // to the one file, in the order written
    CHECK(m.holds("O.TXT", OUT1 + ERR1 + OUT2));
    // A child inherits its parent's; the parent's and the shell's are theirs after.
    CHECK(m.says("STDT c > W:/O.TXT", ERR1));
    CHECK(m.holds("O.TXT", "stdt: the parent, before\r\n" + OUT1 + OUT2 + "stdt: the parent, after\r\n"));
    CHECK(m.says("ECHO here", "here\r\n"));
    // One CON_WRITE across a bank's end, and one longer than a piece of the kernel's.
    CHECK(m.says("STDT x > W:/X.TXT", ""));
    CHECK(m.holds("X.TXT", pattern(600) + pattern(9000)));
    // PROC_STDIO itself.
    CHECK(m.says("STDT s W:/S.TXT", "stdt: errors to the console\r\nstdt: failed 0\r\n"));
    CHECK(m.holds("S.TXT", "to the file\r\nand this\r\n"));
    CHECK(m.unmounts());
}

TEST(a_redirected_input_is_read_to_its_end_in_the_background_too)
{
    Redir m;
    CHECK(m.says("STDT n 60 > W:/IN.TXT", ""));
    unsigned sum = 0;
    for (const char c : numbers(60))
        sum += static_cast<uint8_t>(c);
    const std::string got = "read " + std::to_string(numbers(60).size()) + " sum " + std::to_string(sum) +
                            " status not 1 0; then 1 26 26\r\n";
    CHECK(m.says("STDT r < W:/IN.TXT", got));
    // In the background, where CON_IN from the console would wait for FG: it reads its file and ends.
    CHECK(Redir::has(m.cmd("STDT r < W:/IN.TXT > W:/R.TXT &"), "[3] STDT\r\n"));
    CHECK(m.ended(3));
    m.cmd("");
    CHECK(m.holds("R.TXT", got));
    // A shell whose input is a file: it ends at the file's end. In the background its output's handle is its alone (the
    // first shell has closed it), and it has it still after sending a command's elsewhere.
    CHECK(m.says("STDT l \"ECHO one > W:/Z.TXT\" > W:/S.TXT", ""));
    CHECK(m.says("STDT l \"ECHO two\" >> W:/S.TXT", ""));
    CHECK(Redir::has(m.cmd("SYSTEM:/System/SHELL < W:/S.TXT > W:/O.TXT &"), "[3] "));
    CHECK(m.ended(3));
    m.cmd("");
    CHECK(m.holds("Z.TXT", "one\r\n"));
    CHECK(Redir::has(m.cmd("STDT t < W:/O.TXT"), ") ECHO two\r\ntwo\r\n")); // (its prompts not cmd()'s)
    CHECK(m.unmounts());
}

TEST(a_background_programs_output_to_a_file_leaves_the_console_alone_and_a_kill_or_break_leaves_whole_writes)
{
    Redir m;
    CHECK(m.says("STDT n 150 > W:/LOG.TXT &", "[3] STDT\r\n"));
    CHECK(m.state(3) != PS_FREE && m.state(3) != PS_ZOMBIE);
    CHECK(m.says("ECHO here", "here\r\n"));
    CHECK(m.ended(3));
    const std::string o = m.cmd("");
    CHECK(o == "[3] STDT: done\r\n" || o.empty()); // (said before ECHO's prompt, if it had ended by then)
    CHECK(m.holds("LOG.TXT", numbers(150)));
    // Killed while it writes. Its file is the volume's to keep mounted until then.
    CHECK(m.says("STDT z > W:/K.TXT &", "[3] STDT\r\n"));
    CHECK(m.in_file_call(3));
    CHECK(m.says("MOUNT W: -D", "MOUNT: W: in use\r\n"));
    CHECK(Redir::has(m.cmd("KILL 3"), "[3] STDT: ended by Break\r\n"));
    unsigned long n = m.length("K.TXT");
    CHECK(n > 0 && n % 100 == 0);
    // Break, the writer in the foreground (the main screen's) and inside a file call.
    m.on_screen("STDT z > W:/B.TXT", "B.TXT");
    CHECK(m.in_file_call(3));
    REQUIRE(m.rig.usb_key(PAUSE, true));
    m.rig.usb_key(PAUSE, false);
    m.back_to_com1("STDT: ended by Break");
    m.length("B.TXT");
    CHECK(m.says("ECHO here", "here\r\n"));
    CHECK(m.unmounts());
}

TEST(output_gathers_in_a_buffer_and_reaches_the_file_whole_and_in_order)
{
    Redir m;
    CHECK(m.says("STDT l \"one\" > W:/A.TXT", ""));
    const unsigned long before = m.changes();
    CHECK(m.says("STDT o 300 >> W:/A.TXT", ""));
    const unsigned long some = m.changes() - before; // one for the output, and what opening and reading may cost
    if (some > 4)
        std::printf("  %lu changes to the volume\n", some);
    CHECK(some >= 1 && some <= 4);
    CHECK(m.holds("A.TXT", "one\r\n" + pattern(300)));
    // More than a buffer, from the middle of a block.
    CHECK(m.says("STDT o 5000 >> W:/A.TXT", ""));
    CHECK(m.length("A.TXT") == 5305);
    CHECK(m.says("STDT x >> W:/A.TXT", ""));
    CHECK(m.holds("A.TXT", "one\r\n" + pattern(300) + pattern(5000) + pattern(600) + pattern(9000)));
    // Two handles on one file, each a stream.
    CHECK(m.says("STDT w >> W:/B.TXT 2>> W:/B.TXT", ""));
    CHECK(m.holds("B.TXT", OUT1 + ERR1 + OUT2));
    // The file looked at while its writer runs.
    CHECK(m.says("STDT y W:/Y.TXT > W:/Y.TXT",
                 "length 13, read stdt: first\r\nthen stdt: second\r\nlisted 40\r\n"));
    CHECK(m.holds("Y.TXT", "stdt: first\r\nstdt: second\r\nstdt: third\r\n"));
    // Break while the bytes wait (the writer the main screen's foreground). ((oodos#222) STDT g waits for a go byte
    // that is never written, where it slept 60 s: Break ends it.)
    m.on_screen("STDT g > W:/I.TXT", "I.TXT");
    m.stdt_go(m.scr);
    REQUIRE(settle(m)); // ((oodos#207) loaded, its line in its buffer, asleep until its deadline)
    m.press_break();
    m.back_to_com1("STDT: ended by Break");
    CHECK(m.holds("I.TXT", "stdt: before\r\n"));
    CHECK(m.unmounts());
}

TEST(the_buffers_size_is_set_by_BUFFER)
{
    Redir m;
    CHECK(m.says("STDT b", "stdt: PROC_OUTBUF is right\r\n"));
    CHECK(m.says("BUFFER", "Output sent to a file: 4096 bytes of buffer\r\n"));
    CHECK(Redir::has(m.cmd("BUFFER 100"), "512 to 16384"));
    CHECK(m.says("BUFFER 512", ""));
    CHECK(m.says("STDT x > W:/X.TXT", ""));
    CHECK(m.holds("X.TXT", pattern(600) + pattern(9000)));
    CHECK(m.says("BUFFER 16384", ""));
    CHECK(m.says("STDT x > W:/X.TXT", ""));
    CHECK(m.says("STDT x >> W:/X.TXT", ""));
    CHECK(m.holds("X.TXT", pattern(600) + pattern(9000) + pattern(600) + pattern(9000)));
    CHECK(m.says("BUFFER 0", ""));
    CHECK(m.says("BUFFER", "Output sent to a file: no buffer\r\n"));
    CHECK(m.says("STDT w > W:/O.TXT 2>&1", ""));
    CHECK(m.holds("O.TXT", OUT1 + ERR1 + OUT2));
    CHECK(m.unmounts());
}

TEST(output_to_a_CPM_volume_is_whole)
{
    Redir m;
    REQUIRE(Redir::has(m.cmd("MOUNT C: BLANKR.IMG -U:0"), "C: mounted"));
    CHECK(m.says("STDT w > C:/O.TXT 2>&1", ""));
    CHECK(m.says("STDT o 5000 >> C:/O.TXT", ""));
    CHECK(m.says("TYPE C:/O.TXT", OUT1 + ERR1 + OUT2 + pattern(5000)));
    CHECK(m.says("MOUNT C: -D", ""));
    CHECK(m.unmounts());
}

TEST(output_is_lost_with_its_card_and_said_and_none_goes_to_the_card_put_in_its_place)
{
    Redir m;
    const auto next = card_media(OODOS_PROGCARD);
    const std::vector<uint8_t> work = fat_file(next->bytes(), "WORK.IMG");
    // ((oodos#222) STDT g goes on to its second line and its end when the test writes its go byte, once the card is
    // changed, where it slept 3 s and the card had to be changed sooner.)
    command(m, "STDT g > W:/C.TXT");
    REQUIRE(m.until("C.TXT\r\n"));
    const uint32_t go = m.stdt_go(m.out);
    REQUIRE(settle(m)); // (loaded, its first line waiting: (oodos#207) asleep until its deadline)
    m.rig.eject_sd();
    REQUIRE(card_out_seen(m)); // ((oodos#222) the removal served by the kernel, not 50 ms)
    REQUIRE(m.rig.insert_sd(next));
    m.rig.poke_physical(go, 1);
    CHECK(m.until("STDT: not all of its output was written: "));
    REQUIRE(prompt(m));
    CHECK(fat_file(next->bytes(), "WORK.IMG") == work);
    CHECK(m.says("ECHO here", "here\r\n"));
}

TEST(a_full_volume_is_a_short_count_and_said)
{
    Redir m;
    REQUIRE(Redir::has(m.cmd("MOUNT S: SMALL.IMG"), "S: mounted"));
    CHECK(m.says("STDT x > W:/X.TXT", ""));
    for (unsigned i = 0; i < 8; ++i)
        CHECK(m.says("TYPE W:/X.TXT >> W:/BIG.TXT", "")); // more than S: holds
    CHECK(m.says("TYPE W:/BIG.TXT > S:/B.TXT", "TYPE: not all of its output was written: the volume is full\r\n"));
    // A little output: all of it waits for its program's end, and is lost there.
    const std::string lost = "STDT: not all of its output was written: the volume is full\r\n";
    CHECK(m.says("STDT n 3 > S:/F.TXT", lost));
    // In the background, still running at the prompt: ((oodos#222) until the test writes its go byte, where it slept
    // 2 s and a slower prompt would have found it ended.)
    uint32_t go = 0;
    const std::string bg = m.cmd_go("STDT g > S:/F.TXT &", go);
    if (bg != "[3] STDT\r\n")
        std::printf("  STDT g > S:/F.TXT & said:\n%s\n", bg.c_str());
    CHECK(bg == "[3] STDT\r\n");
    CHECK(m.state(3) != PS_FREE && m.state(3) != PS_ZOMBIE);
    m.rig.poke_physical(go, 1);
    CHECK(m.ended(3));
    CHECK(m.says("", "[3] STDT: done\r\n[3] " + lost));
    CHECK(m.says("DELETE S:/B.TXT", ""));
    CHECK(m.says("STDT f > S:/F.TXT", "stdt: cut short\r\n" + lost));
    CHECK(m.says("MOUNT S: -D", ""));
    CHECK(m.unmounts());
}

int main()
{
    std::printf("the test API %s, kit %s\n", ooe::test_api::version_string().c_str(), KIT.c_str());
    return oodos_test::run_all();
}
