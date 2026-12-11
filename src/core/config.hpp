#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
namespace rf {
struct Config {
    Config();
    std::map<std::string, bool, std::less<>> fixes;
    bool enabled(std::string_view id) const;
};
Config parse_config(std::string_view text);
Config load_config(const std::filesystem::path& path);
}
