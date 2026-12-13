#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include "../exe_operand.hpp"

// Group::action_city_gather (EE 2024 EXE, RVA 0x301780) runs on every peer for a city gather order. The
// loop clears and sets the gather points of qualifying (finished) cities on all peers. When no city had a
// matching building, the order giver's PC alone (owner == console->who, 0x301abe) shows the red "no ...
// found" feedback and, before it, calls Build::clear_gather on the last processed group member
// (0x301adb-0x301afd). For a finished city that call repeats what the loop already did. For any other
// last member (barracks, airbase, unfinished city) it frees that building's gather points, and for an
// airbase also orders its aircraft home, on one PC only: a desync. With an empty group it even reads
// objects[-1]. This hook skips only that call; message and sound stay. All PCs then behave like the
// non-commanding PCs in vanilla.
namespace rf::multiplayer_city_gather {
namespace {
constexpr std::uint32_t skip_from_rva = 0x301adb;   // mov eax,[GameAccess::objects]
constexpr std::uint32_t continue_rva = 0x301b02;    // mov eax,[message strings] (feedback text)
std::uintptr_t image_base;
multiplayer_event_log::Budget gather_log{16};

void skip_local_clear(safetyhook::Context& context) {
    // The skipped code only loads the member, calls clear_gather and leaves EAX/ECX/EDX clobbered;
    // the continuation reloads EAX and does not read ECX or EDX before writing them.
    context.eip = image_base + continue_rva;
    multiplayer_event_log::write(gather_log, "multiplayer_city_gather",
                                 "no matching building; skipped the order giver's local clear_gather");
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Keep city gather feedback free of local simulation changes"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported city gather build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    gather_log.reset();
    // mov eax,[GameAccess::objects]: the address (VA 0xc0618c) is relocated with the EXE.
    return {{"city_gather_local_clear", skip_from_rva, exe_operand::with_address({0xa1, 0, 0, 0, 0}, 1, base, 0xc0618c), HookKind::mid_hook,
             reinterpret_cast<void*>(skip_local_clear)}};
}
}
