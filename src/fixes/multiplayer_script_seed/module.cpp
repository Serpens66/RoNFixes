#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include "../exe_operand.hpp"
#include <cstring>

// BHS MathUtilFuncSet::rand_seed (EE 2024 EXE, 0x5e1900) seeds the simulation RNG (game_random) from the
// local timeGetTime when its argument is negative, also in multiplayer, where every peer then gets a
// different seed and desyncs at once. Other local script functions are blocked in multiplayer
// ([game+0x820] & 4); this one is not. In multiplayer the hook replaces the time with a value derived
// from the current RNG state, which is identical on all peers, so the script still gets a fresh
// sequence. Single player keeps the native behaviour.
namespace rf::multiplayer_script_seed {
namespace {
constexpr std::uint32_t game_pointer_rva = 0x8061ec;   // GameAccess::game, flags byte at +0x820
constexpr std::uint32_t random_pointer_rva = 0x806184; // game_random, random_seed at +0
std::uintptr_t image_base;
multiplayer_event_log::Budget seed_log{16};

std::uint32_t read_u32(std::uintptr_t a) { std::uint32_t v; std::memcpy(&v, reinterpret_cast<const void*>(a), 4); return v; }

void seed_from_time(safetyhook::Context& context) {
    // At 0x5e190c: call [timeGetTime]; the result in EAX is stored into game_random at 0x5e1918.
    const auto game = read_u32(image_base + game_pointer_rva);
    std::uint8_t flags = 0;
    if (game) std::memcpy(&flags, reinterpret_cast<const void*>(game + 0x820), 1);
    // Bit 4: multiplayer; bit 0x10: playback (also skips checksums in issue_check_sums 0x54079f).
    // A replay recorded with the fix must use the same deterministic seed when played back.
    if (!(flags & (4 | 0x10))) return;              // single player: native timeGetTime call
    const auto random = read_u32(image_base + random_pointer_rva);
    if (!random) return;
    context.eax = next_seed(read_u32(random));
    multiplayer_event_log::write(seed_log, "multiplayer_script_seed", "rand_seed(<0) in %s: seed %u from the shared RNG state",
                                 (flags & 0x10) ? "playback" : "multiplayer", context.eax);
    context.eip = image_base + 0x5e1912;            // skip the call
}
}

std::uint32_t next_seed(std::uint32_t current) { return current * 214013u + 2531011u; }

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Deterministic script rand_seed in multiplayer"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported script runtime build"};
}
std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    seed_log.reset();
    // call [timeGetTime]: the import slot (VA 0xac5460) is relocated with the EXE.
    return {{"script_seed_time", 0x5e190c, exe_operand::with_address({0xff, 0x15, 0, 0, 0, 0}, 2, base, 0xac5460), HookKind::mid_hook,
             reinterpret_cast<void*>(seed_from_time)}};
}
}
