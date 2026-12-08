#pragma once
#include "core/keybind.hpp"

#include <imgui.h>

#include <string>
#include <vector>

// The menu's custom widgets. Positions are in pixels relative to the menu's top left corner.
namespace widgets {

// Call after ImGui::Begin of the menu window, before any widget.
void BeginFrame();

// Call after ImGui::End of the menu window: draws the colour picker and drop-down lists.
void EndFrame();

// Closes pop-ups and stops waiting for a hotkey (tab change, menu hidden).
void Reset();

bool IsCapturingKey();

void Text(float x, float centreY, ImU32 color, const char* text);
void TripleBox(float x0, float y0, float x1, float y1);
void Group(float x0, float y0, float x1, float y1, const char* title);

// A disabled checkbox is greyed out and cannot be clicked.
bool Checkbox(const char* label, float x, float centreY, bool& value, bool enabled = true);

// "[None]" button, right aligned. Left click assigns, right click chooses the mode.
void Hotkey(Toggle& toggle, float rightX, float centreY);

// Colour square that opens the picker. `color` must stay valid while it is open.
void Swatch(const char* id, float x, float y, float (&color)[4]);

// Right click the number to type a value.
void Slider(const char* id, const char* label, float x, float labelY, float width, float& value,
            float minimum, float maximum);

bool Button(const char* id, const char* label, float x, float y, float width);

// Label with a drop-down below it. Returns true when the user picked another entry.
bool Combo(const char* id, const char* label, float x, float labelY, float width,
           const std::vector<std::string>& items, int& selected);

} // namespace widgets
