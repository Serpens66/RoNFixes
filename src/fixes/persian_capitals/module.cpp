#include "module.hpp"
#include "../exe_operand.hpp"
#include "../multiplayer_event_log.hpp"

// Leader::lost_a_city (EE 2024 EXE, RVA 0x2dc6d0) spares a nation with the two-capitals bonus while its
// second capital stands, but only in the sudden-death branch. In the default elimination mode a
// capturer with World Government defeats the nation at once. This applies the native exemption there.
// Fixed before by MHLoppy's Community Balance/Bugfix Patch (Alpha 11) and by Soul (soul-builds) in
// IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::persian_capitals {
namespace {
constexpr int two_capitals_bonus = 0x17;
std::uintptr_t image_base;
multiplayer_event_log::Budget capital_log{16};

void spare_second_capital(safetyhook::Context& context) {
    using Bonus = int (__thiscall*)(void*, int);
    using Capital = void (__thiscall*)(void*, int*, int*, int, int);
    auto* leader = reinterpret_cast<unsigned char*>(context.esi);
    if (!reinterpret_cast<Bonus>(image_base + 0x2e1370)(leader, two_capitals_bonus)) return;
    int city = -1, owner = -1;
    reinterpret_cast<Capital>(image_base + 0x2eb930)(leader, &city, &owner, -1, -1);
    if (city < 0 || owner != *reinterpret_cast<int*>(leader + 8)) return;
    context.eip = image_base + 0x2dc797;   // the native path when nobody can use World Government
    multiplayer_event_log::write(capital_log, "persian_capitals", "player %d keeps playing with capital city %d", owner, city);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Apply the two-capitals exemption to World Government"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    capital_log.reset();
    // mov ebp,ebx / mov ebx,offset leaders: before the loop over World Government owners.
    return {{"second_capital", 0x2dc74c, exe_operand::with_address({0x8b, 0xeb, 0xbb, 0, 0, 0, 0}, 3, base, 0xe3a390),
             HookKind::mid_hook, reinterpret_cast<void*>(spare_second_capital)}};
}
}
