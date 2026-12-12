#include "plugins.hpp"
#include "platform.hpp"
#include "fixes/additive_mods/rules.hpp"

#include <set>
#include <stdexcept>
#include <utility>

namespace rf {
NativePlugins::Loaded::~Loaded() {
    // A started plugin can own live handlers. The launcher tears down the
    // entire paused process if any startup stage fails.
    if (library && !started) FreeLibrary(library);
}

NativePlugins::Loaded::Loaded(Loaded&& other) noexcept
    : library(std::exchange(other.library, nullptr)), descriptor(other.descriptor), started(other.started) {}

NativePlugins::NativePlugins(const std::filesystem::path& game, const std::filesystem::path& profile)
    : game_path_(game.wstring()), profile_path_(std::filesystem::absolute(profile).wstring()) {}

void NativePlugins::prepare(const Config& config, const FeatureSnapshot& snapshot, Log& log) {
    const auto directory = std::filesystem::path(profile_path_).parent_path() / L"plugins";
    std::set<std::string_view> claims;
    for (const auto& [id, enabled] : config.plugins) {
        if (!enabled) continue;
        const auto path = directory / (id + ".dll");
        const auto module = LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) {
            const auto code = GetLastError();
            throw std::runtime_error(id + ": cannot load plugin (Win32 " + std::to_string(code) + ")");
        }
        Loaded loaded(module);
        const auto describe = reinterpret_cast<RoNFixesGetPluginV1Fn>(
            GetProcAddress(module, RONFIXES_GET_PLUGIN_V1_EXPORT));
        const auto* plugin = describe ? describe() : nullptr;
        if (!plugin || plugin->size != sizeof(RoNFixesPluginV1) ||
            !plugin->id || id != plugin->id || !plugin->version || !*plugin->version ||
            plugin->network_mode > 1 || !plugin->prepare || !plugin->start)
            throw std::runtime_error(id + ": missing or invalid V1 descriptor");
        try { static_cast<void>(additive_mods::parse_mod_version(plugin->version)); }
        catch (const std::runtime_error& error) { throw std::runtime_error(id + ": " + error.what()); }
        if (const auto* required = plugin->required_feature) {
            const auto state = snapshot.status(required);
            if (state != RF_FEATURE_ACTIVE && state != RF_FEATURE_ACTIVE_VIA_BUNDLE)
                throw std::runtime_error(id + ": requires active RoNFixes feature " + required);
        }
        if (const auto* claim = plugin->exclusive_capability) {
            if (!valid_feature_id(claim)) throw std::runtime_error(id + ": invalid exclusive capability");
            const auto state = snapshot.status(claim);
            if (state == RF_FEATURE_ACTIVE || state == RF_FEATURE_ACTIVE_VIA_BUNDLE || !claims.insert(claim).second)
                throw std::runtime_error(id + ": exclusive capability already owned: " + claim);
        }
        loaded.descriptor = plugin;
        plugins_.push_back(std::move(loaded));
    }

    const RoNFixesPluginHostV1 host{sizeof(RoNFixesPluginHostV1), game_path_.c_str(), profile_path_.c_str()};
    for (const auto& plugin : plugins_) {
        const auto result = plugin.descriptor->prepare(&host);
        if (result) throw std::runtime_error(std::string(plugin.descriptor->id)
            + ": prepare refused (status " + std::to_string(result) + ")");
        log.write(std::string("Plugin prepared: ") + plugin.descriptor->id);
    }
}

void NativePlugins::start(Log& log) {
    const RoNFixesPluginHostV1 host{sizeof(RoNFixesPluginHostV1), game_path_.c_str(), profile_path_.c_str()};
    for (auto& plugin : plugins_) {
        plugin.started = true;
        const auto& descriptor = *plugin.descriptor;
        const auto result = descriptor.start(&host);
        if (result) throw std::runtime_error(std::string(descriptor.id)
            + ": start refused (status " + std::to_string(result) + ")");
        log.write(std::string("Plugin active: ") + descriptor.id + " " + descriptor.version
            + " NetworkMode=" + std::to_string(descriptor.network_mode));
    }
}
bool NativePlugins::started_provider(std::string_view id, std::string_view capability) const noexcept {
    return std::ranges::any_of(plugins_, [&](const Loaded& plugin) {
        return plugin.started && plugin.descriptor->id == id && plugin.descriptor->exclusive_capability
            && plugin.descriptor->exclusive_capability == capability;
    });
}
}
