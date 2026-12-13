#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include "../exe_operand.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>

// DropControl (EE 2024 EXE) lets every PC send a drop decision (message 0x0e: [type, option]) when its
// own votes are unanimous or its own 90 s timer expires, and applies the first decision it receives.
// Nothing compares the option afterwards, so peers can apply different options (AI replacement, teams,
// diplomacy) and desync. Every decision is sent before its sender reaches the drop barrier
// (SyncPoint::sync in process_need_syncs), so after the barrier all peers hold the same set.
// multiplayer_drop_decision records each received decision with its sender slot (0x551131) and, after
// the second barrier (0x559cf7), writes one deterministic option into the pending DropPackets.
//
// A PC drops a player only after its own NetLib timeout; flags from other peers merely set their bits.
// If only some connections to a player fail, the PCs that removed it wait forever for the others.
// multiplayer_drop_quorum lets a PC take over such a drop through the native on_player_timed_out once
// at least half of the other present players flagged it and the NetLib timeout plus 10 s has passed.
namespace rf::multiplayer_drop_consensus {
namespace {
constexpr std::uint32_t game_pointer_rva = 0x8061ec;   // GameAccess::game
constexpr std::uint32_t console_pointer_rva = 0x806210; // MiscAccess::console, play at +0x2a0
constexpr std::uint32_t netsys_pointer_rva = 0xa335c8;  // netsys
constexpr std::uint32_t drop_control_rva = 0xaae3b0;    // DropControl drop_control
constexpr std::uint32_t drop_flags_rva = 0xaae3d8;      // uchar drop_flags[8]
constexpr std::uint32_t drop_count_rva = 0xaae41c;      // player_drops.count
constexpr std::uint32_t drop_data_rva = 0xaae428;       // player_drops.data, DropPacket{play, frame, action}
constexpr std::uint32_t on_player_timed_out_rva = 0x559110;
constexpr std::uint32_t slot_stride = 0x8c;
constexpr std::uint32_t slot_net_player = 0xc0;
std::uintptr_t image_base;

std::array<Decision, 32> received{};
std::size_t received_count;
std::array<std::uint64_t, 8> first_foreign_flag{};
multiplayer_event_log::Budget decision_log{32};
multiplayer_event_log::Budget quorum_log{32};

std::uint32_t read_u32(std::uintptr_t a) { std::uint32_t v; std::memcpy(&v, reinterpret_cast<const void*>(a), 4); return v; }
std::uintptr_t slot_player(int slot) {
    return read_u32(read_u32(image_base + game_pointer_rva) + slot_net_player + slot_stride * static_cast<std::uint32_t>(slot));
}
bool is_observer(std::uintptr_t player) {
    using Fn = int(__thiscall*)(std::uintptr_t);
    return reinterpret_cast<Fn>(read_u32(read_u32(player) + 0x10))(player) != 0;
}
int slot_of(std::uintptr_t player) {
    if (!player || !read_u32(image_base + game_pointer_rva)) return -1;
    for (int s = 0; s < 8; ++s) if (slot_player(s) == player) return s;
    return -1;
}

void record_decision(safetyhook::Context& context) {
    // ESI = message [0x0e, option], EAX = sender NetPlayer (including the own loopback copy).
    const int slot = slot_of(context.eax);
    if (slot < 0 || received_count == received.size()) return;
    // Duplicates of the same sender add nothing; only its first decision of the round counts.
    for (std::size_t i = 0; i < received_count; ++i) if (received[i].slot == slot) return;
    const auto option = static_cast<int>(*reinterpret_cast<const std::int8_t*>(context.esi + 1));
    received[received_count++] = {slot, option, is_observer(context.eax)};
}

void apply_decision(safetyhook::Context& context) {
    // After the second SyncPoint for need_sync slot ESI; DropPackets of that slot get the shared option.
    const int option = chosen_option(std::span<const Decision>(received.data(), received_count));
    if (option < 0) return;
    const auto count = static_cast<std::int32_t>(read_u32(image_base + drop_count_rva));
    const auto data = read_u32(image_base + drop_data_rva);
    // Native process_drop_decision appends one DropPacket per received decision, so the first matching
    // entry carries the option of the first decision this PC received (its native choice).
    int entries = 0, first = -1, changed = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto entry = data + 12u * static_cast<std::uint32_t>(i);
        if (read_u32(entry) != context.esi) continue;
        const auto old = static_cast<int>(read_u32(entry + 8));
        if (first < 0) first = old;
        changed += old != option;
        std::memcpy(reinterpret_cast<void*>(entry + 8), &option, 4);
        ++entries;
    }
    if (changed)
        multiplayer_event_log::write(decision_log, "multiplayer_drop_decision",
                                     "drop of slot %u: option %d from %zu decisions replaces %d of %d entries (first received option %d)",
                                     context.esi, option, received_count, changed, entries, first);
}

void end_round(safetyhook::Context&) {
    // After all need_syncs of this call: decisions of the finished round must not leak into the next.
    received_count = 0;
}

void check_quorum(safetyhook::Context&) {
    // Outside a running game there is nothing to drop; never touch missing game objects.
    const auto console = read_u32(image_base + console_pointer_rva);
    if (!console || !read_u32(image_base + game_pointer_rva)) return;
    const int self = static_cast<int>(read_u32(console + 0x2a0));
    if (self < 0 || self > 7) return;
    std::array<std::uint8_t, 8> all_flags{};
    std::memcpy(all_flags.data(), reinterpret_cast<const void*>(image_base + drop_flags_rva), 8);
    std::uint8_t present = 0;
    for (int s = 0; s < 8; ++s) {
        const auto player = slot_player(s);
        if (player && !is_observer(player)) present |= static_cast<std::uint8_t>(1u << s);
    }
    const auto netsys = read_u32(image_base + netsys_pointer_rva);
    if (!netsys) return;
    using GetTimeOut = std::uint32_t(__thiscall*)(std::uintptr_t);
    const std::uint64_t grace = reinterpret_cast<GetTimeOut>(read_u32(read_u32(netsys) + 0x44))(netsys) + 10000ull;
    const std::uint64_t now = GetTickCount64();
    for (int x = 0; x < 8; ++x) {
        std::uint8_t flags;
        std::memcpy(&flags, reinterpret_cast<const void*>(image_base + drop_flags_rva + x), 1);
        const auto player = slot_player(x);
        const bool foreign = (flags & ~(1u << self) & present & ~(1u << x)) != 0;
        if (x == self || !player || flags == 0xff || (flags & (1u << self)) || !foreign) {
            first_foreign_flag[x] = 0;
            continue;
        }
        if (!first_foreign_flag[x]) { first_foreign_flag[x] = now; continue; }
        if (now - first_foreign_flag[x] < grace) continue;
        if (!quorum_reached({all_flags, x, self, present})) continue;
        first_foreign_flag[x] = 0;
        multiplayer_event_log::write(quorum_log, "multiplayer_drop_quorum",
                                     "taking over the drop of slot %d: flags=0x%02x present=0x%02x self=%d",
                                     x, all_flags[x], present, self);
        // Native path: sets the own bit, sends DropFlag 0x1d; the consensus below then completes.
        using Timeout = void(__thiscall*)(std::uintptr_t, std::uintptr_t);
        reinterpret_cast<Timeout>(image_base + on_player_timed_out_rva)(image_base + drop_control_rva, player);
    }
}
}

