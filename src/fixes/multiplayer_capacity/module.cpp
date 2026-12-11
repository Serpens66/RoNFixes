#include "module.hpp"
#include "core/platform.hpp"
namespace rf::multiplayer_capacity {
namespace {
std::uintptr_t allocate_player,cleanup;
void __cdecl report_rejection() noexcept {
    runtime_event("mp_capacity_rejected: native roster count outside [0,7]; player not allocated; session recovery not implied");
}
// Duplicate detection has finished; its temporary ID is already released.
// Refuse before allocation so the existing cleanup owns every remaining local.
__declspec(naked) void admit_player() {
    __asm {
        push eax
        mov eax,[ebp-2ch]
        cmp dword ptr [eax+4],8
        pop eax
        jae full
        push 0b0h
        jmp dword ptr [allocate_player]
    full:
        pushfd
        pushad
        call report_rejection
        popad
        popfd
        jmp dword ptr [cleanup]
    }
}
}
bool supported(const BuildIdentity& identity) {
    return identity.machine==IMAGE_FILE_MACHINE_I386
        && identity.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"
        && identity.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7" && identity.age==1;
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    allocate_player=base+0x18e76;
    cleanup=base+0x192d6;
    return {{"capacity_before_player_allocation",0x18e71,{0x68,0xb0,0,0,0},
        HookKind::inline_hook,reinterpret_cast<void*>(admit_player)}};
}
}
