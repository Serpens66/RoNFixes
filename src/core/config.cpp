#include "features.hpp"
#include "platform.hpp"
#include <set>
#include <stdexcept>
namespace rf {
static std::string_view trim(std::string_view text) {
    auto first = text.find_first_not_of(" \t\r");
    if (first == text.npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}
Config::Config() {
    for (const auto& feature : features)
        fixes.emplace(feature.id, feature.enabled_by_default);
}
bool Config::enabled(std::string_view id) const {
    auto it = fixes.find(id); return it != fixes.end() && it->second;
}
Config parse_config(std::string_view text) {
    Config result; std::string section; std::set<std::string> assigned;
    bool use_fix_defaults = true;
    bool fix_defaults_seen = false;
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    while (!text.empty()) {
        auto end = text.find('\n'); auto line = trim(text.substr(0, end));
        text = end == text.npos ? std::string_view{} : text.substr(end + 1);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            if (section != "fixes" && section != "plugins" && section != "host")
                throw std::runtime_error("Unknown configuration section");
            continue;
        }
        auto split = line.find('=');
        if (section.empty() || split == line.npos) throw std::runtime_error("Invalid configuration line");
        std::string key(trim(line.substr(0, split))); auto value = trim(line.substr(split + 1));
        if (section == "fixes" && (!result.fixes.contains(key) || !assigned.insert(key).second))
            throw std::runtime_error("Unknown or duplicate fix: " + key);
        if (value != "true" && value != "false") throw std::runtime_error("Expected true or false for " + key);
        if (section == "host") {
            if (key != "fix_defaults" || fix_defaults_seen)
                throw std::runtime_error("Unknown or duplicate host option: " + key);
            fix_defaults_seen = true;
            use_fix_defaults = value == "true";
        } else if (section == "plugins") {
            if (!valid_feature_id(key) || !result.plugins.emplace(key, value == "true").second)
                throw std::runtime_error("Invalid or duplicate plugin: " + key);
        } else {
            result.fixes[key] = value == "true";
        }
    }
    if (!use_fix_defaults) {
        for (auto& [id, enabled] : result.fixes)
            if (!assigned.contains(id)) enabled = false;
    }
    for (const auto& [id, enabled] : result.plugins) {
        if (result.fixes.contains(id) && fix_plugin(id) == id) {
            result.fixes[id] = enabled;
        } else if (!enabled && is_fix_plugin(id)) {
            for (auto& [fix, fix_enabled] : result.fixes)
                if (fix_plugin(fix) == id) fix_enabled = false;
        }
    }
    for (const auto& feature : features) {
        if (!result.enabled(feature.id)) continue;
        for (auto required : feature.requires_features)
            if (!required.empty() && !result.enabled(required))
                throw std::runtime_error(std::string(feature.id) + " requires " + std::string(required));
    }
    return result;
}
Config load_config(const std::filesystem::path& path) {
    auto bytes = read_file(path);
    return parse_config(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}
}
