#pragma once
#include <cstdint>

// Finds the main gameplay camera and projects world positions with it.
namespace camera {

struct View {
    float right[3];
    float up[3];
    float back[3]; // the camera looks along -back
    float position[3];
    float fovYDeg;
    float nearZ;
};

// Call once per frame. When `wanted` and no camera is known, searches for one in the background.
void Update(bool wanted);

// False if there is no valid camera right now.
bool Get(View& out);

// Address of the camera in use, or 0.
std::uintptr_t Address();

// Waits for a running search. Call before the DLL unloads.
void Shutdown();

} // namespace camera
