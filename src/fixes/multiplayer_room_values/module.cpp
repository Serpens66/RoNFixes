#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <intrin.h>
#include <string_view>

// A room in the online list states its map style and other choices as row numbers (EE 2024 EXE). The list, its sorting
// and filter, and the Steam invitation use such a number as an index without comparing it with the table length. One
// room with a map this PC does not know lets everybody who sees the list read behind the table and can crash the game.
// Lobby::GetKeyValueInt now returns -1 for such a number, its own answer for a missing value. The list leaves that
// column empty. The invitation does not check for -1, so it gets row 0; its map size texts exist for every number.
// Found and first fixed by Soul (soul-builds) in IRoN / RoN-Fix (MIT, roomvalues.c).
namespace rf::multiplayer_room_values {
namespace {
struct Table { std::string_view key; std::uint32_t rva; };
constexpr Table tables[]{
    {"map_style", 0xa7fc08}, {"map_size", 0xa7fc98}, {"teamstyle", 0xa7fb18},
    {"gamerules", 0xa7fb60}, {"gamespeed", 0xa80278}, {"cannontime", 0xa800d0},
};
constexpr std::uint32_t invitation_first = 0x2aba20, invitation_last = 0x2ac0f7;   // WndSteamInvite::on_redraw
using GetValue = int (__fastcall*)(const void*, void*, const char*);
GetValue original{};
std::uintptr_t image_base;
multiplayer_event_log::Budget value_log{4};

int __fastcall get_value(const void* lobby, void*, const char* key) {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - image_base;
    const int value = original(lobby, nullptr, key);
    if (!key) return value;
    for (const auto& table : tables) {
        if (table.key != key) continue;
        const int rows = *reinterpret_cast<const int*>(image_base + table.rva + 4);
        if (value >= 0 && value < rows) return value;
        const bool invitation = caller >= invitation_first && caller < invitation_last;
        if (value != -1)
            multiplayer_event_log::write(value_log, "multiplayer_room_values", "a room states %s %d, this PC knows %d rows", key, value, rows);
        if (!invitation) return -1;
        return table.key == "map_size" ? value : 0;
    }
    return value;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Ignore unknown map and category numbers of online rooms"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    value_log.reset();
    return {{"room_value_range", 0x6471c0, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x81, 0xec, 0x14, 0x02, 0x00, 0x00},
             HookKind::inline_hook, reinterpret_cast<void*>(get_value), reinterpret_cast<void**>(&original)}};
}
}
