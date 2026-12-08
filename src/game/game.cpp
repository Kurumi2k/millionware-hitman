#include "game/game.hpp"

// Game bindings go here as they are reverse engineered. Until then every feature reports
// unsupported, so no code ever reads or writes a guessed address.
namespace game {

bool IsSupported(Feature)
{
    return false;
}

std::vector<Actor> ReadActors()
{
    return {};
}

bool WorldToScreen(const Vec3&, float&, float&)
{
    return false;
}

bool TeleportTo(const Actor&)
{
    return false;
}

} // namespace game
