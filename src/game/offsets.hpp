#pragma once
#include <cstddef>
#include <cstdint>

// HITMAN 2 version 2.72.0.0, DirectX 11 executable (Retail\HITMAN2.exe).
// "Rva" values are relative to the exe's load address.
namespace offsets {

// Static objects and functions in the exe
constexpr std::uintptr_t kActorManagerRva = 0x23CE200;  // ZActorManager instance
constexpr std::uintptr_t kSpatialTypeIdRva = 0x210D5A8; // type id of ZSpatialEntity
constexpr std::uintptr_t kHitmanTypeIdRva = 0x210D5D8;  // type id of ZHitman5
constexpr std::uintptr_t kSetTransformRva = 0xE9BB80;   // void(ZSpatialEntity*, const float[12], bool notify)

namespace actorManager {
constexpr std::size_t kAllSlots = 0x8;        // ActorRef[500]
constexpr std::size_t kActiveActors = 0x1F68; // ActorRef[500]
constexpr std::size_t kActiveCount = 0x3EA8;  // uint32
constexpr std::size_t kCapacity = 500;
} // namespace actorManager

namespace entityType {
constexpr std::size_t kInterfaces = 0x20; // array of { type id, offset from entity }
}

namespace bots {
// void(ZActorManager*, const SGameUpdateEvent*): per-frame steps of the actor manager
constexpr std::uintptr_t kKnowledgeUpdateRva = 0x32C400; // senses and memory
constexpr std::uintptr_t kBehaviourUpdateRva = 0x32CE30; // decisions and routines
// void(ZMorphemeEntity*, const SGameUpdateEvent*): advances one animated entity
constexpr std::uintptr_t kAnimateRva = 0xEEECF0;
constexpr std::size_t kMorphemeInterface = 0x88; // IMorphemeEntity within ZMorphemeEntity
constexpr std::uintptr_t kMorphemeInterfaceVtableRva = 0x18B8DC8;
} // namespace bots

// Everything the AI can perceive has a record in one registry.
namespace perception {
constexpr std::uintptr_t kRegistryPointerRva = 0x23CD4D0; // pointer to { record*[800], count }
constexpr std::size_t kCount = 0x1900;                    // uint32
constexpr std::size_t kCapacity = 800;
constexpr std::size_t kEntityRef = 0x8;    // record: pointer to a pointer to the entity
constexpr std::size_t kPerceptible = 0x1F4; // record: bool
// void(record, bool perceptible)
constexpr std::uintptr_t kSetPerceptibleRva = 0x1E2910;
// bool(soundSensor, soundEvent, bool assignId): every noise the AI can hear is added here
constexpr std::uintptr_t kAddSoundRva = 0x515230;
} // namespace perception

// The loaded mesh table, and the two functions that draw one of its entries.
namespace mesh {
constexpr std::uintptr_t kDrawRva = 0x11CDE10;
constexpr std::uintptr_t kDrawInstancedRva = 0x11CDEB0;
constexpr std::size_t kEntryMesh = 0x90;                // table entry: ZRenderPrimitiveMesh*
constexpr std::size_t kEntryStreamCount = 0x18;         // table entry: byte
constexpr std::size_t kEntryStrides = 0x19;             // table entry: one byte per vertex stream
// Meshes that bend with a skeleton have bone weights as their second stream. Props that are
// only attached to bones, such as chandeliers, use the same class without it.
constexpr std::uint8_t kWeightStreamStride = 12;

// Writes the shader constants of the mesh about to be drawn. Its fourth argument identifies the
// mesh's transform: an index into a table of 64-byte records holding the world position.
constexpr std::uintptr_t kFillInstanceRva = 0x10DF1C0;
constexpr std::size_t kTransformIndex = 0x1C;               // int
constexpr std::uintptr_t kTransformTablePointerRva = 0x2C2D3B0;
constexpr std::size_t kTransformRecordSize = 64;
constexpr std::size_t kTransformPosition = 0x18;            // float[3]
constexpr std::uintptr_t kSkinnedVtableRva = 0x1917C90; // ZRenderPrimitiveMeshBone
} // namespace mesh

namespace actor {
constexpr std::size_t kAnimation = 0x88;       // IMorphemeEntity*
constexpr std::size_t kName = 0x478;           // ZString
constexpr std::size_t kEnforcedOutfits = 0x460; // m_aEnforcedOutfits { begin, end, capacity }
constexpr std::size_t kGroup = 0x488;          // m_eActorGroup
constexpr std::size_t kHitPoints = 0xFF8;      // float, 0..100
constexpr std::size_t kRoleFlags = 0x10DA;     // byte
constexpr std::uint8_t kContractTarget = 1 << 0;
constexpr std::size_t kStateFlags = 0x10DB;    // byte
constexpr std::uint8_t kSpare = 1 << 0;        // set on the unused "John/Jane Doe" actors
constexpr std::size_t kLifeState = 0x10E8;     // int: 1 while conscious
constexpr int kUnconscious = 3;
constexpr std::size_t kSize = 0x13A0;
} // namespace actor

// void(ZActor*, item ref*, setpiece ref*, int damageEvent, int): the game's own scripted
// "accident" death. The two refs are 16 and 8 bytes, zero for none, and are cleared by the call.
constexpr std::uintptr_t kAccidentKillRva = 0x2B1370;

namespace weapon { // ZHM5ItemWeapon
constexpr std::uintptr_t kSetMagazineRva = 0x153820; // void(firearm, int bullets)
constexpr std::uintptr_t kGetMagazineRva = 0x128E30; // int(firearm)
constexpr std::uintptr_t kStartFiringRva = 0x158750; // bool(firearm, float, int shots)
// bool(weapon, bool): fires one round, creating every projectile
constexpr std::uintptr_t kFireRoundRva = 0x126560;
// float4*(weapon, out direction, muzzle position, aim point, float bloom): the player's and
// other non-actors' shot direction, including the random spread
constexpr std::uintptr_t kShotDirectionRva = 0x1209A0;
// void(ZHitman5*, item ref): camera kick, scope kick and recoil animation for the player's shot
constexpr std::uintptr_t kPlayerRecoilRva = 0x3AB270;
constexpr std::size_t kPelletPattern = 0x788;        // object scattering a shot's projectiles, or null
constexpr std::size_t kBloom = 0x80C;                // float 0..1, grows with each shot
constexpr std::size_t kFirearmInterface = 0x418;     // the "firearm" those functions take
constexpr std::size_t kOwner = 0x2C8;                // entity of the character holding it
constexpr std::size_t kFireMode = 0x7C8;             // int
constexpr int kSingleShot = 0;
constexpr int kFullAuto = 1;
constexpr std::size_t kShotsToFire = 0x7E8;          // int, for the current trigger pull
} // namespace weapon

namespace bullet { // ZHM5Projectile
// void(projectile, float time, hit*, position*): decides whether a bullet stops at what it hit
constexpr std::uintptr_t kImpactRva = 0x39B850;
// float(material*) and bool(material*): the energy a surface takes from a bullet passing
// through, and whether it can be passed through at all. Only the impact handler calls them.
constexpr std::uintptr_t kMaterialCostRva = 0x34A580;
constexpr std::uintptr_t kMaterialPierceableRva = 0x34F0B0;
constexpr std::size_t kShooter = 0x28; // entity of the character who fired
constexpr std::size_t kStart = 0xFC;   // float[3]: where the bullet was fired from
constexpr std::size_t kHasHit = 0x2E;  // hit: bool, something was struck
} // namespace bullet

namespace spatial {
constexpr std::size_t kWorldMatrix = 0x20; // float[12]: x axis, y axis, z axis, position
}

namespace camera {
constexpr std::size_t kFovYDeg = 0xDC;
constexpr std::size_t kNearZ = 0xEC;
constexpr std::size_t kFarZ = 0xF0;
} // namespace camera

} // namespace offsets
