#include <windows.h>
#include "module.hpp"
namespace rf::multiplayer_cache_session_reset {
namespace {
std::uintptr_t continuation{};
__declspec(naked) void reset_cache() {
    __asm {
        // Discard the old session's values alongside native FIFO teardown.
        // Keep storage/capacity and preserve ECX, already holding the FIFO address.
        mov dword ptr [esi+328h],0
        mov dword ptr [esi+58h],0
        jmp dword ptr [continuation]
    }
}
}
bool supported(const BuildIdentity& identity) {
    return identity.machine==IMAGE_FILE_MACHINE_I386
        &&identity.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"
        &&identity.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7"&&identity.age==1;
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    continuation=base+0x15dd2;
    return {{"cache_successful_disconnect",0x15dcb,{0xc7,0x46,0x58,0,0,0,0},HookKind::inline_hook,reinterpret_cast<void*>(reset_cache)}};
}
}
