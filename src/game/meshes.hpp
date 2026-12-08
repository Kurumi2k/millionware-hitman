#pragma once
#include "game/game.hpp"

#include <vector>

// Tells which of the game's draw calls are skinned meshes, which is what characters are made of.
// Only does so while chams are switched on.
namespace meshes {

bool Install();

// True on the calling thread while the game is drawing a skinned mesh.
bool DrawingSkinned();

// Whose body a skinned mesh belongs to. Unknown covers crowds and anything else unmatched.
enum Owner { kUnknown, kPlayer, kTarget, kOther };

// Owner of the mesh being drawn on the calling thread.
Owner DrawingOwner();

struct Character {
    game::Vec3 feet;
    Owner owner;
};

// Where everyone is now. Meshes are matched to characters by position.
void SetCharacters(std::vector<Character> characters);

} // namespace meshes
