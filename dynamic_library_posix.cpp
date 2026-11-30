// The OS's shared-library loader through dlopen (Linux, macOS, Android, web).
// The linked libraries and the choice between them and this loader are in
// dynamic_library.cpp; the Windows loader is dynamic_library_windows.cpp.

#include "dynamic_library_os.h"

#include <dlfcn.h>

#include "host_log.h"

bool dynamic_library_os_open(DynamicLibrary* library, const char* path)
{
    // RTLD_LOCAL: the core's symbols don't leak into the global namespace,
    // which matters once two different cores are loaded in one process.
    // RTLD_NOW: fail here on missing dependencies, not later in the middle of a frame.
    void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr)
    {
        const char* reason = dlerror();
        host_log(LogLevel::error, "dlopen failed: %s", reason != nullptr ? reason : "unknown error");
        return false;
    }

    library->handle = handle;
    return true;
}

GenericFunction dynamic_library_os_symbol(const DynamicLibrary* library, const char* name)
{
    // POSIX guarantees dlsym results can be converted to function pointers.
    void* address = dlsym(library->handle, name);
    return reinterpret_cast<GenericFunction>(address);
}

void dynamic_library_os_close(DynamicLibrary* library)
{
    dlclose(library->handle);
    library->handle = nullptr;
}

bool dynamic_library_os_is_loaded(const char* path)
{
    // RTLD_NOLOAD: only succeeds if it's already loaded (the loader matches
    // the file itself, so other spellings of the path are caught). It still
    // returns a new reference, which we give back right away.
    void* handle = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
    if (handle == nullptr)
    {
        dlerror();   // clear the "not loaded" error so it doesn't show up later
        return false;
    }
    dlclose(handle);
    return true;
}
