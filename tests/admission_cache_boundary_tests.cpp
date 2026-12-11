#include "fixes/multiplayer_lobby_admission/cache_boundary.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_lobby_admission/completion_boundary.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "admission_cache_fixture.hpp"
using namespace rf::multiplayer_lobby_admission;
unsigned cache_calls,callback_calls,mode,expected_chat;void* expected_manager;int observed;bool bad;
void check(bool value){if(!value)throw std::runtime_error("cache boundary assertion");}
void __fastcall cache(void* manager,void*,std::uintptr_t handle,unsigned chat){
 ++cache_calls;if(manager!=expected_manager || handle!=0x12345 || chat!=expected_chat)bad=true;
 if(mode==1)throw 719;
}
void __fastcall callback(void*,void*,int* result){++callback_calls;observed=*result;if(mode==4)throw 720;}
unsigned recovery_mode,recovery_calls;void* expected_nested;std::uintptr_t expected_proxy;
bool recover(const JoinCacheFailure& request) {
 ++recovery_calls;
 check(request.nested_callback==expected_nested && request.proxy==expected_proxy && request.event.handle==0x12345 && request.dispatch_status==0);
 check(request.event.context==0x24680 && request.event.member.id && std::strcmp(request.event.member.id,"player")==0);
 if(recovery_mode==0)return false;
 int failure=static_cast<int>(0x80004005u);
 auto table=*reinterpret_cast<void***>(request.nested_callback);
 reinterpret_cast<void(__thiscall*)(void*,int*)>(table[2])(request.nested_callback,&failure);
 if(recovery_mode==2)throw 721;
 return true;
}
__declspec(naked) void cookie(){__asm {ret}}
int main() try {
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto* base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));check(base!=nullptr);
 for(const auto& s:segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 auto jump=[&](unsigned rva,void* target){base[rva]=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(base+rva+5));memcpy(base+rva+1,&rel,4);};
 jump(0xbc50,reinterpret_cast<void*>(cache));jump(0x86488,reinterpret_cast<void*>(cookie));
 FlushInstructionCache(GetCurrentProcess(),base,0xc0000);
 rf::HookManager hooks(base,0xc0000);unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){
  if(phase==1){auto requests=cache_boundary_hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("cache_boundary",requests);}
  if(phase==2)hooks.remove("cache_boundary");
  for(unsigned rva:{0x387a0u,0x389d0u})for(expected_chat=0;expected_chat<2;++expected_chat)for(mode=0;mode<5;++mode){
   void* table[3]{nullptr,nullptr,reinterpret_cast<void*>(callback)};void** target=table;auto* target_ptr=&target;
   unsigned char closure[64]{},proxy[256]{};auto* proxy_ptr=proxy;
   memcpy(closure+8,&proxy_ptr,4);memcpy(closure+0x34,&target_ptr,4);closure[0x38]=static_cast<unsigned char>(expected_chat);
   unsigned event[6]{};event[1]=mode==2?unsigned(-17):0;event[rva==0x387a0?5:3]=0x12345;void* event_ptr=event;
   int result=mode==3?-18:0,caught=0;cache_calls=callback_calls=0;bad=false;observed=123;
   expected_manager=proxy+0x88;CacheBoundary boundary(reinterpret_cast<std::uintptr_t>(expected_manager),0x12345,expected_chat);
   try {reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(base+rva)(closure,&event_ptr,&result);}catch(int value){caught=value;}
   check(!bad && caught==(mode==1?719:mode==4?720:0));
   check(cache_calls==unsigned(mode<2 || mode==4) && callback_calls==unsigned(mode!=1));
   if(mode!=1)check(observed==(mode==2?-17:result));
   auto state=CacheBoundary::State::none;
   if(phase==1 && (mode<2 || mode==4))state=mode==1?CacheBoundary::State::failed:CacheBoundary::State::returned;
   check(boundary.state()==state);++cases;
  }
 }
 // Compose the actual outer Join entry and exact cache call-site adapters.
 hooks.install("cache_boundary",cache_boundary_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("completion_boundary",completion_boundary_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 set_join_cache_failure_handler(recover);unsigned recovery_cases=0;
 for(expected_chat=0;expected_chat<2;++expected_chat)for(mode=0;mode<5;++mode)for(recovery_mode=0;recovery_mode<3;++recovery_mode) {
  void* table[3]{nullptr,nullptr,reinterpret_cast<void*>(callback)};void** target=table;auto* target_ptr=&target;
  unsigned char closure[64]{},proxy[256]{};auto* proxy_ptr=proxy;
  memcpy(closure+8,&proxy_ptr,4);memcpy(closure+0x34,&target_ptr,4);closure[0x38]=static_cast<unsigned char>(expected_chat);
  JoinCompletionEvent event{1,mode==2?-17:0,{"player","type"},0x24680,0x12345};auto* event_ptr=&event;
  int result=mode==3?-18:0,caught=0;cache_calls=callback_calls=recovery_calls=0;bad=false;observed=123;
  expected_manager=proxy+0x88;expected_nested=target_ptr;expected_proxy=reinterpret_cast<std::uintptr_t>(proxy);
  try {reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(base+0x387a0)(closure,&event_ptr,&result);}catch(int value){caught=value;}
  const bool eligible=expected_chat==0 && mode==1;
  check(recovery_calls==unsigned(eligible));
  const int expected_throw=mode==4?720:mode!=1?0:!eligible || recovery_mode==0?719:recovery_mode==1?0:721;
  check(!bad && caught==expected_throw);
  check(cache_calls==unsigned(mode<2 || mode==4));
  check(callback_calls==unsigned(mode!=1 || (eligible && recovery_mode!=0)));
  if(mode!=1)check(observed==(mode==2?-17:result));
  else if(eligible && recovery_mode!=0)check(observed==static_cast<int>(0x80004005u));
  ++recovery_cases;
 }
 set_join_cache_failure_handler(nullptr);
 hooks.remove("completion_boundary");hooks.remove("cache_boundary");
 std::cout<<"PASS "<<recovery_cases<<" composed original Join completion cases: cache-only recovery, decline/accept/throw, chat bypass and upper callback exception exclusion. Recovery handler controlled; no SDK cleanup.\n";
 VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" original Create/Join completion cases before/with/after cache hook: cache failure distinguished from callback failure; status and exceptions preserved. No SDK/game.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
