#include "game/bots.hpp"

#include "config/settings.hpp"
#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

#include <algorithm>
#include <mutex>
#include <shared_mutex>

namespace bots {
namespace {

// The actor manager's per-frame steps, and the update of one animated entity.
using ActorStepFn = void(void* manager, const void* time);
using AnimateFn = void(std::uintptr_t morphemeEntity, const void* time);
using SetPerceptibleFn = void(std::uintptr_t record, bool perceptible);
using AddSoundFn = bool(void* sensor, void* event, bool assignId);
using AccidentKillFn = void(std::uintptr_t actor, std::uint64_t* item, std::uint64_t* setpiece, int damageEvent,
                            int unused);

PlayerEntity g_playerEntity = nullptr;

ActorStepFn* g_originalKnowledge = nullptr;
ActorStepFn* g_originalBehaviour = nullptr;
AnimateFn* g_originalAnimate = nullptr;
AddSoundFn* g_originalAddSound = nullptr;

// Stands in for the frame's time event: no time has passed.
alignas(16) const unsigned char kNoTime[0x40] = {};

// Animation entities of the standing actors and entities of the downed ones, both sorted.
// Written on the render thread and read by the game's update.
std::shared_mutex g_mutex;
std::vector<std::uintptr_t> g_animations;
std::vector<std::uintptr_t> g_bodies;
std::vector<std::uintptr_t> g_victims; // waiting for the game's update thread

bool Frozen()
{
    return g_settings.misc.freezeBots;
}

// A frozen bot must not decide anything either.
bool Passive()
{
    return Frozen() || g_settings.misc.noBotAction;
}

// Takes the player and downed bodies out of what the AI can perceive, or puts them back. Runs
// on the game's update thread, because the setter notifies the AI immediately.
void UpdatePerception()
{
    namespace field = offsets::perception;
    static std::vector<std::uintptr_t> hidden; // records this has switched off
    static bool reported = false;

    const bool hide = g_settings.misc.superStealth.IsOn();
    if (!hide)
        reported = false;
    if (!hide && hidden.empty())
        return;

    const std::uintptr_t player = g_playerEntity();
    const std::uintptr_t base = entity::ModuleBase();
    const auto registry = memory::ReadOr<std::uintptr_t>(base + field::kRegistryPointerRva);
    const auto count = registry ? memory::ReadOr<std::uint32_t>(registry + field::kCount) : 0;
    if (!player || count > field::kCapacity)
        return;

    const auto setPerceptible = reinterpret_cast<SetPerceptibleFn*>(base + field::kSetPerceptibleRva);
    int playerRecords = 0;
    int bodyRecords = 0;
    std::shared_lock lock(g_mutex);
    // Only records still in the registry are touched, so none can be stale.
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto record = memory::ReadOr<std::uintptr_t>(registry + i * sizeof(std::uintptr_t));
        const auto ref = record ? memory::ReadOr<std::uintptr_t>(record + field::kEntityRef) : 0;
        const auto owner = ref ? memory::ReadOr<std::uintptr_t>(ref) : 0;
        if (!owner)
            continue;

        const auto known = std::find(hidden.begin(), hidden.end(), record);
        if (!hide) {
            if (known != hidden.end())
                setPerceptible(record, true);
            continue;
        }

        const bool isPlayer = owner == player;
        if (!isPlayer && !std::binary_search(g_bodies.begin(), g_bodies.end(), owner)) {
            // Woken up: others must be able to see this actor again.
            if (known != hidden.end()) {
                setPerceptible(record, true);
                hidden.erase(known);
            }
            continue;
        }
        ++(isPlayer ? playerRecords : bodyRecords);
        if (memory::ReadOr<std::uint8_t>(record + field::kPerceptible)) {
            setPerceptible(record, false);
            if (known == hidden.end())
                hidden.push_back(record);
        }
    }

