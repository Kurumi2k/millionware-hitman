#pragma once
#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace memory {

// Copies game memory, returning false instead of crashing if the address is bad.
inline bool ReadBytes(std::uintptr_t address, void* out, std::size_t size)
{
    __try {
        std::memcpy(out, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                 : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

template <class T>
bool Read(std::uintptr_t address, T& out)
{
    return ReadBytes(address, &out, sizeof(T));
}

// Returns a value-initialised T (0, nullptr) if the read fails.
template <class T>
T ReadOr(std::uintptr_t address)
{
    T value{};
    if (!Read(address, value))
        value = T{};
    return value;
}

} // namespace memory
