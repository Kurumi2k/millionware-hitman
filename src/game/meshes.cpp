#include "game/meshes.hpp"

#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

#include <array>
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
thread_local bool t_reflected = false;       // ...and whether its camera is a mirror image
std::atomic<unsigned> g_all{0};
std::atomic<unsigned> g_skinned{0};
std::atomic<unsigned> g_owners[kOwners] = {};
std::atomic<float> g_closestToPlayer{-1.0f};
std::atomic<unsigned> g_reflected{0};
std::atomic<int> g_handedness{0}; // which way round most cameras are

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

using Matrix = std::array<float, 16>;

float Determinant(const Matrix& m)
{
    const float a = m[0] * m[5] - m[1] * m[4], b = m[0] * m[6] - m[2] * m[4], c = m[0] * m[7] - m[3] * m[4];
    const float d = m[1] * m[6] - m[2] * m[5], e = m[1] * m[7] - m[3] * m[5], f = m[2] * m[7] - m[3] * m[6];
    const float g = m[8] * m[13] - m[9] * m[12], h = m[8] * m[14] - m[10] * m[12], i = m[8] * m[15] - m[11] * m[12];
    const float j = m[9] * m[14] - m[10] * m[13], k = m[9] * m[15] - m[11] * m[13], l = m[10] * m[15] - m[11] * m[14];
    return a * l - b * k + c * j + d * i - e * h + f * g;
}

// Reflections are drawn by a mirrored camera, whose matrix has the opposite orientation to the
// main one. Most draws belong to the main camera, so the rarer orientation is the reflection.
bool IsReflection(std::uintptr_t cameraMatrix)
{
    Matrix matrix;
    if (!memory::Read(cameraMatrix, matrix))
        return false;
    const bool negative = Determinant(matrix) < 0;

    const int balance = g_handedness.load(std::memory_order_relaxed);
    if (negative && balance > -10000)
        g_handedness.fetch_sub(1, std::memory_order_relaxed);
    else if (!negative && balance < 10000)
        g_handedness.fetch_add(1, std::memory_order_relaxed);
    return negative != (balance < 0);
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
        if (t_reflected)
            g_reflected.fetch_add(1, std::memory_order_relaxed);
    }
    original(context, entry, third, fourth);
    t_skinned = false;
    t_transform = 0; // some draws write no transform and must not inherit this one
    t_reflected = false;
}

std::uintptr_t HookedFillInstance(std::uintptr_t a, std::uintptr_t camera, std::uintptr_t c, std::uintptr_t transform,
                                  std::uintptr_t e, std::uintptr_t f, std::uintptr_t g, std::uintptr_t h,
                                  std::uintptr_t i, std::uintptr_t j, std::uintptr_t k)
{
    t_transform = transform;
    t_reflected = IsReflection(camera);
    return g_originalFillInstance(a, camera, c, transform, e, f, g, h, i, j, k);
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

bool DrawingReflection()
{
    return t_reflected;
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
    counts.reflected = g_reflected.exchange(0);
    return counts;
}

} // namespace meshes
