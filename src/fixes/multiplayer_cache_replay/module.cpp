#include "module.hpp"
#include <array>
#include <cstring>
namespace rf::multiplayer_cache_replay {
namespace {
struct Invocation;
thread_local Invocation* active{};
struct Invocation {
    Invocation* parent;
    void* sys;
    bool valid{true};
    explicit Invocation(void* value):parent(active),sys(value){active=this;}
    ~Invocation(){active=parent;}
    Invocation(const Invocation&)=delete;
    Invocation& operator=(const Invocation&)=delete;
};
void* originals[7]{};
std::uintptr_t receiver{},continuation{};
void* cache(void* sys) noexcept {return static_cast<unsigned char*>(sys)+0x324;}
template<class T>T read(void* p,unsigned offset) noexcept {
    T out;std::memcpy(&out,static_cast<unsigned char*>(p)+offset,sizeof out);return out;
}
void invalidate(void* object,bool is_sys) noexcept {
    for(auto invocation=active;invocation;invocation=invocation->parent)
        if((is_sys?invocation->sys:cache(invocation->sys))==object)invocation->valid=false;
}
int __fastcall disconnect(void* sys,void*,bool notify) {
    // Cancellation happens before native callbacks can publish successor state.
    invalidate(sys,true);
    return reinterpret_cast<int(__thiscall*)(void*,bool)>(originals[0])(sys,notify);
}
int __fastcall remove(void* array,void*,int index) {
    invalidate(array,false);
    return reinterpret_cast<int(__thiscall*)(void*,int)>(originals[1])(array,index);
}
template<unsigned N,bool IsSys>void __fastcall destroy(void* object,void*) {
    invalidate(object,IsSys);
    reinterpret_cast<void(__thiscall*)(void*)>(originals[N])(object);
}
int __fastcall initialize(void* array,void*) {
    invalidate(array,false);
    return reinterpret_cast<int(__thiscall*)(void*)>(originals[3])(array);
}
void* __fastcall construct(void* sys,void*) {
    invalidate(sys,true);
    return reinterpret_cast<void*(__thiscall*)(void*)>(originals[5])(sys);
}
void __cdecl replay(void* sys) {
    // A nested enable must not process the same still-owned queue head twice.
    for(auto parent=active;parent;parent=parent->parent)
        if(parent->sys==sys&&parent->valid)return;
    auto array=cache(sys);
    auto data=read<const unsigned char*>(array,0x10);
    if(read<int>(array,4)<=0||!data)return;
    std::array<unsigned char,34> packet;
    std::memcpy(packet.data(),data,packet.size());
    Invocation invocation(sys);
    reinterpret_cast<void(__thiscall*)(void*,void*)>(receiver)(sys,packet.data());
    // Preserve native exception retention: this runs only after successful return.
    // Use the trampoline so the owning removal does not invalidate itself.
    if(invocation.valid)
        reinterpret_cast<int(__thiscall*)(void*,int)>(originals[1])(array,0);
}
__declspec(naked)void replay_entry() {
    __asm {
        push esi
        call replay
        add esp,4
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
    receiver=base+0x1a8c0;continuation=base+0x159ae;
    // Publish invalidation observers and original removal before enabling replay.
    return {
        {"cache_disconnect",0x15c20,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(disconnect),&originals[0]},
        {"cache_external_remove",0x1fdd0,{0x8b,0xd1,0x8b,0x42,0x04},HookKind::inline_hook,reinterpret_cast<void*>(remove),&originals[1]},
        {"cache_close",0x1fda0,{0x56,0x8b,0xf1,0x8b,0x46,0x10},HookKind::inline_hook,reinterpret_cast<void*>(destroy<2,false>),&originals[2]},
        {"cache_init",0x20db0,{0x56,0x8b,0xf1,0x8b,0x46,0x10},HookKind::inline_hook,reinterpret_cast<void*>(initialize),&originals[3]},
        {"cache_destruct",0x1c2a0,{0x55,0x8b,0xec,0x64,0xa1,0,0,0,0},HookKind::inline_hook,reinterpret_cast<void*>(destroy<4,false>),&originals[4]},
        {"cache_sys_construct",0x14c40,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(construct),&originals[5]},
        {"cache_sys_destruct",0x152c0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(destroy<6,true>),&originals[6]},
        {"cache_replay_completion",0x15995,{0xff,0xb6,0x34,0x03,0,0,0x8b,0xce,0xe8,0x1e,0x4f,0,0,0x51,0x8d,0x8e,0x24,0x03,0,0,0xe8,0x22,0xa4,0,0},HookKind::inline_hook,reinterpret_cast<void*>(replay_entry)}
    };
}
}
