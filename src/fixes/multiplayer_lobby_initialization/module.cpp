#include "module.hpp"
#include "contract.hpp"
#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace rf::multiplayer_lobby_initialization {
namespace {
constexpr std::uint32_t constructor_wipe_site_rva = 0x642169;
constexpr std::size_t update_flag_offset = 0xcc;

void initialize_update_flag(safetyhook::Context& context) {
    // ESI holds the object under construction. Later wipe_data calls keep the live update state.
    *reinterpret_cast<std::uint8_t*>(context.esi + update_flag_offset) = 0;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Initialize lobby update flag during construction"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported lobby initialization build"};
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    verify_contract(base);
    return {{"initialize_lobby_update_flag", constructor_wipe_site_rva,
             {0x8b, 0xce, 0xe8, 0xb0, 0xfb, 0xff, 0xff}, HookKind::mid_hook,
             reinterpret_cast<void*>(initialize_update_flag)}};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
}
