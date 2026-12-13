#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>
#include <cstring>

// CommandManager::recover_from_oos (EE 2024 EXE, RVA 0x53e9e0) picks the player whose save is sent
// to everyone after a desync. With more than two network players the native vote mixes index spaces:
// it lets the first num_players entries of the compact NetLib list vote, but uses their position as
// a game slot for CommandPackage::checksums and connection_data->player_data_server. Slots without a
// received checksum (AI, empty, dropped earlier) all match each other and usually win. The winner's
// ID is then not found by find_player_from_id, and the null result goes unchecked into
// NetPlayer::get_name (0x53eba1), which dereferences it. This fix replaces the vote with a slot-based
// majority of present human players and falls back to the host.
namespace rf::multiplayer_oos_donor {
namespace {
constexpr std::uint32_t vote_rva = 0x53ea52;          // cmp dword ptr [edx+4],2 ; mov esi,[edx+0x2c]
constexpr std::uint32_t continuation_rva = 0x53eb9b;  // lea eax,[ebp-0x5c] ; native donor in ESI
constexpr std::uint32_t game_pointer_rva = 0x8061ec;  // GameAccess::game
constexpr std::uint32_t checksums_rva = 0x8bee90;     // CommandPackage::checksums[8]
constexpr std::uint32_t slot_players_offset = 0xc0;   // GameInfo::player[0].net_player
constexpr std::uint32_t slot_stride = 0x8c;           // sizeof(GameInfo player entry)
constexpr std::uint32_t max_players = 8;
std::uintptr_t image_base;
multiplayer_event_log::Budget donor_log{16};

std::uint32_t read_u32(std::uintptr_t address) {
    std::uint32_t value;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

void select_recovery_donor(safetyhook::Context& context) {
    // EDX = netsys (loaded at 0x53ea47); EDI = 4 is already set by the native code.
    const auto netsys = context.edx;
    const auto num_players = static_cast<std::int32_t>(read_u32(netsys + 4));
    const auto count = static_cast<std::uint32_t>(std::clamp(num_players, 0, static_cast<std::int32_t>(max_players)));
    std::array<const void*, max_players> live{};
    for (std::uint32_t i = 0; i < count; ++i)
        live[i] = reinterpret_cast<const void*>(read_u32(netsys + 8 + 4 * i));
    VoteInput input;
    input.live = std::span<const void* const>(live.data(), count);
    input.host = reinterpret_cast<const void*>(read_u32(netsys + 0x2c));
    const auto game = read_u32(image_base + game_pointer_rva);
    for (std::uint32_t s = 0; s < max_players; ++s)
        input.slot_players[s] = reinterpret_cast<const void*>(read_u32(game + slot_players_offset + slot_stride * s));
    // Native rule for up to two players: the host sends. Without checksums select_donor
    // returns exactly that host, and only falls back when the host is missing.
    if (num_players > 2)
        for (std::uint32_t s = 0; s < max_players; ++s)
            input.checksums[s] = read_u32(image_base + checksums_rva + 4 * s);
    auto donor = reinterpret_cast<std::uintptr_t>(select_donor(input));
    // Never hand a null player to NetPlayer::get_name (the native crash); fall back to the local player.
    const bool local_fallback = !donor;
    if (!donor) donor = read_u32(netsys + 0x28);
    // Mirror select_donor: a vote happens only with a live slot player that sent a checksum.
    bool voted = false;
    for (std::uint32_t s = 0; s < max_players && !voted; ++s)
        voted = input.checksums[s] != 0 && input.slot_players[s] &&
                std::ranges::find(input.live, input.slot_players[s]) != input.live.end();
    const char* source = local_fallback ? "local player fallback"
                       : voted ? "slot vote"
                       : donor == reinterpret_cast<std::uintptr_t>(input.host) ? "host" : "slot fallback";
    int donor_slot = -1;
    for (std::uint32_t s = 0; s < max_players; ++s)
        if (reinterpret_cast<std::uintptr_t>(input.slot_players[s]) == donor) { donor_slot = static_cast<int>(s); break; }
    const auto& c = input.checksums;
    if (num_players > 2)
        multiplayer_event_log::write(donor_log, "multiplayer_oos_donor",
            "recovery donor slot=%d (%s), net players=%d, checksums %08x %08x %08x %08x %08x %08x %08x %08x",
            donor_slot, source, num_players, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]);
    else   // native rule for up to two players: checksums are not used
        multiplayer_event_log::write(donor_log, "multiplayer_oos_donor", "recovery donor slot=%d (%s), net players=%d",
                                     donor_slot, source, num_players);
    context.esi = donor;
    context.eip = image_base + continuation_rva;
}
}

const void* select_donor(const VoteInput& input) {
    const auto is_live = [&](const void* player) {
        return player && std::ranges::find(input.live, player) != input.live.end();
    };
    std::array<bool, max_players> valid{};
    for (std::uint32_t s = 0; s < max_players; ++s)
        valid[s] = is_live(input.slot_players[s]) && input.checksums[s] != 0;
    int best = -1;
    unsigned best_votes = 0;
    for (std::uint32_t s = 0; s < max_players; ++s) {
        if (!valid[s]) continue;
        unsigned votes = 0;
        for (std::uint32_t t = 0; t < max_players; ++t)
            votes += valid[t] && input.checksums[t] == input.checksums[s];
        // Strictly greater keeps the lowest slot on ties; slots are identical on all peers.
        if (votes > best_votes) { best = static_cast<int>(s); best_votes = votes; }
    }
    if (best >= 0) return input.slot_players[best];
    if (is_live(input.host)) return input.host;
    for (const auto* player : input.slot_players)
        if (is_live(player)) return player;
    // Last resorts must not depend on the per-PC connection order of the live list.
    for (const auto* player : input.slot_players)
        if (player) return player;
    return input.host;
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Select the desync recovery donor among present players"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported desync recovery build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    donor_log.reset();
    return {{"oos_recovery_donor", vote_rva,
             {0x83, 0x7a, 0x04, 0x02, 0x8b, 0x72, 0x2c}, HookKind::mid_hook,
             reinterpret_cast<void*>(select_recovery_donor)}};
}
}
