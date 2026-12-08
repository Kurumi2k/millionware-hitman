#include "hooks/draws.hpp"

#include "core/log.hpp"
#include "hooks/hook.hpp"

#include <Windows.h>
#include <d3d11.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>

namespace draws {
namespace {

// Positions in the ID3D11DeviceContext vtable.
constexpr int kDrawIndexedIndex = 12;
constexpr int kDrawIndex = 13;
constexpr int kDrawIndexedInstancedIndex = 20;
constexpr int kDrawInstancedIndex = 21;
constexpr int kDrawIndexedInstancedIndirectIndex = 39;

// Immediate and deferred contexts can have different functions behind the same method.
constexpr int kImmediate = 0;
constexpr int kDeferred = 1;

using DrawIndexedFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT, INT);
using DrawFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT);
using DrawIndexedInstancedFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
using DrawInstancedFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
using IndirectFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, ID3D11Buffer*, UINT);

DrawIndexedFn* g_drawIndexed[2] = {};
DrawFn* g_draw[2] = {};
DrawIndexedInstancedFn* g_drawIndexedInstanced[2] = {};
DrawInstancedFn* g_drawInstanced[2] = {};
IndirectFn* g_indirect[2] = {};

struct Stats {
    unsigned draws = 0;
    UINT minCount = ~0u;
    UINT maxCount = 0;
    UINT maxInstances = 0;
};

std::atomic<int> g_framesToCapture{0};
std::atomic<bool> g_requested{false};
std::mutex g_mutex;
std::map<std::string, Stats> g_signatures;

void Append(std::string& text, const char* format, ...)
{
    char buffer[96];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    text += buffer;
}

template <class T>
void Release(T* object)
{
    if (object)
        object->Release();
}

// Everything bound to the context that could tell one kind of mesh from another.
std::string Describe(ID3D11DeviceContext* context, const char* method)
{
    std::string text = method;

    ID3D11InputLayout* layout = nullptr;
    ID3D11VertexShader* vertexShader = nullptr;
    ID3D11PixelShader* pixelShader = nullptr;
    context->IAGetInputLayout(&layout);
    context->VSGetShader(&vertexShader, nullptr, nullptr);
    context->PSGetShader(&pixelShader, nullptr, nullptr);
    Append(text, " il %p vs %p ps %p", static_cast<void*>(layout), static_cast<void*>(vertexShader),
           static_cast<void*>(pixelShader));
    Release(layout);
    Release(vertexShader);
    Release(pixelShader);

    ID3D11Buffer* vertexBuffers[8] = {};
    UINT strides[8] = {};
    UINT offsets[8] = {};
    context->IAGetVertexBuffers(0, 8, vertexBuffers, strides, offsets);
    text += " stride";
    for (int i = 0; i < 8; ++i) {
        Append(text, " %u", vertexBuffers[i] ? strides[i] : 0);
        Release(vertexBuffers[i]);
    }

    ID3D11Buffer* constants[14] = {};
    context->VSGetConstantBuffers(0, 14, constants);
    text += " cb";
    for (int i = 0; i < 14; ++i) {
        if (!constants[i])
            continue;
        D3D11_BUFFER_DESC description{};
        constants[i]->GetDesc(&description);
        Append(text, " %d:%u", i, description.ByteWidth);
        constants[i]->Release();
    }

    ID3D11ShaderResourceView* resources[24] = {};
    context->VSGetShaderResources(0, 24, resources);
    text += " srv";
    for (int i = 0; i < 24; ++i) {
        if (!resources[i])
            continue;
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        resources[i]->GetDesc(&view);
        Append(text, " %d:%d/%d", i, static_cast<int>(view.ViewDimension), static_cast<int>(view.Format));
        resources[i]->Release();
    }

    ID3D11RenderTargetView* targets[8] = {};
    ID3D11DepthStencilView* depth = nullptr;
    context->OMGetRenderTargets(8, targets, &depth);
    int targetCount = 0;
    for (ID3D11RenderTargetView* target : targets) {
        targetCount += target != nullptr;
        Release(target);
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC depthDescription{};
    if (depth)
        depth->GetDesc(&depthDescription);
    Release(depth);

    D3D11_VIEWPORT viewport{};
    UINT viewports = 1;
    context->RSGetViewports(&viewports, &viewport);
    Append(text, " rt %d depth %d view %.0fx%.0f", targetCount, static_cast<int>(depthDescription.Format),
           viewports ? viewport.Width : 0.0f, viewports ? viewport.Height : 0.0f);

    // Where in the game the draw came from, as offsets into the executable.
    void* frames[24] = {};
    const USHORT depthOfStack = CaptureStackBackTrace(1, 24, frames, nullptr);
    const HMODULE exe = GetModuleHandleW(nullptr);
    text += " from";
    int listed = 0;
    for (USHORT i = 0; i < depthOfStack && listed < 6; ++i) {
        HMODULE owner = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCWSTR>(frames[i]), &owner) &&
            owner == exe) {
            Append(text, " %llX",
                   static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(frames[i]) -
                                                   reinterpret_cast<std::uintptr_t>(exe)));
            ++listed;
        }
    }
    return text;
}

