#include "module.hpp"
#include <cstring>
namespace rf::multiplayer_departure_identity {
namespace {
std::uintptr_t destroy_player, continuation;
template<class T> T read(const void* object, unsigned offset) noexcept {
    T value;
    std::memcpy(&value, static_cast<const unsigned char*>(object)+offset, sizeof value);
    return value;
}
const void* text(const void* id) noexcept {
    return read<unsigned>(id,20)<8 ? id : read<const void*>(id,0);
}
void* __cdecl find_sender(const void* sys, const void* sender) noexcept {
    const auto count=read<unsigned>(sys,4), length=read<unsigned>(sender,16);
    if(count>8 || !length) return nullptr;
    // Borrow the handler-owned ID; native by-value lookup would free its argument.
    const auto data=text(sender);
    for(unsigned i=0;i<count;++i) {
        auto player=read<unsigned char*>(sys,8+4*i);
        if(!player || read<unsigned>(player,0x3c)!=length) continue;
        if(std::memcmp(text(player+0x2c),data,static_cast<std::size_t>(length)*2)==0)
            return player;
    }
    return nullptr;
}
__declspec(naked) void received_departure() {
    __asm {
        lea eax,[ebp+8]
        push eax
        push esi
        call find_sender
        add esp,8
        // Resolve after logging, directly before native removal. No cached EBX pointer.
        push 1
        push eax
        mov ecx,esi
        call dword ptr [destroy_player]
        jmp dword ptr [continuation]
    }
}
}
bool supported(const BuildIdentity& identity) {
    return identity.machine==IMAGE_FILE_MACHINE_I386
        && identity.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"
        && identity.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7" && identity.age==1;
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    destroy_player=base+0x18a90; continuation=base+0x19c4c;
    return {{"received_departure_from_sender",0x19c42,
        {0x6a,0x01,0x57,0x8b,0xce,0xe8,0x04,0xed,0xff,0xff},
        HookKind::inline_hook,reinterpret_cast<void*>(received_departure)}};
}
}
