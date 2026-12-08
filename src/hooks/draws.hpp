#pragma once

// Hooks the D3D11 draw calls. For now they only record how the game draws, which chams needs.
namespace draws {

bool Install();

// Records the next two frames and writes a summary to the log.
void RequestDump();

// Call once per Present.
void OnPresent();

} // namespace draws
