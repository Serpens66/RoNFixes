#include "module.hpp"
#include "fixes/plugin_support.hpp"
#include <RoNFixes/shared_fixes.h>
#include <bit>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")

namespace {
constexpr char feature_id[] = "offmap_lookup";

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return rf::plugin_support::prepare(host, [](const auto& api) {
        // WorldData::get_tregion has the same missing check. RONModBase owns that site, and other mods
        // such as RoN New Worlds request the same service.
        HMODULE base{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(api.submit_hook), &base))
            return static_cast<std::uint32_t>(rf::Status::invalid_request);
        const auto request = std::bit_cast<RONModBaseRequestSharedFixV1Fn>(
            GetProcAddress(base, RONMODBASE_REQUEST_SHARED_FIX_V1_EXPORT));
        if (!request || request(RONMODBASE_FIX_CLAMPED_REGION_LOOKUP) != RONMODBASE_HOOK_GROUP_OK) {
            rf::runtime_event("offmap_lookup: NOT ACTIVE: the shared region lookup is unavailable");
            return static_cast<std::uint32_t>(rf::Status::hook_error);
        }
        return rf::plugin_support::prepare_fix(api, feature_id, rf::offmap_lookup::check, rf::offmap_lookup::hooks);
    });
}

constexpr RoNFixesPluginV1 plugin{
    sizeof(RoNFixesPluginV1), feature_id, "1.0.0", 1, feature_id, nullptr,
    prepare, rf::plugin_support::start, nullptr, nullptr
};
}

extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) { return &plugin; }
