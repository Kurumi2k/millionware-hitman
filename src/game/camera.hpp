#pragma once
#include <cstdint>

// Finds the main gameplay camera and reads its view.
namespace camera {

struct View {
    float right[3];
    float up[3];
    float back[3]; // the camera looks along -back
    float position[3];
    float fovYDeg;
    float nearZ;
};

// Call once per frame.
void Update(bool inMission);

// False if there is no valid camera right now.
bool Get(View& out);

// Address of the camera in use, or 0.
std::uintptr_t Address();

// Call before the DLL unloads.
void Shutdown();

} // namespace camera
