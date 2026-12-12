#include "module.hpp"

#include "core/platform.hpp"
#include <RoNFixes/plugins.h>

#include <exception>
#include <memory>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {

constexpr char feature_id[] = "farther_zoom";
constexpr std::uint32_t success = static_cast<std::uint32_t>(rf::Status::ok);
rf::HookManager* installed_hooks{};

std::uint32_t run_stage(const RoNFixesPluginHostV1* host, bool install) noexcept {
    if (!host || host->size != sizeof(RoNFixesPluginHostV1) || !host->game_exe || !host->profile)
        return static_cast<std::uint32_t>(rf::Status::invalid_request);

    try {
        const std::filesystem::path game = rf::module_path();
        const auto identity = rf::inspect_binary(game);
        const auto check = rf::farther_zoom::check(identity);
        if (check.status != rf::Status::ok) return static_cast<std::uint32_t>(check.status);

        if (install && installed_hooks) return success;

        auto hooks = rf::farther_zoom::hooks(identity);
        auto manager = std::make_unique<rf::HookManager>(GetModuleHandleW(nullptr), identity.image_size,
                                                         rf::utf8(game.filename().wstring()));
        if (install) {
            manager->install(feature_id, hooks);
            // The host keeps started plugins resident for the process lifetime.
            installed_hooks = manager.release();
        } else {
            manager->validate(hooks);
        }
        return success;
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        return static_cast<std::uint32_t>(rf::Status::hook_error);
    } catch (...) {
        return static_cast<std::uint32_t>(rf::Status::internal_error);
    }
}

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return run_stage(host, false);
}

std::uint32_t __stdcall start(const RoNFixesPluginHostV1* host) noexcept {
    return run_stage(host, true);
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 0, feature_id, nullptr, prepare, start
};

} // namespace

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) {
    return &plugin;
}
