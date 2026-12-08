#include "ui/menu.hpp"

#include "config/config.hpp"
#include "config/settings.hpp"
#include "game/game.hpp"
#include "ui/theme.hpp"
#include "ui/widgets.hpp"

#include <Windows.h>
#include <imgui.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace menu {
namespace {

using game::Feature;

// Each tab has a tall box on the left and two stacked boxes on the right.
constexpr float kLeftX = 29.0f;
constexpr float kRightX = 264.0f;
constexpr float kLeftEdge = 235.0f; // right edge of rows
constexpr float kRightEdge = 473.0f;
constexpr float kControlWidth = 150.0f;

void LeftGroup(const char* title)
{
    widgets::Group(20, 70, 247, 387, title);
}

void RightTopGroup(const char* title)
{
    widgets::Group(255, 70, 485, 227, title);
}

void RightBottomGroup(const char* title)
{
    widgets::Group(255, 237, 485, 387, title);
}

// A colour square at the right end of a row.
void RowColor(const char* label, float edge, float y, float (&color)[4])
{
    ImGui::PushID(label);
    widgets::Swatch("##color", edge - 16, y - 4, color);
    ImGui::PopID();
}

void Soon(float edge, float y)
{
    widgets::Text(edge - ImGui::CalcTextSize("soon").x, y, theme::kDim, "soon");
}

// A feature row with a hotkey. Greyed out if unsupported.
void KeyRow(const char* label, float x, float edge, float y, Toggle& toggle, bool supported = true)
{
    widgets::Checkbox(label, x, y, toggle.enabled, supported);
    if (supported)
        widgets::Hotkey(toggle, edge, y);
    else
        Soon(edge, y);
}

// A feature row without a hotkey, optionally with a colour.
void Row(const char* label, float x, float edge, float y, bool& value, bool supported = true,
         float (*color)[4] = nullptr)
{
    widgets::Checkbox(label, x, y, value, supported);
    if (color)
        RowColor(label, edge, y, *color);
    if (!supported)
        Soon(color ? edge - 23 : edge, y);
}

float RowY(int row)
{
    return 86 + theme::kRow * row;
}

void LeftRow(int row, const char* label, bool& value, bool supported = true, float (*color)[4] = nullptr)
{
    Row(label, kLeftX, kLeftEdge, RowY(row), value, supported, color);
}

void RightRow(float y, const char* label, bool& value, bool supported, float (*color)[4] = nullptr)
{
    Row(label, kRightX, kRightEdge, y, value, supported, color);
}
void AssistanceTab()
{
    Settings::Weapon& weapon = g_settings.weapon;
    LeftGroup("Weapon");
    RightTopGroup("Other");
    RightBottomGroup("Info");

    LeftRow(0, "Infinite ammo", weapon.infiniteAmmo, game::IsSupported(Feature::InfiniteAmmo));
    KeyRow("Auto pistol", kLeftX, kLeftEdge, RowY(1), weapon.autoPistol, game::IsSupported(Feature::AutoPistol));
    LeftRow(2, "No spread", weapon.noSpread, game::IsSupported(Feature::NoSpread));
    LeftRow(3, "No recoil", weapon.noRecoil, game::IsSupported(Feature::NoRecoil));
    LeftRow(4, "Unlimited piercing", weapon.piercing, game::IsSupported(Feature::InfiniteAmmo));

    widgets::Text(kRightX, 253, theme::kDim, "Right click a [key] for its mode.");
    widgets::Text(kRightX, 268, theme::kDim, "Escape clears a key.");
}

void VisualsTab()
{
    Settings::Visuals& visuals = g_settings.visuals;
    LeftGroup("Player ESP");
    RightTopGroup("Other ESP");
    RightBottomGroup("Chams");

    KeyRow("ESP master switch", kLeftX, kLeftEdge, RowY(0), visuals.master);
    LeftRow(1, "Bounding box", visuals.boxEsp, true, &visuals.boxColor);
    LeftRow(2, "Player name", visuals.playerName);
    LeftRow(3, "Health bar", visuals.healthBar);
    LeftRow(4, "Flags", visuals.flags);
    LeftRow(5, "Targets only", visuals.targetsOnly, game::IsSupported(Feature::Targets), &visuals.targetColor);
    LeftRow(6, "Show downed NPCs", visuals.showDowned);
    static const std::vector<std::string> boxStyles = {"Full", "Corners", "Rounded"};
    static const std::vector<std::string> healthPositions = {"Left", "Right", "Bottom"};
    widgets::Combo("##boxstyle", "Box style", kRightX, 86, kControlWidth, boxStyles, visuals.boxStyle);
    widgets::Combo("##healthpos", "Health bar position", kRightX, 123, kControlWidth, healthPositions,
                   visuals.healthPosition);

    const bool chams = game::IsSupported(Feature::Chams);
    RightRow(253, "Visible", visuals.chamsVisible, chams, &visuals.chamsVisibleColor);
    RightRow(268, "Behind walls", visuals.chamsHidden, chams, &visuals.chamsHiddenColor);
    RightRow(283, "Local player", visuals.chamsLocal, chams, &visuals.chamsLocalColor);
}

void TeleportBox()
{
    static std::uintptr_t selected = 0;
    static bool failed = false;

    std::vector<game::Actor> targets = game::ReadActors();
    std::erase_if(targets, [](const game::Actor& actor) { return !actor.isTarget; });

    std::vector<std::string> names;
    int index = -1;
    for (const game::Actor& actor : targets) {
        if (actor.address == selected)
            index = static_cast<int>(names.size());
        names.push_back(actor.name);
    }

    if (widgets::Combo("##target", "Target", kRightX, 253, kControlWidth, names, index))
        selected = targets[index].address;

    if (widgets::Button("##teleport", "Teleport to target", kRightX, 290, kControlWidth) && index >= 0)
        failed = !game::TeleportTo(targets[index]);

    if (failed)
        widgets::Text(kRightX, 320, theme::kDim, "Teleport failed, try again.");
}

void KillTargetsButton()
{
    static int killed = 0;
    static double until = 0.0;

    if (widgets::Button("##kill_targets", "Kill all targets", kLeftX + 16, 140, kControlWidth) &&
        game::IsSupported(Feature::Targets)) {
        killed = game::KillTargets();
        until = ImGui::GetTime() + 3.0;
    }

    const char* note = "Counted as accidents.";
    char result[48];
    if (ImGui::GetTime() < until) {
        std::snprintf(result, sizeof(result), killed ? "Killed %d target(s)." : "No living targets found.", killed);
        note = result;
    }
    widgets::Text(kLeftX + 16, 170, theme::kDim, note);
}

void MiscTab()
{
    Settings::Misc& misc = g_settings.misc;
    LeftGroup("Movement");
    RightTopGroup("Bots");
    RightBottomGroup("Teleport");

    KeyRow("Speedhack", kLeftX, kLeftEdge, RowY(0), misc.speedhack);
    widgets::Slider("##speed", "Speed", 45, 101, 136, misc.speed, 0.1f, 10.0f);

    KeyRow("Super stealth", kRightX, kRightEdge, 86, misc.superStealth, game::IsSupported(Feature::SuperStealth));
    RightRow(101, "Freeze bots", misc.freezeBots, game::IsSupported(Feature::FreezeBots));
    RightRow(116, "No bot action", misc.noBotAction, game::IsSupported(Feature::NoBotAction));

    TeleportBox();
    KillTargetsButton();
}

// A button whose label briefly reports whether its action worked.
struct FlashButton {
    double until = 0.0;
    bool ok = false;

