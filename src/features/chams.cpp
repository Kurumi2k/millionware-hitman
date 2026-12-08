#include "features/chams.hpp"

#include "config/settings.hpp"
#include "core/log.hpp"
#include "game/meshes.hpp"

#include <Windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <imgui.h>

#include <cmath>
#include <cstring>
#include <iterator>
#include <mutex>

namespace chams {
namespace {

// The game's pass that fills its geometry buffers binds at least this many targets.
constexpr int kScenePassTargets = 5;

constexpr char kShader[] =
    "cbuffer Colour : register(b0) { float4 colour; };"
    "float4 main() : SV_Target { return colour; }";

enum Layer { kHidden, kVisible, kLayers };

struct Target {
    ID3D11Texture2D* texture = nullptr;
    ID3D11RenderTargetView* target = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    ID3D11Buffer* colour = nullptr;
    bool painted = false;
};

std::mutex g_mutex; // the game records draws on several threads
ID3D11PixelShader* g_shader = nullptr;
ID3D11DepthStencilState* g_noDepth = nullptr;
Target g_layers[kLayers];
ImVec2 g_screen; // copied from ImGui, which the game's threads must not touch
UINT g_width = 0;
UINT g_height = 0;
float g_usedWidth = 1.0f; // part of the layers the game's viewport covers
float g_usedHeight = 1.0f;
bool g_failed = false;
unsigned g_painted = 0;

template <class T>
void Drop(T*& object)
{
    if (object) {
        object->Release();
        object = nullptr;
    }
}

void DropLayers()
{
    for (Target& layer : g_layers) {
        Drop(layer.view);
        Drop(layer.target);
        Drop(layer.texture);
        Drop(layer.colour);
        layer.painted = false;
    }
    g_width = g_height = 0;
}

bool CreateShared(ID3D11Device* device)
{
    if (g_shader)
        return true;

    ID3DBlob* code = nullptr;
    if (FAILED(D3DCompile(kShader, sizeof(kShader) - 1, nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &code,
                          nullptr)))
        return false;
    const HRESULT result =
        device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &g_shader);
    code->Release();

    D3D11_DEPTH_STENCIL_DESC noDepth{};
    return SUCCEEDED(result) && SUCCEEDED(device->CreateDepthStencilState(&noDepth, &g_noDepth));
}

bool CreateLayers(ID3D11Device* device, UINT width, UINT height)
{
    if (width == g_width && height == g_height)
        return true;
    DropLayers();

    D3D11_TEXTURE2D_DESC texture{};
    texture.Width = width;
    texture.Height = height;
    texture.MipLevels = 1;
    texture.ArraySize = 1;
    texture.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture.SampleDesc.Count = 1;
    texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    D3D11_BUFFER_DESC colour{};
    colour.ByteWidth = 4 * sizeof(float);
    colour.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    for (Target& layer : g_layers) {
        if (FAILED(device->CreateTexture2D(&texture, nullptr, &layer.texture)) ||
            FAILED(device->CreateRenderTargetView(layer.texture, nullptr, &layer.target)) ||
            FAILED(device->CreateShaderResourceView(layer.texture, nullptr, &layer.view)) ||
            FAILED(device->CreateBuffer(&colour, nullptr, &layer.colour))) {
            DropLayers();
            return false;
        }
    }
    g_width = width;
    g_height = height;
    logger::Write("chams: layers %ux%u", width, height);
    return true;
}

// The size of the scene's depth buffer, if this looks like the main view rather than a
// shadow map or a reflection.
bool SceneSize(ID3D11DepthStencilView* depth, UINT& width, UINT& height)
{
    ID3D11Resource* resource = nullptr;
    depth->GetResource(&resource);
    ID3D11Texture2D* texture = nullptr;
    const HRESULT result = resource->QueryInterface(IID_PPV_ARGS(&texture));
    resource->Release();
    if (FAILED(result))
        return false;

    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    texture->Release();

    const ImVec2 screen = g_screen;
    if (description.SampleDesc.Count != 1 || screen.x <= 0 || screen.y <= 0 || description.Width * 2 < screen.x ||
        std::fabs(static_cast<float>(description.Width) / description.Height - screen.x / screen.y) > 0.05f)
        return false;
    width = description.Width;
    height = description.Height;
    return true;
}

// The game's depth test without writing, so only unobstructed pixels pass.
ID3D11DepthStencilState* VisibleOnly(ID3D11Device* device, ID3D11DepthStencilState* current)
{
    D3D11_DEPTH_STENCIL_DESC description{};
    if (current)
        current->GetDesc(&description);
    description.DepthEnable = TRUE;
    description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    description.StencilEnable = FALSE;
    // The mesh is already in the depth buffer, so equal depth must pass.
    if (description.DepthFunc == D3D11_COMPARISON_LESS || !current)
        description.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    else if (description.DepthFunc == D3D11_COMPARISON_GREATER)
        description.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
    description.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP,
                             D3D11_COMPARISON_ALWAYS};
    description.BackFace = description.FrontFace;

