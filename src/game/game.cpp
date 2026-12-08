#include "game/game.hpp"

#include "core/hex.hpp"
#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/bots.hpp"
#include "game/camera.hpp"
#include "game/entity.hpp"
#include "game/instance_finder.hpp"
#include "game/meshes.hpp"
#include "game/offsets.hpp"
#include "game/rtti.hpp"
#include "game/weapons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace game {
namespace {

using memory::Read;
using memory::ReadOr;

constexpr float kActorHeight = 1.8f; // world units are metres, Z is up

// How the engine refers to an entity and one of its components.
struct ActorRef {
    std::uintptr_t entity;
    std::uintptr_t actor;
};

InstanceFinder g_player("ZHitman5", [](std::uintptr_t address) {
    return entity::QueryInterface(entity::Of(address), offsets::kHitmanTypeIdRva) == address;
});

std::uintptr_t ActorManager()
{
    return entity::ModuleBase() + offsets::kActorManagerRva;
}

// True only on the executable the offsets were taken from.
bool IsKnownBuild()
{
    static const bool known = [] {
        const std::uintptr_t vtable = rtti::FindVTable("ZActorManager");
        const bool match = vtable && ReadOr<std::uintptr_t>(ActorManager()) == vtable;
        logger::Write(match ? "game build recognised" : "unknown game build, game features disabled");
        return match;
    }();
    return known;
}

// ZString: { length and flag bits, const char* }
std::string ReadString(std::uintptr_t address)
{
    const std::uint32_t length = ReadOr<std::uint32_t>(address) & 0x3FFFFFFF;
    const auto chars = ReadOr<std::uintptr_t>(address + 8);
    char buffer[64];
    const std::size_t size = std::min<std::size_t>(length, sizeof(buffer));
    if (!size || !chars || !memory::ReadBytes(chars, buffer, size))
        return {};
    return std::string(buffer, size);
}

// Whether an engine array { begin, end, capacity } holds anything.
bool HasElements(std::uintptr_t array)
{
    const auto marker = ReadOr<std::uint64_t>(array + 0x10);
    if ((marker >> 62) & 1)
        return (marker & 0xFF) != 0;
    return ReadOr<std::uintptr_t>(array + 8) > ReadOr<std::uintptr_t>(array);
}

std::vector<ActorRef> ActiveActors()
{
    std::vector<ActorRef> actors;
    if (!IsKnownBuild())
        return actors;

    const auto count = ReadOr<std::uint32_t>(ActorManager() + offsets::actorManager::kActiveCount);
    if (count > offsets::actorManager::kCapacity)
        return actors;

    for (std::uint32_t i = 0; i < count; ++i) {
        ActorRef ref{};
        if (Read(ActorManager() + offsets::actorManager::kActiveActors + i * sizeof(ActorRef), ref) &&
            ref.entity && ref.actor)
            actors.push_back(ref);
    }
    return actors;
}

bool ReadPosition(std::uintptr_t actorEntity, Vec3& out)
{
    const std::uintptr_t spatial = entity::Spatial(actorEntity);
    return spatial && Read(spatial + offsets::spatial::kWorldMatrix + 9 * sizeof(float), out);
}

// Dead or unconscious. An unconscious actor keeps its hit points.
bool IsDown(std::uintptr_t actor)
{
    float hitPoints = 0;
    if (Read(actor + offsets::actor::kHitPoints, hitPoints) && hitPoints <= 0.0f)
        return true;
    return ReadOr<int>(actor + offsets::actor::kLifeState) == offsets::actor::kUnconscious;
}

bool ReadActor(const ActorRef& ref, Actor& actor)
{
    namespace field = offsets::actor;

    if (ReadOr<std::uint8_t>(ref.actor + field::kStateFlags) & field::kSpare)
        return false;
    if (!ReadPosition(ref.entity, actor.feet))
        return false;

    actor.address = ref.actor;
    actor.head = {actor.feet.x, actor.feet.y, actor.feet.z + kActorHeight};
    actor.name = ReadString(ref.actor + field::kName);
    // The game's own data has '?' where accented letters were lost. Most were an accented e.
    std::replace(actor.name.begin(), actor.name.end(), '?', 'e');
    actor.isTarget = (ReadOr<std::uint8_t>(ref.actor + field::kRoleFlags) & field::kContractTarget) != 0;

    float hitPoints = 0;
    if (Read(ref.actor + field::kHitPoints, hitPoints))
        actor.health = std::clamp(hitPoints / 100.0f, 0.0f, 1.0f);
    if (IsDown(ref.actor))
        actor.flags |= kDown;
    if (HasElements(ref.actor + field::kEnforcedOutfits))
        actor.flags |= kEnforcer;
    return true;
}

// Moves a ZSpatialEntity through the game's own setter, so dependent state is updated too.
void SetTransform(std::uintptr_t spatial, const float (&matrix)[12])
{
    using SetTransformFn = void (*)(std::uintptr_t, const float*, bool);
    const auto set = reinterpret_cast<SetTransformFn>(entity::ModuleBase() + offsets::kSetTransformRva);
    set(spatial, matrix, true);
}

std::uintptr_t PlayerEntity()
{
    const std::uintptr_t player = g_player.Get();
    return player ? entity::Of(player) : 0;
}

} // namespace

