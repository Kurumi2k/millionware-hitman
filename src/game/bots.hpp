#pragma once
#include <cstdint>
#include <vector>

// "Freeze bots", "No bot action" and "Super stealth".
namespace bots {

// Returns the player's entity, or 0 while it is unknown.
using PlayerEntity = std::uintptr_t (*)();

bool Install(PlayerEntity playerEntity);

// Call once per frame with the actors that are still standing (ZActor addresses) and the
// entities of the downed ones.
void Update(const std::vector<std::uintptr_t>& actors, std::vector<std::uintptr_t> bodies);

} // namespace bots
