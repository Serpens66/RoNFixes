#pragma once

#include "core/api.hpp"
#include "core/features.hpp"
#include "game/ee2024/build.hpp"
#include <memory>

namespace rf {
class Log;

namespace bundled_fixes {
// Bundled patches share the host's preparation/start boundary. Their native
// adapters stay here so plugin discovery and exports do not own fix policy.
class Bundle {
    struct State;
    std::unique_ptr<State> state_;
public:
    Bundle();
    ~Bundle();
    Status prepare(const Config& config, const BuildIdentity& identity, HMODULE host,
                   std::wstring_view image_name, std::uint32_t restart_mapping,
                   FeatureSnapshot& features, Log& log);
    Status start(const Config& config, Log& log);
    void retain(const Config& config, Log& log);
};
}
}
