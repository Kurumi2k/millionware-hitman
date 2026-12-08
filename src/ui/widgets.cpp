#include "ui/widgets.hpp"

#include "ui/theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace widgets {
namespace {

using namespace theme;

constexpr float kCheckSize = 8.0f;
constexpr float kItemHeight = 15.0f;

// At most one drop-down list or hotkey mode list is open at a time.
struct List {
    ImGuiID owner = 0;
    ImVec2 position;
    ImVec2 min, max;
    float width = 0.0f; // 0 = fit the text
    int openFrame = 0;
    int selected = -1;
    std::vector<std::string> items;
    Toggle* mode = nullptr; // set for a hotkey mode list
    float* color = nullptr; // set for the picker's copy/paste list
};

struct Picker {
    float* color = nullptr;
    float hsv[3] = {}; // kept so the hue survives greys and black
    ImVec2 anchor;
    int openFrame = 0;
};

struct State {
    ImDrawList* draw = nullptr;
    ImVec2 origin;
    List list;
    Picker picker;
    ImGuiID resultOwner = 0; // a drop-down choice waiting for its widget
    int result = -1;
    keybind::Capture capture;
    ImGuiID editing = 0;
    char editBuffer[16] = {};
} g;

ImVec2 At(float x, float y)
{
    return {g.origin.x + x, g.origin.y + y};
}

ImVec2 Offset(ImVec2 point, float x, float y)
{
    return {point.x + x, point.y + y};
}

float Saturate(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

void Border(ImDrawList* draw, ImVec2 a, ImVec2 b, ImU32 color, float grow = 0.0f)
{
    draw->AddRect(Offset(a, -grow, -grow), Offset(b, grow, grow), color);
}

// Text with a 1px drop shadow, vertically centred on position.y.
void ShadowText(ImDrawList* draw, ImVec2 position, ImU32 color, const char* text)
{
    const ImVec2 size = ImGui::CalcTextSize(text);
    const ImVec2 p(std::floor(position.x), std::floor(position.y - size.y * 0.5f));
    draw->AddText(Offset(p, 1, 1), kBlack, text);
    draw->AddText(p, color, text);
}

// Dark, light, dark frame.
void Frame(ImDrawList* draw, ImVec2 a, ImVec2 b)
{
    Border(draw, a, b, kOutline, 1.0f);
    Border(draw, a, b, kLight);
    Border(draw, a, b, kDark, -1.0f);
}

bool HoveringInMenu(ImVec2 a, ImVec2 b)
{
    return ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b, false);
}

void OpenList(ImGuiID owner, ImVec2 position, float width, std::vector<std::string> items, int selected)
{
    g.list = {};
    g.list.owner = owner;
    g.list.position = position;
    g.list.width = width;
    g.list.items = std::move(items);
    g.list.selected = selected;
    g.list.openFrame = ImGui::GetFrameCount();
}

// An invisible window that stops clicks reaching whatever is underneath a pop-up.
void BeginPopupWindow(const char* name, ImVec2 position, ImVec2 size, bool focus)
{
    if (focus)
        ImGui::SetNextWindowFocus();
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(name, nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoNav);
}

void CopyColor(const float* color)
{
    char text[16];
    std::snprintf(text, sizeof(text), "#%02X%02X%02X%02X", static_cast<int>(color[0] * 255 + 0.5f),
                  static_cast<int>(color[1] * 255 + 0.5f), static_cast<int>(color[2] * 255 + 0.5f),
                  static_cast<int>(color[3] * 255 + 0.5f));
    ImGui::SetClipboardText(text);
}

// Accepts #RRGGBB or #RRGGBBAA, the '#' being optional.
void PasteColor(float* color)
{
    const char* text = ImGui::GetClipboardText();
    if (!text)
        return;
    while (*text == ' ' || *text == '#')
        ++text;

    char* end = nullptr;
    const unsigned long value = std::strtoul(text, &end, 16);
    const auto digits = end - text;
    if (digits != 6 && digits != 8)
        return;

    const unsigned long rgba = digits == 6 ? (value << 8) | static_cast<int>(color[3] * 255 + 0.5f) : value;
    for (int i = 0; i < 4; ++i)
        color[i] = static_cast<float>((rgba >> (24 - 8 * i)) & 0xFF) / 255.0f;
}

void SyncPickerHsv()
{
    float h, s, v;
    ImGui::ColorConvertRGBtoHSV(g.picker.color[0], g.picker.color[1], g.picker.color[2], h, s, v);
    if (s > 0.0f && v > 0.0f)
        g.picker.hsv[0] = h;
    g.picker.hsv[1] = s;
    g.picker.hsv[2] = v;
}

// Returns the picker's rectangle through min/max.
void DrawPicker(ImVec2& min, ImVec2& max)
{
    constexpr float kWidth = 175.0f, kHeight = 171.0f, kSquare = 150.0f;
    const ImVec2 position(std::floor(g.picker.anchor.x), std::floor(g.picker.anchor.y));
    min = position;
    max = Offset(position, kWidth, kHeight);

    BeginPopupWindow("##mw_picker", position, {kWidth, kHeight}, ImGui::GetFrameCount() == g.picker.openFrame);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImVec2 squareA = Offset(position, 5, 4), squareB = Offset(squareA, kSquare, kSquare);
    const ImVec2 hueA = Offset(position, 159, 4), hueB = Offset(hueA, 12, kSquare);
    const ImVec2 alphaA = Offset(position, 5, 157), alphaB = Offset(alphaA, kSquare, 9);

    float* hsv = g.picker.hsv;
    float& alpha = g.picker.color[3];
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (!g.list.owner) { // not while the copy/paste list is on top
        bool changed = false;
        ImGui::SetCursorScreenPos(squareA);
        ImGui::InvisibleButton("##square", {kSquare, kSquare});
        if (ImGui::IsItemActive()) {
            hsv[1] = Saturate((mouse.x - squareA.x) / (kSquare - 1));
            hsv[2] = 1.0f - Saturate((mouse.y - squareA.y) / (kSquare - 1));
            changed = true;
        }
        ImGui::SetCursorScreenPos(hueA);
        ImGui::InvisibleButton("##hue", {12, kSquare});
        if (ImGui::IsItemActive()) {
            hsv[0] = std::min(Saturate((mouse.y - hueA.y) / (kSquare - 1)), 0.9999f);
            changed = true;
        }
        ImGui::SetCursorScreenPos(alphaA);
        ImGui::InvisibleButton("##alpha", {kSquare, 9});
        if (ImGui::IsItemActive())
            alpha = Saturate((mouse.x - alphaA.x) / (kSquare - 1));
        if (changed)
            ImGui::ColorConvertHSVtoRGB(hsv[0], hsv[1], hsv[2], g.picker.color[0], g.picker.color[1],
                                        g.picker.color[2]);
    }

    draw->AddRectFilled(min, max, kBackground);
    Frame(draw, min, max);

    float r, green, b;
    ImGui::ColorConvertHSVtoRGB(hsv[0], 1.0f, 1.0f, r, green, b);
    const ImU32 pure = ImGui::ColorConvertFloat4ToU32({r, green, b, 1.0f});
    draw->AddRectFilledMultiColor(squareA, squareB, kWhite, pure, pure, kWhite);
    draw->AddRectFilledMultiColor(squareA, squareB, 0, 0, kBlack, kBlack);
    Border(draw, squareA, squareB, kDark, 1);
    Border(draw, squareA, squareB, kLight, 2);

    static const ImU32 kHues[7] = {IM_COL32(255, 0, 0, 255),   IM_COL32(255, 255, 0, 255),
                                   IM_COL32(0, 255, 0, 255),   IM_COL32(0, 255, 255, 255),
                                   IM_COL32(0, 0, 255, 255),   IM_COL32(255, 0, 255, 255),
                                   IM_COL32(255, 0, 0, 255)};
    for (int i = 0; i < 6; ++i) {
        draw->AddRectFilledMultiColor({hueA.x, hueA.y + i * 25.0f}, {hueB.x, hueA.y + (i + 1) * 25.0f},
                                      kHues[i], kHues[i], kHues[i + 1], kHues[i + 1]);
    }
    Border(draw, hueA, hueB, kDark, 1);
    Border(draw, hueA, hueB, kLight, 2);
    const float hueY = std::floor(hueA.y + hsv[0] * (kSquare - 3));
    draw->AddRectFilled({hueA.x, hueY}, {hueB.x, hueY + 3}, kText);
    Border(draw, {hueA.x, hueY}, {hueB.x, hueY + 3}, kDark);

    draw->AddRectFilled(alphaA, alphaB, kAlphaBar);
    Border(draw, alphaA, alphaB, kDark, 1);
    Border(draw, alphaA, alphaB, kLight, 2);
    const float alphaX = std::floor(alphaA.x + alpha * (kSquare - 2));
    draw->AddRectFilled({alphaX, alphaA.y}, {alphaX + 1, alphaB.y}, kBlack);
    draw->AddRectFilled({alphaX + 1, alphaA.y}, {alphaX + 2, alphaB.y}, kWhite);

    const ImVec2 cursor(std::floor(squareA.x + hsv[1] * (kSquare - 1)),
                        std::floor(squareA.y + (1.0f - hsv[2]) * (kSquare - 1)));
    Border(draw, Offset(cursor, -2, -2), Offset(cursor, 3, 3), kBlack);
    draw->AddRectFilled(cursor, Offset(cursor, 1, 1), kWhite);

    ImGui::End();
}

// Drawn on the foreground layer and hit tested by hand, so it is always on top.
void DrawList()
{
    List& list = g.list;
    float width = list.width;
    if (width <= 0.0f) {
        for (const std::string& item : list.items)
            width = std::max(width, std::floor(ImGui::CalcTextSize(item.c_str()).x) + 22.0f);
    }
    const float height = list.items.size() * kItemHeight + 6.0f;

    const ImVec2 a(std::floor(list.position.x), std::floor(list.position.y));
    const ImVec2 b = Offset(a, width, height);
    list.min = a;
    list.max = b;
    const bool fresh = ImGui::GetFrameCount() == list.openFrame; // ignore the opening click

    BeginPopupWindow("##mw_list", a, {width, height}, fresh);
    ImGui::End();

    ImDrawList* draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(a, b, kBackground);
    Frame(draw, a, b);

    int clicked = -1;
    for (int i = 0; i < static_cast<int>(list.items.size()); ++i) {
        const ImVec2 rowA(a.x + 3, a.y + 3 + i * kItemHeight);
        const ImVec2 rowB(b.x - 3, rowA.y + kItemHeight);
        const bool hovered = ImGui::IsMouseHoveringRect(rowA, rowB, false);
        if (hovered)
            draw->AddRectFilled(rowA, rowB, kRowHover);
        if (hovered && !fresh && ImGui::IsMouseClicked(0))
            clicked = i;
        const ImU32 color = i == list.selected ? Accent() : (hovered ? kHover : kText);
        ShadowText(draw, Offset(rowA, 6, kItemHeight * 0.5f), color, list.items[i].c_str());
    }

    const bool clickedOutside = !fresh && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1)) &&
                                !ImGui::IsMouseHoveringRect(a, b, false);
    if (clicked < 0 && !clickedOutside)
        return;

    if (clicked >= 0) {
        if (list.mode) {
            list.mode->mode = clicked;
            list.mode->keyActive = false;
        } else if (list.color) {
            if (clicked == 0) {
                CopyColor(list.color);
            } else {
                PasteColor(list.color);
                SyncPickerHsv();
            }
        } else {
            g.resultOwner = list.owner;
            g.result = clicked;
        }
    }
    list = {};
}

} // namespace

