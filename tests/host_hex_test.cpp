// Checks host_hex.h: keys and signatures are read with it, so whatever isn't
// exactly the digits asked for is refused.
//
// Usage: host_hex_test
// Exit code 0 = all checks passed. Each failure is printed.

#include <cstring>

#include "host_hex.h"
#include "test_check.h"

static bool reads(const char* text, size_t size)
{
    uint8_t out[8] = {};
    return host_hex_to_bytes(text, std::strlen(text), out, size);
}

int main()
{
    const uint8_t bytes[4] = {0x00, 0x9A, 0xBC, 0xFF};
    uint8_t out[4] = {};
    check(host_hex_to_bytes("009abcff", 8, out, 4) && std::memcmp(out, bytes, 4) == 0, "lower case");
    check(host_hex_to_bytes("009ABCFF", 8, out, 4) && std::memcmp(out, bytes, 4) == 0, "upper case");
    check(host_hex_to_bytes("009aBcffzz", 8, out, 4) && std::memcmp(out, bytes, 4) == 0, "only text_size characters are read");
    check(host_hex_to_bytes("", 0, out, 0), "no bytes from no text");

    check(!reads("009abcf", 4), "an odd number of digits");
    check(!reads("009abc", 4), "too short");
    check(!reads("009abcff00", 4), "too long");
    check(!reads("", 4), "empty");
    check(!reads("009abcfg", 4), "a bad last digit");
    check(!reads("g09abcff", 4), "a bad first digit");
    check(!reads("0x9abcff", 4), "a 0x");
    check(!reads(" 09abcff", 4), "a space");
    check(!reads("-09abcff", 4), "a sign");
    check(!reads("009abc\xC3\xB1", 4), "not ASCII");
    check(!host_hex_to_bytes("009a\0cff", 8, out, 4), "a 0 among the digits");
    // The characters next to each run of digits in ASCII.
    check(!reads("/0", 1) && !reads(":0", 1) && !reads("@0", 1) && !reads("G0", 1) && !reads("`0", 1) && !reads("0g", 1),
          "the characters beside the digits");

    char text[9] = {};
    host_bytes_to_hex(bytes, 4, text, sizeof(text));
    check(std::strcmp(text, "009abcff") == 0, "written in lower case");
    host_bytes_to_hex(bytes, 4, text, 8);
    check(std::strcmp(text, "009abc") == 0, "no room for the last one: whole bytes only");
    host_bytes_to_hex(bytes, 4, text, 1);
    check(text[0] == '\0', "room for the end only");
    return test_result("host_hex");
}
