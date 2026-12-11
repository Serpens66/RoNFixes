#include "fixes/multiplayer_creation_attempt/bridge.hpp"
#include "fixes/multiplayer_close_guard/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <stdexcept>
#include "network_reset_fixture.hpp"
using namespace rf::multiplayer_creation_attempt;
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" {std::uintptr_t rf_network_reset_handler_target;void rf_network_reset_handler();}
CreationBridge* bridge;Identity current_attempt;unsigned pf_leaves,cache_clears;std::uintptr_t pf_context;
CreationObserver* retirement_target{};unsigned retirement_calls{};std::uintptr_t retirement_service{};
void retired_service(std::uintptr_t service) noexcept {++retirement_calls;retirement_service=service;if(retirement_target)retirement_target->retiring(service);}
unsigned cookie=0x519fc287,mode,leaves,resets,destroys,deletes;bool bad;std::uintptr_t* active_slot;
void require(bool b){if(!b)throw std::runtime_error("native network reset contract");}
void __cdecl release(void* p,unsigned size){if(size!=16)bad=true;++deletes;HeapFree(GetProcessHeap(),0,p);}
void __fastcall destroy(void*,void*){++destroys;}
void __fastcall leave(void*,void*,void* callback){
 ++leaves;if(active_slot[0]||active_slot[1])bad=true;
 auto vt=*static_cast<std::uintptr_t**>(callback);bool ok=true;
 reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(vt[2])(callback,&ok,nullptr);
 if(bridge && mode==3)bridge->update_failed(current_attempt,-1);
 if(bridge && mode==4){auto next=std::make_shared<Attempt>(current_attempt->generation+1,current_attempt->service);next->bind_handle(current_attempt->handle());EntityKey key{"player","type"};bridge->bound(next,&key);}
 if(bridge && mode==6)bridge->retiring(current_attempt->service);
 if(mode==1)throw 71;
}
void __fastcall reset_callbacks(void*,void*){++resets;if(active_slot[0]||active_slot[1])bad=true;if(mode==2)throw 72;}
__declspec(naked) void check_cookie(){__asm {
 cmp ecx,cookie
 jne bad_cookie
 ret
 bad_cookie:
 int 3
 ret
}}
std::int32_t __stdcall pf_leave(std::uintptr_t handle,const EntityKey* key,void* context){
 ++pf_leaves;pf_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x20000026 || strcmp(key->id,"player") || strcmp(key->type,"type"))bad=true;return 0;
}
void __fastcall clear_cache(void* proxy,void*,std::uintptr_t handle){++cache_clears;auto game=reinterpret_cast<std::uintptr_t*>(static_cast<unsigned char*>(proxy)+0x46c);if(*game!=handle)bad=true;*game=0;}
void* capture_entry;
__declspec(naked) void capture_close(void*,void*) {__asm {
 push ebp
 mov ebp,esp
 sub esp,40h
 push esi
 mov esi,[ebp+8]
 call capture_entry
 lea ecx,[ebp-38h]
 mov eax,[ecx]
 push [ebp+0ch]
 call dword ptr [eax]
 lea ecx,[ebp-38h]
 mov eax,[ecx]
 push 0
 call dword ptr [eax+10h]
 pop esi
 mov esp,ebp
 pop ebp
 ret
}}
unsigned notices,replace_at;
std::uintptr_t* next_control;
void (__thiscall* hooked_reset)(void*);
bool notice_reuses_client;
void __fastcall notice(void*,void*,void*) {
 ++notices;
 if(notice_reuses_client && notices==1) {
  auto control=reinterpret_cast<std::uintptr_t*>(active_slot[1]);auto object=active_slot[0];
  hooked_reset(active_slot);++control[1];active_slot[0]=object;active_slot[1]=reinterpret_cast<std::uintptr_t>(control);
  return;
 }
 if(notices==replace_at) {
  --reinterpret_cast<std::uintptr_t*>(active_slot[1])[1];
  active_slot[0]=next_control[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(next_control);
 }
}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 for(auto& s:segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 auto jump=[&](unsigned r,void* p){base[r]=0xe9;auto d=std::uint32_t(reinterpret_cast<std::uintptr_t>(p)-reinterpret_cast<std::uintptr_t>(base+r+5));memcpy(base+r+1,&d,4);};
 jump(0x86488,reinterpret_cast<void*>(check_cookie));jump(0x864c6,reinterpret_cast<void*>(release));
 *reinterpret_cast<unsigned*>(base+0xb2024)=cookie;*reinterpret_cast<void**>(base+0x9c0fc)=reinterpret_cast<void*>(destroy);
 rf_network_reset_handler_target=reinterpret_cast<std::uintptr_t>(base+0x8b435);
 *reinterpret_cast<void**>(base+0x20396)=reinterpret_cast<void*>(rf_network_reset_handler);
 *reinterpret_cast<void**>(base+0x9821c)=reinterpret_cast<void*>(__CxxFrameHandler3);
 base[0x8789f]=0xff;base[0x878a0]=0x25;*reinterpret_cast<std::uintptr_t*>(base+0x878a1)=reinterpret_cast<std::uintptr_t>(base+0x9821c);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 auto native=reinterpret_cast<void(__thiscall*)(void*)>(base+0x20390);
 try{
  std::uintptr_t empty[2]{};native(empty);require(!leaves&&!resets&&!destroys&&!deletes);
  for(mode=0;mode<3;++mode)for(unsigned strong:{1u,2u}){
   std::uintptr_t vt[15]{};vt[4]=reinterpret_cast<std::uintptr_t>(leave);vt[14]=reinterpret_cast<std::uintptr_t>(reset_callbacks);
   std::uintptr_t object[]={reinterpret_cast<std::uintptr_t>(vt)};
   auto control=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));if(!control)throw std::bad_alloc();
   control[0]=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);control[1]=strong;control[2]=1;control[3]=reinterpret_cast<std::uintptr_t>(object);
   std::uintptr_t slot[]={control[3],reinterpret_cast<std::uintptr_t>(control)};active_slot=slot;
   leaves=resets=destroys=deletes=0;bad=false;int caught=0;
   {ClientPin pin(GetCurrentThreadId(),control[0]);require(pin.bind(slot));
    try{native(slot);}catch(int value){caught=value;}
    require(caught==(mode?70+static_cast<int>(mode):0)&&!slot[0]&&!slot[1]&&leaves==1&&resets==(mode==1?0u:1u));
    require(control[1]==strong-1&&control[2]==(strong==1?1u:2u)&&destroys==(strong==1?1u:0u)&&!deletes&&!pin.matches(slot));
   }
   require(!bad&&deletes==(strong==1?1u:0u));
   if(strong==2){require(control[1]==1&&control[2]==1);HeapFree(GetProcessHeap(),0,control);}
  }
  for(mode=0;mode<7;++mode){
   alignas(16) unsigned char service[0x900]{};auto address=reinterpret_cast<std::uintptr_t>(service);
   auto slot=reinterpret_cast<std::uintptr_t*>(service+0x208);active_slot=slot;auto game=reinterpret_cast<std::uintptr_t*>(service+0x2c8+0x46c);*game=0x20000026;
   std::uintptr_t vt[15]{};vt[4]=reinterpret_cast<std::uintptr_t>(leave);vt[14]=reinterpret_cast<std::uintptr_t>(reset_callbacks);std::uintptr_t object[]={reinterpret_cast<std::uintptr_t>(vt)};
   auto control=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));if(!control)throw std::bad_alloc();
   control[0]=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);control[1]=2;control[2]=1;control[3]=reinterpret_cast<std::uintptr_t>(object);slot[0]=control[3];slot[1]=reinterpret_cast<std::uintptr_t>(control);
   leaves=resets=destroys=deletes=pf_leaves=cache_clears=0;bad=false;
   {CreationBridge run(GetCurrentThreadId(),pf_leave,reinterpret_cast<ClearLobby>(clear_cache),control[0],native);bridge=&run;
    current_attempt=std::make_shared<Attempt>(1,address);current_attempt->bind_handle(*game);EntityKey key{"player","type"};run.bound(current_attempt,&key);run.network_bound(current_attempt,slot);
    if(mode==5){auto next=std::make_shared<Attempt>(2,address);next->bind_handle(*game);run.bound(next,&key);run.network_bound(next,slot);}
    run.update_failed(current_attempt,-1);
    using N=CreationBridge::NetworkOutcome;using O=RollbackController::Outcome;
    require(run.healthy()&&!bad);
    require(run.last_network()==(mode==5?N::not_current:(mode==1||mode==2)?N::reset_failed:N::reset_returned));
    require(leaves==(mode==5?0u:1u)&&resets==((mode==1||mode==5)?0u:1u)&&control[1]==(mode==5?2u:1u));
    require(pf_leaves==(mode>=4?0u:1u)&&run.last_request().outcome==(mode>=4?O::blocked:O::pending));
    run.update_failed(current_attempt,-1);require(leaves==(mode==5?0u:1u)&&pf_leaves==(mode>=4?0u:1u));
    if(mode<4){std::uintptr_t event[]={6,0x20000026,0,pf_context};run.event(address+0x2c8,event);require(cache_clears==1&&!*game);}
    else require(!cache_clears&&*game==0x20000026);
    bridge=nullptr;current_attempt.reset();
   }
   require(control[2]==1&&!destroys&&!deletes);HeapFree(GetProcessHeap(),0,control);
  }
  // Reproduce the original late P2PCloseAll completion against a replacement client.
  for(unsigned success:{0u,1u}) {
   alignas(16) unsigned char service[0x900]{};auto slot=reinterpret_cast<std::uintptr_t*>(service+0x208);active_slot=slot;
   std::uintptr_t head[2]{};head[0]=head[1]=reinterpret_cast<std::uintptr_t>(head);*reinterpret_cast<std::uintptr_t*>(service+0x1ec)=head[0];
   std::uintptr_t vt[15]{};vt[4]=reinterpret_cast<std::uintptr_t>(leave);vt[14]=reinterpret_cast<std::uintptr_t>(reset_callbacks);
   std::uintptr_t old_object[]={reinterpret_cast<std::uintptr_t>(vt)},new_object[]={reinterpret_cast<std::uintptr_t>(vt)};
   slot[0]=reinterpret_cast<std::uintptr_t>(old_object);slot[1]=0;
   // The native constructor captures only service at callback+4, not old_object.
   std::uintptr_t old_completion[]={0,reinterpret_cast<std::uintptr_t>(service)};
   auto replacement=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));if(!replacement)throw std::bad_alloc();
   replacement[0]=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);replacement[1]=2;replacement[2]=1;replacement[3]=reinterpret_cast<std::uintptr_t>(new_object);
   slot[0]=replacement[3];slot[1]=reinterpret_cast<std::uintptr_t>(replacement);
   leaves=resets=destroys=deletes=0;mode=0;bad=false;
   reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(base+0x237f0)(old_completion,&success,nullptr);
   require(!bad&&!slot[0]&&!slot[1]&&leaves==1&&resets==1&&replacement[1]==1&&!destroys&&!deletes);
   HeapFree(GetProcessHeap(),0,replacement);
  }
  // Run actual installed hooks, native copy/delete, completion and reset bodies.
  base[0x14d8e]=0xe9;*reinterpret_cast<unsigned*>(base+0x14d8f)=0x14f48-0x14d93;
  memcpy(base+0x141b5,"\x8b\xe5\x5d\xc3",4);base[0x1e2fa]=0xc3;capture_entry=base+0x1e2e3;
  {
   rf::multiplayer_close_guard::set_retirement_observer(retired_service);
   rf::HookManager hooks(base,0x100000);auto requests=rf::multiplayer_close_guard::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("proxy",requests);
   // Retire at the original destructor entry, then make the service unreadable.
   for(unsigned success:{0u,1u}) {
    auto service=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));require(service!=nullptr);
    auto control=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));require(control!=nullptr);
    std::uintptr_t object[1]{};control[0]=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);control[1]=1;control[2]=1;control[3]=reinterpret_cast<std::uintptr_t>(object);
    auto slot=reinterpret_cast<std::uintptr_t*>(service+0x208);slot[0]=control[3];slot[1]=reinterpret_cast<std::uintptr_t>(control);
    std::uintptr_t callback[2]{};capture_close(service,callback);require(control[2]==2);
    CreationBridge dying(GetCurrentThreadId(),nullptr,nullptr);auto root=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(service));dying.started(root);retirement_target=&dying;retirement_calls=0;
    reinterpret_cast<void(__thiscall*)(void*)>(base+0x141b0)(service);
    require(retirement_calls==1&&retirement_service==root->service);retirement_target=nullptr;
    VirtualFree(service,0,MEM_RELEASE);require(!dying.accepts(root)&&dying.healthy());
    reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(base+0x237f0)(callback,&success,nullptr);
    reinterpret_cast<void(__thiscall*)(void*,unsigned)>(base+0x22ff0)(callback,0);
    require(control[2]==1&&rf::multiplayer_close_guard::healthy());HeapFree(GetProcessHeap(),0,control);
   }
   for(unsigned scenario=0;scenario<18;++scenario)for(unsigned success:{0u,1u}) {
    alignas(16) unsigned char service[0xa00]{};
    CreationBridge lifecycle(GetCurrentThreadId(),nullptr,nullptr);auto root=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(service));lifecycle.started(root);retirement_target=&lifecycle;retirement_calls=0;
    active_slot=reinterpret_cast<std::uintptr_t*>(service+0x208);
    std::uintptr_t head[2]{},node[4]{};head[0]=head[1]=reinterpret_cast<std::uintptr_t>(head);*reinterpret_cast<std::uintptr_t*>(service+0x1ec)=head[0];
    std::uintptr_t vt[15]{};vt[4]=reinterpret_cast<std::uintptr_t>(leave);vt[14]=reinterpret_cast<std::uintptr_t>(reset_callbacks);
    std::uintptr_t old_object[]={reinterpret_cast<std::uintptr_t>(vt)},new_object[]={reinterpret_cast<std::uintptr_t>(vt)};
    auto old=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));auto next=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));require(old&&next);
    for(auto block:{old,next}){block[0]=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);block[1]=2;block[2]=1;}
    old[3]=reinterpret_cast<std::uintptr_t>(old_object);next[3]=reinterpret_cast<std::uintptr_t>(new_object);
    active_slot[0]=old[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(old);
    std::uintptr_t callback[2]{},copy[2]{};
    capture_close(service,callback);require(old[2]==2);
    using Copy=void*(__thiscall*)(void*,void*);using Delete=void(__thiscall*)(void*,unsigned);using Call=void(__thiscall*)(void*,void*,void*);
    auto copier=reinterpret_cast<Copy>(base+0x238e0);auto deleter=reinterpret_cast<Delete>(base+0x22ff0);auto call=reinterpret_cast<Call>(base+0x237f0);
    copier(callback,copy);deleter(callback,0);require(old[2]==2); // One reservation shared by native copies.
    if(scenario==3){capture_close(service,callback);require(old[2]==3);}
    mode=0;bad=false;leaves=resets=destroys=deletes=notices=0;replace_at=0;next_control=next;notice_reuses_client=scenario==9;hooked_reset=native;
    if(scenario==7)mode=1;if(scenario==8)mode=2;
    if(scenario==1){--old[1];active_slot[0]=next[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(next);}
    if(scenario==2){native(active_slot);++old[1];active_slot[0]=old[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(old);leaves=resets=0;}
    std::uintptr_t notice_vt[3]{0,0,reinterpret_cast<std::uintptr_t>(notice)},notice_object[]={reinterpret_cast<std::uintptr_t>(notice_vt)};
    if((scenario>=4 && scenario<=6)||scenario==9){
     replace_at=scenario==5?2:1;
     head[0]=head[1]=reinterpret_cast<std::uintptr_t>(node);node[0]=node[1]=reinterpret_cast<std::uintptr_t>(head);node[2]=0x1234;
     *reinterpret_cast<unsigned*>(service+0x1f0)=1;
     *reinterpret_cast<std::uintptr_t*>(service+0x54)=reinterpret_cast<std::uintptr_t>(notice_object);
     *reinterpret_cast<std::uintptr_t*>(service+0xa4)=reinterpret_cast<std::uintptr_t>(notice_object);
    }
    if(scenario==6){ // Already obsolete: no player callback may run at all.
     --old[1];active_slot[0]=next[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(next);
    }
    std::unique_ptr<CreationBridge> combined;
    if(scenario>=10 && scenario<=12) {
     auto address=reinterpret_cast<std::uintptr_t>(service);auto game=reinterpret_cast<std::uintptr_t*>(service+0x2c8+0x46c);*game=0x20000026;
     mode=scenario-10;pf_leaves=cache_clears=0;
     combined=std::make_unique<CreationBridge>(GetCurrentThreadId(),pf_leave,reinterpret_cast<ClearLobby>(clear_cache),old[0],native);
     current_attempt=std::make_shared<Attempt>(1,address);current_attempt->bind_handle(*game);EntityKey key{"player","type"};
     combined->bound(current_attempt,&key);combined->network_bound(current_attempt,active_slot);combined->update_failed(current_attempt,-1);
     require(combined->healthy()&&pf_leaves==1&&leaves==1&&resets==(mode==1?0u:1u));
     require(combined->last_network()==(mode?CreationBridge::NetworkOutcome::reset_failed:CreationBridge::NetworkOutcome::reset_returned));
     std::uintptr_t event[]={6,*game,0,pf_context};combined->event(address+0x2c8,event);require(cache_clears==1&&!*game);
     ++old[1];active_slot[0]=old[3];active_slot[1]=reinterpret_cast<std::uintptr_t>(old);
     // Keep both components alive while a late callback meets the reused client.
    }
    if(scenario>=13){
     *reinterpret_cast<unsigned*>(service+0x930)=scenario-13;
     reinterpret_cast<void(__thiscall*)(void*)>(base+0x14d60)(service);
     require(*reinterpret_cast<unsigned*>(service+0x930)==((scenario==13||scenario==16)?scenario-13:3));
    }
    int caught=0;try{call(copy,&success,nullptr);}catch(int value){caught=value;}
    require(caught==(scenario==7?71:scenario==8?72:0));
    if(scenario>=13){
     bool stopped=scenario!=13&&scenario!=16;
     require(leaves==(stopped?0u:1u)&&resets==(stopped?0u:1u));
     require(stopped?active_slot[0]==old[3]:!active_slot[0]&&!active_slot[1]);
    }
    else if(scenario>=10){require(active_slot[0]==old[3]&&leaves==1&&resets==(mode==1?0u:1u)&&pf_leaves==1&&cache_clears==1);}
    else if(scenario>=7){
     require(leaves==1&&resets==(scenario==7?0u:1u));
     require(scenario==9?active_slot[0]==old[3]:!active_slot[0]&&!active_slot[1]);
     call(copy,&success,nullptr);require(leaves==1&&resets==(scenario==7?0u:1u));
    }
    else if(scenario==0||scenario==3){require(!active_slot[0]&&!active_slot[1]&&leaves==1&&resets==1);call(copy,&success,nullptr);require(leaves==1&&resets==1);}
    else {require(!leaves&&!resets&&active_slot[0]==(scenario==2?old[3]:next[3]));}
    require(retirement_calls==((scenario>=13&&scenario!=13&&scenario!=16)?1u:0u));
    require(lifecycle.accepts(root)==(retirement_calls==0)&&lifecycle.healthy());retirement_target=nullptr;
    require(notices==((scenario==4||scenario==9)?1u:scenario==5?2u:0u));
    if(scenario==3){call(callback,&success,nullptr);require(leaves==1&&resets==1);deleter(callback,0);}
    deleter(copy,0);combined.reset();current_attempt.reset();require(rf::multiplayer_close_guard::healthy()&&!bad&&old[2]==1&&next[2]==1&&!destroys&&!deletes);
    HeapFree(GetProcessHeap(),0,old);HeapFree(GetProcessHeap(),0,next);
   }
  }
  rf::multiplayer_close_guard::set_retirement_observer(nullptr);
  VirtualFree(base,0,MEM_RELEASE);std::cout<<"PASS 7 native ResetNetworkObject cases: empty slot, normal/Leave-throw/ResetCallbacks-throw with shared or last strong owner; native EH releases exactly once and weak pin survives object destruction. Virtual network methods and object destructor stubbed. Seven bridge integration cases add once-only reset, independent PF leave after exceptions, recursive duplicate failure, ownership replacement during reset, retirement inside native Leave and stale attempt with identical live client. Two unpatched P2PCloseAll cases reproduce late completion resetting a replacement client for both success and failure flags. Two destructor-entry cases suppress callbacks after service memory release. Thirty-six installed-guard cases cover native copies/deletion, valid completion, obsolete completion, duplicate calls, reset then identical client reuse, replacement in either player notification, same-client reset inside a notification, both native reset exception paths, and six simultaneous CreationBridge/close-guard rollback cases with late callbacks after client reuse, plus ten StopSession status-branch cases.\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
