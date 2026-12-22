// Checks host_utf8.h: a cut never leaves half a character, and what isn't a
// character reads as U+FFFD without losing the text after it.
//
// Usage: host_utf8_test
// Exit code 0 = all checks passed. Each failure is printed.

#include <cstdio>
#include <cstring>

#include "host_utf8.h"

static int g_failures = 0;

static void check(bool condition, const char* what)
{
    if (!condition)
    {
        std::printf("FAIL %s\n", what);
        g_failures++;
    }
}

// The first code point of `text`, and how many bytes it took.
static bool reads(const char* text, uint32_t code, size_t bytes)
{
    const char* cursor = text;
    uint32_t got = host_utf8_next(&cursor);
    return got == code && static_cast<size_t>(cursor - text) == bytes;
}

int main()
{
    const char* text = "a\xC3\xB1\xE2\x82\xAC\xF0\x9F\x8E\xAE";   // a, n with a tilde, the euro, a gamepad: 1 + 2 + 3 + 4 bytes
    size_t length = std::strlen(text);
    check(host_utf8_cut(text, length, 20) == length, "cut: it all fits");
    check(host_utf8_cut(text, length, length) == length, "cut: it fits exactly");
    check(host_utf8_cut(text, length, 9) == 6, "cut: not inside four bytes");
    check(host_utf8_cut(text, length, 6) == 6, "cut: between two characters");
    check(host_utf8_cut(text, length, 5) == 3, "cut: not inside three bytes");
    check(host_utf8_cut(text, length, 2) == 1, "cut: not inside two bytes");
    check(host_utf8_cut(text, length, 0) == 0, "cut: no room");
    check(host_utf8_cut("\xC3\xB1", 2, 1) == 0, "cut: the first character doesn't fit");

    check(reads("a", 'a', 1), "next: one byte");
    check(reads("\xC3\xB1", 0xF1, 2), "next: two bytes");
    check(reads("\xE2\x82\xAC", 0x20AC, 3), "next: three bytes");
    check(reads("\xF0\x9F\x8E\xAE", 0x1F3AE, 4), "next: four bytes");
    check(reads("", 0, 0), "next: the end");
    check(reads("\x80z", 0xFFFD, 1), "next: a stray byte");
    check(reads("\xE2\x82z", 0xFFFD, 2), "next: cut short, goes on at the byte that broke it");
    check(reads("\xC0\x80", 0xFFFD, 2), "next: an overlong 0 doesn't end the text");
    check(reads("\xED\xA0\x80", 0xFFFD, 3), "next: a surrogate");
    check(reads("\xF4\x90\x80\x80", 0xFFFD, 4), "next: past U+10FFFF");
    if (g_failures == 0)
    {
        std::printf("host_utf8: ok\n");
    }
    return g_failures == 0 ? 0 : 1;
}
