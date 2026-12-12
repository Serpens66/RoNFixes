#pragma once
#include "core/module.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace rf::multiplayer_oos_donor {
// Inputs of the desync recovery vote, indexed by game slot.
struct VoteInput {
    std::array<const void*, 8> slot_players{};   // GameInfo::player[s].net_player
    std::array<std::uint32_t, 8> checksums{};    // CommandPackage::checksums[s], 0 = none received
    std::span<const void* const> live;           // current netsys->players
    const void* host = nullptr;                  // netsys->host_player
};

// Majority of present human slots with a received checksum, lowest slot on ties.
// Falls back to the host, then to the lowest present slot, then to the lowest occupied
// slot and the host pointer as given; returns null only when all of these are missing.
const void* select_donor(const VoteInput& input);

ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