bool Install()
{
    return !IsKnownBuild() || (weapons::Install(&PlayerEntity) && bots::Install(&PlayerEntity) && meshes::Install());
}

bool IsSupported(Feature feature)
{
    switch (feature) {
    case Feature::InfiniteAmmo:
    case Feature::AutoPistol:
    case Feature::NoSpread:
    case Feature::NoRecoil:
    case Feature::FreezeBots:
    case Feature::NoBotAction:
    case Feature::SuperStealth:
    case Feature::Actors:
    case Feature::Targets:
    case Feature::Health:
    case Feature::Flags:
    case Feature::Teleport:
    case Feature::Chams:
        return IsKnownBuild();
    default:
        return false;
    }
}

void Update()
{
    const bool inMission =
        IsKnownBuild() && ReadOr<std::uint32_t>(ActorManager() + offsets::actorManager::kActiveCount) > 0;
    camera::Update(inMission);
    g_player.Update(inMission);

    if (!IsKnownBuild())
        return;
    // Downed actors are kept apart: they must still finish falling when bots are frozen.
    std::vector<std::uintptr_t> standing;
    std::vector<std::uintptr_t> bodies;
    for (const ActorRef& ref : ActiveActors()) {
        if (IsDown(ref.actor))
            bodies.push_back(ref.entity);
        else
            standing.push_back(ref.actor);
    }
    bots::Update(standing, std::move(bodies));

    std::vector<meshes::Character> characters;
    Vec3 position;
    if (const std::uintptr_t player = PlayerEntity(); player && ReadPosition(player, position))
        characters.push_back({position, meshes::kPlayer});
    for (const ActorRef& ref : ActiveActors()) {
        if (!ReadPosition(ref.entity, position))
            continue;
        const bool target =
            (ReadOr<std::uint8_t>(ref.actor + offsets::actor::kRoleFlags) & offsets::actor::kContractTarget) != 0;
        characters.push_back({position, target ? meshes::kTarget : meshes::kOther});
    }
    meshes::SetCharacters(std::move(characters));
}

void Shutdown()
{
    camera::Shutdown();
    g_player.Shutdown();
}

std::vector<Actor> ReadActors()
{
    std::vector<Actor> actors;
    for (const ActorRef& ref : ActiveActors()) {
        Actor actor;
        if (ReadActor(ref, actor))
            actors.push_back(std::move(actor));
    }
    return actors;
}

bool WorldToScreen(const Vec3& world, float screenWidth, float screenHeight, float& screenX, float& screenY)
{
    camera::View view;
    if (screenHeight <= 0 || !camera::Get(view))
        return false;

    const float delta[3] = {world.x - view.position[0], world.y - view.position[1], world.z - view.position[2]};
    const auto dot = [&delta](const float (&axis)[3]) {
        return delta[0] * axis[0] + delta[1] * axis[1] + delta[2] * axis[2];
    };

    const float depth = -dot(view.back);
    if (depth < view.nearZ)
        return false;

    const float halfHeight = depth * std::tan(view.fovYDeg * 0.5f * 3.14159265f / 180.0f);
    const float halfWidth = halfHeight * screenWidth / screenHeight;

    screenX = (1.0f + dot(view.right) / halfWidth) * 0.5f * screenWidth;
    screenY = (1.0f - dot(view.up) / halfHeight) * 0.5f * screenHeight;
    return true;
}

