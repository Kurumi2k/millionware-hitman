#include "game/game.hpp"

#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/camera.hpp"
#include "game/offsets.hpp"
#include "game/rtti.hpp"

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

std::uintptr_t Base()
{
    static const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

std::uintptr_t ActorManager()
{
    return Base() + offsets::kActorManagerRva;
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

// The engine's own interface lookup: find a component of `entity` by type id.
std::uintptr_t QueryInterface(std::uintptr_t entity, std::uintptr_t typeId)
{
    const auto type = ReadOr<std::uintptr_t>(entity);
    const auto array = ReadOr<std::uintptr_t>(type + offsets::entityType::kInterfaces);
    if (!array)
        return 0;

    // { begin, end, capacity }; bit 62 of the third word marks storage held inline.
    const auto marker = ReadOr<std::uint64_t>(array + 0x10);
    const bool isInline = (marker >> 62) & 1;
    const std::uintptr_t begin = isInline ? array : ReadOr<std::uintptr_t>(array);
    const std::uint64_t count = isInline ? (marker & 0xFF) : (ReadOr<std::uintptr_t>(array + 8) - begin) / 16;

    for (std::uint64_t i = 0; i < std::min<std::uint64_t>(count, 256); ++i) {
        if (ReadOr<std::uintptr_t>(begin + i * 16) == typeId)
            return entity + ReadOr<std::int64_t>(begin + i * 16 + 8);
    }
    return 0;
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

bool ReadPosition(std::uintptr_t entity, Vec3& out)
{
    const std::uintptr_t spatial = QueryInterface(entity, Base() + offsets::kSpatialTypeIdRva);
    return spatial && Read(spatial + offsets::spatial::kWorldMatrix + 9 * sizeof(float), out);
}

} // namespace

bool IsSupported(Feature feature)
{
    return feature == Feature::Actors && IsKnownBuild();
}

void Update()
{
    const bool inMission =
        IsKnownBuild() && ReadOr<std::uint32_t>(ActorManager() + offsets::actorManager::kActiveCount) > 0;
    camera::Update(inMission);
}

void Shutdown()
{
    camera::Shutdown();
}

std::vector<Actor> ReadActors()
{
    std::vector<Actor> actors;
    for (const ActorRef& ref : ActiveActors()) {
        Actor actor;
        actor.address = ref.actor;
        if (!ReadPosition(ref.entity, actor.feet))
            continue;
        actor.head = {actor.feet.x, actor.feet.y, actor.feet.z + kActorHeight};
        actor.name = ReadString(ref.actor + offsets::actor::kName);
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

bool TeleportTo(const Actor&)
{
    return false;
}

std::string Status()
{
    if (!IsKnownBuild())
        return "Unknown game build.";

    camera::View view{};
    const bool haveCamera = camera::Get(view);
    char text[256];
    std::snprintf(text, sizeof(text), "active actors: %u\ncamera: %llX\nfov %.1f  pos %.1f %.1f %.1f",
                  ReadOr<std::uint32_t>(ActorManager() + offsets::actorManager::kActiveCount),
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
        const auto health = ReadOr<std::uintptr_t>(ref.actor + offsets::actor::kHealthData);

        logger::Write("actor %zu \"%s\" %llX group %d pos %d %.2f %.2f %.2f hp %d %d", i,
                      ReadString(ref.actor + offsets::actor::kName).c_str(),
                      static_cast<unsigned long long>(ref.actor),
                      ReadOr<int>(ref.actor + offsets::actor::kGroup), havePosition ? 1 : 0, position.x,
                      position.y, position.z, health ? ReadOr<int>(health + 0x78) : -1,
                      health ? ReadOr<int>(health + 0x7C) : -1);

        std::vector<std::uint8_t> bytes(offsets::actor::kSize);
        if (!memory::ReadBytes(ref.actor, bytes.data(), bytes.size()))
            continue;
        std::string hex;
        hex.reserve(bytes.size() * 2);
        for (const std::uint8_t byte : bytes) {
            hex += "0123456789ABCDEF"[byte >> 4];
            hex += "0123456789ABCDEF"[byte & 15];
        }
        logger::Write("raw %zu %s", i, hex.c_str());
    }
    logger::Write("=== end of dump ===");
}

} // namespace game
