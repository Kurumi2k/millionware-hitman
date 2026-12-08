#pragma once

struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;

// Paints characters in flat colours onto separate layers, which are laid over the frame.
namespace chams {

// Redraws the mesh the game has just drawn. Call after every indexed draw; `draw` repeats it.
void Paint(ID3D11DeviceContext* context, void (*draw)(void* arguments), void* arguments);

// Call inside the ImGui frame, before anything that should appear above the chams.
void Composite();

// Empties the layers. Call once the frame has been composited.
void Clear(ID3D11DeviceContext* immediate);

void Release();

} // namespace chams
