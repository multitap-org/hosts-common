// The OS's shared-library loader on Windows (LoadLibraryW). The linked
// libraries and the choice between them and this loader are in
// dynamic_library.cpp; the POSIX loader is dynamic_library_posix.cpp.

#include "dynamic_library_os.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "host_log.h"

// A UTF-16 copy of the UTF-8 `path` (delete[] it), or nullptr if it isn't valid UTF-8.
// Paths are UTF-8 everywhere in our code; Windows wants UTF-16 for non-ASCII paths.
static wchar_t* utf8_to_wide(const char* path)
{
    int wide_length = MultiByteToWideChar(CP_UTF8, 0, path, -1, nullptr, 0);
    if (wide_length <= 0)
    {
        return nullptr;
    }
    wchar_t* wide_path = new wchar_t[static_cast<size_t>(wide_length)];
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, wide_length);
    return wide_path;
}

bool dynamic_library_os_open(DynamicLibrary* library, const char* path)
{
    wchar_t* wide_path = utf8_to_wide(path);
    if (wide_path == nullptr)
    {
        host_log(LogLevel::error, "Invalid UTF-8 in library path: %s", path);
        return false;
    }

    HMODULE module = LoadLibraryW(wide_path);
    delete[] wide_path;

    if (module == nullptr)
    {
        host_log(LogLevel::error, "LoadLibraryW failed for %s (error %lu)", path, GetLastError());
        return false;
    }

    library->handle = reinterpret_cast<void*>(module);
    return true;
}

GenericFunction dynamic_library_os_symbol(const DynamicLibrary* library, const char* name)
{
    FARPROC address = GetProcAddress(reinterpret_cast<HMODULE>(library->handle), name);
    return reinterpret_cast<GenericFunction>(address);
}

void dynamic_library_os_close(DynamicLibrary* library)
{
    FreeLibrary(reinterpret_cast<HMODULE>(library->handle));
    library->handle = nullptr;
}

bool dynamic_library_os_is_loaded(const char* path)
{
    wchar_t* wide_path = utf8_to_wide(path);
    if (wide_path == nullptr)
    {
        return false;
    }
    // GetModuleHandleW doesn't load anything or change the reference count.
    HMODULE module = GetModuleHandleW(wide_path);
    delete[] wide_path;
    return module != nullptr;
}