void BeginFrame()
{
    g.draw = ImGui::GetWindowDrawList();
    g.origin = ImVec2(std::floor(ImGui::GetWindowPos().x), std::floor(ImGui::GetWindowPos().y));
    g.capture.Poll();
}

void EndFrame()
{
    if (g.picker.color) {
        const bool listWasOpen = g.list.owner != 0;
        ImVec2 min, max;
        DrawPicker(min, max);

        const bool overPicker = ImGui::IsMouseHoveringRect(min, max, false);
        const bool overList = listWasOpen && ImGui::IsMouseHoveringRect(g.list.min, g.list.max, false);
        if (overPicker && ImGui::IsMouseClicked(1)) {
            OpenList(ImGui::GetID("##colorlist"), ImGui::GetIO().MousePos, 0.0f, {"Copy", "Paste"}, -1);
            g.list.color = g.picker.color;
        } else if (ImGui::GetFrameCount() != g.picker.openFrame && ImGui::IsMouseClicked(0) && !overPicker &&
                   !overList) {
            g.picker.color = nullptr;
        }
    }
    if (g.list.owner)
        DrawList();
}

void Reset()
{
    g.list = {};
    g.picker = {};
    g.capture.Cancel();
    g.editing = 0;
    g.resultOwner = 0;
}

