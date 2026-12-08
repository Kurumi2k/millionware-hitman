#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct Settings;

namespace config {

// Configs are stored as <directory>/configs/<name>.cfg
void SetDirectory(const std::filesystem::path& directory);

// Letters, digits, space, '-' and '_' only, so a name can never leave the config folder.
bool IsValidName(const std::string& name);

std::vector<std::string> List();
bool Save(const std::string& name, Settings& settings);
bool Load(const std::string& name, Settings& settings);
bool Remove(const std::string& name);

} // namespace config
