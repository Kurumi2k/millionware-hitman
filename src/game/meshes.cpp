#include "game/meshes.hpp"

#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <shared_mutex>

namespace meshes {
namespace {

// Both draw one entry of the loaded mesh table. All four argument registers are passed on.
using DrawMeshFn = void(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth);

// Four register and seven stack arguments, all passed on untouched.
using FillInstanceFn = std::uintptr_t(std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t,
                                      std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t,
                                      std::uintptr_t);

FillInstanceFn* g_originalFillInstance = nullptr;
DrawMeshFn* g_originalDraw = nullptr;
DrawMeshFn* g_originalDrawInstanced = nullptr;

thread_local bool t_skinned = false;
thread_local Owner t_owner = kUnknown;
thread_local std::uintptr_t t_transform = 0; // of the mesh whose constants were last written
std::atomic<unsigned> g_all{0};
std::atomic<unsigned> g_skinned{0};
std::atomic<unsigned> g_owners[kOwners] = {};
std::atomic<float> g_closestToPlayer{-1.0f};

std::shared_mutex g_mutex; // characters are set on the render thread, read while drawing
std::vector<Character> g_characters;

bool MeshPosition(game::Vec3& out)
{
    namespace field = offsets::mesh;
    const auto table = memory::ReadOr<std::uintptr_t>(entity::ModuleBase() + field::kTransformTablePointerRva);
    int index = -1;
    if (!table || !t_transform || !memory::Read(t_transform + field::kTransformIndex, index) || index < 0)
        return false;
    return memory::Read(table + index * field::kTransformRecordSize + field::kTransformPosition, out);
}

// The nearest character standing where the mesh is.
Owner FindOwner()
{
    game::Vec3 at;
    if (!MeshPosition(at))
        return kUnknown;

    Owner owner = kUnknown;
    float nearest = 0.8f; // metres across the ground
    std::shared_lock lock(g_mutex);
    for (const Character& character : g_characters) {
        const float across = std::hypot(at.x - character.feet.x, at.y - character.feet.y);
        if (character.owner == kPlayer) {
            const float closest = g_closestToPlayer.load();
            if (closest < 0 || across < closest)
                g_closestToPlayer = across;
        }
        const float up = at.z - character.feet.z;
        if (across < nearest && up > -1.0f && up < 2.2f) {
            nearest = across;
            owner = character.owner;
        }
    }
    return owner;
}

bool IsSkinned(std::uintptr_t entry)
{
    namespace field = offsets::mesh;
    const auto mesh = memory::ReadOr<std::uintptr_t>(entry + field::kEntryMesh);
    return mesh && memory::ReadOr<std::uintptr_t>(mesh) == entity::ModuleBase() + field::kSkinnedVtableRva &&
           memory::ReadOr<std::uint8_t>(entry + field::kEntryStreamCount) >= 2 &&
           memory::ReadOr<std::uint8_t>(entry + field::kEntryStrides + 1) == field::kWeightStreamStride;
}

// `single` is false when one call draws several characters, which cannot share an owner.
void Run(DrawMeshFn* original, void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth,
         bool single)
{
    t_skinned = IsSkinned(entry);
    g_all.fetch_add(1, std::memory_order_relaxed);
    if (t_skinned) {
        t_owner = single ? FindOwner() : kUnknown;
        g_skinned.fetch_add(1, std::memory_order_relaxed);
        g_owners[t_owner].fetch_add(1, std::memory_order_relaxed);
    }
    original(context, entry, third, fourth);
    t_skinned = false;
    t_transform = 0; // some draws write no transform and must not inherit this one
}

std::uintptr_t HookedFillInstance(std::uintptr_t a, std::uintptr_t b, std::uintptr_t c, std::uintptr_t transform,
                                  std::uintptr_t e, std::uintptr_t f, std::uintptr_t g, std::uintptr_t h,
                                  std::uintptr_t i, std::uintptr_t j, std::uintptr_t k)
{
    t_transform = transform;
    return g_originalFillInstance(a, b, c, transform, e, f, g, h, i, j, k);
}

void HookedDraw(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth)
{
    Run(g_originalDraw, context, entry, third, fourth, true);
}

void HookedDrawInstanced(void* context, std::uintptr_t entry, std::uintptr_t third, std::uintptr_t fourth)
{
    // The third argument is the number of instances.
    Run(g_originalDrawInstanced, context, entry, third, fourth, static_cast<std::uint32_t>(third) == 1);
}

} // namespace

bool Install()
{
    const std::uintptr_t base = entity::ModuleBase();
    return hook::Create("FillInstance", reinterpret_cast<void*>(base + offsets::mesh::kFillInstanceRva),
                        &HookedFillInstance, g_originalFillInstance) &&
           hook::Create("DrawMesh", reinterpret_cast<void*>(base + offsets::mesh::kDrawRva), &HookedDraw,
                        g_originalDraw) &&
           hook::Create("DrawMeshInstanced", reinterpret_cast<void*>(base + offsets::mesh::kDrawInstancedRva),
                        &HookedDrawInstanced, g_originalDrawInstanced);
}

bool DrawingSkinned()
{
    return t_skinned;
}

Owner DrawingOwner()
{
    return t_owner;
}

void SetCharacters(std::vector<Character> characters)
{
    std::unique_lock lock(g_mutex);
    g_characters.swap(characters);
}

Counts TakeCounts()
{
    Counts counts{g_all.exchange(0), g_skinned.exchange(0), {}, g_closestToPlayer.exchange(-1.0f)};
    for (int i = 0; i < kOwners; ++i)
        counts.owners[i] = g_owners[i].exchange(0);
    return counts;
}

} // namespace meshes
