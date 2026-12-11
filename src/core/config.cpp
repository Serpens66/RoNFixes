#include "config.hpp"
#include "platform.hpp"
#include <set>
#include <stdexcept>
namespace rf {
static std::string_view trim(std::string_view text) {
    auto first = text.find_first_not_of(" \t\r");
    if (first == text.npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}
bool Config::enabled(std::string_view id) const {
    auto it = fixes.find(std::string(id)); return it != fixes.end() && it->second;
}
Config parse_config(std::string_view text) {
    Config result; std::string section; std::set<std::string> assigned;
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    while (!text.empty()) {
        auto end = text.find('\n'); auto line = trim(text.substr(0, end));
        text = end == text.npos ? std::string_view{} : text.substr(end + 1);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            if (section != "fixes") throw std::runtime_error("Unknown configuration section");
            continue;
        }
        auto split = line.find('=');
        if (section != "fixes" || split == line.npos) throw std::runtime_error("Invalid configuration line");
        std::string key(trim(line.substr(0, split))); auto value = trim(line.substr(split + 1));
        if (!result.fixes.contains(key) || !assigned.insert(key).second) throw std::runtime_error("Unknown or duplicate fix: " + key);
        if (value != "true" && value != "false") throw std::runtime_error("Expected true or false for " + key);
        result.fixes[key] = value == "true";
    }
    // Discarding old values must not let a suspended replay consume a successor.
    if(result.enabled("multiplayer_cache_session_reset")&&!result.enabled("multiplayer_cache_replay"))
        throw std::runtime_error("multiplayer_cache_session_reset requires multiplayer_cache_replay");
    if(result.enabled("multiplayer_connection_deadline")&&!result.enabled("multiplayer_start_attempt"))
        throw std::runtime_error("multiplayer_connection_deadline requires multiplayer_start_attempt");
    if(result.enabled("multiplayer_lock_order")&&!result.enabled("multiplayer_start_attempt"))
        throw std::runtime_error("multiplayer_lock_order requires multiplayer_start_attempt");
    if(result.enabled("multiplayer_event_batch")&&!result.enabled("multiplayer_callback_lifetime"))
        throw std::runtime_error("multiplayer_event_batch requires multiplayer_callback_lifetime");
    // Search callbacks can throw during error reporting; both ownership scopes must remain active.
    if(result.enabled("multiplayer_search_recovery")&&!result.enabled("multiplayer_event_batch"))
        throw std::runtime_error("multiplayer_search_recovery requires multiplayer_event_batch");
    if(result.enabled("multiplayer_text_transport"))
        for(auto dependency:{"multiplayer_lobby_admission","multiplayer_update_completion","multiplayer_lifecycle","multiplayer_callback_lifetime","multiplayer_event_batch","multiplayer_search_recovery","multiplayer_rejected_create","multiplayer_rejected_update"})
            if(!result.enabled(dependency))throw std::runtime_error(std::string("multiplayer_text_transport requires ")+dependency);
    return result;
}
Config load_config(const std::filesystem::path& path) {
    auto bytes = read_file(path);
    return parse_config(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}
}
