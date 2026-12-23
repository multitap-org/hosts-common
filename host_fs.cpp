// File helpers common to every platform, in the order of host_fs.h. What
// differs per OS (opening, seeking, the path separator, folder listing,
// host_fs_forward_slashes) is in host_fs_posix.cpp / host_fs_windows.cpp, which
// host_fs_os.h declares (hosts-common's CMakeLists.txt picks one).

#include "host_fs.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

#include "host_fs_os.h"
#include "host_log.h"

// host_fs*.cpp are the only files that use <filesystem> (STYLE.md). Every
// call takes a std::error_code: those overloads report errors there and never
// throw (we build with -fno-exceptions).

// Our paths are UTF-8. A path built from plain char text uses the system's
// narrow encoding, which isn't UTF-8 on Windows; char8_t text is always read
// as UTF-8 (C++20). Same bytes, so the cast through void* is exact.
std::filesystem::path host_fs_utf8_path(const char* path)
{
    const char8_t* text = static_cast<const char8_t*>(static_cast<const void*>(path));
    return std::filesystem::path(text);
}

// A file time as seconds since 1970 (0 before it).
uint64_t host_fs_seconds_since_1970(std::filesystem::file_time_type time)
{
    // Straight to seconds: to_sys keeps file_clock's duration, which isn't
    // system_clock's everywhere (NDK libc++: 128-bit nanoseconds).
    int64_t seconds = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                               std::chrono::file_clock::to_sys(time).time_since_epoch())
                                               .count());
    return seconds > 0 ? static_cast<uint64_t>(seconds) : 0;
}

bool host_fs_exists(const char* path)
{
    std::error_code error;
    return std::filesystem::exists(host_fs_utf8_path(path), error);
}

HostFsAccess host_fs_access(const char* path)
{
    std::filesystem::path file_path = host_fs_utf8_path(path);
    std::error_code error;
    std::filesystem::file_status status = std::filesystem::status(file_path, error);
    if (error)
    {
        // ENOENT / ENOTDIR (Windows: the same two as path-not-found): nothing there.
        if (error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory)
        {
            return HostFsAccess::missing;
        }
        host_log(LogLevel::warning, "Could not look at %s: %s", path, error.message().c_str());
        return HostFsAccess::unreadable;
    }
    if (status.type() == std::filesystem::file_type::not_found)
    {
        return HostFsAccess::missing;
    }
    if (status.type() == std::filesystem::file_type::directory)
    {
        std::filesystem::directory_iterator iterator(file_path, error);
        if (error)
        {
            host_log(LogLevel::warning, "Could not read the folder %s: %s", path, error.message().c_str());
            return HostFsAccess::unreadable;
        }
        return HostFsAccess::readable;
    }
    FILE* file = host_fs_os_open(&file_path, "rb");
    if (file == nullptr)
    {
        host_log(LogLevel::warning, "Could not open %s for reading", path);
        return HostFsAccess::unreadable;
    }
    std::fclose(file);
    return HostFsAccess::readable;
}

bool host_fs_is_directory(const char* path)
{
    std::error_code error;
    return std::filesystem::is_directory(host_fs_utf8_path(path), error);
}

bool host_fs_make_directories(const char* path)
{
    if (path[0] == '\0')
    {
        host_log(LogLevel::error, "Empty directory path");
        return false;
    }
    std::filesystem::path directory = host_fs_utf8_path(path);
    std::error_code error;
    // Returns false without an error when it already exists.
    std::filesystem::create_directories(directory, error);
    if (error)
    {
        host_log(LogLevel::error, "Could not create directory %s: %s", path, error.message().c_str());
        return false;
    }
    if (!std::filesystem::is_directory(directory, error))
    {
        host_log(LogLevel::error, "Not a directory: %s", path);
        return false;
    }
    return true;
}

