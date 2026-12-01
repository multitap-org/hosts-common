// Internal: what each OS file (host_fs_posix.cpp, host_fs_windows.cpp)
// provides to host_fs.cpp, and the two helpers of host_fs.cpp they use. Do not
// include it from anywhere else; the public API is host_fs.h.

#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "host_fs.h"

// fopen with a UTF-8 path: Windows needs the UTF-16 one (_wfopen).
// mode: "rb", "wb" or "ab".
FILE* host_fs_os_open(const std::filesystem::path* path, const char* mode);

// Moves `file` to `offset` bytes from its start.
bool host_fs_os_seek(FILE* file, uint64_t offset);

// Flushes what `file` wrote (after fflush) to the disk itself: fsync, _commit.
bool host_fs_os_sync(FILE* file);

// Flushes a folder's entries (the rename into it) to the disk. Best effort:
// Windows has no way to do it (nothing happens, true).
bool host_fs_os_sync_folder(const std::filesystem::path* folder);

// Windows also accepts '\\' as a separator.
bool host_fs_os_is_separator(char c);

// The listing behind host_fs_list_directory (with_info) and
// host_fs_list_entries.
bool host_fs_os_list_folder(const char* path, std::vector<HostFsEntry>* entries, bool with_info);

// In host_fs.cpp, used by the OS files.
std::filesystem::path host_fs_utf8_path(const char* path);
uint64_t host_fs_seconds_since_1970(std::filesystem::file_time_type time);
