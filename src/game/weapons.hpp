#pragma once
#include <cstdint>

// Hooks on the game's firearm code.
namespace weapons {

// Returns the player's entity, or 0 when unknown. Must be callable from any thread.
using PlayerEntity = std::uintptr_t (*)();

// Creates the hooks; call hook::EnableAll() afterwards. Only call on a known game build.
bool Install(PlayerEntity playerEntity);

} // namespace weapons