bool host_fs_read_file(const char* path, uint8_t** data, size_t* size)
{
    *data = nullptr;
    *size = 0;

    std::filesystem::path file_path = host_fs_utf8_path(path);
    std::error_code error;
    uintmax_t file_size = std::filesystem::file_size(file_path, error);
    if (error)
    {
        host_log(LogLevel::error, "Could not get the size of %s: %s", path, error.message().c_str());
        return false;
    }
    if (file_size > SIZE_MAX)
    {
        host_log(LogLevel::error, "File too big: %s", path);
        return false;
    }

    FILE* file = host_fs_os_open(&file_path, "rb");
    if (file == nullptr)
    {
        host_log(LogLevel::error, "Could not open %s", path);
        return false;
    }

    size_t length = static_cast<size_t>(file_size);
    // new[] of size 0 is valid, but a 1-byte buffer keeps "data != nullptr" true.
    uint8_t* buffer = new uint8_t[length > 0 ? length : 1];
    size_t read = std::fread(buffer, 1, length, file);
    std::fclose(file);

    if (read != length)
    {
        host_log(LogLevel::error, "Short read on %s (%zu of %zu bytes)", path, read, length);
        delete[] buffer;
        return false;
    }

    *data = buffer;
    *size = length;
    return true;
}

static bool write_file(const char* path, const void* data, size_t size, bool owner_only)
{
    std::filesystem::path file_path = host_fs_utf8_path(path);
    std::error_code error;

    std::filesystem::path directory = file_path.parent_path();
    if (!directory.empty())
    {
        std::filesystem::create_directories(directory, error);
        if (error)
        {
            host_log(LogLevel::error, "Could not create the directory for %s: %s", path, error.message().c_str());
            return false;
        }
    }

    std::filesystem::path temporary = file_path;
    temporary += ".tmp";

    FILE* file = host_fs_os_open(&temporary, "wb");
    if (file == nullptr)
    {
        host_log(LogLevel::error, "Could not create %s.tmp", path);
        return false;
    }
    if (owner_only)
    {
        // Before anything is written, so the data is never readable by others.
        // On Windows this only touches the read-only flag (a user's profile
        // folder is private there already).
        std::filesystem::permissions(temporary, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                     std::filesystem::perm_options::replace, error);
        if (error)
        {
            host_log(LogLevel::error, "Could not make %s.tmp private: %s", path, error.message().c_str());
            std::fclose(file);
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
    }
    bool ok = size == 0 || std::fwrite(data, 1, size, file) == size;
    ok = std::fflush(file) == 0 && ok;
    // On the disk itself before the rename: otherwise a power cut can leave
    // the new name over data that never arrived (an empty file).
    ok = ok && host_fs_os_sync(file);
    ok = std::fclose(file) == 0 && ok;
    if (!ok)
    {
        host_log(LogLevel::error, "Could not write %s.tmp", path);
        std::filesystem::remove(temporary, error);
        return false;
    }

    // Replaces an existing file in one step, on Windows too (MoveFileExW).
    std::filesystem::rename(temporary, file_path, error);
    if (error)
    {
        host_log(LogLevel::error, "Could not replace %s: %s", path, error.message().c_str());
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    // The rename itself lives in the folder: flush it too. A failure here
    // leaves the new file in place, so it is only logged.
    std::filesystem::path folder = directory.empty() ? std::filesystem::path(".") : directory;
    if (!host_fs_os_sync_folder(&folder))
    {
        host_log(LogLevel::warning, "Could not flush the folder of %s", path);
    }
    return true;
}

bool host_fs_write_file(const char* path, const void* data, size_t size)
{
    return write_file(path, data, size, false);
}

bool host_fs_write_private_file(const char* path, const void* data, size_t size)
{
    return write_file(path, data, size, true);
}

bool host_fs_copy(const char* from, const char* to)
{
    std::filesystem::path source = host_fs_utf8_path(from);
    std::filesystem::path destination = host_fs_utf8_path(to);
    std::error_code error;

    std::filesystem::path parent = destination.parent_path();
    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, error);
        if (error)
        {
            host_log(LogLevel::error, "Could not create the directory for %s: %s", to, error.message().c_str());
            return false;
        }
    }
    std::filesystem::copy(source, destination,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing,
                          error);
    if (error)
    {
        host_log(LogLevel::error, "Could not copy %s to %s: %s", from, to, error.message().c_str());
        return false;
    }
    return true;
}

