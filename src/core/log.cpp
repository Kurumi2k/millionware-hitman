#include "core/log.hpp"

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
    std::scoped_lock lock(g_mutex);
    _wfopen_s(&g_file, (directory / L"trainer.log").c_str(), L"w");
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
