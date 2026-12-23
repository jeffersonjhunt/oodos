// vt_model.h: (OODOS 2.14, oodos issue 159) a terminal at the far end of COM1, as the tests see it: the screen that
// the bytes OODOS sends there make on an xterm-like terminal, and its answers to what OODOS asks.
//
// It takes what OODOS sends to a remote terminal (oodos2/kernel/termc1.s, dflat/port/oo2screen.c): UTF-8 or single
// bytes (`utf8`), CUP, CUF and the other cursor moves, EL, ED, SGR's colours, the second screen (1049), the cursor
// shown or hidden (25) and its shape (SP q), the mouse's modes (1002, 1006), ESC 7 and ESC 8, (2.14) IL (L); and it answers the
// size's ask (18 t), the cursor's place (6 n) and what it is (c), each as the test chooses, into `replies`, which the
// test types back on COM1. What it doesn't know it counts in `unknown`, so a test can check that nothing was sent that
// a terminal wouldn't take. (2.14, oodos issue 189) An xterm title, OSC 0 or 2 (ESC ] 2 ; text BEL or ST), is kept in
// `title`, as a terminal shows it above its screen, never on it; any other string (APC, DCS, OSC) is taken and dropped.
//
// Copyright (c) 2026 Jefferson J. Hunt (MIT).
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace oodos_test
{
    struct VtModel
    {
        struct Cell
        {
            uint32_t cp = ' '; // the character, as Unicode
            int fg = 7, bg = 0; // its colours, 0-15 (bright 8-15)
            bool operator==(const Cell &o) const { return cp == o.cp && fg == o.fg && bg == o.bg; }
        };

        unsigned cols, rows;
        bool utf8 = true; // the terminal reads UTF-8; else every byte is a character of its own
        bool answers_size = true, answers_cursor = true, answers_what = true, sixel = false;

        std::vector<Cell> main, alt; // the two screens
        bool on_alt = false;
        unsigned cx = 0, cy = 0, saved_x = 0, saved_y = 0, alt_saved_x = 0, alt_saved_y = 0;
        bool wrap_next = false, cursor_shown = true;
        int fg = 7, bg = 0, shape = 0;
        bool mouse_buttons = false, mouse_sgr = false; // modes 1002 and 1006
        std::string replies; // what the terminal answered, for the test to type back
        std::string title; // (2.14, oodos issue 189) the last xterm title (OSC 0 or 2) it was sent
        unsigned long bytes = 0, unknown = 0; // what came in; sequences it didn't know

        VtModel(unsigned c = 80, unsigned r = 24) : cols(c), rows(r), main(c * r), alt(c * r) {}

        std::vector<Cell> &grid() { return on_alt ? alt : main; }
        const std::vector<Cell> &grid() const { return on_alt ? alt : main; }
        const Cell &at(unsigned x, unsigned y) const { return grid()[y * cols + x]; }

        /// Row `y` of the screen shown, as UTF-8, its trailing spaces dropped.
        std::string row(unsigned y) const
        {
            std::string s;
            for (unsigned x = 0; x < cols; ++x)
                put_utf8(s, at(x, y).cp);
            s.erase(s.find_last_not_of(' ') + 1);
            return s;
        }
        /// The first row from `from` that holds `text`, or rows if none.
        unsigned find(const std::string &text, unsigned from = 0) const
        {
            for (unsigned y = from; y < rows; ++y)
                if (row(y).find(text) != std::string::npos)
                    return y;
            return rows;
        }
        /// The column where `text` starts on row `y`, counted in cells, or cols if it isn't there.
        unsigned column(unsigned y, const std::string &text) const
        {
            const std::string r = row(y);
            const size_t at = r.find(text);
            if (at == std::string::npos)
                return cols;
            unsigned n = 0;
            for (size_t i = 0; i < at; ++i)
                n += (static_cast<uint8_t>(r[i]) & 0xC0) != 0x80;
            return n;
        }

        /// The terminal's window made another size (the screens cleared, as a test's terminal may).
        void resize(unsigned c, unsigned r)
        {
            cols = c;
            rows = r;
            main.assign(c * r, Cell{});
            alt.assign(c * r, Cell{});
            cx = cy = 0;
        }

        void feed(const std::string &s)
        {
            for (unsigned char b : s)
                byte(b);
        }

    private:
        enum class St { ground, esc, csi, str, str_esc, utf } st = St::ground;
        std::string seq; // a CSI's bytes after ESC [
        char str_kind = 0; // the string being taken: '_', 'P' or ']'
        std::string str; // an OSC's bytes, for a title

        void str_end()
        {
            if (str_kind == ']' && (str.rfind("0;", 0) == 0 || str.rfind("2;", 0) == 0))
                title = str.substr(2);
        }
        uint32_t ucp = 0;
        unsigned uleft = 0;

        static void put_utf8(std::string &s, uint32_t cp)
        {
            if (cp < 0x80)
                s += static_cast<char>(cp);
            else if (cp < 0x800)
            {
                s += static_cast<char>(0xC0 | cp >> 6);
                s += static_cast<char>(0x80 | (cp & 0x3F));
            }
            else
            {
                s += static_cast<char>(0xE0 | cp >> 12);
                s += static_cast<char>(0x80 | (cp >> 6 & 0x3F));
                s += static_cast<char>(0x80 | (cp & 0x3F));
            }
        }

        void print(uint32_t cp)
        {
            if (wrap_next)
            {
                wrap_next = false;
                cx = 0;
                line_feed();
            }
            grid()[cy * cols + cx] = Cell{cp, fg, bg};
            if (cx + 1 < cols)
                ++cx;
            else
                wrap_next = true;
        }
        void line_feed()
        {
            if (cy + 1 < rows)
            {
                ++cy;
                return;
            }
            auto &g = grid();
            g.erase(g.begin(), g.begin() + cols);
            g.insert(g.end(), cols, Cell{' ', 7, bg});
        }
        void go(int x, int y)
        {
            cx = static_cast<unsigned>(x < 0 ? 0 : x >= static_cast<int>(cols) ? cols - 1 : x);
            cy = static_cast<unsigned>(y < 0 ? 0 : y >= static_cast<int>(rows) ? rows - 1 : y);
            wrap_next = false;
        }

        void byte(uint8_t b)
        {
            ++bytes;
            switch (st)
            {
            case St::ground:
                if (b == 0x1B)
                    st = St::esc;
                else if (b == '\r')
                    go(0, static_cast<int>(cy));
                else if (b == '\n')
                {
                    wrap_next = false;
                    line_feed();
                }
                else if (b == 0x08)
                    go(static_cast<int>(cx) - 1, static_cast<int>(cy));
                else if (b < 0x20 || b == 0x7F)
                    ; // (the bell and the rest: nothing on the screen)
                else if (b < 0x80 || !utf8)
                    print(b);
                else if ((b & 0xE0) == 0xC0)
                {
                    ucp = b & 0x1F;
                    uleft = 1;
                    st = St::utf;
                }
                else if ((b & 0xF0) == 0xE0)
                {
                    ucp = b & 0x0F;
                    uleft = 2;
                    st = St::utf;
                }
                else
                {
                    ++unknown;
                    print(0xFFFD);
                }
                return;
            case St::utf:
                if ((b & 0xC0) != 0x80)
                {
                    ++unknown;
                    st = St::ground;
                    print(0xFFFD);
                    --bytes;
                    byte(b);
                    return;
                }
                ucp = ucp << 6 | (b & 0x3F);
                if (--uleft == 0)
                {
                    st = St::ground;
                    print(ucp);
                }
                return;
            case St::esc:
                st = St::ground;
                if (b == '[')
                {
                    seq.clear();
                    st = St::csi;
                }
                else if (b == '_' || b == 'P' || b == ']')
                {
                    st = St::str; // (APC, DCS, OSC: taken; (2.14) an OSC 0 or 2 kept as the title)
                    str_kind = static_cast<char>(b);
                    str.clear();
                }
                else if (b == '7')
                {
                    saved_x = cx;
                    saved_y = cy;
                }
                else if (b == '8')
                    go(static_cast<int>(saved_x), static_cast<int>(saved_y));
                else
                    ++unknown;
                return;
            case St::str:
                if (b == 0x1B)
                    st = St::str_esc;
                else if (b == 0x07)
                {
                    st = St::ground;
                    str_end();
                }
                else if (str_kind == ']' && str.size() < 256)
                    str += static_cast<char>(b);
                return;
            case St::str_esc:
                st = b == '\\' ? St::ground : St::str;
                if (st == St::ground)
                    str_end();
                return;
            case St::csi:
                // (oodos#214) A sequence cut off, as a program ended in the middle of one leaves it: ESC drops it and
                // starts a new escape, CAN and SUB drop it and go back to text, as a real terminal (a VT500-series
                // parser, xterm's) does. So the kernel's reset after such a program (termc1.s's s_reset) is read
                // whole, not taken as the cut sequence's end.
                if (b == 0x1B)
                {
                    st = St::esc;
                    return;
                }
                if (b == 0x18 || b == 0x1A)
                {
                    st = St::ground;
                    return;
                }
                if (b >= 0x40 && b <= 0x7E)
                {
                    st = St::ground;
                    csi(static_cast<char>(b));
                }
                else
                    seq += static_cast<char>(b);
                return;
            }
        }

        std::vector<int> params(size_t from) const
        {
            std::vector<int> p;
            int v = -1;
            for (size_t i = from; i < seq.size(); ++i)
            {
                if (seq[i] == ';')
                {
                    p.push_back(v);
                    v = -1;
                }
                else if (seq[i] >= '0' && seq[i] <= '9')
                    v = (v < 0 ? 0 : v * 10) + (seq[i] - '0');
            }
            p.push_back(v);
            return p;
        }

        void csi(char f)
        {
            const bool priv = !seq.empty() && seq[0] == '?';
            const bool space = !seq.empty() && seq.back() == ' ';
            std::vector<int> p = params(priv ? 1 : 0);
            const auto n = [&](size_t i, int d) { return i < p.size() && p[i] > 0 ? p[i] : d; };
            const int x = static_cast<int>(cx), y = static_cast<int>(cy);
            if (space && f == 'q')
            {
                shape = n(0, 0);
                return;
            }
            if (priv && (f == 'h' || f == 'l'))
            {
                const bool on = f == 'h';
                for (int m : p)
                    if (m == 1049)
                    {
                        if (on && !on_alt)
                        {
                            alt_saved_x = cx;
                            alt_saved_y = cy;
                            alt.assign(cols * rows, Cell{});
                            on_alt = true;
                        }
                        else if (!on && on_alt)
                        {
                            on_alt = false;
                            go(static_cast<int>(alt_saved_x), static_cast<int>(alt_saved_y));
                        }
                    }
                    else if (m == 25)
                        cursor_shown = on;
                    else if (m == 1002)
                        mouse_buttons = on;
                    else if (m == 1006)
                        mouse_sgr = on;
                    else
                        ++unknown;
                return;
            }
            if (priv)
            {
                ++unknown;
                return;
            }
            switch (f)
            {
            case 'H':
            case 'f':
                go(n(1, 1) - 1, n(0, 1) - 1);
                return;
            case 'A':
                go(x, y - n(0, 1));
                return;
            case 'B':
                go(x, y + n(0, 1));
                return;
            case 'C':
                go(x + n(0, 1), y);
                return;
            case 'D':
                go(x - n(0, 1), y);
                return;
            case 'G':
                go(n(0, 1) - 1, y);
                return;
            case 'K':
            {
                const int m = p[0] < 0 ? 0 : p[0];
                const unsigned a = m == 0 ? cx : 0, e = m == 1 ? cx + 1 : cols;
                for (unsigned i = a; i < e; ++i)
                    grid()[cy * cols + i] = Cell{' ', 7, bg};
                return;
            }
            case 'L': // ((2.14, oodos issue 186) the boot's plates) lines put in at the cursor's, those below moved down
            {
                auto &g = grid();
                const unsigned k = std::min(static_cast<unsigned>(n(0, 1)), rows - cy);
                for (unsigned y = rows; y-- > cy + k;)
                    for (unsigned i = 0; i < cols; ++i)
                        g[y * cols + i] = g[(y - k) * cols + i];
                for (unsigned y = cy; y < cy + k; ++y)
                    for (unsigned i = 0; i < cols; ++i)
                        g[y * cols + i] = Cell{' ', 7, bg};
                return;
            }
            case 'J':
                if (p[0] == 2)
                    grid().assign(cols * rows, Cell{' ', 7, bg});
                else
                    ++unknown;
                return;
            case 'm':
                for (size_t i = 0; i < p.size(); ++i)
                {
                    const int v = p[i] < 0 ? 0 : p[i];
                    if (v == 0)
                        fg = 7, bg = 0;
                    else if (v >= 30 && v <= 37)
                        fg = v - 30;
                    else if (v >= 90 && v <= 97)
                        fg = v - 90 + 8;
                    else if (v >= 40 && v <= 47)
                        bg = v - 40;
                    else if (v >= 100 && v <= 107)
                        bg = v - 100 + 8;
                    else if (v == 39)
                        fg = 7;
                    else if (v == 49)
                        bg = 0;
                    else
                        ++unknown;
                }
                return;
            case 't':
                if (p[0] == 18 && answers_size)
                    replies += "\x1b[8;" + std::to_string(rows) + ";" + std::to_string(cols) + "t";
                return;
            case 'n':
                if (p[0] == 6 && answers_cursor)
                    replies += "\x1b[" + std::to_string(cy + 1) + ";" + std::to_string(cx + 1) + "R";
                return;
            case 'c':
                if (answers_what)
                    replies += sixel ? "\x1b[?62;4;22c" : "\x1b[?62;22c";
                return;
            default:
                ++unknown;
            }
        }
    };
}