const char* host_fs_file_name(const char* path)
{
    const char* name = path;
    for (const char* cursor = path; *cursor != '\0'; cursor++)
    {
        if (*cursor == '/' || *cursor == '\\')
        {
            name = cursor + 1;
        }
    }
    return name;
}

bool host_fs_stem(const char* path, char* out, size_t out_size)
{
    const char* name = path;
    for (const char* cursor = path; *cursor != '\0'; cursor++)
    {
        if (host_fs_os_is_separator(*cursor))
        {
            name = cursor + 1;
        }
    }
    const char* dot = std::strrchr(name, '.');
    size_t length = dot != nullptr && dot != name ? static_cast<size_t>(dot - name) : std::strlen(name);
    if (length + 1 > out_size)
    {
        return false;
    }
    std::memcpy(out, name, length);
    out[length] = '\0';
    return true;
}

bool host_fs_canonical(const char* path, char* out, size_t out_size)
{
    if (path[0] == '\0')
    {
        return false;
    }
    std::error_code error;
    std::filesystem::path canonical = std::filesystem::canonical(host_fs_utf8_path(path), error);
    if (error)
    {
        host_log(LogLevel::debug, "No such path %s: %s", path, error.message().c_str());
        return false;
    }
    // generic_u8string: '/' separators and UTF-8 on every platform.
    std::u8string text = canonical.generic_u8string();
    if (text.size() + 1 > out_size)
    {
        host_log(LogLevel::error, "Path too long: %s", path);
        return false;
    }
    std::memcpy(out, text.data(), text.size());
    out[text.size()] = '\0';
    return true;
}

bool host_fs_is_inside(const char* folder, const char* path)
{
    // Heap buffers: two 4 KiB paths are too much for some threads' stacks.
    constexpr size_t PATH_SIZE = 4096;
    std::string canonical_folder(PATH_SIZE, '\0');
    std::string canonical_path(PATH_SIZE, '\0');
    if (!host_fs_canonical(folder, &canonical_folder[0], PATH_SIZE) ||
        !host_fs_canonical(path, &canonical_path[0], PATH_SIZE))
    {
        return false;
    }
    size_t folder_length = std::strlen(canonical_folder.c_str());
    if (std::strncmp(canonical_path.c_str(), canonical_folder.c_str(), folder_length) != 0)
    {
        return false;
    }
    // "/roms" holds "/roms" and "/roms/x", not "/roms2". A root ("/",
    // "C:/") already ends in '/'.
    char next = canonical_path[folder_length];
    return next == '\0' || next == '/' || canonical_folder[folder_length - 1] == '/';
}

bool host_fs_list_directory(const char* path, std::vector<HostFsEntry>* entries)
{
    return host_fs_os_list_folder(path, entries, true);
}

bool host_fs_list_entries(const char* path, std::vector<HostFsEntry>* entries)
{
    return host_fs_os_list_folder(path, entries, false);
}

bool host_fs_file_info(const char* path, uint64_t* size, uint64_t* mtime)
{
    std::filesystem::path file_path = host_fs_utf8_path(path);
    std::error_code error;
    if (!std::filesystem::is_regular_file(file_path, error) || error)
    {
        host_log(LogLevel::debug, "%s is not a file", path);
        return false;
    }
    uint64_t file_size = std::filesystem::file_size(file_path, error);
    if (error)
    {
        host_log(LogLevel::error, "Could not read the size of %s: %s", path, error.message().c_str());
        return false;
    }
    std::filesystem::file_time_type time = std::filesystem::last_write_time(file_path, error);
    *size = file_size;
    *mtime = error ? 0 : host_fs_seconds_since_1970(time);
    return true;
}

