#include "api.hpp"
#include "mods/runtime_observation.hpp"
#include "mods/artifact_sidecar.hpp"
#include "features.hpp"
#include "module.hpp"
#include "platform.hpp"
#include "plugins.hpp"
#include <RoNFixes/camera_zoom.h>
#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <cstring>
#ifndef RONFIXES_TEST_HOST
#include "fixes/bundle.hpp"
#include "fixes/graphics_device_diagnostics/module.hpp"
#endif
namespace {
std::mutex initialization_mutex;
std::atomic<bool> initialized{false};
constinit rf::FeatureSnapshot published_features;
#ifdef RONFIXES_TEST_HOST
DWORD WINAPI probe_destination() { return 77; }
bool is_fixture(HMODULE host) {
    auto marker=GetProcAddress(host,"RoNFixesFixtureMarker");
    return marker && reinterpret_cast<DWORD (WINAPI*)()>(marker)()==0x46585231;
}
#endif
}
extern "C" std::uint32_t WINAPI RoNFixesQueryFeatureV1(const char* id, std::uint32_t length) noexcept {
    if (!id || length == 0 || length > RONFIXES_FEATURE_ID_MAX_BYTES) return RF_FEATURE_INVALID_ARGUMENT;
    const std::string_view name(id, length);
    if (!rf::valid_feature_id(name)) return RF_FEATURE_INVALID_ARGUMENT;
    if (!initialized.load(std::memory_order_acquire)) return RF_FEATURE_NOT_READY;
    const auto feature = published_features.status(name);
#ifndef RONFIXES_TEST_HOST
    if (name == "graphics_device_diagnostics" && feature == RF_FEATURE_ACTIVE)
        return rf::graphics_device_diagnostics::status();
#endif
    return feature;
}

extern "C" std::uint32_t WINAPI RoNFixesRequestCameraZoomV1(std::uint32_t extra_steps) noexcept {
    if (extra_steps != 1) return RF_FEATURE_INVALID_ARGUMENT;
    constexpr std::string_view camera_feature = "farther_zoom";
    return RoNFixesQueryFeatureV1(camera_feature.data(), static_cast<std::uint32_t>(camera_feature.size()));
}

extern "C" std::uint32_t WINAPI RoNFixesReadModEventV1(std::uint64_t after, RoNFixesModEventV1* event,
                                                        std::uint32_t size) noexcept {
    if (!initialized.load(std::memory_order_acquire) ||
        published_features.status("mod_observation") != RF_FEATURE_ACTIVE)
        return RF_MOD_EVENT_UNAVAILABLE;
    return rf::mods::read_mod_event(after, event, size);
}