bool IsCapturingKey()
{
    return g.capture.Active();
}

void Text(float x, float centreY, ImU32 color, const char* text)
{
    ShadowText(g.draw, At(x, centreY), color, text);
}

void TripleBox(float x0, float y0, float x1, float y1)
{
    Frame(g.draw, At(x0, y0), At(x1, y1));
}

void Group(float x0, float y0, float x1, float y1, const char* title)
{
    TripleBox(x0, y0, x1, y1);
    const ImVec2 size = ImGui::CalcTextSize(title);
    g.draw->AddRectFilled(At(x0 + 7, y0 - 2), At(x0 + 13 + size.x, y0 + 3), kBackground);
    Text(x0 + 10, y0, kTitle, title);
}

bool Checkbox(const char* label, float x, float centreY, bool& value, bool enabled)
{
    const ImVec2 a = At(x, centreY - kCheckSize * 0.5f);
    const ImVec2 b = Offset(a, kCheckSize, kCheckSize);

    bool pressed = false;
    if (enabled) {
        ImGui::SetCursorScreenPos(Offset(a, -1, -3));
        ImGui::PushID(label);
        pressed = ImGui::InvisibleButton(
            "##check", {kCheckSize + 9 + ImGui::CalcTextSize(label).x, kCheckSize + 6});
        ImGui::PopID();
        if (pressed)
            value = !value;
    }

    Border(g.draw, a, b, kDark, 1);
    g.draw->AddRectFilled(a, b, enabled && value ? Accent() : kTrack);
    Text(x + kCheckSize + 7, centreY, enabled ? kText : kDim, label);
    return pressed;
}

