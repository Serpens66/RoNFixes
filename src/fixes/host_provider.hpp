#pragma once
#include <RoNFixes/plugins.h>
#include <windows.h>
#include <bit>

namespace rf {
// The host owns the callback throughout prepare, even under a custom DLL name.
inline HMODULE host_provider(const RoNFixesPluginHostV1& host) noexcept {
    HMODULE provider{};
    if (!host.feature_enabled || !GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            std::bit_cast<LPCWSTR>(host.feature_enabled), &provider)) return nullptr;
    return provider;
}
}
