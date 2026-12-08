#include "config/config.hpp"
#include "config/settings.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace config {
namespace {

fs::path g_directory;

fs::path PathFor(const std::string& name)
{
    return g_directory / (name + ".cfg");
}

struct Writer {
    std::ofstream& out;

    void operator()(const char* key, bool value) const { out << key << '=' << (value ? 1 : 0) << '\n'; }
    void operator()(const char* key, float value) const { out << key << '=' << value << '\n'; }
    void operator()(const char* key, const float (&color)[4]) const
    {
        out << key << '=' << color[0] << ' ' << color[1] << ' ' << color[2] << ' ' << color[3] << '\n';
    }
};

// Keys missing from the file, or that fail to parse, keep their current value.
struct Reader {
    const std::map<std::string, std::string>& values;

    template <class T>
    void Parse(const char* key, T* destination, int count) const
    {
        const auto found = values.find(key);
        if (found == values.end())
            return;

        std::istringstream stream(found->second);
        for (int i = 0; i < count; ++i) {
            T value{};
            if (!(stream >> value))
                return;
            destination[i] = value;
        }
    }

    void operator()(const char* key, bool& value) const { Parse(key, &value, 1); }
    void operator()(const char* key, float& value) const { Parse(key, &value, 1); }
    void operator()(const char* key, float (&color)[4]) const { Parse(key, color, 4); }
};

} // namespace

void SetDirectory(const fs::path& directory)
{
    g_directory = directory / L"configs";
    std::error_code error;
    fs::create_directories(g_directory, error);
}

bool IsValidName(const std::string& name)
{
    return !name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return std::isalnum(c) || c == ' ' || c == '-' || c == '_';
    });
}

std::vector<std::string> List()
{
    std::vector<std::string> names;
    std::error_code error;
    for (fs::directory_iterator it(g_directory, error), end; !error && it != end; it.increment(error)) {
        if (it->path().extension() != ".cfg")
            continue;
        // u8string() cannot throw for names outside the ANSI code page, unlike string().
        const auto stem = it->path().stem().u8string();
        const std::string name(stem.begin(), stem.end());
        if (IsValidName(name))
            names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool Save(const std::string& name, Settings& settings)
{
    if (!IsValidName(name))
        return false;

    std::ofstream out(PathFor(name), std::ios::trunc);
    if (!out)
        return false;

    settings.ForEach(Writer{out});
    out.flush();
    return out.good();
}

bool Load(const std::string& name, Settings& settings)
{
    if (!IsValidName(name))
        return false;

    std::ifstream in(PathFor(name));
    if (!in)
        return false;

    std::map<std::string, std::string> values;
    for (std::string line; std::getline(in, line);) {
        const auto split = line.find('=');
        if (split != std::string::npos)
            values[line.substr(0, split)] = line.substr(split + 1);
    }

    settings.ForEach(Reader{values});
    return true;
}

bool Remove(const std::string& name)
{
    std::error_code error;
    return IsValidName(name) && fs::remove(PathFor(name), error);
}

} // namespace config
