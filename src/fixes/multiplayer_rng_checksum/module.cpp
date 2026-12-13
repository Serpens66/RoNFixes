#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <cstring>

// CommandManager::issue_check_sums (EE 2024 EXE, 0x540770) sends 15 partial checksums and their total
// every turn; end_process compares only the totals. The simulation RNG (game_random) is not part of
// them, so a peer whose RNG diverged is only noticed once the divergence reaches checked objects, which
// makes the cause hard to find. This hook mixes the RNG state into the total right before the command
// is added (0x5409f5), so a diverged RNG is reported in the same turn through the native desync path.
// All peers must use it: a mixed setting reports a desync immediately.
namespace rf::multiplayer_rng_checksum {
namespace {
constexpr std::uint32_t random_pointer_rva = 0x806184;   // game_random, random_seed at +0
std::uintptr_t image_base;
// One line for the first mixed turn since the game was started (budgets last for the process);
// a line per turn would flood the log.
multiplayer_event_log::Budget mix_log{1, false};

std::uint32_t read_u32(std::uintptr_t a) { std::uint32_t v; std::memcpy(&v, reinterpret_cast<const void*>(a), 4); return v; }

void mix_rng(safetyhook::Context& context) {
    // Command buffer at EBP-0x70 (0x39, 15 parts, total); total at EBP-0x33, written at 0x5409f2.
    const auto random = read_u32(image_base + random_pointer_rva);
    if (!random) return;
    const auto total_address = context.ebp - 0x33;
    const auto total = combined_total(read_u32(total_address), read_u32(random));
    std::memcpy(reinterpret_cast<void*>(total_address), &total, 4);
    multiplayer_event_log::write(mix_log, "multiplayer_rng_checksum", "first turn checksum with the RNG state mixed in since game start");
}
}

std::uint32_t combined_total(std::uint32_t native_total, std::uint32_t rng_seed) {
    // Rotation keeps RNG and object sums from cancelling; end_process skips totals of 0, so avoid it.
    const auto mixed = native_total ^ ((rng_seed << 13) | (rng_seed >> 19)) ^ 0x9e3779b9u;
    return mixed ? mixed : 1u;
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Include the simulation RNG in the turn checksum"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported checksum build"};
}
std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    mix_log.reset();
    // lea eax,[ebp-0x70] ; push 0x41 (start of the add_command call sequence)
    return {{"rng_checksum_total", 0x5409f5, {0x8d, 0x45, 0x90, 0x6a, 0x41}, HookKind::mid_hook,
             reinterpret_cast<void*>(mix_rng)}};
}
}