    ID3D11DepthStencilState* state = nullptr;
    device->CreateDepthStencilState(&description, &state); // identical states are shared
    return state;
}

// Logs each different view painted into, once. More than one would explain a second copy of a
// character, from a reflection or another camera.
void ReportView(ID3D11DepthStencilView* depth, const D3D11_VIEWPORT& viewport)
{
    struct View {
        ID3D11Resource* depth;
        float x, y, width, height;
    };
    static View seen[12] = {};
    static int count = 0;

    ID3D11Resource* resource = nullptr;
    depth->GetResource(&resource);
    resource->Release(); // only the address is compared
    const View view{resource, viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height};
    for (int i = 0; i < count; ++i) {
        if (seen[i].depth == view.depth && seen[i].x == view.x && seen[i].y == view.y &&
            seen[i].width == view.width && seen[i].height == view.height)
            return;
    }
    if (count == static_cast<int>(std::size(seen)))
        return;
    seen[count++] = view;
    logger::Write("chams: view %d depth %p at %.0f,%.0f size %.0fx%.0f", count, static_cast<void*>(view.depth), view.x,
                  view.y, view.width, view.height);
}

} // namespace

void Paint(ID3D11DeviceContext* context, void (*draw)(void*), void* arguments)
{
    const bool enabled[kLayers] = {g_settings.visuals.chamsHidden.IsOn(), g_settings.visuals.chamsVisible.IsOn()};
    if (!meshes::DrawingSkinned() || meshes::DrawingReflection() || (!enabled[kHidden] && !enabled[kVisible]))
        return;

    const meshes::Owner owner = meshes::DrawingOwner();
    if (owner == meshes::kPlayer) {
        if (!g_settings.visuals.chamsLocal.IsOn())
            return;
    } else if (g_settings.visuals.targetsOnly.IsOn() && owner != meshes::kTarget) {
        return;
    }

    ID3D11RenderTargetView* targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    ID3D11DepthStencilView* depth = nullptr;
    context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, targets, &depth);
    int bound = 0;
    for (ID3D11RenderTargetView* target : targets)
        bound += target != nullptr;

    std::scoped_lock lock(g_mutex);
    ID3D11Device* device = nullptr;
    context->GetDevice(&device);
    UINT width = 0;
    UINT height = 0;

    if (!g_failed && bound >= kScenePassTargets && depth && SceneSize(depth, width, height)) {
        g_failed = !CreateShared(device) || !CreateLayers(device, width, height);
        if (g_failed)
            logger::Write("chams: could not create the drawing resources");
    } else {
        width = 0;
    }

    if (!g_failed && width) {
        ID3D11PixelShader* shader = nullptr;
        ID3D11Buffer* constants = nullptr;
        ID3D11DepthStencilState* depthState = nullptr;
        ID3D11BlendState* blend = nullptr;
        UINT stencil = 0;
        float factor[4] = {};
        UINT mask = 0;
        context->PSGetShader(&shader, nullptr, nullptr);
        context->PSGetConstantBuffers(0, 1, &constants);
        context->OMGetDepthStencilState(&depthState, &stencil);
        context->OMGetBlendState(&blend, factor, &mask);

        D3D11_VIEWPORT viewport{};
        UINT viewports = 1;
        context->RSGetViewports(&viewports, &viewport);
        if (viewports) {
            ReportView(depth, viewport);
            g_usedWidth = viewport.Width / width;
            g_usedHeight = viewport.Height / height;
        }

        context->PSSetShader(g_shader, nullptr, 0);
        context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
        ID3D11DepthStencilState* visibleOnly = VisibleOnly(device, depthState);

        for (int i = 0; i < kLayers; ++i) {
            if (!enabled[i])
                continue;
            Target& layer = g_layers[i];
            const float* colour = i == kHidden ? g_settings.visuals.chamsHiddenColor
                                               : g_settings.visuals.chamsVisibleColor;
            context->UpdateSubresource(layer.colour, 0, nullptr, colour, 0, 0);
            context->PSSetConstantBuffers(0, 1, &layer.colour);
            context->OMSetRenderTargets(1, &layer.target, depth);
            context->OMSetDepthStencilState(i == kHidden ? g_noDepth : visibleOnly, 0);
            draw(arguments);
            layer.painted = true;
        }
        ++g_painted;

        context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, targets, depth);
        context->OMSetDepthStencilState(depthState, stencil);
        context->OMSetBlendState(blend, factor, mask);
        context->PSSetShader(shader, nullptr, 0);
        context->PSSetConstantBuffers(0, 1, &constants);

        Drop(visibleOnly);
        Drop(shader);
        Drop(constants);
        Drop(depthState);
        Drop(blend);
    }

    device->Release();
    for (ID3D11RenderTargetView*& target : targets)
        Drop(target);
    Drop(depth);
}

