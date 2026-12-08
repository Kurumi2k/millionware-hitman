#pragma once

// Tells which of the game's draw calls are skinned meshes, which is what characters are made of.
namespace meshes {

bool Install();

// True on the calling thread while the game is drawing a skinned mesh.
bool DrawingSkinned();

struct Counts {
    unsigned all;
    unsigned skinned;
};

// Mesh draws since the previous call.
Counts TakeCounts();

} // namespace meshes
