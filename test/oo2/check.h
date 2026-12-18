#pragma once

/**
 * @file check.h
 * @brief OODOS 2.x's tests' assertions: TEST, CHECK, REQUIRE and run_all(), nothing more.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 * The cases register themselves and run in order; a failed CHECK is reported and the case goes on, a failed REQUIRE
 * ends the case. run_all() returns 1 if anything failed, or no case ran, for CTest. A MEASURE case is a measurement,
 * printed and not a guard: it runs only with OODOS_MEASURE=1, never in a gate. seed(n) is a seeded case's seed: n,
 * fixed, unless OODOS_SEED picks another. ooe-6502's harness.h is the emulator's own and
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
        bool measure;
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
        Registrar(const char *name, void (*fn)(), bool measure = false) { cases().push_back({name, fn, measure}); }
    };
    struct Stop
    {
    };
    inline void fail(const char *file, int line, const std::string &what)
    {
        std::printf("  FAIL %s:%d: %s\n", file, line, what.c_str());
        ++failures();
    }
    /// A seeded case's seed: `fixed`, or OODOS_SEED's to try another (said either way, to repeat a run).
    inline unsigned seed(unsigned fixed)
    {
        unsigned s = fixed;
        if (const char *e = std::getenv("OODOS_SEED"))
            s = static_cast<unsigned>(std::strtoul(e, nullptr, 0));
        std::printf("  seed %u (OODOS_SEED picks another)\n", s);
        return s;
    }
    inline int run_all()
    {
        const char *measuring = std::getenv("OODOS_MEASURE"); // the measurements too, printed (never in a gate)
        const bool measure = measuring && std::strcmp(measuring, "1") == 0;
        const char *only = std::getenv("OODOS_CASE"); // (P3) one case, by a part of its name, for a rerun
        size_t share = 1, shares = 1;                 // (GW7) OODOS_SHARE=k/n: every nth case from the kth
        if (const char *s = std::getenv("OODOS_SHARE"))
            if (std::sscanf(s, "%zu/%zu", &share, &shares) != 2 || share < 1 || share > shares)
            {
                std::printf("OODOS_SHARE is '%s', not k/n\n", s);
                return 1;
            }
        size_t ran = 0;
        for (size_t i = 0; i < cases().size(); ++i)
        {
            const Case &c = cases()[i];
            if ((only && !std::strstr(c.name, only)) || i % shares != share - 1 || (c.measure && !measure))
                continue;
            ++ran;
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
        std::printf("%zu of %zu case(s), %d failure(s)\n", ran, cases().size(), failures());
        return failures() == 0 && ran > 0 ? 0 : 1; // (no case run is a failure)
    }
} // namespace oodos_test

#define TEST(name)                                                                                                  \
    static void name();                                                                                             \
    static const oodos_test::Registrar name##_registrar(#name, name);                                               \
    static void name()

/// A measurement: run only with OODOS_MEASURE=1; what it prints is the point, and what it checks is no guard.
#define MEASURE(name)                                                                                               \
    static void name();                                                                                             \
    static const oodos_test::Registrar name##_registrar(#name, name, true);                                         \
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
