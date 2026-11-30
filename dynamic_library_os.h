// Internal: the four functions each OS file (dynamic_library_posix.cpp,
// dynamic_library_windows.cpp) implements for dynamic_library.cpp. Do not
// include it from anywhere else; the public API is dynamic_library.h.

#pragma once

#include "dynamic_library.h"

bool            dynamic_library_os_open(DynamicLibrary* library, const char* path);
GenericFunction dynamic_library_os_symbol(const DynamicLibrary* library, const char* name);
void            dynamic_library_os_close(DynamicLibrary* library);
bool            dynamic_library_os_is_loaded(const char* path);
