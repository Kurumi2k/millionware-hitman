#include "core/keybind.hpp"

#include <Windows.h>

namespace keybind {
namespace {

bool IsDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

bool CanBind(int key)
{
    switch (key) {
    case VK_LBUTTON:
    case VK_RBUTTON:
    case VK_INSERT: // menu
    case VK_END:    // unload
    case VK_SHIFT:  // the left/right codes are reported too, bind those
    case VK_CONTROL:
    case VK_MENU:
        return false;
    default:
        return true;
    }
}

} // namespace

void Update(Toggle& toggle, bool inputAllowed)
{
    const bool down = inputAllowed && toggle.key != 0 && IsDown(toggle.key);

    if (toggle.mode == Toggle::kHold)
        toggle.keyActive = down;
    else if (toggle.mode == Toggle::kToggle && down && !toggle.keyWasDown)
        toggle.keyActive = !toggle.keyActive;

    toggle.keyWasDown = down;
}

std::string Name(int key)
{
    switch (key) {
    case 0: return "None";
    case VK_MBUTTON: return "Mouse 3";
    case VK_XBUTTON1: return "Mouse 4";
    case VK_XBUTTON2: return "Mouse 5";
    default: break;
    }

    const UINT scan = MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC_EX);
    LONG parameter = static_cast<LONG>((scan & 0xFF) << 16);
    const bool navigation = key >= VK_PRIOR && key <= VK_DELETE; // arrows, home, page up...
    if ((scan & 0xFF00) || navigation)
        parameter |= 1 << 24; // extended key

    wchar_t wide[32]{};
    char utf8[96]{};
    if (GetKeyNameTextW(parameter, wide, 32) <= 0 ||
        !WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof(utf8), nullptr, nullptr))
        return "Key " + std::to_string(key);
    return utf8;
}

void Capture::Begin(Toggle& toggle)
{
    target_ = &toggle;
    for (int key = 1; key < 255; ++key)
        held_[key] = IsDown(key);
}

void Capture::Poll()
{
    if (!target_)
        return;

    for (int key = 1; key < 255; ++key) {
        const bool down = IsDown(key);
        const bool pressed = down && !held_[key];
        held_[key] = down;
        if (!pressed || !CanBind(key))
            continue;

        target_->key = key == VK_ESCAPE ? 0 : key;
        target_->keyActive = false;
        target_->keyWasDown = true; // do not treat this same press as a toggle
        target_ = nullptr;
        return;
    }
}

} // namespace keybind
