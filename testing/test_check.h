#pragma once

// What every test's main shares: each check that fails is printed and counted,
// and the last line says how it went (CTest looks for "FAIL"). For tests only,
// through the host_test library; the count is the one global a test needs.
//
//   check(add(1, 2) == 3, "add: two numbers");
//   return test_result("add");   // the end of main

#include <cstdint>
#include <cstdio>

inline uint32_t g_test_failures = 0;

inline void check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what);
        g_test_failures++;
    }
}

// main's exit code: 0 when everything passed.
inline int test_result(const char* name)
{
    if (g_test_failures == 0)
    {
        std::printf("%s: all checks passed\n", name);
        return 0;
    }
    std::printf("%s: %u check(s) failed\n", name, static_cast<unsigned>(g_test_failures));
    return 1;
}
