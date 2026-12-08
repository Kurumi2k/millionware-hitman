#pragma once
#include <cstdint>
#include <vector>

// "Freeze bots" and "No bot action".
namespace bots {

bool Install();

// Call once per frame with the actors that are still standing (ZActor addresses).
void Update(const std::vector<std::uintptr_t>& actors);

} // namespace bots
