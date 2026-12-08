#include "game/entity.hpp"

#include "core/memory.hpp"
#include "game/offsets.hpp"

#include <algorithm>

namespace entity {

using memory::ReadOr;

std::uintptr_t ModuleBase()
{
    static const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

// Mirrors the engine's ZEntityImpl::GetID. The word at +8 is either the entity type pointer
// itself, or, when its low bit is set, twice the signed distance to it plus one.
std::uintptr_t Of(std::uintptr_t component)
{
    const std::uintptr_t field = component + 8;
    std::int64_t value = 0;
    if (!memory::Read(field, value))
        return 0;
    return (value & 1) ? field + static_cast<std::uintptr_t>(value >> 1) : field;
}

std::uintptr_t QueryInterface(std::uintptr_t entity, std::uintptr_t typeIdRva)
{
    const std::uintptr_t typeId = ModuleBase() + typeIdRva;
    const auto type = ReadOr<std::uintptr_t>(entity);
    const auto array = ReadOr<std::uintptr_t>(type + offsets::entityType::kInterfaces);
    if (!array)
        return 0;

    // { begin, end, capacity }; bit 62 of the third word marks storage held inline.
    const auto marker = ReadOr<std::uint64_t>(array + 0x10);
    const bool isInline = (marker >> 62) & 1;
    const std::uintptr_t begin = isInline ? array : ReadOr<std::uintptr_t>(array);
    const std::uint64_t count = isInline ? (marker & 0xFF) : (ReadOr<std::uintptr_t>(array + 8) - begin) / 16;

    for (std::uint64_t i = 0; i < std::min<std::uint64_t>(count, 256); ++i) {
        if (ReadOr<std::uintptr_t>(begin + i * 16) == typeId)
            return entity + ReadOr<std::int64_t>(begin + i * 16 + 8);
    }
    return 0;
}

std::uintptr_t Spatial(std::uintptr_t entity)
{
    return QueryInterface(entity, offsets::kSpatialTypeIdRva);
}

} // namespace entity
