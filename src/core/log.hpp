#pragma once
#include <filesystem>

namespace logger {

// Opens trainer.log inside `directory`, truncating any previous run.
void Open(const std::filesystem::path& directory);
void Close();

// printf-style, thread safe.
void Write(const char* format, ...);

} // namespace logger