void Hotkey(Toggle& toggle, float rightX, float centreY)
{
    const bool listening = g.capture.IsFor(toggle);
    const std::string text = "[" + (listening ? std::string("...") : keybind::Name(toggle.key)) + "]";
    const float x = rightX - ImGui::CalcTextSize(text.c_str()).x;
    const bool hovered = HoveringInMenu(At(x - 2, centreY - 7), At(rightX + 2, centreY + 7));

    if (!g.capture.Active() && hovered && ImGui::IsMouseClicked(0)) {
        g.capture.Begin(toggle);
    } else if (hovered && ImGui::IsMouseClicked(1)) {
        g.capture.Cancel();
        ImGui::PushID(&toggle);
        OpenList(ImGui::GetID("##mode"), ImGui::GetIO().MousePos, 0.0f, {"Toggle", "Hold", "Always"},
                 toggle.mode);
        ImGui::PopID();
        g.list.mode = &toggle;
    }

    const ImU32 color = listening ? Accent() : (hovered ? kHover : (toggle.key ? kText : kDim));
    Text(x, centreY, color, text.c_str());
}

void Swatch(const char* id, float x, float y, float (&color)[4])
{
    const ImVec2 a = At(x, y), b = Offset(a, 16, 8);
    ImGui::SetCursorScreenPos(a);
    ImGui::InvisibleButton(id, {16, 8});
    if (ImGui::IsItemActivated()) {
        if (g.picker.color == color) {
            g.picker.color = nullptr;
        } else {
            g.picker = {};
            g.picker.color = color;
            g.picker.openFrame = ImGui::GetFrameCount();
            SyncPickerHsv();
        }
    }
    if (g.picker.color == color)
        g.picker.anchor = Offset(b, 4, -2);

    g.draw->AddRectFilled(a, b, kBackground);
    g.draw->AddRectFilled(a, b, ImGui::ColorConvertFloat4ToU32({color[0], color[1], color[2], color[3]}));
    Border(g.draw, a, b, kLight, 1);
    Border(g.draw, a, b, kOutline, 2);
}

void Slider(const char* id, const char* label, float x, float labelY, float width, float& value,
            float minimum, float maximum)
{
    const ImGuiID myId = ImGui::GetID(id);
    Text(x, labelY, kText, label);

    char number[16];
    std::snprintf(number, sizeof(number), "%.1f", value);
    const float numberX = x + width - 1 - ImGui::CalcTextSize(number).x;

    bool justOpened = false;
    if (g.editing != myId && HoveringInMenu(At(numberX - 3, labelY - 7), At(x + width + 1, labelY + 7)) &&
        ImGui::IsMouseClicked(1)) {
        g.editing = myId;
        std::snprintf(g.editBuffer, sizeof(g.editBuffer), "%.1f", value);
        justOpened = true;
    }

    if (g.editing == myId) {
        constexpr float kBoxWidth = 36.0f;
        ImGui::SetCursorScreenPos(At(x + width - kBoxWidth, labelY - 7));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3, 0));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, kTrack);
        ImGui::PushStyleColor(ImGuiCol_Text, kText);
        if (justOpened)
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(kBoxWidth);
        ImGui::PushID(id);
        const bool entered = ImGui::InputText("##edit", g.editBuffer, sizeof(g.editBuffer),
                                              ImGuiInputTextFlags_CharsDecimal |
                                                  ImGuiInputTextFlags_EnterReturnsTrue |
                                                  ImGuiInputTextFlags_AutoSelectAll);
        ImGui::PopID();
        const bool lost = !justOpened && ImGui::IsItemDeactivated();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar();

        if (entered || (lost && !ImGui::IsKeyPressed(ImGuiKey_Escape)))
            value = std::clamp(std::strtof(g.editBuffer, nullptr), minimum, maximum);
        if (entered || lost)
            g.editing = 0;
    } else {
        Text(numberX, labelY, kText, number);
    }

    const ImVec2 a = At(x, labelY + 9), b = Offset(a, width, 6);
    ImGui::SetCursorScreenPos(Offset(a, 0, -3));
    ImGui::InvisibleButton(id, {width, 12});
    if (ImGui::IsItemActive()) {
        const float t = Saturate((ImGui::GetIO().MousePos.x - a.x - 1) / (width - 2));
        value = std::round((minimum + t * (maximum - minimum)) * 10.0f) / 10.0f;
    }

    const float fill = Saturate((value - minimum) / (maximum - minimum));
    g.draw->AddRectFilled(a, b, kTrack);
    Border(g.draw, a, b, kDark);
    g.draw->AddRectFilled(Offset(a, 1, 1), {a.x + 1 + std::floor((width - 2) * fill), b.y - 1}, Accent());
}

