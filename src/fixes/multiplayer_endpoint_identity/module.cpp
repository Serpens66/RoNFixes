#include "module.hpp"
#include "core/platform.hpp"
namespace rf::multiplayer_endpoint_identity {
namespace {
std::uintptr_t remove_current,missing_key,string_destructor,epilog;
void __cdecl report_stale() noexcept {
    runtime_event("mp_stale_endpoint_destroy: preserved replacement endpoint; obsolete departure ignored");
}
__declspec(naked) void remove_matching_endpoint() {
    __asm {
        mov esi,[eax+4]
        test esi,esi
        jz missing
        mov eax,[ebp-14h]
        mov eax,[eax+8]
        cmp [esi+20h],eax
        jne stale
        jmp dword ptr [remove_current]
    missing:
        // Preserve native behavior for an absent key; this fix only protects replacements.
        jmp dword ptr [missing_key]
    stale:
        // Only the lookup string exists here. No table mutation has happened yet.
        lea ecx,[ebp-40h]
        call dword ptr [string_destructor]
        pushad
        call report_stale
        popad
        jmp dword ptr [epilog]
    }
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    remove_current=base+0x27eb1; missing_key=base+0x27f41;
    string_destructor=base+0x23c0; epilog=base+0x28017;
    return {{"destroy_only_current_endpoint",0x27ea6,{0x8b,0x70,0x04,0x85,0xf6},
        HookKind::inline_hook,reinterpret_cast<void*>(remove_matching_endpoint)}};
}
}
