#include "module.hpp"
#include "../exe_operand.hpp"
#include "../multiplayer_event_log.hpp"

// Two unchecked results in the lobby window (EE 2024 EXE).
// SetupWin::check_local_connected reads the text pointer of a player who has no name yet.
// SetupWin::countdown looks up a control and writes to it; other callers of that lookup test for null.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::multiplayer_lobby_window_guard {
namespace {
std::uintptr_t image_base;
multiplayer_event_log::Budget guard_log{16};

void nameless_player(safetyhook::Context& context) {
    // EAX: String whose text lives behind a pointer. Null means an empty name.
    if (*reinterpret_cast<const std::uint32_t*>(context.eax)) return;
    context.edx = 0;
    context.eip = image_base + 0x1bd26d;   // native path for length 0
    multiplayer_event_log::write(guard_log, "multiplayer_lobby_window_guard", "player without a name");
}

void countdown_text(safetyhook::Context& context) {
    if (context.eax) return;
    context.eip = image_base + 0x1bc61a;   // after the text assignment
    multiplayer_event_log::write(guard_log, "multiplayer_lobby_window_guard", "countdown control missing");
}

void countdown_done(safetyhook::Context& context) {
    if (context.eax) return;
    context.eip = image_base + 0x1bc7a7;   // after the control update
    multiplayer_event_log::write(guard_log, "multiplayer_lobby_window_guard", "countdown control missing at the end");
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Handle missing names and controls in the lobby window"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    guard_log.reset();
    constexpr auto mid = HookKind::mid_hook;
    return {
        {"lobby_player_name", 0x1bd254, {0x8b, 0x10, 0x85, 0xd2, 0x74, 0x0b}, mid, reinterpret_cast<void*>(nameless_player)},
        {"lobby_countdown_text", 0x1bc60e, {0x56, 0x8d, 0x88, 0xc4, 0x02, 0x00, 0x00}, mid, reinterpret_cast<void*>(countdown_text)},
        {"lobby_countdown_done", 0x1bc773, exe_operand::with_address({0x8b, 0x0d, 0, 0, 0, 0}, 2, base, 0xc8cd00), mid,
         reinterpret_cast<void*>(countdown_done)},
    };
}
}
