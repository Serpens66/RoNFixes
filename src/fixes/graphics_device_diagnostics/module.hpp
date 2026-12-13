#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <RoNFixes/plugins.h>

namespace rf::graphics_device_diagnostics {
bool supported(const BuildIdentity& identity) noexcept;
std::vector<HookRequest> requests();
std::vector<HookRequest> loader_requests(std::uintptr_t executable);
void renderer_loaded(void* module, bool supported) noexcept;
void renderer_closing(void* module) noexcept;
void set_hook_host(void* context, decltype(RoNFixesPluginHostV1::install_late_hook_group) install,
                   decltype(RoNFixesPluginHostV1::remove_late_hook_group) remove) noexcept;
std::uint32_t status() noexcept;
}
