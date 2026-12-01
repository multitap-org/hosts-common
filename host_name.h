#pragma once

// The machine's own name, for naming this device to others (pairing, the
// network list). No SDL. The OS's half is host_name_posix.cpp or
// host_name_windows.cpp (CMakeLists.txt picks one).

#include <cstddef>

// This machine's host name into `out` as UTF-8 (GetComputerNameW on Windows,
// gethostname elsewhere), always ended, cut to fit `capacity` without
// splitting a UTF-8 character. False, and `out` empty, when there is none to
// show: Android and the browser have no host name worth showing, and the
// call can fail.
bool platform_host_name(char* out, size_t capacity);
