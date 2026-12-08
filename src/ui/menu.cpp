#include "ui/menu.hpp"

#include "config/config.hpp"
#include "config/settings.hpp"
#include "game/game.hpp"
#include "game/rtti.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace menu {
namespace {

using game::Feature;

void Toggle(const char* label, bool& value, Feature feature)
{
    const bool supported = game::IsSupported(feature);
    ImGui::BeginDisabled(!supported);
    ImGui::Checkbox(label, &value);
    ImGui::EndDisabled();
    if (!supported) {
        ImGui::SameLine();
        ImGui::TextDisabled("(not implemented)");
    }
}

void ColorSetting(const char* label, float (&color)[4])
{
    ImGui::ColorEdit4(label, color, ImGuiColorEditFlags_NoInputs);
}

void WeaponTab()
{
    Settings::Weapon& weapon = g_settings.weapon;
    Toggle("Infinite ammo", weapon.infiniteAmmo, Feature::InfiniteAmmo);
    Toggle("Auto pistol", weapon.autoPistol, Feature::AutoPistol);
    Toggle("No spread", weapon.noSpread, Feature::NoSpread);
    Toggle("No recoil", weapon.noRecoil, Feature::NoRecoil);
}

void VisualsTab()
{
    Settings::Visuals& visuals = g_settings.visuals;

    // Health bar and flags stay clickable so the preview can show them.
    ImGui::Checkbox("Box ESP", &visuals.boxEsp);
    ImGui::Checkbox("Health bar ESP", &visuals.healthBar);
    ImGui::Checkbox("Flags", &visuals.flags);
    Toggle("Targets only", visuals.targetsOnly, Feature::Targets);
    ImGui::Checkbox("Preview with fake actors", &visuals.preview);
    if (!game::IsSupported(Feature::Health) || !game::IsSupported(Feature::Flags))
        ImGui::TextDisabled("Real actors have no health bar or flags yet.");
    ColorSetting("Box colour", visuals.boxColor);
    ColorSetting("Target colour", visuals.targetColor);

    ImGui::Separator();
    Toggle("Chams (visible)", visuals.chamsVisible, Feature::Chams);
    ColorSetting("Visible colour", visuals.chamsVisibleColor);
    Toggle("Chams (behind walls)", visuals.chamsHidden, Feature::Chams);
    ColorSetting("Hidden colour", visuals.chamsHiddenColor);
}

void TeleportSection()
{
    static std::uintptr_t selected = 0;

    std::vector<game::Actor> targets = game::ReadActors();
    std::erase_if(targets, [](const game::Actor& actor) { return !actor.isTarget; });
    const auto current = std::find_if(targets.begin(), targets.end(),
                                      [](const game::Actor& actor) { return actor.address == selected; });

    ImGui::BeginDisabled(!game::IsSupported(Feature::Teleport));
    if (ImGui::BeginCombo("Target", current != targets.end() ? current->name.c_str() : "<none>")) {
        for (const game::Actor& actor : targets) {
            ImGui::PushID(reinterpret_cast<const void*>(actor.address));
            if (ImGui::Selectable(actor.name.c_str(), actor.address == selected))
                selected = actor.address;
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::BeginDisabled(current == targets.end());
    if (ImGui::Button("Teleport to target"))
        game::TeleportTo(*current);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if (!game::IsSupported(Feature::Teleport))
        ImGui::TextDisabled("Teleport is not implemented.");
}

void MiscTab()
{
    Settings::Misc& misc = g_settings.misc;
    ImGui::Checkbox("Speedhack", &misc.speedhack);
    ImGui::SliderFloat("Speed", &misc.speed, 0.1f, 10.0f, "%.1fx", ImGuiSliderFlags_AlwaysClamp);

    Toggle("Airwalk", misc.airwalk, Feature::Airwalk);
    Toggle("Super stealth", misc.superStealth, Feature::SuperStealth);
    Toggle("Freeze bots", misc.freezeBots, Feature::FreezeBots);
    Toggle("No bot action", misc.noBotAction, Feature::NoBotAction);

    ImGui::Separator();
    TeleportSection();
}

void ConfigTab()
{
    static char name[64] = "default";
    static std::vector<std::string> names = config::List();
    static std::string status;

    ImGui::InputText("Name", name, sizeof(name));

    if (ImGui::BeginListBox("Saved")) {
        for (const std::string& entry : names) {
            if (ImGui::Selectable(entry.c_str(), entry == name))
                std::snprintf(name, sizeof(name), "%s", entry.c_str());
        }
        ImGui::EndListBox();
    }

    if (ImGui::Button("Save")) {
        status = config::Save(name, g_settings) ? "Saved." : "Save failed (check the name).";
        names = config::List();
    }
    ImGui::SameLine();
    if (ImGui::Button("Load"))
        status = config::Load(name, g_settings) ? "Loaded." : "No such config.";
    ImGui::SameLine();
    if (ImGui::Button("Delete")) {
        status = config::Remove(name) ? "Deleted." : "No such config.";
        names = config::List();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh"))
        names = config::List();

    ImGui::TextUnformatted(status.c_str());
}

// Checks that the game's classes can be located at runtime, and lists live object candidates.
void DebugTab()
{
    static const char* const kClasses[] = {
        "ZActorManager", "ZActor", "ZHitman5", "ZHM5MainCamera",
        "ZHM5ItemWeapon", "ZHM5WeaponControl", "ZHM5WeaponRecoilController",
    };
    constexpr std::size_t kLimit = 2048;

    ImGui::TextUnformatted(game::Status().c_str());
    if (ImGui::Button("Dump actors to trainer.log"))
        game::DumpActors();
    ImGui::Separator();

    static int selected = 0;
    static std::uintptr_t vtable = 0;
    static std::vector<std::uintptr_t> instances;

    ImGui::Combo("Class", &selected, kClasses, IM_ARRAYSIZE(kClasses));
    if (ImGui::Button("Scan (freezes for a moment)")) {
        vtable = rtti::FindVTable(kClasses[selected]);
        instances = rtti::FindInstances(vtable, kLimit);
    }

    ImGui::Text("vtable: 0x%llX", static_cast<unsigned long long>(vtable));
    ImGui::Text("candidates: %zu%s", instances.size(), instances.size() == kLimit ? " (limit)" : "");
    if (ImGui::BeginListBox("Addresses")) {
        for (const std::uintptr_t address : instances) {
            char text[32];
            std::snprintf(text, sizeof(text), "%llX", static_cast<unsigned long long>(address));
            if (ImGui::Selectable(text))
                ImGui::SetClipboardText(text);
        }
        ImGui::EndListBox();
    }
    ImGui::TextDisabled("Click an address to copy it.");
}

void Tab(const char* label, void (*content)())
{
    if (ImGui::BeginTabItem(label)) {
        content();
        ImGui::EndTabItem();
    }
}

} // namespace

void Draw()
{
    ImGui::SetNextWindowSize({440, 480}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("HITMAN 2 Trainer  |  Insert: menu  End: unload")) {
        if (ImGui::BeginTabBar("tabs")) {
            Tab("Weapon", WeaponTab);
            Tab("Visuals", VisualsTab);
            Tab("Misc", MiscTab);
            Tab("Configs", ConfigTab);
            Tab("Debug", DebugTab);
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}

} // namespace menu
