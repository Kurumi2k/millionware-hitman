#pragma once
#include <cstddef>
#include <cstdint>

// HITMAN 2 version 2.72.0.0, DirectX 11 executable (Retail\HITMAN2.exe).
// Found by static analysis; "RVA" values are relative to the exe's load address.
namespace offsets {

// Static objects in the exe
constexpr std::uintptr_t kActorManagerRva = 0x23CE200;  // ZActorManager instance
constexpr std::uintptr_t kSpatialTypeIdRva = 0x210D5A8; // type id of ZSpatialEntity

namespace actorManager {
constexpr std::size_t kAllSlots = 0x8;          // ActorRef[500]
constexpr std::size_t kActiveActors = 0x1F68;   // ActorRef[500]
constexpr std::size_t kActiveCount = 0x3EA8;    // uint32
constexpr std::size_t kCapacity = 500;
} // namespace actorManager

namespace entityType {
constexpr std::size_t kInterfaces = 0x20; // array of { type id, offset from entity }
}

namespace actor {
constexpr std::size_t kName = 0x478;      // ZString
constexpr std::size_t kGroup = 0x488;     // m_eActorGroup
constexpr std::size_t kHealthData = 0x1110; // pointer; ints at +0x78/+0x7C, meaning unconfirmed
constexpr std::size_t kSize = 0x13A0;
} // namespace actor

namespace spatial {
constexpr std::size_t kWorldMatrix = 0x20; // float[12]: x axis, y axis, z axis, position
}

namespace camera {
constexpr std::size_t kFovYDeg = 0xDC;
constexpr std::size_t kNearZ = 0xEC;
constexpr std::size_t kFarZ = 0xF0;
} // namespace camera

} // namespace offsets
