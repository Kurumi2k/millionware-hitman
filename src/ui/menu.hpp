#pragma once

// The millionware menu: layout only. It edits g_settings and calls config/game functions.
namespace menu {

void Draw();

// Call on frames where the menu is closed, so pop-ups do not linger.
void Hide();

// True while waiting for the user to press a key to assign; hotkeys should be ignored.
bool IsCapturingKey();

} // namespace menu
