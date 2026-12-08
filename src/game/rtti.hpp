#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Locates game classes by their C++ RTTI names, so no hardcoded addresses are needed.
namespace rtti {

// Address of the primary vtable of `className` (e.g. "ZActor") in the main exe, or 0.
std::uintptr_t FindVTable(const char* className);

// Addresses in private writable memory holding that vtable pointer. These are candidate
// objects: stale or coincidental hits are possible. Slow, do not call every frame.
std::vector<std::uintptr_t> FindInstances(std::uintptr_t vtable, std::size_t limit);

} // namespace rtti
