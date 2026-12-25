#include "module.hpp"
#include "fixes/plugin_support.hpp"
#include <RoNFixes/feature_status.h>
#include <atomic>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {
constexpr char feature_id[] = "sound_path_lifetime";
void* host_context{};
decltype(RoNFixesPluginHostV1::install_late_hook_group) install_hooks{};
decltype(RoNFixesPluginHostV1::remove_late_hook_group) remove_hooks{};
// The game loads and frees the sound library on its main thread.
HMODULE hooked{};
std::atomic<std::uint32_t> binding{RF_FEATURE_NOT_READY};

void on_loaded(safetyhook::Context& context) noexcept {
    const auto library = reinterpret_cast<HMODULE>(context.eax);
    if (!library || hooked) return;
    try {
        // RONModBase can select the community xasl.dll here instead; it has its own code.
        if (!rf::sound_path_lifetime::supported(rf::inspect_binary(rf::module_path(library)))) {
            rf::runtime_event("sound_path_lifetime: inactive, the game uses another sound library");
            binding.store(RF_FEATURE_UNAVAILABLE);
            return;
        }
        const auto requests = rf::sound_path_lifetime::requests();
        const auto view = rf::plugin_support::hook(library, feature_id, requests.front());
        if (install_hooks(host_context, &view, 1)) {
            rf::runtime_event("sound_path_lifetime: hook installation failed");
            binding.store(RF_FEATURE_UNAVAILABLE);
            return;
        }
        hooked = library;
        binding.store(RF_FEATURE_ACTIVE);
        rf::runtime_event("sound_path_lifetime: active");
    } catch (...) {
        rf::runtime_event("sound_path_lifetime: hook installation failed");
        binding.store(RF_FEATURE_UNAVAILABLE);
    }
}

void on_closing(safetyhook::Context& context) noexcept {
    // Release the host's reference so that FreeLibrary really unloads the library, as without the fix.
    if (!hooked || reinterpret_cast<HMODULE>(context.eax) != hooked) return;
    const auto library = hooked;
    hooked = nullptr;
    binding.store(RF_FEATURE_NOT_READY);
    if (remove_hooks(host_context, library)) rf::runtime_event("sound_path_lifetime: hook removal failed");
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
        const auto image = GetModuleHandleW(nullptr);
        return rf::plugin_support::submit(api, image, feature_id,
            rf::sound_path_lifetime::loader_requests(reinterpret_cast<std::uintptr_t>(image),
                reinterpret_cast<void*>(on_loaded), reinterpret_cast<void*>(on_closing)));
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
