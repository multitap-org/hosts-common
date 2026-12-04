// The POSIX side of host_name: gethostname. Android has no host name worth
// showing ("localhost"): its app passes the device's name (Settings > About)
// in MULTITAP_DEVICE_NAME instead. The browser has none. The Windows side is
// host_name_windows.cpp.

#include "host_name.h"

#include <cstdio>
#include <cstdlib>

#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include <unistd.h>
#endif

bool platform_host_name(char* out, size_t capacity)
{
    if (capacity == 0)
    {
        return false;
    }
    out[0] = '\0';
#if !defined(__EMSCRIPTEN__)
#if defined(__ANDROID__)
    const char* device_name = std::getenv("MULTITAP_DEVICE_NAME");
    std::snprintf(out, capacity, "%s", device_name != nullptr ? device_name : "");
#else
    if (gethostname(out, capacity) != 0)
    {
        out[0] = '\0';
    }
#endif
    out[capacity - 1] = '\0';   // a cut name is not ended by gethostname (nor by snprintf mid-character)
    // A cut name must not end in half a UTF-8 character: drop the lead byte
    // and its continuation bytes if the last character is incomplete.
    size_t length = 0;
    while (out[length] != '\0')
    {
        length++;
    }
    size_t start = length;
    while (start > 0 && (static_cast<unsigned char>(out[start - 1]) & 0xC0) == 0x80)
    {
        start--;
    }
    if (start > 0 && (static_cast<unsigned char>(out[start - 1]) & 0xC0) == 0xC0)
    {
        unsigned char lead = static_cast<unsigned char>(out[start - 1]);
        size_t needed = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
        if (length - (start - 1) < needed)
        {
            out[start - 1] = '\0';
        }
    }
#endif
    return out[0] != '\0';
}
