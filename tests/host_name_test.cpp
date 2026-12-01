// Checks platform_host_name (host_name.h): always ended, cut to the capacity,
// empty when it returns false.
//
// Usage: host_name_test
// Exit code 0 = all checks passed. Each failure is printed.

#include <cstdio>
#include <cstring>

#include "host_name.h"

static int g_failures = 0;

static void check(bool condition, const char* what)
{
    if (!condition)
    {
        std::printf("FAIL %s\n", what);
        g_failures++;
    }
}

int main()
{
    char zero[1] = {'x'};
    check(!platform_host_name(zero, 0), "capacity 0 is false");
    check(zero[0] == 'x', "capacity 0 writes nothing");

    char big[256];
    std::memset(big, 'x', sizeof(big));
    bool found = platform_host_name(big, sizeof(big));
    check(std::memchr(big, '\0', sizeof(big)) != nullptr, "the name is ended");
    check(found == (big[0] != '\0'), "true exactly when the name is not empty");

    if (found)
    {
        char small[4];
        std::memset(small, 'x', sizeof(small));
        bool small_found = platform_host_name(small, sizeof(small));
        check(std::memchr(small, '\0', sizeof(small)) != nullptr, "a cut name is ended");
        check(small_found == (small[0] != '\0'), "a cut name: true exactly when not empty");
        check(std::strlen(small) <= 3, "a cut name fits");
        check(std::strncmp(small, big, std::strlen(small)) == 0, "a cut name is the start of the full one");

        char one[1] = {'x'};
        check(!platform_host_name(one, 1), "capacity 1 has no room for a name");
        check(one[0] == '\0', "capacity 1 is ended");
    }
    if (g_failures == 0)
    {
        std::printf("host_name: ok\n");
    }
    return g_failures == 0 ? 0 : 1;
}
