#pragma once

#include "features.hpp"
#include <RoNFixes/plugins.h>
#include <windows.h>
#include <filesystem>
#include <vector>

namespace rf {
class Log;

class NativePlugins {
    struct Loaded {
        HMODULE library{};
        const RoNFixesPluginV1* descriptor{};
        bool started{};
        ~Loaded();
        explicit Loaded(HMODULE module) noexcept : library(module) {}
        Loaded(Loaded&& other) noexcept;
    };

    std::wstring game_path_;
    std::wstring profile_path_;
    std::vector<Loaded> plugins_;

public:
    NativePlugins(const std::filesystem::path& game, const std::filesystem::path& profile);
    void prepare(const Config& config, const FeatureSnapshot& features, Log& log);
    void start(Log& log);
    bool started_provider(std::string_view id, std::string_view capability) const noexcept;
};
}
