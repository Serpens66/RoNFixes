#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::multiplayer_rng_checksum {
// Total that is sent in the 0x39 checksum command: native total combined with the RNG state.
std::uint32_t combined_total(std::uint32_t native_total, std::uint32_t rng_seed);
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
