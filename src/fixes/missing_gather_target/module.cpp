#include "module.hpp"
#include "../multiplayer_event_log.hpp"

// Group::action_gather (EE 2024 EXE, RVA 0x300b90) loads the target from the owner's object list and
// reads its position and building type without checking either pointer. The order can arrive after the
// target slot was emptied. Skipping exactly those orders keeps every other gather order native.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::missing_gather_target {
namespace {
using Gather = int (__fastcall*)(unsigned char*, void*, int, int);
Gather original{};
std::uintptr_t image_base;
multiplayer_event_log::Budget gather_log{16};

bool usable(const unsigned char* group, int id) {
    const auto* objects = *reinterpret_cast<const unsigned char* const*>(image_base + 0x80618c);
    const auto* list = *reinterpret_cast<const unsigned char* const* const*>(objects + group[0x4a] * 0x1c + 0x14);
    if (!list || id < 0) return false;
    const auto* target = list[id];
    if (!target) return false;
    // Only targets with the plain ObjectData::is slot use the type pointer directly.
    const auto* table = *reinterpret_cast<const std::uintptr_t* const*>(target);
    return table[0xb8 / 4] != image_base + 0x253790 || *reinterpret_cast<void* const*>(target + 0x18);
}

int __fastcall action_gather(unsigned char* group, void* edx, int id, int queue) {
    if (usable(group, id)) return original(group, edx, id, queue);
    multiplayer_event_log::write(gather_log, "missing_gather_target", "skipped an order to missing object %d of player %d", id, group[0x4a]);
    return 0;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Skip gather orders whose target is gone"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    gather_log.reset();
    return {{"gather_target", 0x300b90, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x14, 0x0a, 0x00, 0x00}, HookKind::inline_hook,
             reinterpret_cast<void*>(action_gather), reinterpret_cast<void**>(&original)}};
}
}
