#include "hooks/renderer.hpp"

#include "config/settings.hpp"
#include "core/log.hpp"
#include "features/chams.hpp"
#include "features/esp.hpp"
#include "features/speedhack.hpp"
#include "game/game.hpp"
#include "hooks/draws.hpp"
#include "hooks/hook.hpp"
#include "hooks/input.hpp"
#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include "ui/watermark.hpp"

#include <Windows.h>
#include <d3d11.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <atomic>
#include <mutex>
#include <type_traits>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace renderer {
namespace {

constexpr int kPresentIndex = 8;
constexpr int kResizeBuffersIndex = 13;

using PresentFn = HRESULT STDMETHODCALLTYPE(IDXGISwapChain*, UINT, UINT);
using ResizeBuffersFn = HRESULT STDMETHODCALLTYPE(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
using SetCursorPosFn = BOOL WINAPI(int, int);
using ClipCursorFn = BOOL WINAPI(const RECT*);

PresentFn* g_originalPresent = nullptr;
ResizeBuffersFn* g_originalResizeBuffers = nullptr;
SetCursorPosFn* g_originalSetCursorPos = nullptr;
ClipCursorFn* g_originalClipCursor = nullptr;

IDXGISwapChain* g_swapChain = nullptr; // the chain we draw on, not owned
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
ID3D11RenderTargetView* g_target = nullptr;
HWND g_window = nullptr;
WNDPROC g_originalWndProc = nullptr;

// ImGui is touched by both the render thread and the window thread.
std::recursive_mutex g_imguiMutex;
std::atomic<bool> g_menuOpen{true};
std::atomic<bool> g_unload{false};
bool g_ready = false;

bool IsInputMessage(UINT message)
{
    return (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) ||
           (message >= WM_KEYFIRST && message <= WM_KEYLAST) || message == WM_INPUT;
}

LRESULT CALLBACK WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const bool firstPress = message == WM_KEYDOWN && !(lParam & (1 << 30));
    if (firstPress && wParam == VK_INSERT)
        g_menuOpen = !g_menuOpen;
    if (firstPress && wParam == VK_END)
        g_unload = true;

    if (g_menuOpen) {
        {
            std::scoped_lock lock(g_imguiMutex);
            ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam);
        }
        // Key releases still reach the game so nothing stays "held" after the menu opens.
        if (IsInputMessage(message) && message != WM_KEYUP && message != WM_SYSKEYUP) {
            // WM_INPUT must reach DefWindowProc for the system to free it.
            return message == WM_INPUT ? DefWindowProcW(window, message, wParam, lParam) : 0;
        }
    }
    return CallWindowProcW(g_originalWndProc, window, message, wParam, lParam);
}

// The game re-centres and clips the cursor every frame; ignore that while the menu is open.
BOOL WINAPI HookedSetCursorPos(int x, int y)
{
    return g_menuOpen ? TRUE : g_originalSetCursorPos(x, y);
}

BOOL WINAPI HookedClipCursor(const RECT* rect)
{
    return g_originalClipCursor(g_menuOpen ? nullptr : rect);
}

bool CreateTarget(IDXGISwapChain* swapChain)
{
    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))))
        return false;

    const HRESULT result = g_device->CreateRenderTargetView(backBuffer, nullptr, &g_target);
    backBuffer->Release();
    return SUCCEEDED(result);
}

void ReleaseTarget()
{
    if (g_target) {
        g_target->Release();
        g_target = nullptr;
    }
}

bool Setup(IDXGISwapChain* swapChain)
{
    DXGI_SWAP_CHAIN_DESC description{};
    if (FAILED(swapChain->GetDesc(&description)))
        return false;
    if (FAILED(swapChain->GetDevice(IID_PPV_ARGS(&g_device))))
        return false; // not a D3D11 swap chain (the DX12 build is not supported)

    g_device->GetImmediateContext(&g_context);
    g_window = description.OutputWindow;
    g_swapChain = swapChain;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    theme::Apply();
    ImGui_ImplWin32_Init(g_window);
    ImGui_ImplDX11_Init(g_device, g_context);
    watermark::Init(g_device);

    // Saved before swapping: the window thread can call WndProc as soon as it is installed.
    g_originalWndProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(g_window, GWLP_WNDPROC));
    SetWindowLongPtrW(g_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&WndProc));

    logger::Write("overlay ready");
    return true;
}

