#include "game/weapons.hpp"

#include "config/settings.hpp"
#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

namespace weapons {
namespace {

// Both take the firearm interface of a ZHM5ItemWeapon, not the weapon itself.
using GetMagazineFn = int(std::uintptr_t firearm);
using SetMagazineFn = void(std::uintptr_t firearm, int bullets);
using StartFiringFn = bool(std::uintptr_t firearm, float charge, int shots);

constexpr int kUntilReleased = 1 << 30; // releasing the trigger overwrites the shot count

PlayerEntity g_playerEntity = nullptr;
GetMagazineFn* g_getMagazine = nullptr;
SetMagazineFn* g_originalSetMagazine = nullptr;
StartFiringFn* g_originalStartFiring = nullptr;

bool IsHeldByPlayer(std::uintptr_t firearm)
{
    const std::uintptr_t weapon = firearm - offsets::weapon::kFirearmInterface;
    const std::uintptr_t player = g_playerEntity();
    return player && memory::ReadOr<std::uintptr_t>(weapon + offsets::weapon::kOwner) == player;
}

// Every magazine change goes through here. For the player's weapons, refuse decreases.
void HookedSetMagazine(std::uintptr_t firearm, int bullets)
{
    if (g_settings.weapon.infiniteAmmo.IsOn() && IsHeldByPlayer(firearm)) {
        const int current = g_getMagazine(firearm);
        if (bullets < current)
            bullets = current;
    }
    g_originalSetMagazine(firearm, bullets);
}

// Runs on trigger pull. The game decides here how many shots to fire while it is held:
// one for single shot weapons, the magazine count for automatic ones.
bool HookedStartFiring(std::uintptr_t firearm, float charge, int shots)
{
    const bool started = g_originalStartFiring(firearm, charge, shots);

    const bool infinite = g_settings.weapon.infiniteAmmo.IsOn();
    const bool autoPistol = g_settings.weapon.autoPistol.IsOn();
    if (!started || !(infinite || autoPistol) || !IsHeldByPlayer(firearm))
        return started;

    const std::uintptr_t weapon = firearm - offsets::weapon::kFirearmInterface;
    const int mode = memory::ReadOr<int>(weapon + offsets::weapon::kFireMode);
    const bool makeAutomatic = autoPistol && mode == offsets::weapon::kSingleShot;
    const bool keepAutomatic = infinite && mode == offsets::weapon::kFullAuto;

    int& shotsToFire = *reinterpret_cast<int*>(weapon + offsets::weapon::kShotsToFire);
    if ((makeAutomatic || keepAutomatic) && shotsToFire > 0)
        shotsToFire = infinite ? kUntilReleased : g_getMagazine(firearm);

    return started;
}

} // namespace

bool Install(PlayerEntity playerEntity)
{
    const std::uintptr_t base = entity::ModuleBase();
    g_playerEntity = playerEntity;
    g_getMagazine = reinterpret_cast<GetMagazineFn*>(base + offsets::weapon::kGetMagazineRva);

    return hook::Create("SetBulletsInMagazine",
                        reinterpret_cast<void*>(base + offsets::weapon::kSetMagazineRva), &HookedSetMagazine,
                        g_originalSetMagazine) &&
           hook::Create("StartFiring", reinterpret_cast<void*>(base + offsets::weapon::kStartFiringRva),
                        &HookedStartFiring, g_originalStartFiring);
}

} // namespace weapons
