#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>
#include <utility>

// UnitData::needs_transport (EE 2024 EXE, RVA 0x209920) reads the terrain word of both cells without
// checking them against the map. Orders and searches near the border can pass coordinates outside it.
// The clamp only changes calls whose native read was out of range.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
//
// GroupData::get_loc (RVA 0x30E030) can also place a group outside the map: it adds the leader's distance from the last
// target to the stored target. Group orders start their path search there. PathFinder checks only the goal and reads the
// start from behind the map, so each PC may continue with a different value. The leader's own position counts then.
// Reported and first fixed by Soul in IRoN / RoN-Fix 2.5.4 (MIT), at the three group orders.
namespace rf::offmap_lookup {
namespace {
using Lookup = int (__stdcall*)(int, int, int, int);
Lookup original{};
std::uintptr_t image_base;
multiplayer_event_log::Budget lookup_log{8}, place_log{8};

int __stdcall needs_transport(int x1, int y1, int x2, int y2) {
    const auto* world = *reinterpret_cast<const unsigned char* const*>(image_base + 0x8061d0);
    const int width = *reinterpret_cast<const int*>(world + 0x18);
    const int height = *reinterpret_cast<const int*>(world + 0x1c);
    const auto outside = [&](int x, int y) { return x < 0 || y < 0 || x >= width || y >= height; };
    if (width <= 0 || height <= 0 || (!outside(x1, y1) && !outside(x2, y2))) return original(x1, y1, x2, y2);
    multiplayer_event_log::write(lookup_log, "offmap_lookup", "clamped (%d,%d) to (%d,%d) on a %dx%d map", x1, y1, x2, y2, width, height);
    const auto cx = [&](int x) { return std::clamp(x, 0, width - 1); };
    const auto cy = [&](int y) { return std::clamp(y, 0, height - 1); };
    return original(cx(x1), cy(y1), cx(x2), cy(y2));
}

using GroupPlace = int (__fastcall*)(int*, void*, int*, int*, int*);
GroupPlace original_place{};

int __fastcall group_place(int* group, void*, int* x, int* y, int* z) {
    const int result = original_place(group, nullptr, x, y, z);
    const auto* world = *reinterpret_cast<const int* const*>(image_base + 0x8061d0);
    if (result || !world || world[0] <= 0 || world[1] <= 0) return result;   // 1: no leader, no place
    constexpr int cell = 0x300;
    const int width = world[0] * cell, height = world[1] * cell;
    if (*x >= 0 && *y >= 0 && *x < width && *y < height) return result;
    multiplayer_event_log::write(place_log, "offmap_lookup", "group place (%d,%d) is outside the map of %dx%d", *x, *y, width, height);
    const int stored = std::exchange(group[6], -1);      // without a stored target the original returns the leader
    original_place(group, nullptr, x, y, z);
    group[6] = stored;
    *x = std::clamp(*x, 0, width - 1);
    *y = std::clamp(*y, 0, height - 1);
    return result;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Keep terrain lookups inside the map"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    lookup_log.reset();
    place_log.reset();
    return {{"needs_transport_bounds", 0x209920, {0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08, 0x8b, 0x45, 0x14}, HookKind::inline_hook,
             reinterpret_cast<void*>(needs_transport), reinterpret_cast<void**>(&original)},
            {"group_place_bounds", 0x30e030, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08}, HookKind::inline_hook,
             reinterpret_cast<void*>(group_place), reinterpret_cast<void**>(&original_place)}};
}
}