bool TeleportTo(const Actor& actor)
{
    const std::uintptr_t player = g_player.Get();
    if (!player)
        return false;

    // Look the actor up again: the list may have changed since the menu showed it.
    const std::vector<ActorRef> actors = ActiveActors();
    const auto target = std::find_if(actors.begin(), actors.end(),
                                     [&actor](const ActorRef& ref) { return ref.actor == actor.address; });
    Vec3 destination;
    if (target == actors.end() || !ReadPosition(target->entity, destination))
        return false;

    const std::uintptr_t spatial = entity::Spatial(PlayerEntity());
    float matrix[12];
    if (!spatial || !Read(spatial + offsets::spatial::kWorldMatrix, matrix))
        return false;

    // Keep the player's rotation, replace the position.
    matrix[9] = destination.x;
    matrix[10] = destination.y;
    matrix[11] = destination.z;
    SetTransform(spatial, matrix);
    logger::Write("teleported to %s", actor.name.c_str());
    return true;
}

int KillTargets()
{
    std::vector<std::uintptr_t> victims;
    for (const Actor& actor : ReadActors()) {
        // An unconscious target still counts: it has hit points left.
        if (actor.isTarget && ReadOr<float>(actor.address + offsets::actor::kHitPoints) > 0.0f) {
            victims.push_back(actor.address);
            logger::Write("accident kill: %s", actor.name.c_str());
        }
    }
    const int count = static_cast<int>(victims.size());
    bots::KillByAccident(std::move(victims));
    return count;
}

std::string Status()
{
    if (!IsKnownBuild())
        return "Unknown game build.";

    camera::View view{};
    const bool haveCamera = camera::Get(view);
    char text[256];
    std::snprintf(text, sizeof(text), "active actors: %u\nplayer: %llX\ncamera: %llX\nfov %.1f  pos %.1f %.1f %.1f",
                  ReadOr<std::uint32_t>(ActorManager() + offsets::actorManager::kActiveCount),
                  static_cast<unsigned long long>(g_player.Get()),
                  static_cast<unsigned long long>(haveCamera ? camera::Address() : 0), view.fovYDeg,
                  view.position[0], view.position[1], view.position[2]);
    return text;
}

void DumpActors()
{
    if (!IsKnownBuild())
        return;

    std::uint32_t usedSlots = 0;
    for (std::size_t i = 0; i < offsets::actorManager::kCapacity; ++i) {
        if (ReadOr<std::uintptr_t>(ActorManager() + offsets::actorManager::kAllSlots + i * sizeof(ActorRef)))
            ++usedSlots;
    }

    const std::vector<ActorRef> actors = ActiveActors();
    logger::Write("=== dump: %zu active, %u used slots ===", actors.size(), usedSlots);
    logger::Write("%s", Status().c_str());

    for (std::size_t i = 0; i < actors.size(); ++i) {
        const ActorRef& ref = actors[i];
        Vec3 position;
        const bool havePosition = ReadPosition(ref.entity, position);

        logger::Write("actor %zu \"%s\" %llX group %d pos %d %.2f %.2f %.2f hp %.2f", i,
                      ReadString(ref.actor + offsets::actor::kName).c_str(),
                      static_cast<unsigned long long>(ref.actor),
                      ReadOr<int>(ref.actor + offsets::actor::kGroup), havePosition ? 1 : 0, position.x,
                      position.y, position.z, ReadOr<float>(ref.actor + offsets::actor::kHitPoints));

        logger::Write("raw %zu %s", i, memory::Hex(ref.actor, offsets::actor::kSize).c_str());
    }
    logger::Write("=== end of dump ===");
}

} // namespace game