void Composite()
{
    std::scoped_lock lock(g_mutex);

    // Report once, a few seconds after being switched on, to help if nothing is coloured.
    static int frames = 0;
    if (!g_settings.visuals.chamsHidden.IsOn() && !g_settings.visuals.chamsVisible.IsOn()) {
        frames = 0;
    } else if (frames <= 300) {
        const meshes::Counts counts = meshes::TakeCounts();
        if (++frames == 1) {
            g_painted = 0;
        } else if (frames == 300) {
            logger::Write("chams: last frame %u mesh draws, %u skinned; %u painted in 300 frames", counts.all,
                          counts.skinned, g_painted);
            logger::Write("chams: owners unknown %u, player %u, target %u, other %u; closest to player %.2f m; reflected %u",
                          counts.owners[meshes::kUnknown], counts.owners[meshes::kPlayer],
                          counts.owners[meshes::kTarget], counts.owners[meshes::kOther], counts.closestToPlayer,
                          counts.reflected);
        }
    }

    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    g_screen = screen;
    for (const Target& layer : g_layers) { // hidden first, so visible parts cover it
        if (layer.painted)
            list->AddImage(reinterpret_cast<ImTextureID>(layer.view), {0, 0}, screen, {0, 0},
                           {g_usedWidth, g_usedHeight});
    }
}

void Clear(ID3D11DeviceContext* immediate)
{
    std::scoped_lock lock(g_mutex);
    const float nothing[4] = {};
    for (Target& layer : g_layers) {
        if (layer.painted)
            immediate->ClearRenderTargetView(layer.target, nothing);
        layer.painted = false;
    }
}

void Release()
{
    std::scoped_lock lock(g_mutex);
    DropLayers();
    Drop(g_shader);
    Drop(g_noDepth);
}

} // namespace chams