// Hotkeys only react while the game has focus and nothing is being typed in the menu.
void UpdateHotkeys()
{
    const bool allowed = GetForegroundWindow() == g_window && !menu::IsCapturingKey() &&
                         !(g_menuOpen && ImGui::GetIO().WantTextInput);
    g_settings.ForEach([allowed](const char*, auto& value) {
        if constexpr (std::is_same_v<std::remove_reference_t<decltype(value)>, Toggle>)
            keybind::Update(value, allowed);
    });
}

void DrawFrame()
{
    std::scoped_lock lock(g_imguiMutex);

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    const bool menuOpen = g_menuOpen;
    io.MouseDrawCursor = menuOpen;
    if (menuOpen && GetForegroundWindow() == g_window) {
        // Fallback in case the game suppresses legacy mouse button messages.
        io.AddMouseButtonEvent(0, (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
        io.AddMouseButtonEvent(1, (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
    }

    ImGui::NewFrame();
    UpdateHotkeys();
    game::Update();
    chams::Composite();
    esp::Draw();
    if (menuOpen)
        menu::Draw();
    else
        menu::Hide();
    watermark::Draw();
    ImGui::Render();

    ID3D11RenderTargetView* previousTarget = nullptr;
    ID3D11DepthStencilView* previousDepth = nullptr;
    g_context->OMGetRenderTargets(1, &previousTarget, &previousDepth);

    g_context->OMSetRenderTargets(1, &g_target, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    chams::Clear(g_context);
    g_context->OMSetRenderTargets(1, &previousTarget, previousDepth);

    if (previousTarget)
        previousTarget->Release();
    if (previousDepth)
        previousDepth->Release();
}

HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* swapChain, UINT interval, UINT flags)
{
    if (!g_ready)
        g_ready = Setup(swapChain);

    speedhack::Update();

    if (g_ready && swapChain == g_swapChain && (g_target || CreateTarget(swapChain)))
        DrawFrame();

    return g_originalPresent(swapChain, interval, flags);
}

HRESULT STDMETHODCALLTYPE HookedResizeBuffers(IDXGISwapChain* swapChain, UINT count, UINT width, UINT height,
                                              DXGI_FORMAT format, UINT flags)
{
    // Every back buffer reference must be gone or the resize fails. Recreated on next Present.
    if (swapChain == g_swapChain)
        ReleaseTarget();
    return g_originalResizeBuffers(swapChain, count, width, height, format, flags);
}

// All swap chains share one vtable, so a throwaway chain gives us the function addresses.
bool FindSwapChainMethods(void*& present, void*& resizeBuffers)
{
    const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED, 0, 0, 8, 8, nullptr, nullptr,
                                        nullptr, nullptr);
    if (!window)
        return false;

    DXGI_SWAP_CHAIN_DESC description{};
    description.BufferCount = 1;
    description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.OutputWindow = window;
    description.SampleDesc.Count = 1;
    description.Windowed = TRUE;

    IDXGISwapChain* swapChain = nullptr;
    ID3D11Device* device = nullptr;
    const HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &description,
        &swapChain, &device, nullptr, nullptr);

    if (SUCCEEDED(result)) {
        void** vtable = *reinterpret_cast<void***>(swapChain);
        present = vtable[kPresentIndex];
        resizeBuffers = vtable[kResizeBuffersIndex];
        swapChain->Release();
        device->Release();
    }
    DestroyWindow(window);
    return SUCCEEDED(result);
}

} // namespace

bool Install()
{
    void* present = nullptr;
    void* resizeBuffers = nullptr;
    if (!FindSwapChainMethods(present, resizeBuffers)) {
        logger::Write("could not create a dummy D3D11 swap chain");
        return false;
    }

    return hook::Create("Present", present, &HookedPresent, g_originalPresent) &&
           hook::Create("ResizeBuffers", resizeBuffers, &HookedResizeBuffers, g_originalResizeBuffers) &&
           hook::Create("SetCursorPos", reinterpret_cast<void*>(&SetCursorPos), &HookedSetCursorPos,
                        g_originalSetCursorPos) &&
           hook::Create("ClipCursor", reinterpret_cast<void*>(&ClipCursor), &HookedClipCursor,
                        g_originalClipCursor) &&
           input::Install([] { return g_menuOpen.load(); }) && draws::Install();
}

bool UnloadRequested()
{
    return g_unload;
}

void Release()
{
    g_menuOpen = false;
    if (!g_ready)
        return;

    SetWindowLongPtrW(g_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_originalWndProc));
    Sleep(100); // let a WndProc call that is already running return

    std::scoped_lock lock(g_imguiMutex);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    watermark::Shutdown();
    chams::Release();
    ReleaseTarget();
    g_context->Release();
    g_device->Release();
    g_ready = false;
}

} // namespace renderer
