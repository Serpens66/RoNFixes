#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>
#include <array>
#include <cstring>

// A dropped player has to leave the match at the same turn on every PC (EE 2024 EXE).
// DropControl::process_need_syncs brings the player's last packages in line on all PCs and notes the number of the
// last one, which counts turns. DropControl::process_drops then compares it with Game::frame, which counts frames.
// The drop is therefore due at once, at each PC's own next turn. PCs at different turns run a different number of
// the player's packages and go out of sync.
//
// The drop now happens at "last package + 3" on every PC. Until then the entry only stays hidden from process_drops
// with the game's own "not known yet" number, so the turn loop still runs waiting packages and skips missing ones.
// Three turns are needed because a PC can lose the player inside process_need_syncs and then votes one turn later.
// If the player resigned or was defeated in turn R before the last package, the PCs stopped taking packages at
// different numbers, so R counts instead. Packages the player still sends after being lost are not taken.
// Found, explained and first fixed by Soul (soul-builds) in IRoN / RoN-Fix (MIT, dropturn.c); this follows that rule.
namespace rf::multiplayer_drop_turn {
namespace {
constexpr std::uint32_t game_pointer_rva = 0x8061ec;    // GameAccess::game
constexpr std::uint32_t turn_rva = 0xa8ff84;            // command_manager.local_package_stamp
constexpr std::uint32_t fifos_rva = 0xa901a0;           // command_manager.package_fifos
constexpr std::uint32_t need_syncs_rva = 0xaae3e4;      // DropControl arrays: count, data at +0xc
constexpr std::uint32_t pendings_rva = 0xaae400;
constexpr std::uint32_t drops_rva = 0xaae41c;
constexpr std::uint32_t slot_stride = 0x8c, slot_flags = 0x74, slot_net_player = 0xc0;
constexpr std::uint32_t fifo_stride = 0x29f0, package_stride = 0x218;
constexpr int fifo_packages = 20;
constexpr int unknown_number = 0xfffffff;               // process_drop_decision's value before the packages are in line
constexpr int turns_after = 3;
constexpr unsigned out_of_match = 0xd0;                 // resigned 0x40, left 0x10, defeated 0x80
constexpr unsigned takes_packages_mask = 0x1d9;         // the turn loop runs the slot's packages if only bit 0 is set

struct Drop { int slot, number, option; };
struct Fifo { int front, next, length, unread; };
struct Package { int stamp, slot, valid; };

std::uintptr_t image_base;
using ProcessDrops = void (__fastcall*)(void*, void*);
ProcessDrops original{};
int last_turn;
std::array<int, 8> out_since{};                         // turn at whose head the slot was first seen out of the match
unsigned announced, gone, refused;
multiplayer_event_log::Budget turn_log{32};

template<class T> T& at(std::uint32_t rva) { return *reinterpret_cast<T*>(image_base + rva); }
template<class T> T& field(std::uintptr_t object, std::uint32_t offset) { return *reinterpret_cast<T*>(object + offset); }

bool contains(std::uint32_t list_rva, int slot) {
    const int count = at<int>(list_rva);
    const auto* slots = at<const int*>(list_rva + 0xc);
    return slots && count > 0 && std::find(slots, slots + count, slot) != slots + count;
}

void reset() {
    last_turn = 0;
    out_since = {};
    announced = gone = refused = 0;
}

// Whether the drop is due at the head of this turn. Raises last to the newest package in the queue.
bool due(int slot, int& last, int turn, bool runs) {
    const auto queue = image_base + fifos_rva + fifo_stride * static_cast<std::uint32_t>(slot);
    const auto& fifo = field<const Fifo>(queue, 0);
    const auto package = [&](int index) -> const Package& {
        return field<const Package>(queue, 0x10 + package_stride * static_cast<std::uint32_t>(index));
    };
    if (fifo.front < 0 || fifo.front >= fifo_packages || fifo.next < 0 || fifo.next >= fifo_packages ||
        fifo.length < 0 || fifo.length > fifo_packages || fifo.unread < 0 || fifo.unread > fifo_packages) return true;
    for (int i = 0; i < fifo.length; ++i) last = std::max(last, package((fifo.front + i) % fifo_packages).stamp);
    if (last - turn > fifo_packages) return true;       // impossible number: never wait for it
    if (!runs || !fifo.unread) return turn >= last + turns_after;
    // The loop runs this package now. A package of another turn would end the match, so drop at once like the original.
    const auto& next = package(fifo.next);
    return !next.valid || next.stamp != turn;
}

void __fastcall process_drops(void* self, void*) {
    const auto game = at<std::uintptr_t>(game_pointer_rva);
    if (!game) return original(self, nullptr);
    const int turn = at<int>(turn_rva);
    if (turn < last_turn) reset();                      // a new match or a reloaded state
    last_turn = turn;
    const auto flags = [&](int slot) { return static_cast<unsigned>(field<std::uint16_t>(game, slot_stride * static_cast<std::uint32_t>(slot) + slot_flags)); };
    for (int slot = 0; slot < 8; ++slot)
        if (!out_since[slot] && (flags(slot) & out_of_match)) out_since[slot] = turn;

    std::array<int, 8> number{}, target{};
    unsigned held = 0, released = 0;
    const int count = at<int>(drops_rva);
    auto* drops = at<Drop*>(drops_rva + 0xc);
    for (int i = 0; drops && i < count; ++i) {
        auto& drop = drops[i];
        if (drop.slot < 0 || drop.slot > 7) continue;
        const unsigned bit = 1u << drop.slot;
        if ((held | released) & bit) {                  // further entries of a slot follow its first one
            if (held & bit) drop.number = unknown_number;
            continue;
        }
        // The original never notes the number of a player lost during the exchange of another one's packages.
        const bool missed = drop.number == unknown_number;
        if (missed && contains(need_syncs_rva, drop.slot)) continue;
        int last = missed ? 0 : drop.number;
        bool now = due(drop.slot, last, turn, (flags(drop.slot) & takes_packages_mask) == 1);
        target[drop.slot] = last + turns_after;
        if (const int out = out_since[drop.slot] - 1; out >= 0 && out <= last) {
            // Nobody waits for this player any more, so nothing guarantees that all PCs already list the drop.
            if (missed) continue;
            target[drop.slot] = out + turns_after;
            now = turn >= target[drop.slot];
        }
        number[drop.slot] = drop.number;
        if (now) {
            if (missed) drop.number = last;
            released |= bit;
            continue;
        }
        drop.number = unknown_number;
        held |= bit;
        if (!(announced & bit))
            multiplayer_event_log::write(turn_log, "multiplayer_drop_turn", "slot %d leaves at turn %d; this PC is at turn %d",
                                         drop.slot, target[drop.slot], turn);
        announced |= bit;
    }
    original(self, nullptr);
    if (!(held | released)) return;
    drops = at<Drop*>(drops_rva + 0xc);                 // executed entries are gone and the rest has moved up
    for (int i = 0; drops && i < at<int>(drops_rva); ++i) {
        if (drops[i].slot < 0 || drops[i].slot > 7) continue;
        const unsigned bit = 1u << drops[i].slot;
        if (held & bit) drops[i].number = number[drops[i].slot];
        released &= ~bit;
    }
    for (int slot = 0; slot < 8; ++slot)
        if (released & (1u << slot))
            multiplayer_event_log::write(turn_log, "multiplayer_drop_turn", "slot %d left at turn %d, planned turn %d", slot, turn, target[slot]);
    announced &= ~released;
    gone |= released;
}

void refuse_late_package(safetyhook::Context& context) {
    // ESI: command package message with the player slot at +5, already checked for >= 0. EAX: sending NetPlayer.
    const auto game = at<std::uintptr_t>(game_pointer_rva);
    const int slot = *reinterpret_cast<const signed char*>(context.esi + 5);
    if (!game || slot < 0 || slot > 7) return;
    // A connected sender passes on its own package or resends one of the lost player: both count.
    for (std::uint32_t i = 0; i < 8; ++i)
        if (field<std::uintptr_t>(game, slot_stride * i + slot_net_player) == context.eax) return;
    const unsigned bit = 1u << slot;
    bool lost = (gone & bit) || contains(pendings_rva, slot);
    const auto* drops = at<const Drop*>(drops_rva + 0xc);
    for (int i = 0; !lost && drops && i < at<int>(drops_rva); ++i) lost = drops[i].slot == slot;
    if (!lost) return;
    if (!(refused & bit)) multiplayer_event_log::write(turn_log, "multiplayer_drop_turn", "ignoring late packages of slot %d", slot);
    refused |= bit;
    context.eip = image_base + 0x5510fd;                // native end of a handled message
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Drop a player at the same turn on every PC"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    reset();
    turn_log.reset();
    return {
        {"drop_turn_process", 0x5598b0, {0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00}, HookKind::inline_hook,
         reinterpret_cast<void*>(process_drops), reinterpret_cast<void**>(&original)},
        // NetDaemon::process, case 7: push ecx ; push esi ; call process_command_package_data
        {"drop_turn_late_package", 0x55110a, {0x51, 0x56, 0xe8, 0xbf, 0xeb, 0xfe, 0xff}, HookKind::mid_hook,
         reinterpret_cast<void*>(refuse_late_package)},
    };
}
}
