#include "module.hpp"
#include <windows.h>
#include <array>
#include <cstring>
#include <stdexcept>

namespace rf::farther_zoom {
namespace {
constexpr std::uint32_t zoom_lock_test = 0x444008;

void extend_zoom_limit(safetyhook::Context& context) {
    // The native LEA has already selected either 4 or the wider limit of 2.
    if (context.edx == 4) context.edx = 3;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    if (!is_ee2024(identity)) return {Status::unsupported_build, "Unsupported zoom build"};
    return {Status::ok, "Audited camera limit"};
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    constexpr std::array<std::uint8_t, 7> native_limit{0x8d, 0x14, 0x55, 0x02, 0x00, 0x00, 0x00};
    if (std::memcmp(reinterpret_cast<const void*>(base + zoom_lock_test - native_limit.size()),
                    native_limit.data(), native_limit.size()) != 0)
        throw std::runtime_error("Camera::zoom_out limit instructions differ at RVA 0x444001");

    // Execute the game's original lock test and all subsequent camera transitions.
    return {{"extend_camera_zoom_limit", zoom_lock_test, {0x85, 0x81, 0x60, 0x03, 0x00, 0x00},
             HookKind::mid_hook, reinterpret_cast<void*>(extend_zoom_limit)}};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
}
