#pragma once

// DX11 overlay: hooks Present/ResizeBuffers, owns the ImGui context and the window input.
namespace renderer {

// Creates the hooks; call hook::EnableAll() afterwards.
bool Install();

// True once the user pressed End.
bool UnloadRequested();

// Call after hook::Shutdown().
void Release();

} // namespace renderer
