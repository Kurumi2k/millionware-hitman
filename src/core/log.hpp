#pragma once
#include <filesystem>

namespace logger {

// Starts a new trainer.log inside `directory`, deleting the previous one.
void Open(const std::filesystem::path& directory);
void Close();

// printf-style, thread safe.
void Write(const char* format, ...);

} // namespace logger
