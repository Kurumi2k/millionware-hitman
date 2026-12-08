#pragma once

// The game reads the mouse and keyboard through DirectInput, which window messages do not
// affect. These hooks hide that input from the game while `blocked` returns true.
namespace input {

bool Install(bool (*blocked)());

} // namespace input
