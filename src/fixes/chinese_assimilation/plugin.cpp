#include "fixes/plugin_support.hpp"
#include <RoNFixes/city_capture.h>
#include <bit>

// City::assimilate gives a nation with the large-cities bonus a Large City whatever the city was before.
// That shrinks a Major City and replaces the Forbidden City. Only a Small City may be upgraded.
// Fixed before by MHLoppy's Community Balance/Bugfix Patch (Alpha 11) and by Soul (soul-builds) in
// IRoN / RoN-Fix, commit b12f111 (MIT). RONModBase owns the native site.
#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {
constexpr char feature_id[] = "chinese_assimilation";
constexpr std::int32_t small_city = 0x19e;

std::uint32_t __stdcall allow_upgrade(const RONModBaseAssimilationUpgradeV1* event) {
    return event->original_type == small_city ? RONMODBASE_CITY_CAPTURE_ALLOW : RONMODBASE_CITY_CAPTURE_DENY;
}

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return rf::plugin_support::prepare(host, [](const auto& api) {
        if (!rf::is_ee2024(rf::inspect_binary(api.game_exe)))
            return static_cast<std::uint32_t>(rf::Status::unsupported_build);
        HMODULE base{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(api.submit_hook), &base))
            return static_cast<std::uint32_t>(rf::Status::invalid_request);
        const auto subscribe = std::bit_cast<RONModBaseSubscribeAssimilationUpgradeV1Fn>(
            GetProcAddress(base, RONMODBASE_SUBSCRIBE_ASSIMILATION_UPGRADE_V1_EXPORT));
        RONModBaseHookConflictV1 conflict{};
        if (!subscribe || subscribe(allow_upgrade, &conflict) != RONMODBASE_HOOK_GROUP_OK) {
            rf::runtime_event("chinese_assimilation: NOT ACTIVE: the assimilation service is unavailable");
            return static_cast<std::uint32_t>(rf::Status::hook_error);
        }
        return rf::plugin_support::success;
    });
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 1, feature_id, nullptr,
    prepare, rf::plugin_support::start, nullptr, nullptr
};
}

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) { return &plugin; }
