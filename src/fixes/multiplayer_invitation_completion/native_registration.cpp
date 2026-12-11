#include "native_registration.hpp"
#include <windows.h>
#include <intrin.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_invitation_completion {
namespace {
std::uintptr_t moduleBase{};RegistrationObserver* target{};
struct Environment {
 alignas(16) unsigned char floating[512];DWORD error=GetLastError();
 Environment(){_fxsave(floating);}~Environment(){SetLastError(error);_fxrstor(floating);}
};
template<class T>T field(std::uintptr_t p,unsigned offset){T v;std::memcpy(&v,reinterpret_cast<const void*>(p+offset),sizeof(v));return v;}
bool identify(std::uintptr_t token,std::uintptr_t dispatcher,Registration& result){
 if(!token||field<unsigned char>(token,0x28)!=4)return false;
 const auto outer=field<std::uintptr_t>(token,0x24);
 if(!outer||field<std::uintptr_t>(outer,0)!=moduleBase+0x9c71c||field<unsigned char>(outer,0x38)!=0)return false;
 const auto inner=field<std::uintptr_t>(outer,0x34);
 // Use the actual copied callable pointer; inline-storage placement is not assumed.
 if(!inner||field<std::uintptr_t>(inner,0)!=moduleBase+0x9c5e8)return false;
 const auto proxy=field<std::uintptr_t>(outer,8);
 if(!proxy||field<std::uintptr_t>(inner,4)!=proxy)return false;
 if(dispatcher!=proxy+0x30)return false;
 result={proxy,token,field<std::uintptr_t>(proxy,0x46c)};
 return true;
}
void registered(safetyhook::Context& c){
 observe_registration(field<std::uintptr_t>(c.ebp-0x530,0),c.eax);
}
void rejected(safetyhook::Context& c){
 Environment keep;Registration value{};
 const auto token=field<std::uintptr_t>(c.ebp-0x510,0);
 // ESI is the immediate negative SDK return; Context is still in the list.
 if(identify(token,field<std::uintptr_t>(c.ebp-0x530,0),value))
  target->rejected(value,static_cast<std::int32_t>(c.esi));
}
}
void observe_registration(std::uintptr_t dispatcher,std::uintptr_t token) noexcept{
 Environment keep;Registration value{};
 if(target&&identify(token,dispatcher,value))target->registered(value);
}
std::vector<HookRequest> registration_hooks_at(std::uintptr_t base,RegistrationObserver* observer,bool own_registration){
 if(!base||!observer)throw std::invalid_argument("missing invitation registration environment");
 if(moduleBase&&(moduleBase!=base||target!=observer))throw std::logic_error("invitation registration already bound");
 moduleBase=base;target=observer;
 std::vector<HookRequest> hooks{{"invitation_registration",0x34ba3,{0x89,0x85,0xf0,0xfa,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(registered)},
         {"invitation_rejected",0x357be,{0xff,0xb5,0xf0,0xfa,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(rejected)}};
 if(!own_registration)hooks.erase(hooks.begin());
 return hooks;
}
}
