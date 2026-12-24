// Linked libraries, and the choice between them and the OS's loader. The OS
// loader is dynamic_library_posix.cpp or dynamic_library_windows.cpp
// (hosts-common's CMakeLists.txt picks one).

#include "dynamic_library.h"

#include <atomic>
#include <cstring>

#include "dynamic_library_os.h"
#include "host_log.h"

// ---------------------------------------------------------------------------
// Linked libraries (every platform)
// ---------------------------------------------------------------------------

struct LinkedEntry
{
    LinkedLibrary        library = {};
    std::atomic<int32_t> open_count{0};   // opens not closed yet (dynamic_library_is_loaded)
};

// Global because a linked library is part of the program itself, like the
// OS loader's own list of open libraries: there is one, and callers only give
// a path. The list is set once at the start, before anything opens a library
// (dynamic_library_set_linked), and only read after that. The counts change
// with every open and close, and a program may load cores on several threads,
// so they are atomics.
static LinkedEntry g_linked[DYNAMIC_LIBRARY_LINKED_MAX] = {};
static int32_t     g_linked_count                       = 0;

void dynamic_library_set_linked(const LinkedLibrary* libraries, int32_t count)
{
    g_linked_count = 0;
    for (int32_t i = 0; i < count; i++)
    {
        if (g_linked_count == DYNAMIC_LIBRARY_LINKED_MAX)
        {
            host_log(LogLevel::error, "Too many linked libraries: %s ignored", libraries[i].file_name);
            continue;
        }
        g_linked[g_linked_count].library = libraries[i];
        g_linked[g_linked_count].open_count = 0;
        g_linked_count++;
    }
}

// The file name part of a path (after the last slash or backslash).
static const char* file_name_of(const char* path)
{
    const char* name = path;
    for (const char* c = path; *c != '\0'; c++)
    {
        if (*c == '/' || *c == '\\')
        {
            name = c + 1;
        }
    }
    return name;
}

// The linked library `path` names, or nullptr.
static LinkedEntry* find_linked(const char* path)
{
    const char* name = file_name_of(path);
    for (int32_t i = 0; i < g_linked_count; i++)
    {
        if (std::strcmp(g_linked[i].library.file_name, name) == 0)
        {
            return &g_linked[i];
        }
    }
    return nullptr;
}

static GenericFunction linked_symbol(const LinkedEntry* entry, const char* name)
{
    for (int32_t i = 0; i < entry->library.symbol_count; i++)
    {
        if (std::strcmp(entry->library.symbols[i].name, name) == 0)
        {
            return entry->library.symbols[i].function;
        }
    }
    return nullptr;
}

bool dynamic_library_open(DynamicLibrary* library, const char* path)
{
    LinkedEntry* entry = find_linked(path);
    if (entry != nullptr)
    {
        entry->open_count++;
        library->handle = entry;
        library->linked = true;
        return true;
    }
    library->linked = false;
    return dynamic_library_os_open(library, path);
}

GenericFunction dynamic_library_symbol(const DynamicLibrary* library, const char* name)
{
    if (library->handle == nullptr)
    {
        return nullptr;
    }
    if (library->linked)
    {
        return linked_symbol(static_cast<const LinkedEntry*>(library->handle), name);
    }
    return dynamic_library_os_symbol(library, name);
}

void dynamic_library_close(DynamicLibrary* library)
{
    if (library->handle == nullptr)
    {
        return;
    }
    if (library->linked)
    {
        static_cast<LinkedEntry*>(library->handle)->open_count--;
        library->handle = nullptr;
        library->linked = false;
        return;
    }
    dynamic_library_os_close(library);
}

bool dynamic_library_is_loaded(const char* path)
{
    const LinkedEntry* entry = find_linked(path);
    if (entry != nullptr)
    {
        return entry->open_count > 0;
    }
    return dynamic_library_os_is_loaded(path);
}
