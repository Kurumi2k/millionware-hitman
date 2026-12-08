#include "game/camera.hpp"

#include "core/memory.hpp"
#include "game/instance_finder.hpp"
#include "game/offsets.hpp"

#include <cmath>

namespace camera {
namespace {

bool IsUnit(const float (&v)[3])
{
    const float length = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    return std::fabs(length - 1.0f) < 0.05f;
}

// False if the object at `address` does not look like a live camera.
bool ReadView(std::uintptr_t address, View& view)
{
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

InstanceFinder g_camera("ZHM5MainCamera", [](std::uintptr_t address) {
    View view;
    return ReadView(address, view);
});

// This frame's view, read once however many points are projected with it.
View g_view{};
bool g_haveView = false;

} // namespace

void Update(bool inMission)
{
    g_camera.Update(inMission);
    const std::uintptr_t address = g_camera.Get();
    g_haveView = address && ReadView(address, g_view);
}

bool Get(View& out)
{
    if (g_haveView)
        out = g_view;
    return g_haveView;
}

std::uintptr_t Address()
{
    return g_camera.Get();
}

void Shutdown()
{
    g_camera.Shutdown();
}

} // namespace camera
