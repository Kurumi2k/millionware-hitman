#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The only place features learn about HITMAN 2. Nothing outside src/game touches game memory.
namespace game {

enum class Feature {
    Actors,  // ESP boxes and names
    Targets, // knowing which actors are mission targets
    Health,
    Flags,
    InfiniteAmmo,
    AutoPistol,
    NoSpread,
    NoRecoil,
    Chams,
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
    kEnforcer = 1 << 0, // has outfits they can see through
    kDown = 1 << 1,     // dead or unconscious
};

struct Actor {
    std::uintptr_t address = 0;
    std::string name;
    Vec3 feet;
    Vec3 head;
    float health = -1.0f; // 0..1, negative when unknown
    std::uint32_t flags = 0;
    bool isTarget = false;
};

// Creates the game hooks; call hook::EnableAll() afterwards. Succeeds without doing anything
// on an unknown game build.
bool Install();

// Call once per rendered frame.
void Update();

// Call before the DLL unloads.
void Shutdown();

std::vector<Actor> ReadActors();
bool WorldToScreen(const Vec3& world, float screenWidth, float screenHeight, float& screenX, float& screenY);

// Moves the player to the actor. False if the player or actor cannot be found.
bool TeleportTo(const Actor& actor);

// Kills every living target as an accident. Returns how many there were.
int KillTargets();

// One line describing what is currently being read, for the Debug tab.
std::string Status();

// Writes every active actor, including its raw memory, to the log.
void DumpActors();

// Writes the raw memory of the player and weapon objects to the log. Takes a few seconds.
void DumpWeapons();

} // namespace game
