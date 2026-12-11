#include "module.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_log_capacity {
namespace {
std::uintptr_t resume;
__declspec(naked) void bounded_count() {
    // The original memset leaves element511 zero, even when legacy formatting fills its limit.
    __asm { push 1ffh }
    __asm { jmp dword ptr [resume] }
}
}
bool supported(const BuildIdentity& id) {
    return id.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60" &&
        id.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7" && id.age==1 && id.machine==0x14c;
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    const unsigned char clear[]{0x68,0x00,0x04,0x00,0x00,0x8d,0x85,0xe0,0xfb,0xff,0xff,0x6a,0x00,0x50};
    const unsigned char next[]{0x50,0xe8,0xb1,0x5a,0xfe,0xff};
    if(!base || (resume && resume!=base+0x1bb79) ||
       std::memcmp(reinterpret_cast<void*>(base+0x1bb4f),clear,sizeof clear) ||
       std::memcmp(reinterpret_cast<void*>(base+0x1bb79),next,sizeof next))
        throw std::runtime_error("Log formatter buffer contract differs");
    resume=base+0x1bb79;
    return {{"bounded_log_formatter",0x1bb74,{0x68,0x00,0x04,0x00,0x00},HookKind::inline_hook,reinterpret_cast<void*>(bounded_count)}};
}
}
