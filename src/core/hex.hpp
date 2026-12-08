#pragma once
#include "core/memory.hpp"

#include <string>

namespace memory {

// Hex text of up to `size` bytes, stopping early at the first unreadable block.
inline std::string Hex(std::uintptr_t address, std::size_t size)
{
    constexpr std::size_t kBlock = 0x40;
    std::string text;
    text.reserve(size * 2);

    std::uint8_t block[kBlock];
    for (std::size_t offset = 0; offset < size; offset += kBlock) {
        const std::size_t count = size - offset < kBlock ? size - offset : kBlock;
        if (!ReadBytes(address + offset, block, count))
            break;
        for (std::size_t i = 0; i < count; ++i) {
            text += "0123456789ABCDEF"[block[i] >> 4];
            text += "0123456789ABCDEF"[block[i] & 15];
        }
    }
    return text;
}

} // namespace memory
