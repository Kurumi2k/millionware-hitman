#include "game/weapons.hpp"

#include "config/settings.hpp"
#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/entity.hpp"
#include "game/offsets.hpp"
#include "hooks/hook.hpp"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <unordered_map>

namespace weapons {
namespace {

// Both take the firearm interface of a ZHM5ItemWeapon, not the weapon itself.
using GetMagazineFn = int(std::uintptr_t firearm);
using SetMagazineFn = void(std::uintptr_t firearm, int bullets);
using StartFiringFn = bool(std::uintptr_t firearm, float charge, int shots);

// These take the weapon itself.
using FireRoundFn = bool(std::uintptr_t weapon, bool flag);
using ShotDirectionFn = float*(std::uintptr_t weapon, float* direction, const float* muzzle,
                               const float* aimPoint, float bloom);

// Only ever called for the player.
using PlayerRecoilFn = void(std::uintptr_t hitman, void* item);

using ImpactFn = void(std::uintptr_t projectile, float time, void* hit, void* position);
using MaterialCostFn = float(std::uintptr_t material);
using MaterialPierceableFn = bool(std::uintptr_t material);

constexpr int kUntilReleased = 1 << 30; // releasing the trigger overwrites the shot count

PlayerEntity g_playerEntity = nullptr;
GetMagazineFn* g_getMagazine = nullptr;
SetMagazineFn* g_originalSetMagazine = nullptr;
StartFiringFn* g_originalStartFiring = nullptr;
FireRoundFn* g_originalFireRound = nullptr;
ShotDirectionFn* g_originalShotDirection = nullptr;
PlayerRecoilFn* g_originalPlayerRecoil = nullptr;
ImpactFn* g_originalImpact = nullptr;
MaterialCostFn* g_originalMaterialCost = nullptr;
MaterialPierceableFn* g_originalMaterialPierceable = nullptr;

// Set while this thread is handling an impact of one of the player's bullets.
thread_local bool t_piercing = false;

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

// Runs on trigger pull. The game decides here how many shots to fire while it is held:
// one for single shot weapons, the magazine count for automatic ones.
bool HookedStartFiring(std::uintptr_t firearm, float charge, int shots)
{
    const bool started = g_originalStartFiring(firearm, charge, shots);

    const bool infinite = g_settings.weapon.infiniteAmmo;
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

bool NoSpreadFor(std::uintptr_t weapon)
{
    return g_settings.weapon.noSpread && IsHeldByPlayer(weapon + offsets::weapon::kFirearmInterface);
}

// Shotguns scatter their pellets with a pattern object. Without it every projectile of the
// round follows the shot direction.
bool HookedFireRound(std::uintptr_t weapon, bool flag)
{
    if (!NoSpreadFor(weapon))
        return g_originalFireRound(weapon, flag);

    auto& pattern = *reinterpret_cast<std::uintptr_t*>(weapon + offsets::weapon::kPelletPattern);
    const std::uintptr_t saved = pattern;
    pattern = 0;
    const bool fired = g_originalFireRound(weapon, flag);
    pattern = saved;

    *reinterpret_cast<float*>(weapon + offsets::weapon::kBloom) = 0.0f; // keeps the crosshair tight
    return fired;
}

// Replaces the randomised direction with the straight line from the muzzle to the aim point.
float* HookedShotDirection(std::uintptr_t weapon, float* direction, const float* muzzle, const float* aimPoint,
                           float bloom)
{
    float* result = g_originalShotDirection(weapon, direction, muzzle, aimPoint, bloom);
    if (!NoSpreadFor(weapon))
        return result;

    const float x = aimPoint[0] - muzzle[0];
    const float y = aimPoint[1] - muzzle[1];
    const float z = aimPoint[2] - muzzle[2];
    const float length = std::sqrt(x * x + y * y + z * z);
    if (length > 0.0f) {
        direction[0] = x / length;
        direction[1] = y / length;
        direction[2] = z / length;
        direction[3] = 0.0f;
    }
    return result;
}

void HookedPlayerRecoil(std::uintptr_t hitman, void* item)
{
    if (!g_settings.weapon.noRecoil)
        g_originalPlayerRecoil(hitman, item);
}

// A bullet that passes through everything can stay stuck against a surface and never finish,
// and the player cannot fire once no bullets are free. Past this many hits it is ended.
constexpr int kMaxHits = 48;

// Counts a bullet's hits and returns true once it has had too many.
bool HasHitTooMuch(std::uintptr_t projectile)
{
    struct Flight {
        std::array<float, 3> start{};
        ULONGLONG lastHit = 0;
        int hits = 0;
    };
    static std::mutex mutex;
    static std::unordered_map<std::uintptr_t, Flight> flights;

    const auto start = memory::ReadOr<std::array<float, 3>>(projectile + offsets::bullet::kStart);
    const ULONGLONG now = GetTickCount64();

    std::scoped_lock lock(mutex);
    Flight& flight = flights[projectile];
    // The game reuses bullet objects: a new start or a pause means a new shot.
    if (flight.start != start || now - flight.lastHit > 500)
        flight = {start, now, 0};
    flight.lastHit = now;
    return ++flight.hits > kMaxHits;
}

// Moves the recorded start so far away that the bullet counts as out of range.
void EndBullet(std::uintptr_t projectile)
{
    auto* start = reinterpret_cast<float*>(projectile + offsets::bullet::kStart);
    std::fill_n(start, 3, 1.0e9f);

    static int reports = 0;
    if (reports < 5) {
        ++reports;
        logger::Write("piercing: ended a bullet after %d hits", kMaxHits);
    }
}

void HookedImpact(std::uintptr_t projectile, float time, void* hit, void* position)
{
    if (g_settings.weapon.piercing) {
        const std::uintptr_t player = g_playerEntity();
        const auto shooter = memory::ReadOr<std::uintptr_t>(projectile + offsets::bullet::kShooter);
        t_piercing = player && shooter == player;
        if (t_piercing && memory::ReadOr<bool>(reinterpret_cast<std::uintptr_t>(hit) + offsets::bullet::kHasHit) &&
            HasHitTooMuch(projectile)) {
            EndBullet(projectile);
            t_piercing = false;
        }

        // Report the first few, to help if bullets still stop.
        static int reports = 0;
        if (reports < 5) {
            ++reports;
            logger::Write("piercing: impact, shooter %llX, player %llX", static_cast<unsigned long long>(shooter),
                          static_cast<unsigned long long>(player));
        }
    }
    g_originalImpact(projectile, time, hit, position);
    t_piercing = false;
}

float HookedMaterialCost(std::uintptr_t material)
{
    return t_piercing ? 0.0f : g_originalMaterialCost(material);
}

bool HookedMaterialPierceable(std::uintptr_t material)
{
    return t_piercing || g_originalMaterialPierceable(material);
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
                        &HookedStartFiring, g_originalStartFiring) &&
           hook::Create("FireRound", reinterpret_cast<void*>(base + offsets::weapon::kFireRoundRva),
                        &HookedFireRound, g_originalFireRound) &&
           hook::Create("ShotDirection", reinterpret_cast<void*>(base + offsets::weapon::kShotDirectionRva),
                        &HookedShotDirection, g_originalShotDirection) &&
           hook::Create("PlayerRecoil", reinterpret_cast<void*>(base + offsets::weapon::kPlayerRecoilRva),
                        &HookedPlayerRecoil, g_originalPlayerRecoil) &&
           hook::Create("BulletImpact", reinterpret_cast<void*>(base + offsets::bullet::kImpactRva), &HookedImpact,
                        g_originalImpact) &&
           hook::Create("MaterialCost", reinterpret_cast<void*>(base + offsets::bullet::kMaterialCostRva),
                        &HookedMaterialCost, g_originalMaterialCost) &&
           hook::Create("MaterialPierceable",
                        reinterpret_cast<void*>(base + offsets::bullet::kMaterialPierceableRva),
                        &HookedMaterialPierceable, g_originalMaterialPierceable);
}

} // namespace weapons