    if (!hide) {
        hidden.clear();
    } else if (!reported) {
        logger::Write("super stealth: %d player and %d body records among %u", playerRecords, bodyRecords, count);
        reported = true;
    }
}

// Runs on the game's update thread, as the game's own scripted deaths do.
void KillVictims()
{
    std::vector<std::uintptr_t> victims;
    {
        std::unique_lock lock(g_mutex);
        victims.swap(g_victims);
    }
    const auto kill = reinterpret_cast<AccidentKillFn*>(entity::ModuleBase() + offsets::kAccidentKillRva);
    for (const std::uintptr_t actor : victims) {
        std::uint64_t item[2] = {};
        std::uint64_t setpiece = 0;
        kill(actor, item, &setpiece, 0, 0);
        logger::Write("accident kill: %llX now has %.0f hit points", static_cast<unsigned long long>(actor),
                      memory::ReadOr<float>(actor + offsets::actor::kHitPoints));
    }
}

// What actors see, hear and remember. Never skipped: hits on actors are processed here too,
// so without it nobody can be hurt. It is only a per-frame spot on the game's update thread.
void HookedKnowledge(void* manager, const void* time)
{
    UpdatePerception();
    KillVictims();
    g_originalKnowledge(manager, time);
}

// What actors decide to do, including their routines.
void HookedBehaviour(void* manager, const void* time)
{
    if (!Passive())
        g_originalBehaviour(manager, time);
}

void HookedAnimate(std::uintptr_t morphemeEntity, const void* time)
{
    if (Frozen()) {
        std::shared_lock lock(g_mutex);
        if (std::binary_search(g_animations.begin(), g_animations.end(), morphemeEntity))
            time = kNoTime;
    }
    g_originalAnimate(morphemeEntity, time);
}

// Gunshots, impacts and other noises. Reports "not added", as when the queue is full.
bool HookedAddSound(void* sensor, void* event, bool assignId)
{
    if (g_settings.misc.superStealth.IsOn())
        return false;
    return g_originalAddSound(sensor, event, assignId);
}

} // namespace

bool Install(PlayerEntity playerEntity)
{
    g_playerEntity = playerEntity;
    const std::uintptr_t base = entity::ModuleBase();
    return hook::Create("ActorKnowledge", reinterpret_cast<void*>(base + offsets::bots::kKnowledgeUpdateRva),
                        &HookedKnowledge, g_originalKnowledge) &&
           hook::Create("ActorBehaviour", reinterpret_cast<void*>(base + offsets::bots::kBehaviourUpdateRva),
                        &HookedBehaviour, g_originalBehaviour) &&
           hook::Create("Animate", reinterpret_cast<void*>(base + offsets::bots::kAnimateRva), &HookedAnimate,
                        g_originalAnimate) &&
           hook::Create("AddSound", reinterpret_cast<void*>(base + offsets::perception::kAddSoundRva),
                        &HookedAddSound, g_originalAddSound);
}

void Update(const std::vector<std::uintptr_t>& actors, std::vector<std::uintptr_t> bodies)
{
    std::sort(bodies.begin(), bodies.end());

    const std::uintptr_t expected = entity::ModuleBase() + offsets::bots::kMorphemeInterfaceVtableRva;

    std::vector<std::uintptr_t> animations;
    if (Frozen()) {
        for (const std::uintptr_t actor : actors) {
            const auto animation = memory::ReadOr<std::uintptr_t>(actor + offsets::actor::kAnimation);
            if (animation && memory::ReadOr<std::uintptr_t>(animation) == expected)
                animations.push_back(animation - offsets::bots::kMorphemeInterface);
        }
        std::sort(animations.begin(), animations.end());
    }

    // Report once per activation, to help if bots keep moving.
    static bool reported = false;
    if (!Frozen()) {
        reported = false;
    } else if (!reported && !actors.empty()) {
        logger::Write("freeze bots: %zu of %zu actors have an animation to stop", animations.size(), actors.size());
        reported = true;
    }

    std::unique_lock lock(g_mutex);
    g_animations.swap(animations);
    g_bodies.swap(bodies);
}

void KillByAccident(std::vector<std::uintptr_t> actors)
{
    std::unique_lock lock(g_mutex);
    g_victims = std::move(actors);
}

} // namespace bots
