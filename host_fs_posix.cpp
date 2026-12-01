// The POSIX side of host_fs (Linux, macOS, Android, web): fopen, seek, the
// path separator, folder listing, host_fs_forward_slashes (nothing to do). The
// common part is host_fs.cpp; the Windows side is host_fs_windows.cpp.

#include "host_fs_os.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <system_error>

#include <unistd.h>

#include "host_log.h"

FILE* host_fs_os_open(const std::filesystem::path* path, const char* mode)
{
    return std::fopen(path->c_str(), mode);
}

bool host_fs_os_seek(FILE* file, uint64_t offset)
{
    return fseeko(file, static_cast<off_t>(offset), SEEK_SET) == 0;
}

// Some filesystems can't flush (EINVAL / ENOTSUP: a FUSE share, a special
// file): nothing to do there, not a failed write.
static bool sync_descriptor(int descriptor)
{
#if defined(__APPLE__) && defined(F_FULLFSYNC)
    // fsync on macOS only reaches the drive's cache.
    if (fcntl(descriptor, F_FULLFSYNC) == 0)
    {
        return true;
    }
#endif
    return fsync(descriptor) == 0 || errno == EINVAL || errno == ENOTSUP;
}

bool host_fs_os_sync(FILE* file)
{
    return sync_descriptor(fileno(file));
}

bool host_fs_os_sync_folder(const std::filesystem::path* folder)
{
    int descriptor = open(folder->c_str(), O_RDONLY | O_DIRECTORY);
    if (descriptor < 0)
    {
        return false;
    }
    bool ok = sync_descriptor(descriptor);
    close(descriptor);
    return ok;
}

bool host_fs_os_is_separator(char c)
{
    return c == '/';
}

void host_fs_forward_slashes(char* path)
{
    (void)path;
}

// Elsewhere <filesystem>'s directory_entry keeps the type the listing gave
// (d_type): only the size and time cost a stat each, and only `with_info`.
bool host_fs_os_list_folder(const char* path, std::vector<HostFsEntry>* entries, bool with_info)
{
    entries->clear();
    std::error_code error;
    std::filesystem::directory_iterator iterator(host_fs_utf8_path(path), error);
    if (error)
    {
        host_log(LogLevel::error, "Could not list %s: %s", path, error.message().c_str());
        return false;
    }
    // <filesystem> lists folders only through an iterator (STYLE.md allows
    // it here). Walked by hand with increment(error): a range-for would use
    // the throwing increment.
    std::filesystem::directory_iterator end;
    while (iterator != end)
    {
        std::filesystem::directory_entry item = *iterator;   // a copy: no reference kept
        std::error_code type_error;
        bool directory = item.is_directory(type_error);   // follows symlinks
        bool file = !type_error && item.is_regular_file(type_error);
        if (!type_error && (directory || file))
        {
            HostFsEntry entry;
            std::u8string name = item.path().filename().u8string();
            entry.name.assign(static_cast<const char*>(static_cast<const void*>(name.data())), name.size());
            entry.is_directory = directory;
            std::error_code link_error;
            entry.is_symlink = item.is_symlink(link_error);
            if (file && with_info)
            {
                std::error_code size_error;
                uint64_t size = item.file_size(size_error);
                entry.size = size_error ? 0 : size;
                std::error_code time_error;
                std::filesystem::file_time_type time = item.last_write_time(time_error);
                entry.mtime = time_error ? 0 : host_fs_seconds_since_1970(time);
            }
            entries->push_back(entry);
        }
        iterator.increment(error);
        if (error)
        {
            host_log(LogLevel::error, "Could not list %s: %s", path, error.message().c_str());
            return false;
        }
    }
    return true;
}
