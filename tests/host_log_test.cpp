// host_log: the program's floor and the cores' floor apart (a core's lines
// pass only theirs; OFF drops them all), and the log file: emptied when
// opened, every logged line in it, nothing once closed.

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

#include "host_fs.h"
#include "host_log.h"

static int g_failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what);
        g_failures++;
    }
}

static void core_line(LogLevel level, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    host_log_core_va(level, format, args);
    va_end(args);
}

static std::string read_all(const std::string& path)
{
    std::string text;
    FILE* file = std::fopen(path.c_str(), "r");
    if (file == nullptr)
    {
        return text;
    }
    char buffer[512];
    size_t got = 0;
    while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        text.append(buffer, got);
    }
    std::fclose(file);
    return text;
}

static bool has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

int main(int argc, char** argv)
{
    // The defaults: the program from INFO, the cores from WARNINGS.
    check(host_log_passes(LogLevel::info) && !host_log_passes(LogLevel::debug), "default: the program from INFO");
    check(host_log_core_passes(LogLevel::warning) && !host_log_core_passes(LogLevel::info), "default: the cores from WARNINGS");

    host_log_set_min_level(LogLevel::error);
    check(!host_log_passes(LogLevel::warning) && host_log_passes(LogLevel::error), "program: ERRORS only");
    check(host_log_core_passes(LogLevel::warning), "program's floor: not the cores'");
    host_log_set_core_min_level(LogLevel::debug, false);
    check(host_log_core_passes(LogLevel::debug) && !host_log_passes(LogLevel::info), "cores: DEBUG, the program's apart");
    host_log_set_core_min_level(LogLevel::debug, true);
    check(!host_log_core_passes(LogLevel::error), "cores: OFF drops even errors");

    if (argc < 2)
    {
        std::printf("FAIL no scratch folder\n");
        return 1;
    }
    std::string folder = argv[1];
    host_fs_make_directories(folder.c_str());
    std::string path = folder + "/test.log";
    FILE* old = std::fopen(path.c_str(), "w");
    if (old != nullptr)
    {
        std::fputs("an old run\n", old);
        std::fclose(old);
    }
    host_log_set_min_level(LogLevel::info);
    host_log_set_core_min_level(LogLevel::warning, false);
    check(host_log_file_open(path.c_str()), "file: opened");
    host_log(LogLevel::info, "program line %d", 1);
    host_log(LogLevel::debug, "hidden program line");
    core_line(LogLevel::warning, "core warning %d", 2);
    core_line(LogLevel::info, "core info, every frame");
    host_log_file_write("a frontend line");
    host_log_file_close();
    host_log(LogLevel::info, "after the close");
    std::string text = read_all(path);
    check(!has(text, "an old run"), "file: emptied when opened");
    check(has(text, "[info] program line 1\n"), "file: the program's line");
    check(!has(text, "hidden program line"), "file: below the floor, not in it");
    check(has(text, "[warn] [core] core warning 2\n"), "file: a core's line, [core]");
    check(!has(text, "every frame"), "file: a core's line below its floor, not in it");
    check(has(text, "a frontend line\n"), "file: another logger's line, a newline added");
    check(!has(text, "after the close"), "file: nothing once closed");

    if (g_failures == 0)
    {
        std::printf("host log: all checks passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
