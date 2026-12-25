#include "module.hpp"
#include "../exe_operand.hpp"
#include "../multiplayer_event_log.hpp"

// Random::get returns the low half of a linear congruential generator. Its lowest bits repeat after a
// few draws, so "% 24", "% 8" and "% 2" are strongly patterned: two random nations can form only 74 of
// 552 pairs. Player colors do not use the game seed at all. Derive these few start-up draws from the
// high half of the same generator state. The state itself advances exactly as before.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::random_start_spread {
namespace {
std::uintptr_t image_base;

std::uint32_t state() { return **reinterpret_cast<const std::uint32_t* const*>(image_base + 0x806184); }

// Same range as the native Random::get(0, 0xffff) result that EAX holds.
void use_high_half(safetyhook::Context& context) { context.eax = ((state() >> 16) * 0xffffu) >> 16; }

void seed_colors(safetyhook::Context& context) {
    const auto seed = state();
    context.esi = seed;
    *reinterpret_cast<std::uint32_t*>(context.ebp - 0x13e4) = seed;
    context.eip = image_base + 0x18c2b0;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Spread random nations, positions and colors"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    constexpr auto mid = HookKind::mid_hook;
    const auto spread = reinterpret_cast<void*>(use_high_half);
    std::vector<HookRequest> result{
        {"random_land_side", 0x28ab64, {0x25, 0x01, 0x00, 0x00, 0x80}, mid, spread},
        {"random_start_order", 0x1acdc7, {0x8b, 0xc8, 0x81, 0xe1, 0x07, 0x00, 0x00, 0x80}, mid, spread},
        {"random_color_seed", 0x18c2a6, {0xc7, 0x85, 0x1c, 0xec, 0xff, 0xff, 0x71, 0x15, 0x00, 0x00}, mid,
         reinterpret_cast<void*>(seed_colors)},
    };
    // Game::init_tribes: cdq / mov ecx,<number of choices> after each draw.
    struct Roll { std::uint32_t rva; std::uint8_t choices; };
    for (const auto roll : {Roll{0x18a6c0, 24}, Roll{0x18a6ec, 10}, Roll{0x18a7a1, 24}, Roll{0x18a7cd, 7}, Roll{0x18a84a, 24},
                            Roll{0x18a876, 13}, Roll{0x18a920, 24}, Roll{0x18a949, 6}, Roll{0x18a987, 24}})
        result.push_back({"random_nation_" + std::to_string(roll.rva), roll.rva, {0x99, 0xb9, roll.choices, 0x00, 0x00, 0x00}, mid, spread});
    return result;
}
}
