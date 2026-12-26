#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <windows.h>

// A booted player has to leave the lobby without help from the host (EE 2024 EXE). SetupWin::update_interface skips
// every slot with changes that were not applied yet, so such a player never evaluates the boot and stays connected.
// Reported by Soul (soul-builds) in IRoN / RoN-Fix (MIT), which removes the player from the host's side instead.
namespace rf::multiplayer_boot_pending {
namespace {
constexpr std::uint8_t boot_player = 7;
std::uintptr_t image_base;
multiplayer_event_log::Budget boot_log{16};

void evaluate_boot(safetyhook::Context& context) {
    // ESI: setup window. EDI: slot + 8. ECX: lobby data of the slot.
    const bool pending = *reinterpret_cast<const std::uint8_t*>(context.esi + context.edi + 0x33a4) != 0;
    if (!pending || *reinterpret_cast<const std::uint8_t*>(context.ecx + 0x34) != boot_player) return;
    context.eip = image_base + 0x1b4afe;   // native path: drop the slot's pending changes, then evaluate it
    multiplayer_event_log::write(boot_log, "multiplayer_boot_pending", "boot evaluated despite unapplied changes");
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Evaluate a boot despite unapplied changes"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    boot_log.reset();
    return {{"lobby_boot_pending", 0x1b4ab7, {0x8a, 0x84, 0x37, 0xa4, 0x33, 0x00, 0x00}, HookKind::mid_hook,
             reinterpret_cast<void*>(evaluate_boot)}};
}
}
