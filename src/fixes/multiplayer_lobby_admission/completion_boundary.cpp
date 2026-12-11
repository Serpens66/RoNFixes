#include "completion_boundary.hpp"
namespace rf::multiplayer_lobby_admission {
namespace {
void* original_join;
JoinCacheFailureHandler handler;
using Call=void(__thiscall*)(void*,const JoinCompletionEvent**,std::int32_t*);
void __fastcall joined(void* self,void*,const JoinCompletionEvent** event,std::int32_t* status) {
    auto original=reinterpret_cast<Call>(original_join);
    const auto recover=handler;
    const auto* bytes=static_cast<const unsigned char*>(self);
    // Preserve the native negative-dispatch path, which need not read event data.
    if(!recover || *status<0 || bytes[0x38] || !*event || (*event)->type!=1 || (*event)->result<0) {
        original(self,event,status);return;
    }
    const auto proxy=*reinterpret_cast<const std::uintptr_t*>(bytes+8);
    const JoinCacheFailure request{*reinterpret_cast<void*const*>(bytes+0x34),proxy,**event,*status};
    CacheBoundary boundary(proxy+0x88,request.event.handle,0);
    try {original(self,event,status);}
    catch(...) {
        // Outer ownership has not unwound to callback_lifetime yet. Never free
        // the context here; normal and exceptional dispatcher cleanup remain sole owners.
        if(boundary.state()==CacheBoundary::State::failed && recover(request))return;
        throw;
    }
}
}
void set_join_cache_failure_handler(JoinCacheFailureHandler value) noexcept {handler=value;}
std::vector<HookRequest> completion_boundary_hooks_at(std::uintptr_t) {
    return {{"admission_join_completion",0x387a0,{0x55,0x8b,0xec,0x83,0xec,0x08},
             HookKind::inline_hook,reinterpret_cast<void*>(joined),&original_join}};
}
}
