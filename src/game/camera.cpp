#include "game/camera.hpp"

#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/offsets.hpp"
#include "game/rtti.hpp"

#include <atomic>
#include <cmath>
#include <thread>

namespace camera {
namespace {

std::atomic<std::uintptr_t> g_camera{0};
std::atomic<std::uintptr_t> g_vtable{0};
std::atomic<bool> g_searching{false};
std::thread g_search;
ULONGLONG g_lastSearch = 0;

bool IsUnit(const float (&v)[3])
{
    const float length = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    return std::fabs(length - 1.0f) < 0.05f;
}

// Rejects freed objects and stray copies of the vtable pointer.
bool ReadView(std::uintptr_t address, View& view)
{
    if (!address || memory::ReadOr<std::uintptr_t>(address) != g_vtable)
        return false;

    float matrix[12];
    float farZ = 0;
    if (!memory::Read(address + offsets::spatial::kWorldMatrix, matrix) ||
        !memory::Read(address + offsets::camera::kFovYDeg, view.fovYDeg) ||
        !memory::Read(address + offsets::camera::kNearZ, view.nearZ) ||
        !memory::Read(address + offsets::camera::kFarZ, farZ))
        return false;

    for (int i = 0; i < 3; ++i) {
        view.right[i] = matrix[i];
        view.up[i] = matrix[3 + i];
        view.back[i] = matrix[6 + i];
        view.position[i] = matrix[9 + i];
    }

    return IsUnit(view.right) && IsUnit(view.up) && IsUnit(view.back) && view.fovYDeg > 1.0f &&
           view.fovYDeg < 179.0f && view.nearZ > 0.0f && farZ > view.nearZ;
}

void Search()
{
    g_vtable = rtti::FindVTable("ZHM5MainCamera");
    for (const std::uintptr_t candidate : rtti::FindInstances(g_vtable, 64)) {
        View view;
        if (ReadView(candidate, view)) {
            logger::Write("camera %llX (fov %.1f)", static_cast<unsigned long long>(candidate), view.fovYDeg);
            if (!g_camera)
                g_camera = candidate;
        }
    }
    g_searching = false;
}

} // namespace

void Update(bool wanted)
{
    View view;
    if (!wanted || g_searching || ReadView(g_camera, view))
        return;

    const ULONGLONG now = GetTickCount64();
    if (now - g_lastSearch < 5000)
        return;
    g_lastSearch = now;

    if (g_search.joinable())
        g_search.join();
    g_camera = 0;
    g_searching = true;
    g_search = std::thread(Search);
}

bool Get(View& out)
{
    return ReadView(g_camera, out);
}

std::uintptr_t Address()
{
    return g_camera;
}

void Shutdown()
{
    if (g_search.joinable())
        g_search.join();
}

} // namespace camera
