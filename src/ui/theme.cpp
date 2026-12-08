#include "ui/theme.hpp"

#include "config/settings.hpp"

#include <Windows.h>

#include <filesystem>
#include <string>

namespace theme {

ImU32 Accent()
{
    const float* c = g_settings.menu.accent;
    return ImGui::ColorConvertFloat4ToU32({c[0], c[1], c[2], c[3]});
}

void Apply()
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(0, 0);
    style.WindowBorderSize = 0.0f;
    style.WindowRounding = 0.0f;
    style.AntiAliasedLines = false;
    style.AntiAliasedFill = false;

    // Verdana if Windows has it, otherwise ImGui's built-in font.
    char windows[MAX_PATH]{};
    GetWindowsDirectoryA(windows, MAX_PATH);
    const std::string font = std::string(windows) + "\\Fonts\\verdana.ttf";
    std::error_code error;
    if (std::filesystem::exists(font, error))
        ImGui::GetIO().Fonts->AddFontFromFileTTF(font.c_str(), 12.0f);
}

} // namespace theme
