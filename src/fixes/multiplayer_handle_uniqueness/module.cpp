#include "module.hpp"
#include "retry.hpp"
#include <windows.h>
#include <intrin.h>
namespace rf::multiplayer_handle_uniqueness {
namespace {
std::uintptr_t module_base;
void* originals[5]{};
constexpr std::uintptr_t return_sites[]{0x3e04d,0x3ea4d,0x3f5d6,0x40216,0x40476};
template<unsigned I> long __fastcall producer4(void* self,void*,void* a,void* b,void* context,std::uintptr_t* output){
 auto manager=*reinterpret_cast<std::uintptr_t*>(static_cast<unsigned char*>(self)+0x10);
 return retry_collision(manager,module_base+return_sites[I],[&]{return reinterpret_cast<long(__thiscall*)(void*,void*,void*,void*,std::uintptr_t*)>(originals[I])(self,a,b,context,output);});
}
template<unsigned I> long __fastcall producer5(void* self,void*,void* a,void* b,void* c,void* context,std::uintptr_t* output){
 auto manager=*reinterpret_cast<std::uintptr_t*>(static_cast<unsigned char*>(self)+0x10);
 return retry_collision(manager,module_base+return_sites[I],[&]{return reinterpret_cast<long(__thiscall*)(void*,void*,void*,void*,void*,std::uintptr_t*)>(originals[I])(self,a,b,c,context,output);});
}
void guard_registration(safetyhook::Context& ctx){
 alignas(16) unsigned char floating[512];_fxsave(floating);auto error=GetLastError();
 auto manager=*reinterpret_cast<std::uintptr_t*>(ctx.ebp-0x20);
 auto handle=*reinterpret_cast<std::uintptr_t*>(ctx.ebp-0x28);
 auto find=reinterpret_cast<void*(__thiscall*)(void*,std::uintptr_t)>(module_base+0x4be10);
 if(find(reinterpret_cast<void*>(manager),handle)){
  // EnterCriticalSection already ran. Reject before allocation/ownership publication.
  // Match the original unlock-and-return path, including its EH guard state.
  *reinterpret_cast<std::int32_t*>(ctx.ebp-4)=-1;
  LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(manager+0x14));
  CollisionAttempt::rejected(manager,*reinterpret_cast<std::uintptr_t*>(ctx.ebp+4));
  ctx.eax=duplicate_status;
  ctx.eip=module_base+0x38c89;
 }
 SetLastError(error);_fxrstor(floating);
}
}
bool supported(const BuildIdentity& id){return id.machine==0x14c&&id.age==1&&id.guid=="adb1a626-007f-4f2f-9970-b98f736401d8"&&id.sha256=="3a6e7a0fadce8c9ddb5da8a571de4c58fb9f040faf6a5f68c9962d93e4c4fad8";}
std::vector<HookRequest> hooks_at(std::uintptr_t base){
 module_base=base;
 return {{"unique_lobby_registration",0x38ac8,{0xc7,0x45,0xec,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(guard_registration)}};
}
std::vector<HookRequest> producer_hooks_at(std::uintptr_t base){
 module_base=base;
 const std::uint32_t rvas[]{0x3df30,0x3e930,0x3f4b0,0x400f0,0x40350};
 void* targets[]{reinterpret_cast<void*>(producer4<0>),reinterpret_cast<void*>(producer4<1>),reinterpret_cast<void*>(producer5<2>),reinterpret_cast<void*>(producer5<3>),reinterpret_cast<void*>(producer5<4>)};
 std::vector<HookRequest> result;
 for(unsigned i=0;i<5;++i)result.push_back({"lobby_collision_retry_"+std::to_string(i),rvas[i],{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,targets[i],&originals[i]});
 return result;
}

}
