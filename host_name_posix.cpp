// The POSIX side of host_name: gethostname. Android has no host name worth
// showing ("localhost"): its app passes the device's name (Settings > About)
// in MULTITAP_DEVICE_NAME instead. The browser has none. The Windows side is
// host_name_windows.cpp.

#include "host_name.h"
#include "host_utf8.h"

#include <cstdlib>
#include <cstring>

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
    const char* name = nullptr;
#if defined(__ANDROID__)
    name = std::getenv("MULTITAP_DEVICE_NAME");
#elif !defined(__EMSCRIPTEN__)
    char host[256] = {};   // the last byte stays 0: gethostname doesn't end a name it cut
    if (gethostname(host, sizeof(host) - 1) == 0)
    {
        name = host;
    }
#endif
    if (name != nullptr)
    {
        size_t kept = host_utf8_cut(name, std::strlen(name), capacity - 1);
        std::memcpy(out, name, kept);
        out[kept] = '\0';
    }
    return out[0] != '\0';
}
