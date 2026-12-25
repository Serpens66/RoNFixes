#include "module.hpp"

// SetupWin::validate_start reads the ranked-game byte at +0x1f28 to reject teams of 2, 3 or 4. No code
// in this build ever writes it, not even the constructor, so leftover heap contents decide.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::multiplayer_team_rules {
namespace {
void clear_ranked(safetyhook::Context& context) { *reinterpret_cast<unsigned char*>(context.edi + 0x1f28) = 0; }
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Initialize the ranked-game flag of the lobby window"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t) {
    // SetupWin constructor: mov dword ptr [edi+0x1f14],0
    return {{"lobby_ranked_flag", 0x1c8bc5, {0xc7, 0x87, 0x14, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, HookKind::mid_hook,
             reinterpret_cast<void*>(clear_ranked)}};
}
}
