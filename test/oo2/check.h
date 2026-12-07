#pragma once

/**
 * @file check.h
 * @brief OODOS 2.x's tests' assertions: TEST, CHECK, REQUIRE and run_all(), nothing more.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The cases register themselves and run in order; a failed CHECK is reported and the case goes on, a failed REQUIRE
 * ends the case. run_all() returns 1 if anything failed, for CTest. ooe-6502's harness.h is the emulator's own and
 * isn't part of its test API, so OODOS's tests keep this one.
 */

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace oodos_test
{
    struct Case
    {
        const char *name;
        void (*fn)();
    };
    inline std::vector<Case> &cases()
    {
        static std::vector<Case> c;
        return c;
    }
    inline int &failures()
    {
        static int f = 0;
        return f;
    }
    struct Registrar
    {
        Registrar(const char *name, void (*fn)()) { cases().push_back({name, fn}); }
    };
    struct Stop
    {
    };
    inline void fail(const char *file, int line, const std::string &what)
    {
        std::printf("  FAIL %s:%d: %s\n", file, line, what.c_str());
        ++failures();
    }
    inline int run_all()
    {
        const char *only = std::getenv("OODOS_CASE"); // (P3) one case, by a part of its name, for a rerun
        for (const auto &c : cases())
        {
            if (only && !std::strstr(c.name, only))
                continue;
            const int before = failures();
            try
            {
                c.fn();
            }
            catch (const Stop &)
            {
            }
            std::printf("%s %s\n", failures() == before ? "ok  " : "FAIL", c.name);
        }
        std::printf("%zu case(s), %d failure(s)\n", cases().size(), failures());
        return failures() == 0 ? 0 : 1;
    }
} // namespace oodos_test

#define TEST(name)                                                                                                  \
    static void name();                                                                                             \
    static const oodos_test::Registrar name##_registrar(#name, name);                                               \
    static void name()

#define CHECK(cond)                                                                                                 \
    do                                                                                                              \
    {                                                                                                               \
        if (!(cond))                                                                                                \
            oodos_test::fail(__FILE__, __LINE__, #cond);                                                            \
    } while (0)

#define REQUIRE(cond)                                                                                               \
    do                                                                                                              \
    {                                                                                                               \
        if (!(cond))                                                                                                \
        {                                                                                                           \
            oodos_test::fail(__FILE__, __LINE__, #cond);                                                            \
            throw oodos_test::Stop{};                                                                               \
        }                                                                                                           \
    } while (0)
