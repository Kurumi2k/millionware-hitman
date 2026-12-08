#pragma once

// Scales the Windows clocks the game reads.
namespace speedhack {

// Creates the hooks; call hook::EnableAll() afterwards.
bool Install();

// Applies the current setting. Call once per frame.
void Update();

} // namespace speedhack
