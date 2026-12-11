#include "core/module.hpp"
namespace rf::multiplayer_member_batch {
namespace {
std::uintptr_t get_member,add_member,destroy_member,continuation;
// Entered by a jump inside the original frame. Keep its locals and EH ownership states.
__declspec(naked) void process_members() {
    __asm {
        cmp dword ptr [esi+1ch],0
        jbe finished
        push ebx
        mov ebx,[esi+20h]
        push dword ptr [esi+1ch]
    next_member:
        push ebx
        mov ecx,[ebp-98h]
        lea eax,[ebp-1c8h]
        push dword ptr [esi+4]
        push eax
        call dword ptr [get_member]
        push eax
        mov ecx,edi
        mov byte ptr [ebp-4],2
        call dword ptr [add_member]
        lea ecx,[ebp-1c8h]
        mov byte ptr [ebp-4],1
        call dword ptr [destroy_member]
        add ebx,14h
        dec dword ptr [esp]
        jnz next_member
        add esp,4
        pop ebx
    finished:
        jmp dword ptr [continuation]
    }
}
}
// Runtime checks the exact EXE and proxy identities before preparing these module-relative hooks.
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    get_member=base+0xd450; add_member=base+0x5050;
    destroy_member=base+0x6110; continuation=base+0xea8e;
    return {{"all_members_before_settings",0xea55,{0x83,0x7e,0x1c,0x0,0x76,0x33,0xff,0x76,0x20,0x8b,0x8d,0x68,0xff,0xff,0xff,0x8d,0x85,0x38,0xfe,0xff,0xff,0xff,0x76,0x4,0x50,0xe8,0xdd,0xe9,0xff,0xff,0x50,0x8b,0xcf,0xc6,0x45,0xfc,0x2,0xe8,0xd1,0x65,0xff,0xff,0x8d,0x8d,0x38,0xfe,0xff,0xff,0xc6,0x45,0xfc,0x1,0xe8,0x82,0x76,0xff,0xff},HookKind::inline_hook,reinterpret_cast<void*>(process_members)}};
}
}
