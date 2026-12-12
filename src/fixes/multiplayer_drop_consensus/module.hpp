#pragma once
#include "core/module.hpp"
#include <cstdint>
#include <array>
#include <span>

// Both features change how all peers agree on dropping a player; every player needs the same setting.
namespace rf::multiplayer_drop_consensus {
struct Decision { int slot; int option; bool observer; };

// D5: option applied after the drop barrier. Lowest sending human slot wins; observer decisions only
// count when no player decision was received. Returns -1 when no decision is known.
int chosen_option(std::span<const Decision> decisions);

// D6: take over a drop that other peers reported, once at least half of the other present players
// (this PC included, the dropped player excluded) have flagged the player. drop_flags[x] bit s means
// "slot s flagged x". Two players that flagged each other (a failed link between just them) are an
// ambiguous pair: only the higher slot of the pair may be taken over, so all uninvolved PCs drop the
// same one. Observers (not in present_players) never take over a drop.
struct QuorumInput { std::array<std::uint8_t, 8> flags; int target; int self; std::uint8_t present_players; };
bool quorum_reached(const QuorumInput& input);

ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> decision_hooks(const BuildIdentity&);
std::vector<HookRequest> quorum_hooks(const BuildIdentity&);
std::vector<HookRequest> decision_hooks_at(std::uintptr_t base);
std::vector<HookRequest> quorum_hooks_at(std::uintptr_t base);
}
