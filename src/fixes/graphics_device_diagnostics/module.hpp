#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"

namespace rf::graphics_device_diagnostics {
bool supported(const BuildIdentity& identity) noexcept;
std::vector<HookRequest> requests();
std::vector<HookRequest> loader_requests(std::uintptr_t executable);
std::uint32_t status() noexcept;
}
