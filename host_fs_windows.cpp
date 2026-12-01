// The Windows side of host_fs: _wfopen, _fseeki64, the path separators,
// folder listing (FindFirstFileExW), host_fs_forward_slashes. The common part
// is host_fs.cpp; the POSIX side is host_fs_posix.cpp.

#include "host_fs_os.h"

#include <cstdio>
#include <io.h>
#include <filesystem>
#include <string>

#include <windows.h>   // FindFirstFileExW: a folder listed with its entries' types, sizes, times

#include "host_log.h"

FILE* host_fs_os_open(const std::filesystem::path* path, const char* mode)
{
    // The mode is ASCII ("rb", "wb", "ab"): widened one char at a time.
    wchar_t wide_mode[4] = {};
    for (size_t i = 0; i < 3 && mode[i] != '\0'; i++)
    {
        wide_mode[i] = static_cast<wchar_t>(mode[i]);
    }
    return _wfopen(path->c_str(), wide_mode);
}

bool host_fs_os_seek(FILE* file, uint64_t offset)
{
    return _fseeki64(file, static_cast<__int64>(offset), SEEK_SET) == 0;
}

bool host_fs_os_sync(FILE* file)
{
    return _commit(_fileno(file)) == 0;   // FlushFileBuffers
}

bool host_fs_os_sync_folder(const std::filesystem::path* folder)
{
    (void)folder;   // a folder can't be flushed on Windows; NTFS journals the rename
    return true;
}

bool host_fs_os_is_separator(char c)
{
    return c == '/' || c == '\\';
}

void host_fs_forward_slashes(char* path)
{
    for (char* cursor = path; *cursor != '\0'; cursor++)
    {
        if (*cursor == '\\')
        {
            *cursor = '/';
        }
    }
}

// A FILETIME (100 ns steps since 1601) as seconds since 1970 (0 before it).
static uint64_t filetime_seconds(FILETIME time)
{
    constexpr uint64_t TICKS_1601_TO_1970 = 116444736000000000ull;
    uint64_t ticks = (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    return ticks > TICKS_1601_TO_1970 ? (ticks - TICKS_1601_TO_1970) / 10000000ull : 0;
}

// Windows: FindFirstFileExW hands each entry's type, size and time with its
// name, in batches (LARGE_FETCH). <filesystem>'s directory_entry asks for
// each of them apart (MinGW's libstdc++ caches none): five round trips a
// file, which on a network share (an SMB NAS) made a big folder take minutes.
bool host_fs_os_list_folder(const char* path, std::vector<HostFsEntry>* entries, bool with_info)
{
    (void)with_info;   // (the size and time come anyway)
    entries->clear();
    std::wstring pattern = host_fs_utf8_path(path).native();
    if (!pattern.empty() && pattern.back() != L'\\' && pattern.back() != L'/')
    {
        pattern += L'\\';
    }
    pattern += L'*';
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr,
                                   FIND_FIRST_EX_LARGE_FETCH);
    if (find == INVALID_HANDLE_VALUE)
    {
        DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND)
        {
            return true;   // nothing at all in it (an empty drive's root has no "." either)
        }
        host_log(LogLevel::error, "Could not list %s: error %u", path, static_cast<unsigned>(code));
        return false;
    }
    do
    {
        bool dot = data.cFileName[0] == L'.' &&
                   (data.cFileName[1] == L'\0' || (data.cFileName[1] == L'.' && data.cFileName[2] == L'\0'));
        if (dot)
        {
            continue;
        }
        HostFsEntry entry;
        std::u8string name = std::filesystem::path(data.cFileName).u8string();
        entry.name.assign(static_cast<const char*>(static_cast<const void*>(name.data())), name.size());
        entry.is_directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.is_symlink = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && data.dwReserved0 == IO_REPARSE_TAG_SYMLINK;
        if (!entry.is_directory)
        {
            entry.size = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            entry.mtime = filetime_seconds(data.ftLastWriteTime);
        }
        entries->push_back(entry);
    } while (FindNextFileW(find, &data));
    DWORD code = GetLastError();
    FindClose(find);
    if (code != ERROR_NO_MORE_FILES)
    {
        host_log(LogLevel::error, "Could not list %s: error %u", path, static_cast<unsigned>(code));
        return false;
    }
    return true;
}
