#include "module.hpp"
#include "../exe_operand.hpp"
#include "../multiplayer_event_log.hpp"

// DSSLSound::play (dssl.dll, RVA 0x171e0) stores a new playback path in the sound without telling the
// previous path. That path keeps its pointer to the sound. Once the sound is freed, reusing or closing the
// old path writes into freed memory; while it lives, the old path clears the sound's current path.
// Soul (soul-builds) found stale owners while closing the sound system in IRoN / RoN-Fix, commit b12f111
// (MIT), and clears them at exit. This change detaches the old path where the stale pointer is created.
namespace rf::sound_path_lifetime {
namespace {
multiplayer_event_log::Budget path_log{8};

void replace_path(safetyhook::Context& context) {
    // EDI: sound, +0x40 its path. EAX: the new path or null. Path +0x24: the sound it plays.
    const auto previous = *reinterpret_cast<const std::uintptr_t*>(context.edi + 0x40);
    if (!previous || previous == context.eax) return;
    auto& owner = *reinterpret_cast<std::uintptr_t*>(previous + 0x24);
    if (owner != context.edi) return;
    owner = 0;
    multiplayer_event_log::write(path_log, "sound_path_lifetime", "detached a replaced playback path");
}
}

bool supported(const BuildIdentity& identity) noexcept {
    return identity.machine == IMAGE_FILE_MACHINE_I386 &&
        identity.sha256 == "926bf537149e6e984b34b815e3cb0772c1cda7fead234c9ec5b5ee2c3d28bb91";
}

std::vector<HookRequest> requests() {
    path_log.reset();
    return {{"sound_replace_path", 0x17254, {0x8b, 0xc8, 0x89, 0x47, 0x40}, HookKind::mid_hook,
             reinterpret_cast<void*>(replace_path)}};
}

std::vector<HookRequest> loader_requests(std::uintptr_t base, void* loaded, void* closing) {
    // SoundSys::init_system stores the module; SoundSys::close_system clears its object before FreeLibrary.
    return {
        {"sound_library_loaded", 0x13fc28, exe_operand::with_address({0xa3, 0, 0, 0, 0}, 1, base, 0xe335e8), HookKind::mid_hook, loaded},
        {"sound_library_closing", 0x13fb55, exe_operand::with_address({0xc7, 0x05, 0, 0, 0, 0, 0, 0, 0, 0}, 2, base, 0xe335dc),
         HookKind::mid_hook, closing},
    };
}
}
