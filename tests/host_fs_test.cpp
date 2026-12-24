// Checks host_fs_access (missing / readable / unreadable) and that
// host_fs_write_file flushes the temporary file, then the folder, to the disk.
//
// Usage: host_fs_test <scratch directory>
// Exit code 0 = all checks passed. Each failure is printed.
//
// The flush check (Linux only) defines fsync itself: the program's own
// definition wins over libc's, and records which file or folder each call was
// for. A power cut can't be done in a test; what is checked is that the
// temporary file is flushed before the rename and the folder after it.

#include <cstdio>
#include <cstring>
#include <string>

#include "host_fs.h"
#include "test_check.h"

#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
#define HOST_FS_TEST_SYNC 1
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef HOST_FS_TEST_SYNC
static std::string g_synced[8];
static int g_synced_count = 0;
static bool g_recording = false;

extern "C" int fsync(int descriptor)
{
    if (g_recording && g_synced_count < 8)
    {
        char link[64];
        std::snprintf(link, sizeof(link), "/proc/self/fd/%d", descriptor);
        char target[1024] = {};
        ssize_t length = readlink(link, target, sizeof(target) - 1);
        g_synced[g_synced_count++] = length > 0 ? std::string(target, static_cast<size_t>(length)) : std::string("?");
    }
    return 0;
}

static bool ends_with(const std::string* text, const char* suffix)
{
    size_t length = std::strlen(suffix);
    return text->size() >= length && text->compare(text->size() - length, length, suffix) == 0;
}
#endif

int main(int argc, char** argv)
{
    std::string scratch = argc > 1 ? argv[1] : "host_fs_test";
    check(host_fs_make_directories(scratch.c_str()), "scratch folder");

    check(std::string(host_fs_file_name("/a/b.sfc")) == "b.sfc" && std::string(host_fs_file_name("C:\\a\\b.dll")) == "b.dll" &&
              std::string(host_fs_file_name("b.sfc")) == "b.sfc" && host_fs_file_name("/a/")[0] == '\0',
          "host_fs_file_name: after the last separator, either kind");

    // host_fs_access
    std::string file = scratch + "/there.bin";
    check(host_fs_write_file(file.c_str(), "abc", 3), "write");
    check(host_fs_access(file.c_str()) == HostFsAccess::readable, "a file: readable");
    check(host_fs_access(scratch.c_str()) == HostFsAccess::readable, "a folder: readable");
    check(host_fs_access((scratch + "/nothing").c_str()) == HostFsAccess::missing, "no file: missing");
    check(host_fs_access((file + "/inside").c_str()) == HostFsAccess::missing, "under a file: missing");
    check(host_fs_access((scratch + "/no/such/folder/x").c_str()) == HostFsAccess::missing, "under no folder: missing");
    check(host_fs_exists(file.c_str()), "host_fs_exists: true for a file");

#ifdef HOST_FS_TEST_SYNC
    if (geteuid() != 0)
    {
        // A file the user can't read, and one in a folder the user can't enter.
        std::string locked = scratch + "/locked.bin";
        check(host_fs_write_file(locked.c_str(), "x", 1), "write the locked file");
        chmod(locked.c_str(), 0);
        check(host_fs_access(locked.c_str()) == HostFsAccess::unreadable, "a file without read permission: unreadable");
        check(host_fs_exists(locked.c_str()), "host_fs_exists: still true for an unreadable file");
        chmod(locked.c_str(), 0600);

        std::string closed = scratch + "/closed";
        check(host_fs_make_directories(closed.c_str()), "make the closed folder");
        check(host_fs_write_file((closed + "/save.srm").c_str(), "x", 1), "write inside it");
        chmod(closed.c_str(), 0);
        check(host_fs_access((closed + "/save.srm").c_str()) == HostFsAccess::unreadable,
              "a file in a folder without permission: unreadable");
        check(host_fs_access(closed.c_str()) == HostFsAccess::unreadable, "a folder without permission: unreadable");
        chmod(closed.c_str(), 0700);
    }

    // host_fs_write_file flushes the temporary file, then the folder.
    g_synced_count = 0;
    g_recording = true;
#endif
    check(host_fs_write_file(file.c_str(), "new contents", 12), "overwrite");
#ifdef HOST_FS_TEST_SYNC
    g_recording = false;
    check(g_synced_count == 2, "two flushes: the file and the folder");
    if (g_synced_count == 2)
    {
        check(ends_with(&g_synced[0], "/there.bin.tmp"), "the temporary file is flushed first, before the rename");
        check(ends_with(&g_synced[1], "host_fs_test") || g_synced[1] == scratch ||
                  g_synced[1].find(scratch) != std::string::npos,
              "the folder is flushed after it");
    }
#endif
    uint8_t* data = nullptr;
    size_t size = 0;
    check(host_fs_read_file(file.c_str(), &data, &size) && size == 12 && std::memcmp(data, "new contents", 12) == 0,
          "the new contents are in place");
    delete[] data;

    return test_result("host_fs");
}
