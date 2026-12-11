#pragma once
#include <cstdint>
namespace rf::multiplayer_text_codec {
// Audited EE2024 primitive only; not registered as a runtime hook.
// Caller must retain the live dispatcher and supply its own pre-submit token.
inline bool cancel_native_update_registration(std::uintptr_t base,void* dispatcher,void* token) {
    auto context=reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0x39360)(dispatcher,token);
    if(!context)return false;
    // popCallback transfers ownership, including the variant and its closure.
    const auto destroy=base+0x26510;
    __asm {
        mov eax,context
        push eax
        movsx ecx,byte ptr[eax+28h]
        inc ecx
        call destroy
        add esp,4
    }
    reinterpret_cast<void(__cdecl*)(void*,unsigned)>(base+0x864c6)(context,0x38);
    // Do not change issued revisions or pending: no request was submitted here.
    return true;
}
}
