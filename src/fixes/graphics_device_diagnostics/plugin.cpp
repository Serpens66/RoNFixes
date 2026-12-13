#include "module.hpp"
#include "fixes/plugin_support.hpp"
#include <RoNFixes/feature_status.h>
#if __has_include(<RoNFixes/renderer_module.h>)
#include <RoNFixes/renderer_module.h>
#pragma comment(linker, "/EXPORT:RoNModBaseGetRendererModuleCallbackV1=_RoNModBaseGetRendererModuleCallbackV1@0")
#endif

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {
constexpr char feature_id[] = "graphics_device_diagnostics";
bool started{};
bool shared_lifecycle{};

#if defined(RONMODBASE_GET_RENDERER_MODULE_CALLBACK_V1_EXPORT)
void __stdcall on_renderer_module(const RONModBaseRendererModuleV1* event) noexcept {
    if (!event || event->size != sizeof(*event)) return;
    if (event->phase == RONMODBASE_RENDERER_MODULE_LOADED)
        rf::graphics_device_diagnostics::renderer_loaded(event->module, event->supported != 0);
    if (event->phase == RONMODBASE_RENDERER_MODULE_CLOSING)
        rf::graphics_device_diagnostics::renderer_closing(event->module);
}
#endif

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return rf::plugin_support::prepare(host, [](const auto& api) {
        if (!api.install_late_hook_group || !api.remove_late_hook_group)
            return static_cast<std::uint32_t>(rf::Status::invalid_request);
        if (!rf::is_ee2024(rf::inspect_binary(api.game_exe)))
            return static_cast<std::uint32_t>(rf::Status::unsupported_build);
        rf::graphics_device_diagnostics::set_hook_host(api.context, api.install_late_hook_group,
                                                      api.remove_late_hook_group);
        if (shared_lifecycle) return rf::plugin_support::success;
        // Hosts without the discovery export still use the original private loader hooks.
        const auto image = GetModuleHandleW(nullptr);
        const auto hooks = rf::graphics_device_diagnostics::loader_requests(reinterpret_cast<std::uintptr_t>(image));
        return rf::plugin_support::submit(api, image, feature_id, hooks);
    });
}

std::uint32_t __stdcall start(const RoNFixesPluginHostV1*) noexcept {
    started = true;
    return rf::plugin_support::success;
}

std::uint32_t __stdcall status(const char* id) noexcept {
    if (std::string_view(id) != feature_id) return RF_FEATURE_UNKNOWN;
    return started ? rf::graphics_device_diagnostics::status() : RF_FEATURE_ACTIVE;
}

void __stdcall abort_preparation() noexcept {
    started = false;
    shared_lifecycle = false;
    rf::graphics_device_diagnostics::set_hook_host(nullptr, nullptr, nullptr);
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 0, feature_id, nullptr,
    prepare, start, status, abort_preparation
};
}

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) { return &plugin; }

#if defined(RONMODBASE_GET_RENDERER_MODULE_CALLBACK_V1_EXPORT)
extern "C" RONModBaseOnRendererModuleV1Fn __stdcall RoNModBaseGetRendererModuleCallbackV1(void) {
    shared_lifecycle = true;
    return on_renderer_module;
}
#endif
