#pragma once
#include <imgui.h>

// Colours and metrics of the millionware menu.
namespace theme {

inline constexpr ImU32 kBackground = IM_COL32(0x18, 0x18, 0x18, 255);
inline constexpr ImU32 kOutline = IM_COL32(0x0A, 0x0A, 0x0A, 255);
inline constexpr ImU32 kDark = IM_COL32(0x0C, 0x0C, 0x0C, 255);
inline constexpr ImU32 kLight = IM_COL32(0x3A, 0x3A, 0x3A, 255);
inline constexpr ImU32 kTrack = IM_COL32(0x0E, 0x0E, 0x0E, 255);
inline constexpr ImU32 kText = IM_COL32(0xC8, 0xC8, 0xC8, 255);
inline constexpr ImU32 kDim = IM_COL32(0x78, 0x78, 0x78, 255);
inline constexpr ImU32 kHover = IM_COL32(0xF0, 0xF0, 0xF0, 255);
inline constexpr ImU32 kRowHover = IM_COL32(0x24, 0x24, 0x24, 255);
inline constexpr ImU32 kTitle = IM_COL32(0xC0, 0xC0, 0xC0, 255);
inline constexpr ImU32 kAccent = IM_COL32(0x00, 0xE5, 0xEE, 255);
inline constexpr ImU32 kAlphaBar = IM_COL32(0xBE, 0xBE, 0xBE, 255);
inline constexpr ImU32 kBlack = IM_COL32(0, 0, 0, 255);
inline constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);

inline constexpr float kMenuWidth = 500.0f;
inline constexpr float kMenuHeight = 402.0f;
inline constexpr float kRow = 15.0f;
inline constexpr float kDragHeight = 62.0f;

// The user's accent colour, for the watermark, tabs and logo. kAccent colours the controls.
ImU32 Accent();

// Applies the ImGui style and font. Call once, after the ImGui context exists.
void Apply();

} // namespace theme
