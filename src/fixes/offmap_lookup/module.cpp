#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>

// UnitData::needs_transport (EE 2024 EXE, RVA 0x209920) reads the terrain word of both cells without
// checking them against the map. Orders and searches near the border can pass coordinates outside it.
// The clamp only changes calls whose native read was out of range.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::offmap_lookup {
namespace {
using Lookup = int (__stdcall*)(int, int, int, int);
Lookup original{};
std::uintptr_t image_base;
multiplayer_event_log::Budget lookup_log{8};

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
    return {{"needs_transport_bounds", 0x209920, {0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08, 0x8b, 0x45, 0x14}, HookKind::inline_hook,
             reinterpret_cast<void*>(needs_transport), reinterpret_cast<void**>(&original)}};
}
}
