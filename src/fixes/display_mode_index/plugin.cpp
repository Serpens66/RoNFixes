#include "module.hpp"
#include "fixes/plugin_support.hpp"
#include <RoNFixes/feature_status.h>
#include <RoNFixes/renderer_module.h>
#include <atomic>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")
#pragma comment(linker, "/EXPORT:RoNModBaseGetRendererModuleCallbackV1=_RoNModBaseGetRendererModuleCallbackV1@0")

namespace {
constexpr char feature_id[] = "display_mode_index";
void* host_context{};
decltype(RoNFixesPluginHostV1::install_late_hook_group) install_hooks{};
decltype(RoNFixesPluginHostV1::remove_late_hook_group) remove_hooks{};
void* hooked{};
std::atomic<std::uint32_t> binding{RF_FEATURE_NOT_READY};

void __stdcall on_renderer(const RONModBaseRendererModuleV1* event) noexcept {
    if (!event || event->size != sizeof(*event) || !install_hooks) return;
    if (event->phase == RONMODBASE_RENDERER_MODULE_LOADED && !hooked) {
        try {
            const auto requests = rf::display_mode_index::requests();
            const auto view = rf::plugin_support::hook(static_cast<HMODULE>(event->module), feature_id, requests.front());
            if (!event->supported || install_hooks(host_context, &view, 1)) {
                rf::runtime_event("display_mode_index: NOT ACTIVE: unsupported renderer or hook refused");
                binding.store(RF_FEATURE_UNAVAILABLE);
                return;
            }
            hooked = event->module;
            binding.store(RF_FEATURE_ACTIVE);
            rf::runtime_event("display_mode_index: active");
        } catch (...) {
            binding.store(RF_FEATURE_UNAVAILABLE);
        }
    } else if (event->phase == RONMODBASE_RENDERER_MODULE_CLOSING && hooked && hooked == event->module) {
        const auto module = static_cast<HMODULE>(hooked);
        hooked = nullptr;
        binding.store(RF_FEATURE_NOT_READY);
        if (remove_hooks(host_context, module)) rf::runtime_event("display_mode_index: hook removal failed");
    }
}

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return rf::plugin_support::prepare(host, [](const auto& api) {
        if (!api.install_late_hook_group || !api.remove_late_hook_group)
            return static_cast<std::uint32_t>(rf::Status::invalid_request);
        if (!rf::is_ee2024(rf::inspect_binary(api.game_exe)))
            return static_cast<std::uint32_t>(rf::Status::unsupported_build);
        host_context = api.context;
        install_hooks = api.install_late_hook_group;
        remove_hooks = api.remove_late_hook_group;
        return rf::plugin_support::success;
    });
}

std::uint32_t __stdcall status(const char* id) noexcept {
    return std::string_view(id) == feature_id ? binding.load() : RF_FEATURE_UNKNOWN;
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 0, feature_id, nullptr,
    prepare, rf::plugin_support::start, status, nullptr
};
}

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) { return &plugin; }
extern "C" RONModBaseOnRendererModuleV1Fn __stdcall RoNModBaseGetRendererModuleCallbackV1(void) { return on_renderer; }
