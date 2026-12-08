#include "ui/theme.hpp"

#include <Windows.h>

#include <filesystem>
#include <string>

namespace theme {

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
