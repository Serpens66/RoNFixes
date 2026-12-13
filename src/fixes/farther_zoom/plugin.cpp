#include "module.hpp"
#include "fixes/plugin_support.hpp"
#include <RoNFixes/camera_zoom.h>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {
constexpr char feature_id[] = "farther_zoom";
std::uint32_t zoom_status = RF_FEATURE_UNAVAILABLE;

std::uint32_t __stdcall feature_status(const char*) noexcept { return zoom_status; }

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return rf::plugin_support::prepare(host, [](const auto& api) {
#if defined(RONMODBASE_REQUEST_CAMERA_ZOOM_OUT_LIMIT_V1_EXPORT)
        // Resolve through the host's callback so renamed host DLLs also provide the service.
        HMODULE base{};
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(api.submit_hook), &base)) {
            const auto request = reinterpret_cast<RoNModBaseRequestCameraZoomOutLimitV1Fn>(
                GetProcAddress(base, RONMODBASE_REQUEST_CAMERA_ZOOM_OUT_LIMIT_V1_EXPORT));
            if (request) {
                const auto result = request(3);
                if (result == RONMODBASE_CAMERA_ZOOM_OK) {
                    zoom_status = RF_FEATURE_ACTIVE;
                    return rf::plugin_support::success;
                }
                rf::runtime_event("farther_zoom: shared camera policy request rejected: " + std::to_string(result));
                if (result == RONMODBASE_CAMERA_ZOOM_CONFLICT || result == RONMODBASE_CAMERA_ZOOM_REFUSED)
                    return rf::plugin_support::success;
                return static_cast<std::uint32_t>(rf::Status::hook_error);
            }
        }
#endif
        const auto result = rf::plugin_support::prepare_fix(api, feature_id, rf::farther_zoom::check, rf::farther_zoom::hooks);
        if (result == rf::plugin_support::success) zoom_status = RF_FEATURE_ACTIVE;
        return result;
    });
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 0, feature_id, nullptr,
    prepare, rf::plugin_support::start, feature_status, nullptr
};
}

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) { return &plugin; }
