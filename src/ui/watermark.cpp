#include "ui/watermark.hpp"

#include "ui/theme.hpp"

#include <Windows.h>
#include <d3d11.h>

#include <cstdint>
#include <cstring>
#include <cwchar>
#include <vector>

namespace watermark {
namespace {

constexpr wchar_t kText[] = L"millionware";
constexpr int kFontPixels = 13;
constexpr int kWeight = 550;
constexpr int kPadding = 2;

ID3D11ShaderResourceView* g_view = nullptr;
int g_width = 0;
int g_height = 0;

// White text with a baked 1px black outline, RGBA8.
std::vector<std::uint32_t> Rasterize()
{
    std::vector<std::uint32_t> pixels;
    const int length = static_cast<int>(wcslen(kText));

    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT font = CreateFontW(-kFontPixels, 0, 0, 0, kWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");
    const HGDIOBJ oldFont = SelectObject(dc, font);

    SIZE size{};
    GetTextExtentPoint32W(dc, kText, length, &size);
    g_width = size.cx + kPadding * 2;
    g_height = size.cy + kPadding * 2;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = g_width;
    info.bmiHeader.biHeight = -g_height; // top down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    if (const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0)) {
        const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        std::memset(bits, 0, static_cast<std::size_t>(g_width) * g_height * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, kPadding, kPadding, kText, length);
        GdiFlush();

        const auto* source = static_cast<const std::uint32_t*>(bits);
        const auto lit = [&](int x, int y) {
            return x >= 0 && y >= 0 && x < g_width && y < g_height && (source[y * g_width + x] & 0x808080) != 0;
        };

        pixels.resize(static_cast<std::size_t>(g_width) * g_height);
        for (int y = 0; y < g_height; ++y) {
            for (int x = 0; x < g_width; ++x) {
                std::uint32_t& out = pixels[y * g_width + x];
                if (lit(x, y)) {
                    out = 0xFFFFFFFFu;
                    continue;
                }
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (lit(x + dx, y + dy))
                            out = 0xFF000000u;
                    }
                }
            }
        }
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
    }

    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
    return pixels;
}

} // namespace

bool Init(ID3D11Device* device)
{
    const std::vector<std::uint32_t> pixels = Rasterize();
    if (!device || pixels.empty())
        return false;

    D3D11_TEXTURE2D_DESC description{};
    description.Width = g_width;
    description.Height = g_height;
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_IMMUTABLE;
    description.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = pixels.data();
    data.SysMemPitch = g_width * 4;

    ID3D11Texture2D* texture = nullptr;
    if (FAILED(device->CreateTexture2D(&description, &data, &texture)))
        return false;

    const HRESULT result = device->CreateShaderResourceView(texture, nullptr, &g_view);
    texture->Release();
    return SUCCEEDED(result);
}

void Shutdown()
{
    if (g_view) {
        g_view->Release();
        g_view = nullptr;
    }
}

void Draw()
{
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    const ImVec2 position(6, 4);
    if (!g_view) {
        draw->AddText(position, theme::Accent(), "millionware");
        return;
    }
    draw->AddImage((ImTextureID)(intptr_t)g_view, position, {position.x + g_width, position.y + g_height},
                   {0, 0}, {1, 1}, theme::Accent());
}

} // namespace watermark
