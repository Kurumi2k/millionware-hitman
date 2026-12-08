#include "game/game.hpp"

#include "core/hex.hpp"
#include "core/log.hpp"
#include "game/rtti.hpp"

// Research aid for the weapon features: records the raw memory of weapon related objects so
// that dumps taken at known ammo counts can be compared.
namespace game {

void DumpWeapons()
{
    static const char* const kClasses[] = {
        "ZHitman5",
        "ZHM5ItemWeapon",
        "ZHM5WeaponControl",
        "ZHM5WeaponRecoilController",
    };
    static int number = 0;
    constexpr std::size_t kBytes = 0x1000;

    logger::Write("=== weapon dump %d ===", ++number);
    for (const char* className : kClasses) {
        const std::uintptr_t vtable = rtti::FindVTable(className);
        const auto instances = rtti::FindInstances(vtable, 512);
        logger::Write("class %s: %zu instances", className, instances.size());

        for (const std::uintptr_t address : instances) {
            // logger::Write is printf based, so the long hex string goes through %s.
            logger::Write("object %s %llX %s", className, static_cast<unsigned long long>(address),
                          memory::Hex(address, kBytes).c_str());
        }
    }
    logger::Write("=== end of weapon dump %d ===", number);
}

} // namespace game