    template <class Action>
    void Draw(const char* id, const char* label, const char* done, float y, Action&& action)
    {
        const double now = ImGui::GetTime();
        const char* shown = now < until ? (ok ? done : "Failed!") : label;
        if (widgets::Button(id, shown, kLeftX + 7, y, kControlWidth)) {
            ok = action();
            until = now + 1.2;
        }
    }
};

void ConfigBox()
{
    static std::vector<std::string> names = config::List();
    static std::string current = "default";
    static FlashButton load, save, create, remove;

    int index = -1;
    const auto found = std::find(names.begin(), names.end(), current);
    if (found != names.end())
        index = static_cast<int>(found - names.begin());

    if (widgets::Combo("##config", "Config", kLeftX + 7, 86, kControlWidth, names, index))
        current = names[index];

    load.Draw("##load", "Load config", "Loaded!", 124, [] { return config::Load(current, g_settings); });
    save.Draw("##save", "Save config", "Saved!", 150, [] {
        const bool ok = config::Save(current, g_settings);
        names = config::List();
        return ok;
    });
    create.Draw("##create", "Create config", "Created!", 176, [] {
        // The first unused config_N.
        for (int i = 1; i < 1000; ++i) {
            const std::string name = "config_" + std::to_string(i);
            if (std::find(names.begin(), names.end(), name) != names.end())
                continue;
            const bool ok = config::Save(name, g_settings);
            names = config::List();
            if (ok)
                current = name;
            return ok;
        }
        return false;
    });
    remove.Draw("##delete", "Delete config", "Deleted!", 202, [] {
        const bool ok = config::Remove(current);
        names = config::List();
        return ok;
    });

    if (widgets::Button("##open", "Open file location", kLeftX + 7, 228, kControlWidth)) {
        names = config::List(); // picks up files added by hand, too
        ShellExecuteW(nullptr, L"open", config::Directory().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void DebugBox()
{
    const std::string status = game::Status();
    float y = 86;
    for (std::size_t start = 0; start < status.size(); y += theme::kRow) {
        const std::size_t end = std::min(status.find('\n', start), status.size());
        widgets::Text(kRightX, y, theme::kDim, status.substr(start, end - start).c_str());
        start = end + 1;
    }

    if (widgets::Button("##dumpactors", "Dump actors", kRightX, 160, kControlWidth))
        game::DumpActors();
    if (widgets::Button("##dumpweapons", "Dump weapons", kRightX, 186, kControlWidth))
        game::DumpWeapons();
}

void SettingsTab()
{
    LeftGroup("Config");
    RightTopGroup("Debug");
    RightBottomGroup("Menu");

    ConfigBox();
    DebugBox();
    widgets::Text(kRightX, 253, theme::kText, "Insert: show / hide menu");
    widgets::Text(kRightX, 268, theme::kText, "End: unload");
    widgets::Text(kRightX, 292, theme::kText, "Accent colour");
    RowColor("accent", kRightEdge, 292, g_settings.menu.accent);
}

struct Tab {
    const char* name;
    float x;
    void (*draw)();
};

constexpr Tab kTabs[] = {
    {"Assistance", 35, AssistanceTab},
    {"Visuals", 138, VisualsTab},
    {"Misc", 237, MiscTab},
    {"Settings", 322, SettingsTab},
};

int g_tab = 1;

// Drag by the top bar, except where the tabs are.
void HandleDrag()
{
    static bool dragging = false;
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 window = ImGui::GetWindowPos();

    if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() &&
        ImGui::IsMouseHoveringRect(window, {window.x + theme::kMenuWidth, window.y + theme::kDragHeight}, false)) {
        dragging = !ImGui::IsAnyItemHovered();
    }
    if (!io.MouseDown[0])
        dragging = false;
    if (dragging)
        ImGui::SetWindowPos({window.x + io.MouseDelta.x, window.y + io.MouseDelta.y});
}

void Header()
{
    widgets::TripleBox(12, 12, 388, 54);
    widgets::TripleBox(399, 12, 486, 54);

    const ImVec2 window = ImGui::GetWindowPos();
    for (int i = 0; i < IM_ARRAYSIZE(kTabs); ++i) {
        const float width = ImGui::CalcTextSize(kTabs[i].name).x;
        ImGui::SetCursorScreenPos({std::floor(window.x) + kTabs[i].x - 8, std::floor(window.y) + 14});
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##tab", {width + 16, 38}) && g_tab != i) {
            g_tab = i;
            widgets::Reset();
        }
        ImGui::PopID();
        widgets::Text(kTabs[i].x, 32, g_tab == i ? theme::Accent() : theme::kText, kTabs[i].name);
    }

    const float width = ImGui::CalcTextSize("millionware").x;
    widgets::Text(399 + std::floor((87 - width) * 0.5f), 32, theme::Accent(), "millionware");
}

} // namespace

void Draw()
{
    ImGui::SetNextWindowPos({20, 30}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({theme::kMenuWidth, theme::kMenuHeight});
    ImGui::Begin("##millionware", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    widgets::BeginFrame();

    // Outer frame
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 min(std::floor(ImGui::GetWindowPos().x), std::floor(ImGui::GetWindowPos().y));
    const ImVec2 max(min.x + theme::kMenuWidth, min.y + theme::kMenuHeight);
    draw->AddRectFilled(min, max, theme::kBackground);
    draw->AddRect(min, max, theme::kOutline);
    draw->AddRect({min.x + 1, min.y + 1}, {max.x - 1, max.y - 1}, theme::kLight);
    draw->AddRect({min.x + 2, min.y + 2}, {max.x - 2, max.y - 2}, theme::kDark);

    Header();
    kTabs[g_tab].draw();
    HandleDrag(); // after the widgets, so it knows whether one is under the mouse
    ImGui::End();

    widgets::EndFrame();
}

void Hide()
{
    widgets::Reset();
}

bool IsCapturingKey()
{
    return widgets::IsCapturingKey();
}

} // namespace menu
