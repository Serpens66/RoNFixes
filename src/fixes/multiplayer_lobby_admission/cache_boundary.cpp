#include "cache_boundary.hpp"
namespace rf::multiplayer_lobby_admission {
thread_local CacheBoundary* CacheBoundary::top_{};
void CacheBoundary::dispatch(Refresh refresh,void* manager,std::uintptr_t handle,unsigned chat) {
    auto* scope=top_;
    const bool match=scope && scope->manager_==reinterpret_cast<std::uintptr_t>(manager) && scope->handle_==handle && scope->chat_==chat;
    const bool first=match && scope->state_==State::none;
    if(match)scope->state_=first?State::entered:State::ambiguous;
    try {
        refresh(manager,handle,chat);
        if(first && scope->state_==State::entered)scope->state_=State::returned;
    }catch(...) {
        if(first && scope->state_==State::entered)scope->state_=State::failed;
        throw;
    }
}
namespace {
CacheBoundary::Refresh refresh;
std::uintptr_t join_return,create_return;
void __fastcall invoke(void* manager,void*,std::uintptr_t handle,unsigned chat){CacheBoundary::dispatch(refresh,manager,handle,chat);}
__declspec(naked) void join_entry(){__asm {
 push dword ptr[join_return]
 jmp invoke
}}
__declspec(naked) void create_entry(){__asm {
 push dword ptr[create_return]
 jmp invoke
}}
}
std::vector<HookRequest> cache_boundary_hooks_at(std::uintptr_t base){
    refresh=reinterpret_cast<CacheBoundary::Refresh>(base+0xbc50);
    join_return=base+0x387ee;create_return=base+0x38a1e;
    return {
      {"admission_join_cache",0x387e9,{0xe8,0x62,0x34,0xfd,0xff},HookKind::inline_hook,reinterpret_cast<void*>(join_entry)},
      {"admission_create_cache",0x38a19,{0xe8,0x32,0x32,0xfd,0xff},HookKind::inline_hook,reinterpret_cast<void*>(create_entry)}
    };
}
}
