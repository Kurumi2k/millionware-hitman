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

PlayerEntity g_playerEntity = nullptr;

ActorStepFn* g_originalKnowledge = nullptr;
ActorStepFn* g_originalBehaviour = nullptr;
AnimateFn* g_originalAnimate = nullptr;

// Stands in for the frame's time event: no time has passed.
alignas(16) const unsigned char kNoTime[0x40] = {};

// Animation entities of the standing actors, sorted. Written on the render thread and read
// by the game's update.
std::shared_mutex g_mutex;
std::vector<std::uintptr_t> g_animations;

bool Frozen()
{
    return g_settings.misc.freezeBots.IsOn();
}

// A frozen bot must not decide anything either.
bool Passive()
{
    return Frozen() || g_settings.misc.noBotAction.IsOn();
}

// Takes the player out of what the AI can perceive, or puts them back. Runs on the game's
// update thread, because the setter notifies the AI immediately.
void UpdatePlayerVisibility()
{
    namespace field = offsets::perception;
    static bool hidden = false;
    static bool reported = false;

    const bool hide = g_settings.misc.superStealth.IsOn();
    if (!hide)
        reported = false;
    if (!hide && !hidden)
        return;

    const std::uintptr_t player = g_playerEntity();
    const std::uintptr_t base = entity::ModuleBase();
    const auto registry = memory::ReadOr<std::uintptr_t>(base + field::kRegistryPointerRva);
    const auto count = registry ? memory::ReadOr<std::uint32_t>(registry + field::kCount) : 0;
    if (!player || count > field::kCapacity)
        return;

    const auto setPerceptible = reinterpret_cast<SetPerceptibleFn*>(base + field::kSetPerceptibleRva);
    int records = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto record = memory::ReadOr<std::uintptr_t>(registry + i * sizeof(std::uintptr_t));
        const auto ref = record ? memory::ReadOr<std::uintptr_t>(record + field::kEntityRef) : 0;
        if (!ref || memory::ReadOr<std::uintptr_t>(ref) != player)
            continue;
        setPerceptible(record, !hide); // does nothing if already in that state
        ++records;
    }
    hidden = hide;

    if (hide && !reported) {
        logger::Write("super stealth: %d player records among %u", records, count);
        reported = true;
    }
}

// What actors see, hear and remember. Never skipped: hits on actors are processed here too,
// so without it nobody can be hurt. It is only a per-frame spot on the game's update thread.
void HookedKnowledge(void* manager, const void* time)
{
    UpdatePlayerVisibility();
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
                        g_originalAnimate);
}

void Update(const std::vector<std::uintptr_t>& actors)
{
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
}

} // namespace bots
