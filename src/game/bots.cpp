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

// What actors see, hear and remember. Without it they carry on their routines, oblivious.
void HookedKnowledge(void* manager, const void* time)
{
    if (!Passive() && !g_settings.misc.superStealth.IsOn())
        g_originalKnowledge(manager, time);
}

// What actors decide to do about it, including their routines.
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

bool Install()
{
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
