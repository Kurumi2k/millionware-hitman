#include "game/rtti.hpp"

#include <Windows.h>

#include <cstring>
#include <string>
#include <string_view>

namespace rtti {
namespace {

// x64 MSVC layout; the p* members are offsets from the module base.
struct CompleteObjectLocator {
    std::uint32_t signature;
    std::uint32_t offset;
    std::uint32_t cdOffset;
    std::uint32_t pTypeDescriptor;
    std::uint32_t pClassDescriptor;
    std::uint32_t pSelf;
};

struct Range {
    const std::uint8_t* begin = nullptr;
    std::size_t size = 0;
};

Range FindSection(const std::uint8_t* base, const char* name)
{
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (std::strncmp(reinterpret_cast<const char*>(section->Name), name, IMAGE_SIZEOF_SHORT_NAME) == 0)
            return {base + section->VirtualAddress, section->Misc.VirtualSize};
    }
    return {};
}

// Copies the matches within one region into `out`. SEH because the game may free the
// memory while we read it; no C++ objects with destructors are allowed in here.
std::size_t ScanRegion(const std::uintptr_t* words, std::size_t count, std::uintptr_t value,
                       std::uintptr_t* out, std::size_t capacity)
{
    std::size_t found = 0;
    __try {
        for (std::size_t i = 0; i < count && found < capacity; ++i) {
            if (words[i] == value)
                out[found++] = reinterpret_cast<std::uintptr_t>(words + i);
        }
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                 : EXCEPTION_CONTINUE_SEARCH) {
    }
    return found;
}

} // namespace

std::uintptr_t FindVTable(const char* className)
{
    const auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
    const Range data = FindSection(base, ".data");
    const Range rdata = FindSection(base, ".rdata");
    if (!data.size || !rdata.size)
        return 0;

    // The type descriptor is { vftable*, spare*, char name[] }.
    const std::string mangled = std::string(".?AV") + className + "@@";
    const std::string_view haystack(reinterpret_cast<const char*>(data.begin), data.size);
    const std::size_t name = haystack.find(std::string_view(mangled.c_str(), mangled.size() + 1));
    if (name == std::string_view::npos || name < 16)
        return 0;
    const auto descriptor = static_cast<std::uint32_t>(data.begin + name - 16 - base);

    for (std::size_t at = 0; at + sizeof(CompleteObjectLocator) <= rdata.size; at += 4) {
        const auto* locator = reinterpret_cast<const CompleteObjectLocator*>(rdata.begin + at);
        if (locator->signature != 1 || locator->offset != 0 || locator->pTypeDescriptor != descriptor ||
            locator->pSelf != static_cast<std::uint32_t>(rdata.begin + at - base))
            continue;

        // The slot just before a vtable points at its locator.
        const auto wanted = reinterpret_cast<std::uintptr_t>(locator);
        const auto* words = reinterpret_cast<const std::uintptr_t*>(rdata.begin);
        for (std::size_t i = 0; i < rdata.size / sizeof(std::uintptr_t); ++i) {
            if (words[i] == wanted)
                return reinterpret_cast<std::uintptr_t>(words + i + 1);
        }
    }
    return 0;
}

std::vector<std::uintptr_t> FindInstances(std::uintptr_t vtable, std::size_t limit)
{
    std::vector<std::uintptr_t> results(limit);
    std::size_t found = 0;
    if (!vtable)
        limit = 0;

    // Our own stack holds copies of the value we are looking for; never report those.
    ULONG_PTR stackLow = 0;
    ULONG_PTR stackHigh = 0;
    GetCurrentThreadStackLimits(&stackLow, &stackHigh);

    MEMORY_BASIC_INFORMATION info{};
    const std::uint8_t* address = nullptr;
    while (found < limit && VirtualQuery(address, &info, sizeof(info)) == sizeof(info)) {
        const auto region = reinterpret_cast<ULONG_PTR>(info.BaseAddress);
        const bool ownStack = region >= stackLow && region < stackHigh;
        if (!ownStack && info.State == MEM_COMMIT && info.Type == MEM_PRIVATE && info.Protect == PAGE_READWRITE) {
            found += ScanRegion(static_cast<const std::uintptr_t*>(info.BaseAddress),
                                info.RegionSize / sizeof(std::uintptr_t), vtable, results.data() + found,
                                limit - found);
        }
        address = static_cast<const std::uint8_t*>(info.BaseAddress) + info.RegionSize;
    }

    results.resize(found);
    return results;
}

} // namespace rtti
