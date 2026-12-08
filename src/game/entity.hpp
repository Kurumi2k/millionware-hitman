#pragma once
#include <cstdint>

// Glacier entity access. An "entity" is the address of its type pointer; components such as
// ZActor or ZSpatialEntity sit at fixed distances from it, listed by the entity type.
namespace entity {

std::uintptr_t ModuleBase();

// The engine's interface lookup: the component with the given type id, or 0.
std::uintptr_t QueryInterface(std::uintptr_t entity, std::uintptr_t typeIdRva);

// The entity's ZSpatialEntity component, or 0.
std::uintptr_t Spatial(std::uintptr_t entity);

// The entity a component belongs to, for components deriving from ZEntityImpl.
constexpr std::uintptr_t Of(std::uintptr_t component)
{
    return component + 8;
}

} // namespace entity