bool host_fs_set_mtime(const char* path, uint64_t mtime)
{
    std::chrono::system_clock::time_point system{std::chrono::seconds(static_cast<int64_t>(mtime))};
    std::filesystem::file_time_type time = std::chrono::file_clock::from_sys(system);
    std::error_code error;
    std::filesystem::last_write_time(host_fs_utf8_path(path), time, error);
    if (error)
    {
        host_log(LogLevel::warning, "Could not set the date of %s: %s", path, error.message().c_str());
        return false;
    }
    return true;
}

bool host_fs_is_symlink(const char* path)
{
    std::error_code error;
    bool link = std::filesystem::is_symlink(std::filesystem::symlink_status(host_fs_utf8_path(path), error));
    return !error && link;
}

bool host_fs_rename(const char* from, const char* to)
{
    std::error_code error;
    std::filesystem::rename(host_fs_utf8_path(from), host_fs_utf8_path(to), error);
    if (error)
    {
        host_log(LogLevel::error, "Could not move %s to %s: %s", from, to, error.message().c_str());
        return false;
    }
    return true;
}

bool host_fs_remove_file(const char* path)
{
    std::error_code error;
    std::filesystem::remove(host_fs_utf8_path(path), error);
    if (error)
    {
        host_log(LogLevel::error, "Could not delete %s: %s", path, error.message().c_str());
        return false;
    }
    return true;
}

bool host_fs_free_space(const char* path, uint64_t* bytes)
{
    std::error_code error;
    std::filesystem::space_info info = std::filesystem::space(host_fs_utf8_path(path), error);
    if (error)
    {
        host_log(LogLevel::error, "Could not read the free space at %s: %s", path, error.message().c_str());
        return false;
    }
    *bytes = info.available;
    return true;
}

struct HostFsFile
{
    FILE*       file = nullptr;
    std::string path;   // for the log
};

static HostFsFile* open_with_mode(const char* path, const char* mode)
{
    std::filesystem::path file_path = host_fs_utf8_path(path);
    FILE* file = host_fs_os_open(&file_path, mode);
    if (file == nullptr)
    {
        host_log(LogLevel::error, "Could not open %s", path);
        return nullptr;
    }
    HostFsFile* handle = new HostFsFile;
    handle->file = file;
    handle->path = path;
    return handle;
}

HostFsFile* host_fs_open_read(const char* path, uint64_t offset)
{
    HostFsFile* file = open_with_mode(path, "rb");
    if (file == nullptr)
    {
        return nullptr;
    }
    if (!host_fs_os_seek(file->file, offset))
    {
        host_log(LogLevel::error, "Could not seek in %s", path);
        std::fclose(file->file);
        delete file;
        return nullptr;
    }
    return file;
}

HostFsFile* host_fs_open_append(const char* path)
{
    return open_with_mode(path, "ab");
}

FILE* host_fs_open_stdio(const char* path, const char* mode)
{
    std::filesystem::path file_path = host_fs_utf8_path(path);
    return host_fs_os_open(&file_path, mode);
}

bool host_fs_file_read(HostFsFile* file, uint8_t* data, size_t size, size_t* read)
{
    *read = std::fread(data, 1, size, file->file);
    if (*read < size && std::ferror(file->file) != 0)
    {
        host_log(LogLevel::error, "Could not read %s", file->path.c_str());
        return false;
    }
    return true;
}

bool host_fs_file_write(HostFsFile* file, const uint8_t* data, size_t size)
{
    if (std::fwrite(data, 1, size, file->file) != size)
    {
        host_log(LogLevel::error, "Could not write %s", file->path.c_str());
        return false;
    }
    return true;
}

bool host_fs_file_close(HostFsFile* file)
{
    if (file == nullptr)
    {
        return true;
    }
    bool ok = std::fclose(file->file) == 0;
    if (!ok)
    {
        host_log(LogLevel::error, "Could not finish writing %s", file->path.c_str());
    }
    delete file;
    return ok;
}