bool Button(const char* id, const char* label, float x, float y, float width)
{
    constexpr float kHeight = 18.0f;
    const ImVec2 a = At(x, y), b = Offset(a, width, kHeight);
    ImGui::SetCursorScreenPos(a);
    const bool pressed = ImGui::InvisibleButton(id, {width, kHeight});
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();

    const int shade = held ? 0x13 : (hovered ? 0x2B : 0x23);
    const int shadeBottom = held ? 0x1F : (hovered ? 0x1C : 0x16);
    const ImU32 top = IM_COL32(shade, shade, shade, 255);
    const ImU32 bottom = IM_COL32(shadeBottom, shadeBottom, shadeBottom, 255);
    g.draw->AddRectFilledMultiColor(a, b, top, top, bottom, bottom);
    if (!held)
        g.draw->AddRectFilled(Offset(a, 1, 1), {b.x - 1, a.y + 2}, IM_COL32(255, 255, 255, 14));
    Border(g.draw, a, b, kDark);
    Border(g.draw, a, b, hovered || held ? Accent() : kLight, 1);
    Border(g.draw, a, b, kOutline, 2);

    const float textX = x + std::floor((width - ImGui::CalcTextSize(label).x) * 0.5f);
    Text(textX, y + kHeight * 0.5f + (held ? 1.0f : 0.0f), held ? Accent() : (hovered ? kHover : kText), label);
    return pressed;
}

bool Combo(const char* id, const char* label, float x, float labelY, float width,
           const std::vector<std::string>& items, int& selected)
{
    constexpr float kHeight = 14.0f;
    const ImGuiID myId = ImGui::GetID(id);

    bool changed = false;
    if (g.resultOwner == myId) {
        g.resultOwner = 0;
        if (g.result >= 0 && g.result < static_cast<int>(items.size()) && g.result != selected) {
            selected = g.result;
            changed = true;
        }
    }

    Text(x, labelY, kText, label);
    const ImVec2 a = At(x, labelY + 9), b = Offset(a, width, kHeight);
    ImGui::SetCursorScreenPos(a);
    ImGui::InvisibleButton(id, {width, kHeight});
    const bool open = g.list.owner == myId;
    if (ImGui::IsItemActivated() && !items.empty()) {
        if (open)
            g.list = {};
        else
            OpenList(myId, {a.x - 1, b.y + 3}, width + 2, items, selected);
    }

    g.draw->AddRectFilled(a, b, kTrack);
    Border(g.draw, a, b, kDark);
    Border(g.draw, a, b, kLight, 1);
    Border(g.draw, a, b, kOutline, 2);

    const bool valid = selected >= 0 && selected < static_cast<int>(items.size());
    const ImU32 color = ImGui::IsItemHovered() || open ? kHover : kText;
    ShadowText(g.draw, Offset(a, 6, kHeight * 0.5f), color, valid ? items[selected].c_str() : "<none>");

    // Pixel arrow: 5, 3 and 1 pixel rows.
    const float arrowX = b.x - 9, arrowY = a.y + 5;
    for (int row = 0; row < 3; ++row) {
        g.draw->AddRectFilled({arrowX - 2 + row, arrowY + row}, {arrowX + 3 - row, arrowY + row + 1},
                              open ? Accent() : kText);
    }
    return changed;
}

} // namespace widgets
