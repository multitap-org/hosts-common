// The Windows side of host_name: GetComputerNameW, converted to UTF-8. The
// POSIX side is host_name_posix.cpp.

#include "host_name.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

bool platform_host_name(char* out, size_t capacity)
{
    if (capacity == 0)
    {
        return false;
    }
    out[0] = '\0';
    wchar_t wide[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD wide_size = MAX_COMPUTERNAME_LENGTH + 1;   // in characters, the end included
    if (GetComputerNameW(wide, &wide_size) == 0 || wide_size == 0)
    {
        return false;
    }
    // At most 3 UTF-8 bytes per UTF-16 unit.
    char utf8[(MAX_COMPUTERNAME_LENGTH + 1) * 3] = {};
    int length = WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(wide_size), utf8,
                                     static_cast<int>(sizeof(utf8) - 1), nullptr, nullptr);
    if (length <= 0)
    {
        return false;
    }
    // Cut at a character boundary: never in the middle of a multi-byte one.
    size_t keep = static_cast<size_t>(length);
    if (keep > capacity - 1)
    {
        keep = capacity - 1;
        while (keep > 0 && (static_cast<unsigned char>(utf8[keep]) & 0xC0) == 0x80)
        {
            keep--;
        }
    }
    for (size_t i = 0; i < keep; i++)
    {
        out[i] = utf8[i];
    }
    out[keep] = '\0';
    return out[0] != '\0';
}
