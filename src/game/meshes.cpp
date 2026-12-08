#include "game/meshes.hpp"

#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

#include <atomic>
#include <cstdint>

namespace meshes {
namespace {

// Both draw one entry of the loaded mesh table. All four argument registers are passed on.
using DrawMeshFn = void(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth);

DrawMeshFn* g_originalDraw = nullptr;
DrawMeshFn* g_originalDrawInstanced = nullptr;

thread_local bool t_skinned = false;
std::atomic<unsigned> g_all{0};
std::atomic<unsigned> g_skinned{0};

bool IsSkinned(std::uintptr_t entry)
{
    namespace field = offsets::mesh;
    const auto mesh = memory::ReadOr<std::uintptr_t>(entry + field::kEntryMesh);
    return mesh && memory::ReadOr<std::uintptr_t>(mesh) == entity::ModuleBase() + field::kSkinnedVtableRva &&
           memory::ReadOr<std::uint8_t>(entry + field::kEntryStreamCount) >= 2 &&
           memory::ReadOr<std::uint8_t>(entry + field::kEntryStrides + 1) == field::kWeightStreamStride;
}

void Run(DrawMeshFn* original, void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth)
{
    t_skinned = IsSkinned(entry);
    g_all.fetch_add(1, std::memory_order_relaxed);
    if (t_skinned)
        g_skinned.fetch_add(1, std::memory_order_relaxed);
    original(context, entry, third, fourth);
    t_skinned = false;
}

void HookedDraw(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth)
{
    Run(g_originalDraw, context, entry, third, fourth);
}

void HookedDrawInstanced(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth)
{
    Run(g_originalDrawInstanced, context, entry, third, fourth);
}

} // namespace

bool Install()
{
    const std::uintptr_t base = entity::ModuleBase();
    return hook::Create("DrawMesh", reinterpret_cast<void*>(base + offsets::mesh::kDrawRva), &HookedDraw,
                        g_originalDraw) &&
           hook::Create("DrawMeshInstanced", reinterpret_cast<void*>(base + offsets::mesh::kDrawInstancedRva),
                        &HookedDrawInstanced, g_originalDrawInstanced);
}

bool DrawingSkinned()
{
    return t_skinned;
}

Counts TakeCounts()
{
    return {g_all.exchange(0), g_skinned.exchange(0)};
}

} // namespace meshes