void Record(ID3D11DeviceContext* context, const char* method, UINT count, UINT instances)
{
    if (g_framesToCapture.load(std::memory_order_relaxed) <= 0)
        return;

    const std::string key = Describe(context, method);
    std::scoped_lock lock(g_mutex);
    Stats& stats = g_signatures[key];
    ++stats.draws;
    stats.minCount = std::min(stats.minCount, count);
    stats.maxCount = std::max(stats.maxCount, count);
    stats.maxInstances = std::max(stats.maxInstances, instances);
}

template <int Kind>
void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* context, UINT count, UINT start, INT base)
{
    Record(context, "indexed", count, 1);
    g_drawIndexed[Kind](context, count, start, base);
}

template <int Kind>
void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* context, UINT count, UINT start)
{
    Record(context, "plain", count, 1);
    g_draw[Kind](context, count, start);
}

template <int Kind>
void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* context, UINT count, UINT instances,
                                                  UINT start, INT base, UINT firstInstance)
{
    Record(context, "instanced", count, instances);
    g_drawIndexedInstanced[Kind](context, count, instances, start, base, firstInstance);
}

template <int Kind>
void STDMETHODCALLTYPE HookedDrawInstanced(ID3D11DeviceContext* context, UINT count, UINT instances, UINT start,
                                           UINT firstInstance)
{
    Record(context, "plaininstanced", count, instances);
    g_drawInstanced[Kind](context, count, instances, start, firstInstance);
}

template <int Kind>
void STDMETHODCALLTYPE HookedIndirect(ID3D11DeviceContext* context, ID3D11Buffer* arguments, UINT offset)
{
    Record(context, "indirect", 0, 0);
    g_indirect[Kind](context, arguments, offset);
}

template <int Kind>
bool HookContext(void** vtable)
{
    return hook::Create("DrawIndexed", vtable[kDrawIndexedIndex], &HookedDrawIndexed<Kind>, g_drawIndexed[Kind]) &&
           hook::Create("Draw", vtable[kDrawIndex], &HookedDraw<Kind>, g_draw[Kind]) &&
           hook::Create("DrawIndexedInstanced", vtable[kDrawIndexedInstancedIndex], &HookedDrawIndexedInstanced<Kind>,
                        g_drawIndexedInstanced[Kind]) &&
           hook::Create("DrawInstanced", vtable[kDrawInstancedIndex], &HookedDrawInstanced<Kind>,
                        g_drawInstanced[Kind]) &&
           hook::Create("DrawIndexedInstancedIndirect", vtable[kDrawIndexedInstancedIndirectIndex],
                        &HookedIndirect<Kind>, g_indirect[Kind]);
}

} // namespace

bool Install()
{
    // A throwaway device gives us the function addresses.
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* immediate = nullptr;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                 &device, nullptr, &immediate))) {
        logger::Write("could not create a dummy D3D11 device");
        return false;
    }

    void** immediateTable = *reinterpret_cast<void***>(immediate);
    bool ok = HookContext<kImmediate>(immediateTable);

    ID3D11DeviceContext* deferred = nullptr;
    if (ok && SUCCEEDED(device->CreateDeferredContext(0, &deferred))) {
        void** deferredTable = *reinterpret_cast<void***>(deferred);
        // Shared functions are already hooked.
        if (deferredTable[kDrawIndexedIndex] != immediateTable[kDrawIndexedIndex])
            ok = HookContext<kDeferred>(deferredTable);
        deferred->Release();
    }

    immediate->Release();
    device->Release();
    return ok;
}

void RequestDump()
{
    g_requested = true;
}

void OnPresent()
{
    if (g_framesToCapture > 0) {
        if (--g_framesToCapture > 0)
            return;

        std::scoped_lock lock(g_mutex);
        static int dump = 0;
        logger::Write("=== draw dump %d: %zu kinds ===", ++dump, g_signatures.size());
        for (const auto& [key, stats] : g_signatures)
            logger::Write("draw n %u count %u-%u inst %u | %s", stats.draws, stats.minCount, stats.maxCount,
                          stats.maxInstances, key.c_str());
        logger::Write("=== end of draw dump ===");
        g_signatures.clear();
    } else if (g_requested.exchange(false)) {
        g_framesToCapture = 2;
    }
}

} // namespace draws
