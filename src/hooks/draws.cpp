#include "hooks/draws.hpp"

#include "core/log.hpp"
#include "features/chams.hpp"
#include "hooks/hook.hpp"

#include <Windows.h>
#include <d3d11.h>

namespace draws {
namespace {

// Positions in the ID3D11DeviceContext vtable.
constexpr int kDrawIndexedIndex = 12;
constexpr int kDrawIndexedInstancedIndex = 20;

// Immediate and deferred contexts can have different functions behind the same method.
constexpr int kImmediate = 0;
constexpr int kDeferred = 1;

using DrawIndexedFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT, INT);
using DrawIndexedInstancedFn = void STDMETHODCALLTYPE(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);

DrawIndexedFn* g_drawIndexed[2] = {};
DrawIndexedInstancedFn* g_drawIndexedInstanced[2] = {};

template <int Kind>
void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* context, UINT count, UINT start, INT base)
{
    g_drawIndexed[Kind](context, count, start, base);

    auto again = [&] { g_drawIndexed[Kind](context, count, start, base); };
    chams::Paint(context, [](void* draw) { (*static_cast<decltype(again)*>(draw))(); }, &again);
}

template <int Kind>
void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* context, UINT count, UINT instances,
                                                  UINT start, INT base, UINT firstInstance)
{
    g_drawIndexedInstanced[Kind](context, count, instances, start, base, firstInstance);

    auto again = [&] { g_drawIndexedInstanced[Kind](context, count, instances, start, base, firstInstance); };
    chams::Paint(context, [](void* draw) { (*static_cast<decltype(again)*>(draw))(); }, &again);
}

template <int Kind>
bool HookContext(void** vtable)
{
    return hook::Create("DrawIndexed", vtable[kDrawIndexedIndex], &HookedDrawIndexed<Kind>, g_drawIndexed[Kind]) &&
           hook::Create("DrawIndexedInstanced", vtable[kDrawIndexedInstancedIndex], &HookedDrawIndexedInstanced<Kind>,
                        g_drawIndexedInstanced[Kind]);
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

} // namespace draws
