#include "core/log.hpp"

#include <share.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace logger {
namespace {

std::mutex g_mutex;
std::FILE* g_file = nullptr;

} // namespace

void Open(const std::filesystem::path& directory)
{
    const std::filesystem::path path = directory / L"trainer.log";
    std::error_code error;
    std::filesystem::remove(path, error); // every run starts with a new file

    std::scoped_lock lock(g_mutex);
    // Others may read it while the game is running.
    g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
}

void Close()
{
    std::scoped_lock lock(g_mutex);
    if (g_file) {
        std::fclose(g_file);
        g_file = nullptr;
    }
}

void Write(const char* format, ...)
{
    std::scoped_lock lock(g_mutex);
    if (!g_file)
        return;

    va_list args;
    va_start(args, format);
    std::vfprintf(g_file, format, args);
    va_end(args);

    std::fputc('\n', g_file);
    std::fflush(g_file);
}

} // namespace logger
