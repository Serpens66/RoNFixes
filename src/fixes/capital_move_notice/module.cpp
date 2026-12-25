#include "module.hpp"

// Build::activate tells the other players about a moved capital with the text of the capital countdown
// (string offset 0x16d0). The owner's message uses the intended "capital moved" text at 0x16bc.
// Fixed before by MHLoppy's Community Balance/Bugfix Patch (Alpha 11) and by Soul (soul-builds) in
// IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::capital_move_notice {
namespace {
std::uintptr_t image_base;

void use_moved_text(safetyhook::Context& context) {
    context.eax += 0x16bc;
    context.eip = image_base + 0x224aa2;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Announce a moved capital with the right text"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    return {{"capital_moved_text", 0x224a9d, {0x05, 0xd0, 0x16, 0x00, 0x00}, HookKind::mid_hook,
             reinterpret_cast<void*>(use_moved_text)}};
}
}
