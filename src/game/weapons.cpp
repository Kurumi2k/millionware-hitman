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

PlayerEntity g_playerEntity = nullptr;
GetMagazineFn* g_getMagazine = nullptr;
SetMagazineFn* g_originalSetMagazine = nullptr;

bool IsHeldByPlayer(std::uintptr_t firearm)
{
    const std::uintptr_t weapon = firearm - offsets::weapon::kFirearmInterface;
    const std::uintptr_t player = g_playerEntity();
    return player && memory::ReadOr<std::uintptr_t>(weapon + offsets::weapon::kOwner) == player;
}

// Every magazine change goes through here. For the player's weapons, refuse decreases.
void HookedSetMagazine(std::uintptr_t firearm, int bullets)
{
    if (g_settings.weapon.infiniteAmmo && IsHeldByPlayer(firearm)) {
        const int current = g_getMagazine(firearm);
        if (bullets < current)
            bullets = current;
    }
    g_originalSetMagazine(firearm, bullets);
}

} // namespace

bool Install(PlayerEntity playerEntity)
{
    const std::uintptr_t base = entity::ModuleBase();
    g_playerEntity = playerEntity;
    g_getMagazine = reinterpret_cast<GetMagazineFn*>(base + offsets::weapon::kGetMagazineRva);

    return hook::Create("SetBulletsInMagazine",
                        reinterpret_cast<void*>(base + offsets::weapon::kSetMagazineRva), &HookedSetMagazine,
                        g_originalSetMagazine);
}

} // namespace weapons
