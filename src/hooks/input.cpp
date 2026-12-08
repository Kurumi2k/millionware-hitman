#include "hooks/input.hpp"

#include "core/log.hpp"
#include "hooks/hook.hpp"

#define DIRECTINPUT_VERSION 0x0800
#include <Windows.h>
#include <objbase.h> // COM types for dinput.h, left out by WIN32_LEAN_AND_MEAN
#include <dinput.h>

#include <cstring>

namespace input {
namespace {

// IDirectInputDevice8 vtable slots.
constexpr int kGetDeviceStateIndex = 9;
constexpr int kGetDeviceDataIndex = 10;

using GetDeviceStateFn = HRESULT STDMETHODCALLTYPE(void*, DWORD, LPVOID);
using GetDeviceDataFn = HRESULT STDMETHODCALLTYPE(void*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);

bool (*g_blocked)() = nullptr;

// The ANSI and Unicode devices have their own methods, index 0 and 1.
GetDeviceStateFn* g_originalState[2] = {};
GetDeviceDataFn* g_originalData[2] = {};

// DIDEVCAPS and these two methods are the same for both character sets.
BYTE DeviceType(void* device)
{
    DIDEVCAPS caps{};
    caps.dwSize = sizeof(caps);
    if (FAILED(static_cast<IDirectInputDevice8W*>(device)->GetCapabilities(&caps)))
        return 0;
    return LOBYTE(caps.dwDevType);
}

// Controllers are left alone: an all-zero joystick state is not a centred one.
bool IsMouseOrKeyboard(BYTE type)
{
    return type == DI8DEVTYPE_MOUSE || type == DI8DEVTYPE_KEYBOARD;
}

template <int Set>
HRESULT STDMETHODCALLTYPE HookedGetDeviceState(void* device, DWORD size, LPVOID data)
{
    const HRESULT result = g_originalState[Set](device, size, data);
    if (SUCCEEDED(result) && data && g_blocked() && IsMouseOrKeyboard(DeviceType(device)))
        std::memset(data, 0, size); // nothing moved, nothing pressed
    return result;
}

template <int Set>
HRESULT STDMETHODCALLTYPE HookedGetDeviceData(void* device, DWORD size, LPDIDEVICEOBJECTDATA data,
                                              LPDWORD count, DWORD flags)
{
    const HRESULT result = g_originalData[Set](device, size, data, count, flags);
    if (FAILED(result) || !data || !count || !g_blocked())
        return result;

    const BYTE type = DeviceType(device);
    if (!IsMouseOrKeyboard(type))
        return result;

    // Keep only button and key releases. Entries are `size` bytes apart.
    auto* bytes = reinterpret_cast<BYTE*>(data);
    DWORD kept = 0;
    for (DWORD i = 0; i < *count; ++i) {
        const auto* event = reinterpret_cast<const DIDEVICEOBJECTDATA*>(bytes + i * size);
        const bool isButton = type == DI8DEVTYPE_KEYBOARD || event->dwOfs >= static_cast<DWORD>(DIMOFS_BUTTON0);
        if (isButton && !(event->dwData & 0x80)) {
            std::memmove(bytes + kept * size, event, size);
            ++kept;
        }
    }
    *count = kept;
    return result;
}

// Every device of one character set shares its methods, so a throwaway mouse gives us them.
bool FindMethods(REFIID interfaceId, void*& getState, void*& getData)
{
    void* raw = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, interfaceId, &raw, nullptr)))
        return false;

    // CreateDevice sits in the same slot of both interfaces.
    auto* directInput = static_cast<IDirectInput8W*>(raw);
    IDirectInputDevice8W* device = nullptr;
    const bool created = SUCCEEDED(directInput->CreateDevice(GUID_SysMouse, &device, nullptr));
    if (created) {
        void** vtable = *reinterpret_cast<void***>(device);
        getState = vtable[kGetDeviceStateIndex];
        getData = vtable[kGetDeviceDataIndex];
        device->Release();
    }
    directInput->Release();
    return created;
}

} // namespace

bool Install(bool (*blocked)())
{
    g_blocked = blocked;

    void* state[2] = {};
    void* data[2] = {};
    if (!FindMethods(IID_IDirectInput8A, state[0], data[0]) ||
        !FindMethods(IID_IDirectInput8W, state[1], data[1])) {
        logger::Write("could not create a DirectInput device");
        return false;
    }

    // A function shared by both sets must only be hooked once.
    bool ok = hook::Create("GetDeviceState A", state[0], &HookedGetDeviceState<0>, g_originalState[0]) &&
              hook::Create("GetDeviceData A", data[0], &HookedGetDeviceData<0>, g_originalData[0]);
    if (ok && state[1] != state[0])
        ok = hook::Create("GetDeviceState W", state[1], &HookedGetDeviceState<1>, g_originalState[1]);
    if (ok && data[1] != data[0])
        ok = hook::Create("GetDeviceData W", data[1], &HookedGetDeviceData<1>, g_originalData[1]);
    return ok;
}

} // namespace input