extern "C" DWORD WINAPI RoNFixesInitialize(void* opaque) noexcept {
    try {
        if(!opaque) return static_cast<DWORD>(rf::Status::invalid_request);
        const auto& request=*static_cast<const rf::BootstrapRequest*>(opaque);
        const bool with_outbox = request.version == rf::abi_version && request.size == sizeof(request);
        const bool without_outbox = request.version == rf::abi_without_artifact_outbox
            && request.size == offsetof(rf::BootstrapRequest, artifact_mapping);
        if(request.magic!=rf::bootstrap_magic || (!with_outbox && !without_outbox)
            || request.config_path[0]==0 || request.log_path[0]==0
            || !std::ranges::any_of(request.config_path,[](wchar_t c){return c==0;})
            || !std::ranges::any_of(request.log_path,[](wchar_t c){return c==0;})) return static_cast<DWORD>(rf::Status::invalid_request);
        std::scoped_lock lock(initialization_mutex);
        if(initialized.load(std::memory_order_relaxed)) return static_cast<DWORD>(rf::Status::ok);
        rf::Log log(request.log_path);
        rf::configure_runtime_log(request.log_path);
        log.write("RoNFixes 0.2.0; "+rf::environment_description());
        const std::filesystem::path path = rf::module_path();
        auto identity=rf::inspect_binary(path);
        log.write("Host="+rf::utf8(path.wstring())+" SHA256="+identity.sha256+" GUID="+identity.guid+" age="+std::to_string(identity.age));
        auto host=GetModuleHandleW(nullptr);
#ifdef RONFIXES_TEST_HOST
        if(!is_fixture(host)) { log.write("Refused: probe DLL accepts only its compiled fixture marker"); return static_cast<DWORD>(rf::Status::unsupported_build); }
#else
        if(!rf::is_ee2024(identity)) { log.write("Refused: unsupported executable identity"); return static_cast<DWORD>(rf::Status::unsupported_build); }
#endif
        rf::Config config;
        try { config=rf::load_config(request.config_path); }
        catch(const std::exception& ex) { log.write(std::string("Configuration rejected: ")+ex.what()); return static_cast<DWORD>(rf::Status::configuration_error); }
        rf::FeatureSnapshot features(config);
        rf::NativePlugins plugins(path, request.config_path);
        const auto prepare_plugins = [&]() {
            features.apply_bundles();
            try { plugins.prepare(config, features, log); }
            catch (const std::exception& ex) {
                log.write(std::string("Plugin preflight rejected: ") + ex.what());
                return false;
            }
            return true;
        };
#ifndef RONFIXES_TEST_HOST
        if (config.enabled("mod_observation")) {
            rf::mods::initialize_mod_observation(path.parent_path());
            if (with_outbox && request.artifact_mapping &&
                !rf::mods::bind_artifact_outbox(reinterpret_cast<HANDLE>(request.artifact_mapping)))
                log.write("MODARTIFACT outbox unavailable");
        } else if (with_outbox && request.artifact_mapping) {
            rf::Handle unused_channel(reinterpret_cast<HANDLE>(request.artifact_mapping));
        }
        rf::bundled_fixes::Bundle bundle;
        const auto plan_status = bundle.prepare(config, identity, host, path.filename().wstring(),
                                                request.restart_mapping, features, log);
        if (plan_status != rf::Status::ok) return static_cast<DWORD>(plan_status);
#else
        auto manager=std::make_unique<rf::HookManager>(host,identity.image_size,rf::utf8(path.filename().wstring()));
        auto target=GetProcAddress(host,"RoNFixesFixtureTarget");
        if(!target) return static_cast<DWORD>(rf::Status::unsupported_build);
        const auto pointer=reinterpret_cast<std::uint8_t*>(target);
        const std::vector<std::uint8_t> expected{0xb8,0x07,0,0,0,0xc3};
        const std::string_view probe_feature = config.enabled("multiplayer_search_recovery")
            ? "multiplayer_search_recovery" : config.enabled("farther_zoom") ? "farther_zoom" : "";
        if (!probe_feature.empty()) features.mark_active(probe_feature);
        if (!prepare_plugins()) return static_cast<DWORD>(rf::Status::plugin_error);
        if (!probe_feature.empty()) {
            rf::HookRequest probe{"fixture_target",static_cast<std::uint32_t>(pointer-reinterpret_cast<std::uint8_t*>(host)),expected,rf::HookKind::inline_hook,reinterpret_cast<void*>(probe_destination)};
            probe.feature_id = probe_feature;
            try { manager->install("fixture_probe",std::span(&probe,1)); }
            catch(const std::exception& ex) { log.write(std::string("Hook rejected: ")+ex.what()); return static_cast<DWORD>(rf::Status::hook_error); }
            log.write("Test fixture hook installed; this DLL cannot authorize a game build");
        }
#endif
#ifndef RONFIXES_TEST_HOST
        if (!prepare_plugins()) return static_cast<DWORD>(rf::Status::plugin_error);
        const auto fix_status = bundle.start(config, log);
        if (fix_status != rf::Status::ok) return static_cast<DWORD>(fix_status);
#endif
        try { plugins.start(log); }
        catch (const std::exception& ex) {
            log.write(std::string("Plugin startup rejected: ") + ex.what());
            return static_cast<DWORD>(rf::Status::plugin_error);
        }
        if (plugins.started_provider("farther_zoom", "farther_zoom")) features.mark_camera_provider();
        HMODULE pinned{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&RoNFixesInitialize),&pinned)) return static_cast<DWORD>(rf::Status::internal_error);
#ifdef RONFIXES_TEST_HOST
        log.write("READY hooks="+std::to_string(manager->count()));
        (void)manager.release();
#else
        bundle.retain(config, log);
#endif
        published_features = features;
        initialized.store(true, std::memory_order_release);
        return static_cast<DWORD>(rf::Status::ok);
    } catch(const std::exception& ex) {
        OutputDebugStringA(ex.what()); return static_cast<DWORD>(rf::Status::internal_error);
    } catch(...) { return static_cast<DWORD>(rf::Status::internal_error); }
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module);
    return TRUE;
}
