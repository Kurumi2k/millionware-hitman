#include "features/esp.hpp"

#include "config/settings.hpp"
#include "game/game.hpp"

#include <imgui.h>

#include <algorithm>

namespace esp {
namespace {

enum BoxStyle { kFull, kCorners, kRounded };
enum HealthPosition { kLeft, kRight, kBottom };

ImU32 ToColor(const float (&color)[4])
{
    return ImGui::ColorConvertFloat4ToU32({color[0], color[1], color[2], color[3]});
}

void DrawBox(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 color, int style)
{
    if (style == kCorners) {
        const float x = (max.x - min.x) * 0.25f;
        const float y = (max.y - min.y) * 0.2f;
        const auto corner = [&](ImVec2 at, float dx, float dy) {
            draw->AddLine(at, {at.x + dx, at.y}, IM_COL32_BLACK, 3.0f);
            draw->AddLine(at, {at.x, at.y + dy}, IM_COL32_BLACK, 3.0f);
            draw->AddLine(at, {at.x + dx, at.y}, color);
            draw->AddLine(at, {at.x, at.y + dy}, color);
        };
        corner(min, x, y);
        corner({max.x, min.y}, -x, y);
        corner({min.x, max.y}, x, -y);
        corner(max, -x, -y);
        return;
    }

    const float rounding = style == kRounded ? std::min(8.0f, (max.x - min.x) * 0.2f) : 0.0f;
    draw->AddRect({min.x - 1, min.y - 1}, {max.x + 1, max.y + 1}, IM_COL32_BLACK, rounding);
    draw->AddRect(min, max, color, rounding);
}

void DrawHealth(ImDrawList* draw, ImVec2 min, ImVec2 max, float health, int position)
{
    const ImU32 fill = IM_COL32(static_cast<int>(255 * (1 - health)), static_cast<int>(255 * health), 0, 255);

    if (position == kBottom) {
        draw->AddRectFilled({min.x - 1, max.y + 3}, {max.x + 1, max.y + 7}, IM_COL32_BLACK);
        draw->AddRectFilled({min.x, max.y + 4}, {min.x + (max.x - min.x) * health, max.y + 6}, fill);
        return;
    }

    const float x = position == kRight ? max.x + 3 : min.x - 7;
    draw->AddRectFilled({x, min.y - 1}, {x + 4, max.y + 1}, IM_COL32_BLACK);
    draw->AddRectFilled({x + 1, max.y - (max.y - min.y) * health}, {x + 3, max.y}, fill);
}

void DrawActor(const game::Actor& actor, ImVec2 head, ImVec2 feet)
{
    const Settings::Visuals& visuals = g_settings.visuals;
    const float height = feet.y - head.y;
    if (height <= 1.0f)
        return;

    const float width = height * 0.45f;
    const ImVec2 min(head.x - width * 0.5f, head.y);
    const ImVec2 max(head.x + width * 0.5f, feet.y);
    const ImU32 color = ToColor(actor.isTarget ? visuals.targetColor : visuals.boxColor);
    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    if (visuals.boxEsp.IsOn())
        DrawBox(draw, min, max, color, visuals.boxStyle);

    const bool healthBar = visuals.healthBar.IsOn() && actor.health >= 0.0f;
    if (healthBar)
        DrawHealth(draw, min, max, std::clamp(actor.health, 0.0f, 1.0f), visuals.healthPosition);

    if (visuals.flags.IsOn()) {
        ImVec2 cursor(max.x + (healthBar && visuals.healthPosition == kRight ? 10.0f : 4.0f), min.y);
        const auto line = [&](const char* text) {
            draw->AddText({cursor.x + 1, cursor.y + 1}, IM_COL32_BLACK, text);
            draw->AddText(cursor, color, text);
            cursor.y += ImGui::GetTextLineHeight();
        };
        if (actor.isTarget)
            line("TARGET");
        if (actor.flags & game::kArmed)
            line("ARMED");
        if (actor.flags & game::kEnforcer)
            line("ENFORCER");
        if (actor.flags & game::kDown)
            line("DOWN");
    }

    if (visuals.playerName.IsOn() && !actor.name.empty()) {
        const ImVec2 size = ImGui::CalcTextSize(actor.name.c_str());
        const ImVec2 at(head.x - size.x * 0.5f, min.y - size.y - 2);
        draw->AddText({at.x + 1, at.y + 1}, IM_COL32_BLACK, actor.name.c_str());
        draw->AddText(at, color, actor.name.c_str());
    }
}

// Two fake actors in the middle of the screen, to check colours and layout.
void DrawPreview()
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;

    game::Actor guard;
    guard.name = "Preview guard";
    guard.health = 0.65f;
    guard.flags = game::kArmed | game::kEnforcer;

    game::Actor target;
    target.name = "Preview target";
    target.health = 1.0f;
    target.isTarget = true;

    const float top = screen.y * 0.35f;
    const float bottom = screen.y * 0.70f;
    if (!g_settings.visuals.targetsOnly.IsOn())
        DrawActor(guard, {screen.x * 0.58f, top}, {screen.x * 0.58f, bottom});
    DrawActor(target, {screen.x * 0.72f, top}, {screen.x * 0.72f, bottom});
}

} // namespace

void Draw()
{
    const Settings::Visuals& visuals = g_settings.visuals;
    if (!visuals.boxEsp.IsOn() && !visuals.playerName.IsOn() && !visuals.healthBar.IsOn() &&
        !visuals.flags.IsOn())
        return;

    if (visuals.preview)
        DrawPreview();

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const auto project = [screen](const game::Vec3& world, ImVec2& out) {
        return game::WorldToScreen(world, screen.x, screen.y, out.x, out.y);
    };

    // A saved "targets only" must not hide everyone while targets cannot be identified.
    const bool targetsOnly = visuals.targetsOnly.IsOn() && game::IsSupported(game::Feature::Targets);

    for (const game::Actor& actor : game::ReadActors()) {
        if (targetsOnly && !actor.isTarget)
            continue;
        if (!visuals.showDowned && (actor.flags & game::kDown))
            continue;

        ImVec2 head, feet;
        if (project(actor.head, head) && project(actor.feet, feet))
            DrawActor(actor, head, feet);
    }
}

} // namespace esp
