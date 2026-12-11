#include "fixes/multiplayer_creation_attempt/controller.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>
#include "creation_cleanup_fixture.hpp"
using namespace rf::multiplayer_creation_attempt;
RollbackController* controller;
unsigned mode,leaves,clears;const EntityKey* observed_key;std::uintptr_t observed_context;bool bad;
std::int32_t __stdcall leave(std::uintptr_t handle,const EntityKey* key,void* context) {
 ++leaves;observed_key=key;observed_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x20000026 || strcmp(key->id,"player-id") || strcmp(key->type,"title_player_account"))bad=true;
 if(mode==1) {
  if(controller->completed(observed_context,handle)!=RollbackController::Event::recorded || clears)bad=true;
 }
 if(mode==2)return static_cast<std::int32_t>(0x80004005);
 if(mode==3)throw 71;
 return 0;
}
void __fastcall clear_cache(void*,void*,std::uintptr_t handle,bool chat) {++clears;if(handle || chat)bad=true;}
void* __fastcall clear_invitation(void* self,void*,const wchar_t*,unsigned n) {if(n)bad=true;return self;}
void require(bool b) {if(!b)throw std::runtime_error("rollback controller contract");}
void __fastcall retire_during_clear(void* proxy,void*,std::uintptr_t) {
 ++clears;
 auto service=reinterpret_cast<std::uintptr_t>(proxy)-0x2c8;
 controller->retire_service(service);
 DWORD previous{};
 require(VirtualProtect(reinterpret_cast<void*>(service),0x1000,PAGE_NOACCESS,&previous));
}
void check_retired_service() {
 using O=RollbackController::Outcome;using E=RollbackController::Event;
 auto service=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
 require(service!=nullptr);
 struct ReleasePage {
  unsigned char* address;
  ~ReleasePage(){VirtualFree(address,0,MEM_RELEASE);}
 } release{service};
 auto game=reinterpret_cast<std::uintptr_t*>(service+0x2c8+0x46c);
 *game=0x20000026;
 RollbackController run(GetCurrentThreadId(),leave,reinterpret_cast<ClearLobby>(retire_during_clear));
 controller=&run;
 auto identity=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(service));
 require(identity->bind_handle(*game)&&run.bind(identity));
 mode=0;leaves=clears=0;bad=false;
 const auto request=run.request(identity,"player-id","title_player_account");
 require(request.outcome==O::pending && leaves==1 && clears==0);
 const auto event=run.completed(request.context,identity->handle());
 require(event==E::failed && clears==1);
 // Ensure the protected-page check is active even if the Clear callee threw.
 MEMORY_BASIC_INFORMATION memory{};
 require(VirtualQuery(service,&memory,sizeof(memory))!=0 && memory.Protect==PAGE_NOACCESS);
 require(run.request(identity,"player-id","title_player_account").outcome==O::blocked);
 require(leaves==1 && clears==1 && !bad);
}
int main() {
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 memcpy(base+0x372f0,clear_body,sizeof(clear_body));
 for(auto r:clear_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 auto jump=[&](unsigned r,void* dest){auto p=base+r;*p=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(p+5));memcpy(p+1,&rel,4);};
 jump(0xbc50,reinterpret_cast<void*>(clear_cache));jump(0x7b70,reinterpret_cast<void*>(clear_invitation));FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 try {
  using O=RollbackController::Outcome;using E=RollbackController::Event;
  for(unsigned scenario=0;scenario<6;++scenario) {
   alignas(16) unsigned char service[0x900]{};auto game=reinterpret_cast<unsigned*>(service+0x2c8+0x46c);*game=0x20000026;
   RollbackController run(GetCurrentThreadId(),leave,reinterpret_cast<ClearLobby>(base+0x372f0));controller=&run;
   auto identity=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(service));identity->bind_handle(*game);require(run.bind(identity));
   mode=scenario<4?scenario:0;leaves=clears=0;bad=false;
   if(scenario==5) {
    bool rejected=false;std::thread worker([&]{rejected=!run.bind(identity)&&run.request(identity,"player-id","title_player_account").outcome==O::blocked&&run.completed(1,*game)==E::wrong_thread;});worker.join();require(rejected&&!leaves&&!clears);continue;
   }
   auto request=run.request(identity,"player-id","title_player_account");require(leaves==1 && !bad && request.context==observed_context);
   require(!strcmp(observed_key->id,"player-id")&&!strcmp(observed_key->type,"title_player_account"));
   require(run.completed(0x1234,*game)==E::ignored);
   if(scenario==0) {
    require(request.outcome==O::pending&&!clears);
    require(run.request(identity,"player-id","title_player_account").outcome==O::blocked && leaves==1);
    require(run.completed(request.context,0x20000066)==E::ignored);
    require(run.completed(request.context,*game)==E::cleared && clears==1 && !*game);
    require(run.completed(request.context,0x20000026)==E::recorded && clears==1);
   }else if(scenario==1)require(request.outcome==O::cleared && clears==1 && !*game);
   else if(scenario==2) {
    require(request.outcome==O::rejected&&!clears&&run.completed(request.context,*game)==E::ignored);
    auto old_key=observed_key;mode=0;auto retry=run.request(identity,"player-id","title_player_account");
    require(retry.outcome==O::pending&&retry.context!=request.context&&observed_key!=old_key);
    require(!strcmp(old_key->id,"player-id")&&run.completed(retry.context,*game)==E::cleared);
   }else if(scenario==3) {
    require(request.outcome==O::unknown && run.completed(request.context,*game)==E::recorded&&!clears);
    require(run.request(identity,"player-id","title_player_account").outcome==O::blocked&&leaves==1);
   }else {
    auto newer=std::make_shared<Attempt>(2,identity->service);newer->bind_handle(*game);require(run.bind(newer));
    require(run.completed(request.context,*game)==E::not_current&&!clears);
    auto next=run.request(newer,"player-id","title_player_account");require(next.outcome==O::pending&&next.context!=request.context);
    require(run.completed(next.context,*game)==E::cleared&&clears==1);
   }
   require(!bad);
  }
  check_retired_service();
  VirtualFree(base,0,MEM_RELEASE);
  std::cout<<"PASS 6 SDK-adapter scenarios with original ClearLobbyData: deferred/early completion, rejected/unknown request, context lifetime, stale generation and wrong thread. A seventh scenario guards retired service storage at request and after Clear. SDK and cache/string callees are stubs.\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
