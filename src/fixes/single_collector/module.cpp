#include "module.hpp"
#include "../exe_operand.hpp"
#include "../multiplayer_event_log.hpp"

// UnitData::calc_gather (EE 2024 EXE, RVA 0x209180) enforces "one Merchant or Fishing Boat per
// resource" by counting the nation's other collectors closer than both reaches together, within two map
// cells. Two collectors on opposite sides of one resource miss each other and both earn full income.
// Count a collector as well when it works the same resource, and search far enough to find it.
// The rule, the measurements and the search radius come from IRoN / RoN-Fix (gameswitch.c, commit
// b12f111). Adapted from that code: MIT License, Copyright (c) 2026 Soul (soul-builds).
// Full license text: IRoN-LICENSE.md in this directory.
namespace rf::single_collector {
namespace {
using FindGood = int (__stdcall*)(int, int, int, int, int);
std::uintptr_t image_base;
int current_good = -1;   // resource index of the collector being checked; simulation thread only
multiplayer_event_log::Budget collector_log{16};

template<class T> T at(std::uintptr_t address) { return *reinterpret_cast<const T*>(address); }
int find_good(int x, int y, int owner) { return reinterpret_cast<FindGood>(image_base + 0x25bec0)(x, y, owner, 1, 0); }

void begin(safetyhook::Context&) { current_good = -1; }

template<int Shift> void remember_good(safetyhook::Context& context) {
    // EAX is the resource type just found, or -1. ESI/EDI still hold the native lookup's cell.
    const auto owner = at<unsigned char>(at<std::uintptr_t>(context.ebp - 8) + 9);
    current_good = static_cast<int>(context.eax) < 0 ? -1
        : find_good(static_cast<int>(context.edi) >> Shift, static_cast<int>(context.esi) >> Shift, owner);
}

bool works_current_good(std::uintptr_t unit) {
    if (current_good < 0 || !unit) return false;
    const int ring = at<short>(unit + 0x94);
    const auto cells = at<std::uintptr_t>(image_base + 0x8ae5fc);
    const auto world = at<std::uintptr_t>(image_base + 0x8061d0);
    if (ring < 0 || ring >= at<int>(image_base + 0x8be330 + 64 * 4) || !cells || !world) return false;
    const int x = static_cast<int>(at<unsigned>(unit + 0x10) ^ 0x63637u);
    const int y = static_cast<int>(at<unsigned>(unit + 0x14) ^ 0x63637u);
    if (x < 0 || y < 0) return false;
    const int cx = at<int>(cells + (x >> 6) * 4) + at<signed char>(image_base + 0x8b7e90 + ring);
    const int cy = at<int>(cells + (y >> 6) * 4) + at<signed char>(image_base + 0x8bb0e0 + ring);
    if (cx < 0 || cy < 0 || cx >= at<int>(world + 0x18) || cy >= at<int>(world + 0x1c)) return false;
    return find_good(cx >> 2, cy >> 2, at<unsigned char>(unit + 9)) == current_good;
}

void count_collector(safetyhook::Context& context) {
    const int ring = at<int>(context.ebp - 0xc);
    const bool native = ring < at<int>(image_base + 0x8be338) &&
        static_cast<int>(context.esi) < static_cast<int>(context.eax);
    const bool same = !native && works_current_good(at<std::uintptr_t>(context.ebp - 0x20));
    if (same) multiplayer_event_log::write(collector_log, "single_collector", "counted a second collector on resource %d", current_good);
    if (native || same) ++context.edx;
    context.eip = image_base + (native || same ? 0x209827 : 0x20982f);
}

void continue_search(safetyhook::Context& context) {
    const auto limit = at<int>(image_base + (current_good < 0 ? 0x8be338 : 0x8be340));
    context.eip = image_base + (static_cast<int>(context.eax) < limit ? 0x209610 : 0x209858);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Count every collector that shares a resource"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    current_good = -1;
    collector_log.reset();
    constexpr auto mid = HookKind::mid_hook;
    return {
        {"collector_begin", 0x209180, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x20}, mid, reinterpret_cast<void*>(begin)},
        {"collector_good_at_target", 0x2093b8, {0x89, 0x45, 0xe8, 0x85, 0xc0}, mid, reinterpret_cast<void*>(remember_good<0>)},
        {"collector_good_in_ring", 0x2094d1, {0x89, 0x45, 0xe8, 0x85, 0xc0}, mid, reinterpret_cast<void*>(remember_good<2>)},
        {"collector_count", 0x209822, {0x3b, 0xf0, 0x7d, 0x09, 0x42}, mid, reinterpret_cast<void*>(count_collector)},
        {"collector_radius", 0x20984c, exe_operand::with_address({0x3b, 0x05, 0, 0, 0, 0}, 2, base, 0xcbe338), mid,
         reinterpret_cast<void*>(continue_search)},
    };
}
}
