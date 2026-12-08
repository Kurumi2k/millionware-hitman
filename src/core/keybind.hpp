#pragma once
#include <string>

// A feature switch with an optional hotkey. Keys are Windows virtual key codes and are
// polled directly, so hotkeys work whether or not the menu is open.
struct Toggle {
    enum Mode { kToggle = 0, kHold = 1, kAlways = 2 };

    bool enabled = false; // the checkbox
    int key = 0;          // 0 = none
    int mode = kAlways;

    // Runtime state, not saved.
    bool keyActive = false;
    bool keyWasDown = false;

    // Ticked, and the hotkey (if any) currently allows it.
    bool IsOn() const { return enabled && (key == 0 || mode == kAlways || keyActive); }
};

namespace keybind {

// Call once per frame. With `inputAllowed` false, keys are treated as released.
void Update(Toggle& toggle, bool inputAllowed);

std::string Name(int key);

// Waits for the next key press, for assigning a hotkey.
class Capture {
public:
    void Begin(Toggle& toggle);
    void Cancel() { target_ = nullptr; }
    void Poll(); // call once per frame; Escape clears the hotkey

    bool Active() const { return target_ != nullptr; }
    bool IsFor(const Toggle& toggle) const { return target_ == &toggle; }

private:
    Toggle* target_ = nullptr;
    bool held_[256] = {}; // keys already down, which must be released before they count
};

} // namespace keybind