int chosen_option(std::span<const Decision> decisions) {
    const Decision* best = nullptr;
    for (const auto& d : decisions) {
        if (d.option < 0) continue;
        if (!best || (best->observer && !d.observer) || (best->observer == d.observer && d.slot < best->slot)) best = &d;
    }
    return best ? best->option : -1;
}

bool quorum_reached(const QuorumInput& in) {
    if (in.self < 0 || in.self > 7 || in.target < 0 || in.target > 7) return false;
    if (!(in.present_players & (1u << in.self))) return false;      // observers do not decide drops
    const auto target_flags = in.flags[in.target];
    unsigned total = 0, flagged = 0;
    for (int s = 0; s < 8; ++s) {
        if (s == in.target || !(in.present_players & (1u << s))) continue;
        ++total;
        if (s == in.self || !(target_flags & (1u << s))) continue;
        // Mutual flags: the reporter s and the target lost only each other. Take over the higher slot.
        if ((in.flags[s] & (1u << in.target)) && in.target < s) return false;
        ++flagged;
    }
    return total > 0 && flagged > 0 && flagged * 2 >= total;
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Agree on player drops"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported drop control build"};
}

std::vector<HookRequest> decision_hooks(const BuildIdentity&) {
    return decision_hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
std::vector<HookRequest> quorum_hooks(const BuildIdentity&) {
    return quorum_hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> decision_hooks_at(std::uintptr_t base) {
    image_base = base;
    received_count = 0;
    decision_log.reset();
    return {
        // NetDaemon::process, case 0x0e: push esi ; call DropControl::process_drop_decision
        {"drop_decision_record", 0x551131, {0x56, 0xe8, 0x49, 0x7c, 0x00, 0x00}, HookKind::mid_hook,
         reinterpret_cast<void*>(record_decision)},
        // process_need_syncs after the second SyncPoint: mov ecx,[player_drops.count]
        // The operand is player_drops.count (VA 0xeae41c), relocated with the EXE.
        {"drop_decision_apply", 0x559cf7, exe_operand::with_address({0x8b, 0x0d, 0, 0, 0, 0}, 2, base, 0xeae41c), HookKind::mid_hook,
         reinterpret_cast<void*>(apply_decision)},
        // process_need_syncs after the need_sync loop: xor esi,esi ; test ecx,ecx ; jle
        {"drop_decision_end_round", 0x559d87, {0x33, 0xf6, 0x85, 0xc9, 0x0f, 0x8e, 0x95, 0x00, 0x00, 0x00},
         HookKind::mid_hook, reinterpret_cast<void*>(end_round)},
    };
}

std::vector<HookRequest> quorum_hooks_at(std::uintptr_t base) {
    image_base = base;
    first_foreign_flag = {};
    quorum_log.reset();
    // process_time_outs before check_vote_time_out; also pumped during the drop dialog and SyncPoints.
    return {{"drop_quorum_check", 0x559ea8, {0xe8, 0x73, 0xeb, 0xff, 0xff}, HookKind::mid_hook,
             reinterpret_cast<void*>(check_quorum)}};
}
}
