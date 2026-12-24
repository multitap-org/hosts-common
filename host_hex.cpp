// Bytes as hex text and back (host_hex.h).

#include "host_hex.h"

static int32_t hex_value(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

bool host_hex_to_bytes(const char* text, size_t text_size, uint8_t* out, size_t size)
{
    if (text_size != size * 2)
    {
        return false;
    }
    for (size_t i = 0; i < size; i++)
    {
        int32_t high = hex_value(text[2 * i]);
        int32_t low = hex_value(text[2 * i + 1]);
        if (high < 0 || low < 0)
        {
            return false;
        }
        out[i] = static_cast<uint8_t>((high << 4) | low);
    }
    return true;
}

void host_bytes_to_hex(const uint8_t* data, size_t size, char* out, size_t capacity)
{
    static constexpr char DIGITS[] = "0123456789abcdef";
    size_t written = 0;
    for (size_t i = 0; i < size && written + 2 < capacity; i++)
    {
        out[written] = DIGITS[data[i] >> 4];
        out[written + 1] = DIGITS[data[i] & 0x0F];
        written += 2;
    }
    if (capacity > 0)
    {
        out[written] = '\0';
    }
}
