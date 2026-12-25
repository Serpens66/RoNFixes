#include "module.hpp"
#include "../exe_operand.hpp"

// Nation bonuses do not count while a nomad start has no city, so the attrition computed at game start
// lacks the Russian bonus. Founding the first city updates the population limit but does not request new
// unit stats, unlike finished wonders and new technologies. Set the same native request flag here.
// Fixed before by MHLoppy's Community Balance/Bugfix Patch (Alpha 11) and by Soul (soul-builds) in
// IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::nomad_attrition {
namespace {
std::uintptr_t image_base;

void request_unit_stats(safetyhook::Context& context) {
    const auto owner = *reinterpret_cast<const signed char*>(context.esi + 0x5e);
    if (owner < 0 || owner >= 8) return;
    *reinterpret_cast<std::uint32_t*>(image_base + 0xa3a390 + owner * 0x6eec) |= 0x4000000;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Recalculate attrition after founding a city"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    // City::init, after Leader::calc_pop_cap: mov edx,[GameAccess::regions].
    return {{"city_unit_stats", 0x33739d, exe_operand::with_address({0x8b, 0x15, 0, 0, 0, 0}, 2, base, 0xc061b8),
             HookKind::mid_hook, reinterpret_cast<void*>(request_unit_stats)}};
}
}
