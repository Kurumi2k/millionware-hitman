#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The only place features learn about HITMAN 2. Nothing outside src/game touches game memory.
namespace game {

enum class Feature {
    Actors, // ESP data and the target list
    InfiniteAmmo,
    AutoPistol,
    NoSpread,
    NoRecoil,
    Chams,
    Airwalk,
    SuperStealth,
    Teleport,
    FreezeBots,
    NoBotAction,
};

// False until the feature has been implemented against the game; the menu greys it out.
bool IsSupported(Feature feature);

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

enum ActorFlag : std::uint32_t {
    kArmed = 1 << 0,
    kEnforcer = 1 << 1,
    kGuard = 1 << 2,
    kAlerted = 1 << 3,
};

struct Actor {
    std::uintptr_t address = 0;
    std::string name;
    Vec3 feet;
    Vec3 head;
    float health = 1.0f; // 0..1
    std::uint32_t flags = 0;
    bool isTarget = false;
};

// Both return nothing/false while Feature::Actors is unsupported.
std::vector<Actor> ReadActors();
bool WorldToScreen(const Vec3& world, float& screenX, float& screenY);

bool TeleportTo(const Actor& actor);

} // namespace game
