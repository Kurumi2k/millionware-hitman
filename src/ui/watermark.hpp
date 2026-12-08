#pragma once

struct ID3D11Device;

// "millionware" in the top left corner, rendered once by GDI as a crisp bitmap.
namespace watermark {

bool Init(ID3D11Device* device);
void Shutdown();

// Call between NewFrame and Render.
void Draw();

} // namespace watermark
