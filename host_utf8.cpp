#include "host_utf8.h"

// The bytes after a character's first are 10xxxxxx.
static bool continues(char byte)
{
    return (static_cast<unsigned char>(byte) & 0xC0u) == 0x80u;
}

size_t host_utf8_cut(const char* text, size_t length, size_t max)
{
    if (length <= max)
    {
        return length;
    }
    size_t cut = max;
    while (cut > 0 && continues(text[cut]))
    {
        cut--;
    }
    return cut;
}

uint32_t host_utf8_next(const char** text)
{
    const char* bytes = *text;
    uint32_t first = static_cast<unsigned char>(bytes[0]);
    if (first == 0)
    {
        return 0;
    }
    uint32_t length = first < 0x80u ? 1u : (first >> 5) == 0x6u ? 2u : (first >> 4) == 0xEu ? 3u : (first >> 3) == 0x1Eu ? 4u : 0u;
    if (length == 0)
    {
        *text += 1;
        return 0xFFFDu;
    }
    uint32_t code = length == 1 ? first : first & (0xFFu >> (length + 1));
    for (uint32_t i = 1; i < length; i++)
    {
        if (!continues(bytes[i]))
        {
            *text += i;   // cut short: go on at the byte that broke it
            return 0xFFFDu;
        }
        code = (code << 6) | (static_cast<unsigned char>(bytes[i]) & 0x3Fu);
    }
    *text += length;
    // An overlong form (0xC0 0x80 would be a 0 that ends the text early), a
    // UTF-16 surrogate or past U+10FFFF: not a character.
    static const uint32_t SHORTEST[5] = {0, 0, 0x80u, 0x800u, 0x10000u};
    if (code < SHORTEST[length] || (code >= 0xD800u && code <= 0xDFFFu) || code > 0x10FFFFu)
    {
        return 0xFFFDu;
    }
    return code;
}
