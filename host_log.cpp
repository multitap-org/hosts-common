#include "host_log.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "host_fs.h"

#ifdef __ANDROID__
#include <android/log.h>
#endif

// The only globals in this file: the floors and the log file. Logging has
// no context to carry them (a libretro core's log callback has no userdata),
// and every thread logs. The floors are atomics (set from the main thread,
// read by any); the file is behind its lock.
static std::atomic<int> g_min_level{static_cast<int>(LogLevel::info)};
static std::atomic<int> g_core_min_level{static_cast<int>(LogLevel::warning)};
static std::atomic<bool> g_core_off{false};
static std::mutex g_file_lock;
static FILE* g_file = nullptr;

void host_log_set_min_level(LogLevel level)
{
    g_min_level.store(static_cast<int>(level));
}

bool host_log_passes(LogLevel level)
{
    return static_cast<int>(level) >= g_min_level.load();
}

void host_log_set_core_min_level(LogLevel level, bool off)
{
    g_core_min_level.store(static_cast<int>(level));
    g_core_off.store(off);
}

bool host_log_core_passes(LogLevel level)
{
    return !g_core_off.load() && static_cast<int>(level) >= g_core_min_level.load();
}

bool host_log_file_open(const char* path)
{
    FILE* file = host_fs_open_stdio(path, "w");   // emptied: this run's lines only (a UTF-8 path)
    if (file == nullptr)
    {
        host_log(LogLevel::error, "Log file: couldn't open %s", path);
        return false;
    }
    {
        std::lock_guard<std::mutex> guard(g_file_lock);
        if (g_file != nullptr)
        {
            std::fclose(g_file);
        }
        g_file = file;
    }
    host_log(LogLevel::info, "Log file: %s", path);
    return true;
}

void host_log_file_close()
{
    std::lock_guard<std::mutex> guard(g_file_lock);
    if (g_file != nullptr)
    {
        std::fclose(g_file);
        g_file = nullptr;
    }
}

// One whole line into the file (flushed: the lines before a crash are the
// ones that matter).
static void file_line(const char* level, const char* prefix, const char* message)
{
    std::lock_guard<std::mutex> guard(g_file_lock);
    if (g_file == nullptr)
    {
        return;
    }
    size_t length = std::strlen(message);
    bool has_newline = length > 0 && message[length - 1] == '\n';
    std::fprintf(g_file, "%s%s%s%s", level, prefix, message, has_newline ? "" : "\n");
    std::fflush(g_file);
}

void host_log_file_write(const char* line)
{
    file_line("", "", line);
}

static const char* level_name(LogLevel level)
{
    switch (level)
    {
        case LogLevel::debug:   return "debug";
        case LogLevel::info:    return "info";
        case LogLevel::warning: return "warn";
        case LogLevel::error:   return "error";
    }
    return "?";
}

// A line that passed its floor: to stderr (logcat), and the log file.
static void write_line(LogLevel level, const char* prefix, const char* format, va_list args)
{
    // Format into one buffer first so the line is written with a single call
    // and doesn't get interleaved with output from other threads.
    char message[2048] = {};
    vsnprintf(message, sizeof(message), format, args);
    const char* shown_prefix = prefix != nullptr ? prefix : "";

    char level_tag[16] = {};
    std::snprintf(level_tag, sizeof(level_tag), "[%s] ", level_name(level));
    file_line(level_tag, shown_prefix, message);

#ifdef __ANDROID__
    // Android throws stderr away: the line goes to logcat instead, under the
    // tag SDL_Log uses for the app's own lines ("SDL/APP"), so one filter
    // (adb logcat -s SDL/APP) shows the frontend's and the libraries' lines
    // together, in order.
    android_LogPriority priority = ANDROID_LOG_INFO;
    switch (level)
    {
        case LogLevel::debug:   priority = ANDROID_LOG_DEBUG; break;
        case LogLevel::info:    priority = ANDROID_LOG_INFO; break;
        case LogLevel::warning: priority = ANDROID_LOG_WARN; break;
        case LogLevel::error:   priority = ANDROID_LOG_ERROR; break;
    }
    __android_log_print(priority, "SDL/APP", "%s%s", shown_prefix, message);
#else
    size_t length = std::strlen(message);
    bool has_newline = length > 0 && message[length - 1] == '\n';
    std::fprintf(stderr, "%s%s%s%s", level_tag, shown_prefix, message, has_newline ? "" : "\n");
#endif
}

void host_log_va(LogLevel level, const char* prefix, const char* format, va_list args)
{
    if (!host_log_passes(level))
    {
        return;
    }
    write_line(level, prefix, format, args);
}

void host_log_core_va(LogLevel level, const char* format, va_list args)
{
    if (!host_log_core_passes(level))
    {
        return;
    }
    write_line(level, "[core] ", format, args);
}

void host_log(LogLevel level, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    host_log_va(level, nullptr, format, args);
    va_end(args);
}
