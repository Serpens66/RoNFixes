#include "module.hpp"
#include "../multiplayer_event_log.hpp"

// When the process exits during a recording, static destructors run in reverse order: TheModManager
// clears TheModCategories before record_game closes its file. RecordGame::finalize then asks
// ModCategories::getRelativeDirectory for a folder through a null table. Return the native blank name.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::recording_shutdown {
namespace {
std::uintptr_t image_base;
multiplayer_event_log::Budget shutdown_log{4};

void check_table(safetyhook::Context& context) {
    if (context.edi) return;
    context.eip = image_base + 0x649203;   // native result for an unknown category
    multiplayer_event_log::write(shutdown_log, "recording_shutdown", "mod categories already released; used a blank folder");
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Close a recording after the mod manager is gone"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    shutdown_log.reset();
    return {{"mod_category_table", 0x6491fe, {0x83, 0xfe, 0x0c, 0x7c, 0x18}, HookKind::mid_hook,
             reinterpret_cast<void*>(check_table)}};
}
}
