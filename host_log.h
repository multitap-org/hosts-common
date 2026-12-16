#pragma once

// Logging for host code. Writes to stderr (to logcat on Android, where stderr
// is thrown away), and to a log file while one is open (host_log_file_open).
//
// Two floors: the program's own lines (host_log, host_log_va) and the lines
// a core logs through its log interface (host_log_core_va, "[core]"), each
// set on its own (piccolo: SETTINGS > GENERAL > LOGGING). Both may be changed
// while other threads log.
//
// Hosts don't link SDL (they will also run as separate processes later),
// so they can't use SDL_Log. This is the host-side equivalent.

#include <cstdarg>
#include <cstdio>

// printf-style format checking for our own variadic functions. On MinGW plain
// `printf` means the old msvcrt printf (no %zu); mingw's stdio.h names the one
// that matches the C runtime actually used (UCRT understands %zu).
#if defined(__MINGW32__)
#define HOST_PRINTF_FORMAT(format_index, first_arg) __attribute__((format(__MINGW_PRINTF_FORMAT, format_index, first_arg)))
#elif defined(__GNUC__)
#define HOST_PRINTF_FORMAT(format_index, first_arg) __attribute__((format(printf, format_index, first_arg)))
#else
#define HOST_PRINTF_FORMAT(format_index, first_arg)
#endif

enum class LogLevel
{
    debug,
    info,
    warning,
    error,
};

// Messages below this level are dropped. Default: LogLevel::info.
void host_log_set_min_level(LogLevel level);

// Whether a line at `level` passes the program's floor.
bool host_log_passes(LogLevel level);

// The cores' lines (host_log_core_va): below `level` dropped, all of them
// with `off`. Default: LogLevel::warning, on. The program's floor doesn't
// apply to them.
void host_log_set_core_min_level(LogLevel level, bool off);

// Whether a core's line at `level` passes the cores' floor (checked before
// formatting it: a core may log every frame).
bool host_log_core_passes(LogLevel level);

// A core's line: "[core] " before it, the cores' floor (not the program's).
void host_log_core_va(LogLevel level, const char* format, va_list args);

// The log file: every line logged from now on is also written to `path`,
// emptied first (truncated). False (logged) when it can't be opened. Another
// open closes the one before.
bool host_log_file_open(const char* path);

// No log file any more (nothing when none is open).
void host_log_file_close();

// A line from another logger (the frontend's own SDL_Log lines) into the
// log file, when one is open; a newline is added if it has none.
void host_log_file_write(const char* line);

// printf-style. A newline is added if `format` doesn't end with one.
void host_log(LogLevel level, const char* format, ...) HOST_PRINTF_FORMAT(2, 3);

// Same as host_log(), for callers that already have a va_list
// (e.g. the libretro log callback). `prefix` may be nullptr.
void host_log_va(LogLevel level, const char* prefix, const char* format, va_list args);
