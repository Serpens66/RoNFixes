#include "fixes/multiplayer_callback_lifetime/module.hpp"
#include "fixes/multiplayer_lobby_admission/join_recovery.hpp"
#include "fixes/multiplayer_lobby_admission/thread_bound.hpp"
#include <functional>
#include "fixes/multiplayer_creation_attempt/native.hpp"
#include "fixes/multiplayer_lobby_admission/leave_native.hpp"
#include "fixes/multiplayer_lobby_admission/join_bindings.hpp"
#include <thread>
#include "fixes/multiplayer_creation_attempt/thread_bound.hpp"
#include "fixes/multiplayer_creation_attempt/bridge.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <vector>
#include "creation_callbacks_fixture.hpp"
#include "join_tracking_fixture.hpp"
#include "creation_cleanup_fixture.hpp"
#include "client_pin_fixture.hpp"
#include "create_failure_eh_fixture.hpp"
using namespace rf::multiplayer_creation_attempt;
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" {
 std::uintptr_t rf_create_test_original_handler;void rf_create_test_handler();
 std::uintptr_t rf_creation_copy_handler_target,rf_creation_invoke_handler_target;
 void rf_creation_copy_handler(); void rf_creation_invoke_handler();
}
unsigned fault; void* last_outer;
struct Function {unsigned words[10];};
static_assert(sizeof(Function)==40);
unsigned cookie=0x519fc287,calls,allocated,freed,inner_copies,inner_deletes;
bool bad;
Identity expected;
bool follow_children;
bool capture_network;
std::uintptr_t* network_control;
void assign_network();
std::uintptr_t expected_service=0x12345678;
unsigned update_status=17,pf_status=17;bool party_status=true;bool inject_client_null;
void client_null_fragment();
unsigned char* fixture_base;
void child(unsigned stage);
std::uintptr_t inner_vtable[5];
void* __cdecl allocate(unsigned size) {
 if(size==0x60 && fault==1)throw 71;
 auto p=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size);if(!p)std::terminate();
 ++allocated;if(size==0x60)last_outer=p;return p;
}
bool track_admission_frees;void* admission_owned[3]{};unsigned admission_frees[3]{};
void __cdecl release(void* p,unsigned) {
 ++freed;
 if(track_admission_frees) {
  unsigned index=0;while(index<3 && admission_owned[index]!=p)++index;
  if(index==3){bad=true;return;}
  if(++admission_frees[index]!=1){bad=true;return;}
  if(index==0 && registry().find(reinterpret_cast<std::uintptr_t>(p)))bad=true;
  if(index==1 && *reinterpret_cast<void**>(static_cast<unsigned char*>(p)+0x34))bad=true;
  if(index==2 && *reinterpret_cast<void**>(static_cast<unsigned char*>(p)+0x24))bad=true;
 }
 if(!HeapFree(GetProcessHeap(),0,p) && track_admission_frees)bad=true;
}
void* __fastcall inner_copy(void* source,void*,void*) {
 ++inner_copies;if((fault==2 && inner_copies==1) || (fault==3 && inner_copies==2))throw 72;auto p=static_cast<unsigned*>(allocate(8));memcpy(p,source,8);return p;
}
void __fastcall inner_delete(void* object,void*,unsigned heap) {++inner_deletes;if(heap)release(object,8);}
void dispose(Function& f) {
 auto object=reinterpret_cast<void*>(f.words[9]);
 if(object)inner_delete(object,nullptr,object!=&f);
}
void observe(void* service,unsigned result) {
 ++calls;if(service!=reinterpret_cast<void*>(expected_service) || result!=17 || Invocation::current(registry())!=expected)bad=true;
 if(!registry().inherit(0xabcdef,expected_service) || registry().find(0xabcdef)!=expected)bad=true;
 registry().erase(0xabcdef);
}
void __fastcall pf_result(void* self,void*,unsigned result,Function success,Function failure) {
 if(result!=pf_status)bad=true;observe(self,17);if(inject_client_null)client_null_fragment();if(capture_network)assign_network();if(follow_children)child(1);dispose(success);dispose(failure);if(fault==4)throw 74;
}
void __fastcall party_result(void* self,void*,bool success,void* descriptor,void* invitation,Function ok,Function failure) {
 if(success!=party_status || descriptor!=reinterpret_cast<void*>(0x123) || invitation!=reinterpret_cast<void*>(0x456))bad=true;
 observe(self,17);if(follow_children)child(2);dispose(ok);dispose(failure);if(fault==4)throw 74;
}
void __fastcall update_result(void* capture,void*,unsigned result) {if(result!=update_status)bad=true;observe(*static_cast<void**>(capture),17);if(fault==4)throw 74;}
__declspec(naked) void check_cookie() {__asm {
 cmp ecx,cookie
 jne invalid_cookie
 ret
 invalid_cookie:
 int 3
 ret
}}
// Execute the original post-construction stores against a private native-layout frame.
__declspec(naked) void __cdecl fragment(void*,void*,void*,unsigned) {__asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 push ebx
 mov edx,[ebp+8]
 mov ecx,[ebp+0ch]
 mov esi,[ebp+10h]
 mov edi,esi
 mov eax,[ebp+14h]
 push ebp
 mov ebp,ecx
 call edx
 pop ebp
 pop ebx
 pop edi
 pop esi
 mov esp,ebp
 pop ebp
 ret
}}
__declspec(naked) void __cdecl assign_fragment(void*,void*,std::uintptr_t,std::uintptr_t) {__asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 mov edi,[ebp+8]
 mov eax,[ebp+0ch]
 mov ecx,[ebp+10h]
 mov edx,[ebp+14h]
 xor esi,esi
 call edi
 pop edi
 pop esi
 mov esp,ebp
 pop ebp
 ret
}}
void client_null_fragment() {unsigned char storage[0x600]{};fragment(fixture_base+0x16958,storage+0x300,nullptr,0);}
void assign_network() {
 assign_fragment(fixture_base+0x168d0,reinterpret_cast<void*>(expected_service+0x208),network_control[3],reinterpret_cast<std::uintptr_t>(network_control));
}
void child(unsigned stage) {
 unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(fixture_base+(stage==1?0x9b284:0x9b4b4)));object[2]=unsigned(expected_service);
 unsigned char storage[0x600]{};auto frame=storage+0x300;
 fragment(fixture_base+(stage==1?0x16ab6:0x16f31),frame,object,0);
 if(registry().find(reinterpret_cast<std::uintptr_t>(object))!=expected)bad=true;
 auto vt=reinterpret_cast<std::uintptr_t*>(object[0]);unsigned result=update_status,success=1;
 auto copy=reinterpret_cast<void*(__thiscall*)(void*,void*)>(vt[0])(object,nullptr);
 if(stage==1)reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(copy,&success,reinterpret_cast<void*>(0x123),reinterpret_cast<void*>(0x456));
 else reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(copy,&result);
 reinterpret_cast<void(__thiscall*)(void*,unsigned)>(vt[4])(copy,1);
 reinterpret_cast<void(__thiscall*)(void*,unsigned)>(vt[4])(object,0);
}
unsigned rollback_mode,leaves,clears;bool throw_clear,admission_cache_fail;
void dispatch_disconnected(std::uintptr_t handle,std::uintptr_t proxy);
std::uintptr_t leave_context,event_proxy;
void dispatch_leave(std::uintptr_t context,std::uintptr_t handle,std::uintptr_t proxy) {
 unsigned char storage[0x600]{};auto frame=storage+0x300;
 memcpy(frame-0x44,&proxy,4);
 std::uintptr_t event[]={6,handle,0,context};auto ptr=event;
 fragment(fixture_base+0x315d0,frame,&ptr,0);
}
std::int32_t __stdcall leave_lobby(std::uintptr_t handle,const EntityKey* key,void* context) {
 ++leaves;leave_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x20000026 || strcmp(key->id,"player-id") || strcmp(key->type,"title_player_account") || calls!=3)bad=true;
 if(rollback_mode==4) {dispatch_disconnected(handle,event_proxy);dispatch_leave(leave_context,handle,event_proxy);}
 if(rollback_mode==1)dispatch_leave(leave_context,handle,event_proxy);
 if(rollback_mode==2)return static_cast<std::int32_t>(0x80004005);
 if(rollback_mode==3)throw 71;
 return 0;
}
void __fastcall clear_cache(void*,void*,std::uintptr_t handle,bool chat) {if(handle && admission_cache_fail)throw 719;++clears;if(handle || chat)bad=true;}
void* __fastcall clear_invitation(void* self,void*,const wchar_t*,unsigned n) {if(n)bad=true;if(throw_clear)throw 75;return self;}
void dispatch_disconnected(std::uintptr_t handle,std::uintptr_t proxy) {
 std::uintptr_t event[]={10,handle};auto ptr=event;std::uintptr_t capture[]={0,proxy};std::int32_t status=0;
 reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(fixture_base+0x38fc0)(capture,&ptr,&status);
}
unsigned party_stage,party_errors,party_updates;
std::uintptr_t party_hook,party_cleanup;
void __cdecl prepare_party(void* raw) {
 auto frame=static_cast<unsigned char*>(raw);*reinterpret_cast<unsigned*>(frame-4)=1;
 if(party_stage==1)throw 71;
 if(!frame[8])++party_errors;
}
void __cdecl successful_party() {++party_updates;if(party_stage==2)throw 72;}
__declspec(naked) void party_frame() {__asm {
 push ebp
 call prepare_party
 add esp,4
 jmp dword ptr [party_hook]
}}
__declspec(naked) void party_success() {__asm {
 call successful_party
 jmp dword ptr [party_cleanup]
}}
std::int32_t __stdcall party_leave(std::uintptr_t handle,const EntityKey* key,void* context) {
 ++leaves;leave_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x20000026 || strcmp(key->id,"player") || strcmp(key->type,"type") || (party_stage!=1 && !party_errors) || party_updates)bad=true;
 return 0;
}
std::int32_t __stdcall pf_error_leave(std::uintptr_t handle,const EntityKey* key,void* context) {
 ++leaves;leave_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x20000026 || strcmp(key->id,"player") || strcmp(key->type,"type") || calls!=1)bad=true;return 0;
}
std::int32_t __stdcall guard_leave(std::uintptr_t,const EntityKey*,void*) {return 0;}
struct FailureObserver final : CreationObserver {
 unsigned pf{},party{},update{},events{};
 bool accepts(const Identity&) noexcept override {return true;}
 Identity clearing(std::uintptr_t,std::uintptr_t) noexcept override {return {};}
 void cleared(const Identity&) noexcept override {}
 void network_bound(const Identity&,const std::uintptr_t*) noexcept override {}
 void bound(const Identity&,const EntityKey*) noexcept override {}
 void pf_failed(const Identity& id,std::int32_t result) noexcept override {if(id!=expected || result>=0)bad=true;++pf;}
 void party_failed(const Identity& id) noexcept override {if(id!=expected)bad=true;++party;}
 void client_failed(const Identity&) noexcept override {}
 void update_failed(const Identity& id,std::int32_t result) noexcept override {if(id!=expected || result>=0)bad=true;++update;}
 void event(std::uintptr_t,const std::uintptr_t*) noexcept override {++events;}
};
void (*join_action)(){};
unsigned* join_object;Identity join_identity;unsigned join_mode,join_calls;int join_status=-17;
void __fastcall join_result(void* service,void*,int status,Function* success,Function* failure) {
 ++join_calls;
 if(service!=reinterpret_cast<void*>(join_object[2]) || status!=join_status || success!=reinterpret_cast<Function*>(join_object+4) || failure!=reinterpret_cast<Function*>(join_object+14) || Invocation::current(registry())!=join_identity)bad=true;
 if(join_action)join_action();
 const auto mode=join_mode;
 if(mode>=2) {
  auto outer_object=join_object;auto outer_identity=join_identity;
  unsigned inner[24]{};inner[0]=unsigned(reinterpret_cast<std::uintptr_t>(fixture_base+0x9b1dc));inner[2]=0xabcdef;
  join_object=inner;join_identity=mode>=4?registry().begin(reinterpret_cast<std::uintptr_t>(inner),inner[2]):Identity{};join_mode=0;
  int result=join_status;
  reinterpret_cast<void(__thiscall*)(void*,void*)>(fixture_base+0x24fb0)(inner,&result);
  if(Invocation::current(registry())!=outer_identity)bad=true;
  registry().erase(reinterpret_cast<std::uintptr_t>(inner));join_object=outer_object;join_identity=outer_identity;join_mode=mode;
 }
 if(mode&1)throw 79;
}
bool retirement_fanout() {
 using rf::multiplayer_lobby_admission::LeaveScope;
 struct Boundary final : ClearBoundaryObserver {
  unsigned calls{};std::uintptr_t last{};
  std::uint64_t clearing(std::uintptr_t,std::uintptr_t) noexcept override {return 0;}
  void finished(std::uint64_t,bool) noexcept override {}
  void service_retiring(std::uintptr_t service) noexcept override {++calls;last=service;}
 } boundary;
 // No native storage is needed: retirement must use owned attempt identity only.
 constexpr std::uintptr_t service=0x12345000;
 EntityKey key{"player","type"};
 for(bool connected:{false,true}) {
  auto attempt=std::make_shared<Attempt>(1,service);attempt->bind_handle(0x1234);
  CreationBridge bridge(GetCurrentThreadId(),nullptr,nullptr);bridge.started(attempt);
  LeaveScope scope(attempt,key);
  set_observer(&bridge);set_clear_boundary_observer(&boundary);
  set_admission_retirement_observer(connected?LeaveScope::retire_service:nullptr);
  notify_service_retiring(service+0x1000);
  bool ok=bridge.accepts(attempt);
  notify_service_retiring(service);
  ok=ok && !bridge.accepts(attempt) && bridge.healthy();
  ok=ok && scope.claim_fallback(attempt)==!connected;
  // Removal leaves the original two consumers intact on the next iteration.
  set_admission_retirement_observer(nullptr);set_clear_boundary_observer(nullptr);set_observer(nullptr);
  if(!ok)return false;
 }
 return boundary.calls==4 && boundary.last==service;
}
namespace admission_fixture {
#include "admission_cache_fixture.hpp"
}
namespace admission_context_fixture {
#include "admission_context_fixture.hpp"
}
namespace context_fixture {
#include "callback_context_fixture.hpp"
}
using AdmissionRecovery=rf::multiplayer_lobby_admission::JoinRecovery;
JoinBindingObserver* admission_recovery;
std::function<bool(const rf::multiplayer_lobby_admission::JoinCacheFailure&)> admission_recovery_call;unsigned admission_case,admission_fallbacks,admission_observed;
std::uintptr_t admission_proxy,admission_context;Identity admission_next;
std::int32_t __stdcall admission_observed_leave(std::uintptr_t,const EntityKey*,void*) {
 ++admission_observed;if(admission_case==3)throw 82;return admission_case==2?-1:0;
}
bool admission_recover(const rf::multiplayer_lobby_admission::JoinCacheFailure& failure){return admission_recovery_call(failure);}
void admission_error_action() {
 using rf::multiplayer_lobby_admission::LeaveScope;
 if(admission_case>=1 && admission_case<=3) {
  EntityKey key{"player","type"};LeaveScope::dispatch(admission_observed_leave,admission_proxy,0x12345,&key,reinterpret_cast<void*>(0x8888));
 }
 if(admission_case==5)notify_service_retiring(admission_proxy-0x2c8);
 if(admission_case==6) {
  admission_next=registry().begin(admission_proxy+0x900,admission_proxy-0x2c8);
  admission_recovery->started(admission_next);
 }
 if(admission_case==7)*reinterpret_cast<std::uintptr_t*>(admission_proxy+0x46c)=0x9876;
}
std::int32_t __stdcall admission_fallback_leave(std::uintptr_t handle,const EntityKey* key,void* context) {
 ++admission_fallbacks;admission_context=reinterpret_cast<std::uintptr_t>(context);
 if(handle!=0x12345 || strcmp(key->id,"player") || strcmp(key->type,"type"))bad=true;
 if(admission_case==11)reinterpret_cast<ClearLobby>(fixture_base+0x372f0)(reinterpret_cast<void*>(admission_proxy),handle);
 if(admission_case==10 || admission_case==11)dispatch_leave(admission_context,handle,admission_proxy);
 return 0;
}
#include "admission_thread_tests.hpp"
int main() try {
 if(!admission_thread_contracts())return 101;
 if(!retirement_fanout())return 46;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 for(const auto& s:segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(const auto& s:join_segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:join_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 base[0x17456]=0xc3;
 base[0x33146]=base[0x33257]=0xc3;
 memcpy(base+0x372f0,clear_body,sizeof(clear_body));
 for(auto r:clear_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 for(const auto& s:pin_segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:pin_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 for(auto r:relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 auto jump=[&](unsigned rva,void* dest){auto p=base+rva;*p=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(p+5));memcpy(p+1,&rel,4);};
 jump(0x17580,reinterpret_cast<void*>(join_result));
 jump(0xbc50,reinterpret_cast<void*>(clear_cache));jump(0x7b70,reinterpret_cast<void*>(clear_invitation));
 jump(0x86496,reinterpret_cast<void*>(allocate));jump(0x864c6,reinterpret_cast<void*>(release));
 jump(0x86488,reinterpret_cast<void*>(check_cookie));*reinterpret_cast<unsigned*>(base+0xb2024)=cookie;
 jump(0x16640,reinterpret_cast<void*>(pf_result));jump(0x16b80,reinterpret_cast<void*>(party_result));jump(0x170e0,reinterpret_cast<void*>(update_result));
 // Preserve SafeSEH; registered image entries delegate to the native handlers.
 rf_creation_copy_handler_target=reinterpret_cast<std::uintptr_t>(base+0x8b7b8);
 rf_creation_invoke_handler_target=reinterpret_cast<std::uintptr_t>(base+0x8b76d);
 for(auto r:{0x253a6,0x25236,0x250b6,0x24fd6})*reinterpret_cast<void**>(base+r)=reinterpret_cast<void*>(rf_creation_copy_handler);
 for(auto r:{0x252f6,0x25176})*reinterpret_cast<void**>(base+r)=reinterpret_cast<void*>(rf_creation_invoke_handler);
 *reinterpret_cast<void**>(base+0x9821c)=reinterpret_cast<void*>(__CxxFrameHandler3);
 const unsigned char thunk[]={0xff,0x25,0,0,0,0};memcpy(base+0x8789f,thunk,6);
 *reinterpret_cast<std::uintptr_t*>(base+0x878a1)=reinterpret_cast<std::uintptr_t>(base+0x9821c);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 fixture_base=base;
 for(auto r:{0x16321,0x16abd,0x16f37,0x32805,0x315d7,0x168f8,0x1695e})base[r]=0xc3;
 rf::HookManager hooks(base,0x100000);auto requests=callback_hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("creation_identity",requests);
 auto constructors=creation_hooks();hooks.install("creation_constructors",constructors);
 inner_vtable[0]=reinterpret_cast<std::uintptr_t>(inner_copy);inner_vtable[4]=reinterpret_cast<std::uintptr_t>(inner_delete);
 const unsigned tables[]={0x9b310,0x9b284,0x9b4b4};unsigned cases=0;
 using Copy=void*(__thiscall*)(void*,void*);using Delete=void(__thiscall*)(void*,unsigned);
 for(unsigned stage=0;stage<3;++stage)for(unsigned populated=0;populated<2;++populated) {
  unsigned source[24]{};source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+tables[stage]));source[2]=0x12345678;
  for(unsigned offset:{4u,14u})if(populated) {source[offset]=unsigned(reinterpret_cast<std::uintptr_t>(inner_vtable));source[offset+1]=offset;source[offset+9]=unsigned(reinterpret_cast<std::uintptr_t>(source+offset));}
  calls=allocated=freed=inner_copies=inner_deletes=0;bad=false;
  expected=registry().begin(reinterpret_cast<std::uintptr_t>(source),source[2]);
  auto vt=reinterpret_cast<std::uintptr_t*>(source[0]);
  auto one=reinterpret_cast<Copy>(vt[0])(source,nullptr);
  auto two=reinterpret_cast<Copy>(vt[0])(one,nullptr);
  if(registry().find(reinterpret_cast<std::uintptr_t>(two))!=expected)return 3;
  reinterpret_cast<Delete>(vt[4])(source,0);
  auto newer=registry().begin(reinterpret_cast<std::uintptr_t>(source),source[2]);
  if(!newer || newer==expected)return 4;
  unsigned result=17;unsigned success=1;
  if(stage==1)reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(two,&success,reinterpret_cast<void*>(0x123),reinterpret_cast<void*>(0x456));
  else reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(two,&result);
  if(bad || calls!=1 || Invocation::current(registry()) || !healthy())return 5;
  reinterpret_cast<Delete>(vt[4])(one,1);reinterpret_cast<Delete>(vt[4])(two,1);
  if(registry().find(reinterpret_cast<std::uintptr_t>(one)) || registry().find(reinterpret_cast<std::uintptr_t>(two)))return 6;
  registry().erase(reinterpret_cast<std::uintptr_t>(source));
  unsigned expected_copies=populated*(stage==2?4u:6u);
  if(allocated!=freed || inner_copies!=expected_copies || inner_deletes!=expected_copies+2*populated)return 7;
  expected.reset();++cases;
 }
 // Join copies share native destruction with Create, but never its observer.
 auto join_requests=join_tracking_hooks();hooks.install("join_identity",join_requests);
 for(unsigned populated=0;populated<2;++populated)for(unsigned failure=0;failure<4;++failure) {
  unsigned source[24]{};source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b1dc));source[2]=0x12345678;
  for(unsigned offset:{4u,14u})if(populated){source[offset]=unsigned(reinterpret_cast<std::uintptr_t>(inner_vtable));source[offset+1]=offset;source[offset+9]=unsigned(reinterpret_cast<std::uintptr_t>(source+offset));}
  if(!populated && failure>1)continue;
  unsigned char frame_storage[0x100]{};auto frame=frame_storage+0x80;
  ThreadBoundObserver creation_observer(nullptr,nullptr);set_observer(&creation_observer);
  fragment(base+0x1744f,frame,source,0);
  set_observer(nullptr);
  expected=registry().find(reinterpret_cast<std::uintptr_t>(source));
  if(!expected || creation_observer.owner_thread()!=0)return 47;
  allocated=freed=inner_copies=inner_deletes=0;fault=failure;last_outer=nullptr;
  auto vt=reinterpret_cast<std::uintptr_t*>(source[0]);void* one=nullptr;int caught=0;
  try {one=reinterpret_cast<Copy>(vt[0])(source,nullptr);}catch(int value){caught=value;}
  fault=0;
  if(failure) {
   if(caught!=(failure==1?71:72) || allocated!=freed || (last_outer && registry().find(reinterpret_cast<std::uintptr_t>(last_outer))))return 48;
  }else {
   auto two=reinterpret_cast<Copy>(vt[0])(one,nullptr);
   if(registry().find(reinterpret_cast<std::uintptr_t>(one))!=expected || registry().find(reinterpret_cast<std::uintptr_t>(two))!=expected)return 49;
   reinterpret_cast<Delete>(vt[4])(one,1);
   if(registry().find(reinterpret_cast<std::uintptr_t>(one)))return 50;
   reinterpret_cast<Delete>(vt[4])(source,0);
   fragment(base+0x1744f,frame,source,0);
   auto newer=registry().find(reinterpret_cast<std::uintptr_t>(source));
   if(!newer || newer==expected || registry().find(reinterpret_cast<std::uintptr_t>(two))!=expected)return 51;
   reinterpret_cast<Delete>(vt[4])(two,1);
   if(registry().find(reinterpret_cast<std::uintptr_t>(two)) || allocated!=freed)return 52;
  }
  reinterpret_cast<Delete>(vt[4])(source,0);
  if(registry().find(reinterpret_cast<std::uintptr_t>(source)) || !healthy())return 53;
  expected.reset();
 }
 {
  auto parent=registry().begin(0xfff100,0x5555);Invocation outer(registry(),0xfff100);
  for(unsigned mode=0;mode<6;++mode)for(int status:{-17,static_cast<int>(0x80004005u)}) {
   unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b1dc));object[2]=0x12345678;
   join_object=object;join_identity=registry().begin(reinterpret_cast<std::uintptr_t>(object),object[2]);join_mode=mode;join_calls=0;bad=false;
   join_status=status;int result=status,caught=0;
   try {reinterpret_cast<void(__thiscall*)(void*,void*)>(base+0x24fb0)(object,&result);}catch(int value){caught=value;}
   if(bad || caught!=((mode&1)?79:0) || join_calls!=(mode>=2?2u:1u) || Invocation::current(registry())!=parent)return 54;
   registry().erase(reinterpret_cast<std::uintptr_t>(object));join_identity.reset();
  }
  registry().erase(0xfff100);
 }
 if(Invocation::current(registry()))return 55;
 std::cout<<"PASS 12 native Join invocation cases including E_FAIL: exact reference/status forwarding, nested known/unknown identity, exception propagation and restored outer context.\n";
 struct JoinCapture final : JoinBindingObserver {
  Identity attempt;std::string id,type;unsigned calls{};
  void accepted(const Identity& value,const EntityKey& key,std::uintptr_t context) noexcept override {if(context!=0x24680)bad=true;attempt=value;id=key.id;type=key.type;++calls;}
 } capture;
 set_join_binding_observer(&capture);
 for(unsigned chat=0;chat<2;++chat)for(int status:{-1,0,17}) {
  alignas(16) unsigned char service[0x900]{};auto proxy=service+0x2c8;
  unsigned source[24]{};source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b1dc));source[2]=unsigned(reinterpret_cast<std::uintptr_t>(service));
  auto attempt=registry().begin(reinterpret_cast<std::uintptr_t>(source),source[2]);
  char id[]="player",type[]="type";EntityKey key{id,type};
  unsigned char storage[0x200]{};auto frame=storage+0x100;
  auto put=[&](int offset,std::uintptr_t value){memcpy(frame+offset,&value,4);};
  put(-0xb8,0x24680);put(0x38,reinterpret_cast<std::uintptr_t>(source));put(-0x14,reinterpret_cast<std::uintptr_t>(proxy));put(-0x28,reinterpret_cast<std::uintptr_t>(&key));frame[0x3c]=static_cast<unsigned char>(chat);
  *reinterpret_cast<unsigned*>(proxy+0x46c)=0x12345;*reinterpret_cast<unsigned*>(proxy+0x470)=0x67890;
  capture.attempt.reset();capture.id.clear();capture.type.clear();capture.calls=0;bad=false;
  fragment(base+0x3313c,frame,nullptr,static_cast<unsigned>(status));
  const bool accepted=!chat && status>=0;id[0]='X';type[0]='Y';
  if(bad || capture.calls!=unsigned(accepted) || attempt->handle()!=(accepted?0x12345u:0u) || !healthy())return 56;
  if(accepted && (capture.attempt!=attempt || capture.id!="player" || capture.type!="type"))return 57;
  registry().erase(reinterpret_cast<std::uintptr_t>(source));
 }
 set_join_binding_observer(nullptr);
 std::cout<<"PASS 6 native Join submission cases: negative/zero/positive status, chat exclusion, game handle and owned observer key copies.\n";
 {
  rf::multiplayer_lobby_admission::JoinBindings bindings;set_join_binding_observer(&bindings);
  alignas(16) unsigned char service[0x900]{};auto address=reinterpret_cast<std::uintptr_t>(service);
  unsigned source[24]{};source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b1dc));source[2]=unsigned(address);
  unsigned char storage[0x300]{};auto frame=storage+0x180;
  auto put=[&](int offset,std::uintptr_t value){memcpy(frame+offset,&value,4);};
  char id[]="player",type[]="type";EntityKey key{id,type};
  fragment(base+0x1744f,frame,source,0);auto old=registry().find(reinterpret_cast<std::uintptr_t>(source));
  if(bindings.snapshot(old))return 58;
  put(-0xb8,0x24680);put(0x38,reinterpret_cast<std::uintptr_t>(source));put(-0x14,address+0x2c8);put(-0x28,reinterpret_cast<std::uintptr_t>(&key));
  *reinterpret_cast<unsigned*>(service+0x2c8+0x46c)=0x12345;
  fragment(base+0x3313c,frame,nullptr,0);id[0]='X';type[0]='Y';
  auto saved=bindings.snapshot(old);if(!saved || saved->id!="player" || saved->type!="type" || saved->handle!=0x12345)return 59;
  using rf::multiplayer_lobby_admission::JoinCompletionEvent;
  JoinCompletionEvent event{1,0,{"player","type"},0x24680,0x12345};
  for(unsigned scenario=0;scenario<10;++scenario) {
   auto changed=event;auto proxy_address=address+0x2c8;auto identity=old;int dispatch_status=0;
   if(scenario==1)changed.type=0;
   if(scenario==2)changed.result=-1;
   if(scenario==3)dispatch_status=-1;
   if(scenario==4)++proxy_address;
   if(scenario==5)++changed.handle;
   if(scenario==6)++changed.context;
   if(scenario==7)changed.member.id="other";
   if(scenario==8)changed.member.type=nullptr;
   if(scenario==9){identity=std::make_shared<Attempt>(old->generation,address);identity->bind_handle(event.handle);}
   auto match=bindings.successful_completion(identity,proxy_address,dispatch_status,changed);
   if(bool(match)!=(scenario==0))return 67;
  }
  auto wrong_event=event;++wrong_event.context;
  if(bindings.claim_cache_failure(old,address+0x2c8,0,wrong_event))return 68;
  std::atomic<unsigned> claims{};
  auto claim=[&]{if(bindings.claim_cache_failure(old,address+0x2c8,0,event))++claims;};
  std::thread first_claim(claim),second_claim(claim);first_claim.join();second_claim.join();
  if(claims!=1)return 69;
  join_object=source;join_identity=old;join_mode=1;join_calls=0;bad=false;
  join_status=static_cast<int>(0x80004005u);int failure=join_status,caught=0;
  try {reinterpret_cast<void(__thiscall*)(void*,int*)>(base+0x24fb0)(source,&failure);}
  catch(int value){caught=value;}
  if(caught!=79 || bad || join_calls!=1 || bindings.claim_cache_failure(old,address+0x2c8,0,event))return 70;
  using rf::multiplayer_lobby_admission::LeaveScope;
  LeaveScope pending_leave(old,EntityKey{saved->id.c_str(),saved->type.c_str()});
  set_admission_retirement_observer(LeaveScope::retire_service);
  notify_service_retiring(address+1);if(!bindings.snapshot(old))return 60;
  std::thread retiring([&]{notify_service_retiring(address);});retiring.join();
  if(pending_leave.claim_fallback(old) || bindings.successful_completion(old,address+0x2c8,0,event))return 66;
  bindings.started(old);bindings.accepted(old,EntityKey{"player","type"},0x24680);if(bindings.snapshot(old))return 62;
  registry().erase(reinterpret_cast<std::uintptr_t>(source));
  fragment(base+0x1744f,frame,source,0);auto next=registry().find(reinterpret_cast<std::uintptr_t>(source));
  id[0]='p';type[0]='t';fragment(base+0x3313c,frame,nullptr,0);
  if(!bindings.snapshot(next) || bindings.snapshot(old) || bindings.successful_completion(old,address+0x2c8,0,event))return 63;
  if(bindings.claim_cache_failure(old,address+0x2c8,0,event) || !bindings.claim_cache_failure(next,address+0x2c8,0,event)
     || bindings.claim_cache_failure(next,address+0x2c8,0,event))return 71;
  // A newer Create root also supersedes Join ownership before it gets a handle.
  registry().erase(reinterpret_cast<std::uintptr_t>(source));source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b310));
  fragment(base+0x1631b,frame,source,0);
  bindings.accepted(next,key,0x24680);if(bindings.snapshot(next) || !bindings.healthy())return 64;
  if(saved->id!="player" || saved->attempt!=old)return 65;
  registry().erase(reinterpret_cast<std::uintptr_t>(source));set_join_binding_observer(nullptr);set_admission_retirement_observer(nullptr);
  std::cout<<"PASS failure claim: mismatched event, concurrent contenders, throwing native callback and fresh generation.\nPASS 10 completion matching cases plus owned Join binding lifecycle: native root/acceptance, independent strings, unrelated and cross-thread retirement, stale delivery, fresh Join and superseding Create.\n";
 }
 {
  hooks.install("admission_event_test",event_hooks());
  struct AdmissionEvents final : JoinBindingObserver {
   RollbackController* controller{};unsigned events{};RollbackController::Event result{};
   void accepted(const Identity&,const EntityKey&,std::uintptr_t) noexcept override {}
   void event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept override {
    ++events;if(change && change[0]==6)result=controller->completed(change[3],change[1],proxy);
    // Optional observer work must not leak a Win32 error value into the native pump.
    SetLastError(0x9876);
   }
  } admission;
  FailureObserver creation;
  for(unsigned enabled=0;enabled<4;++enabled) {
   alignas(16) unsigned char service[0x900]{};auto address=reinterpret_cast<std::uintptr_t>(service);
   auto proxy=address+0x2c8;auto* game=reinterpret_cast<std::uintptr_t*>(proxy+0x46c);*game=0x12345;
   auto attempt=std::make_shared<Attempt>(enabled+1,address);attempt->bind_handle(*game);
   RollbackController controller(GetCurrentThreadId(),guard_leave,reinterpret_cast<ClearLobby>(base+0x372f0));
   if(!controller.bind(attempt))return 72;
   auto request=controller.request(attempt,"player","type");
   if(request.outcome!=RollbackController::Outcome::pending)return 73;
   admission.controller=&controller;admission.events=0;creation.events=0;clears=0;bad=false;throw_clear=false;
   set_join_binding_observer(enabled&1?&admission:nullptr);set_observer(enabled&2?&creation:nullptr);
   for(unsigned variant=0;variant<5;++variant) {
    // Wrong context/handle/proxy precede matching completion and its duplicate.
    auto context=request.context;auto handle=*game?*game:0x12345u;auto owner=proxy;
    if(variant==0)++context;if(variant==1)++handle;if(variant==2)++owner;
    SetLastError(0x1234);dispatch_leave(context,handle,owner);
    if(GetLastError()!=0x1234 || bad)return 74;
    if(clears!=unsigned((enabled&1) && variant>=3))return 75;
   }
   if(admission.events!=((enabled&1)?5u:0u) || creation.events!=((enabled&2)?5u:0u))return 76;
   if(bool(*game)!=!(enabled&1))return 77;
   set_join_binding_observer(nullptr);set_observer(nullptr);
  }
  hooks.remove("admission_event_test");
  std::cout<<"PASS 20 shared event hook cases: independent Create/Join observers, wrong context/handle/proxy, exactly-once native ClearLobbyData and preserved LastError. SDK Leave controlled.\n";
 }
 {
  for(const auto& segment:admission_fixture::segments)memcpy(base+segment.rva,segment.bytes.data(),segment.bytes.size());
  for(auto r:admission_fixture::relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
  FlushInstructionCache(GetCurrentProcess(),base,0x100000);
  for(const auto& segment:admission_context_fixture::segments)memcpy(base+segment.rva,segment.bytes.data(),segment.bytes.size());
  for(const auto& segment:context_fixture::segments)memcpy(base+segment.rva,segment.bytes.data(),segment.bytes.size());
  for(auto r:context_fixture::relocs)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
  // Synthetic caller frame up to the real dispatcher call site; retain native
  // normal context destruction continuation, then return to the test caller.
  const unsigned char prefix[]={0x55,0x8b,0xec,0x83,0xec,0x40,0x56,0x8b,0xf2,0x89,0x55,0xc8,0x8b,0x45,0x08,0x89,0x45,0xcc,0x8b,0x45,0x0c,0x89,0x45,0xd0,0x8d,0x55,0xd0,0x8b,0x01};
  auto* dispatcher_entry=base+0x31d24-sizeof(prefix);memcpy(dispatcher_entry,prefix,sizeof(prefix));
  const unsigned char tail[]={0x5e,0x8b,0xe5,0x5d,0xc2,0x08,0};memcpy(base+0x31d48,tail,sizeof(tail));
  FlushInstructionCache(GetCurrentProcess(),base,0x100000);
  auto lifetime=rf::multiplayer_callback_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(base));lifetime.resize(1);
  hooks.install("admission_context_lifetime",lifetime);
  hooks.install("admission_recovery_events",event_hooks());
  hooks.install("admission_recovery_cache",rf::multiplayer_lobby_admission::cache_boundary_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
  hooks.install("admission_recovery_outer",rf::multiplayer_lobby_admission::completion_boundary_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
  rf::multiplayer_lobby_admission::set_join_cache_failure_handler(admission_recover);
  for(unsigned binding=0;binding<2;++binding)for(unsigned outer=0;outer<3;++outer)for(admission_case=0;admission_case<14;++admission_case) {
   alignas(16) unsigned char service[0x900]{};auto address=reinterpret_cast<std::uintptr_t>(service);admission_proxy=address+0x2c8;
   auto* game=reinterpret_cast<std::uintptr_t*>(admission_proxy+0x46c);*game=0x12345;
   allocated=freed=0;fault=0;
   unsigned source_storage[24]{};auto* source=outer==2?static_cast<unsigned*>(allocate(0x60)):source_storage;
   source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b1dc));source[2]=unsigned(address);
   Identity identity;
   auto run_recovery=[&](auto& recovery) {
   admission_recovery=&recovery;admission_recovery_call=[&](const auto& failure){return recovery.recover(failure);};
   set_join_binding_observer(&recovery);set_observer(nullptr);
   // Enter both real hook sites; do not directly seed coordinator ownership.
   unsigned char admission_frame_storage[0x300]{};auto admission_frame=admission_frame_storage+0x180;
   auto put_admission=[&](int offset,std::uintptr_t value){memcpy(admission_frame+offset,&value,4);};
   fragment(base+0x1744f,admission_frame,source,0);
   identity=registry().find(reinterpret_cast<std::uintptr_t>(source));
   if(!identity || identity->service!=address || identity->handle())return 103;
   char accepted_id[]="player",accepted_type[]="type";EntityKey accepted_key{accepted_id,accepted_type};
   put_admission(-0xb8,0x24680);put_admission(0x38,reinterpret_cast<std::uintptr_t>(source));
   put_admission(-0x14,admission_proxy);put_admission(-0x28,reinterpret_cast<std::uintptr_t>(&accepted_key));
   fragment(base+0x3313c,admission_frame,nullptr,0);
   if(identity->handle()!=*game || !recovery.healthy())return 104;
   if constexpr(requires {recovery.owner_thread();})if(recovery.owner_thread()!=GetCurrentThreadId())return 105;
   accepted_id[0]='X';accepted_type[0]='Y'; // SDK key storage may expire before completion.
   rf::multiplayer_lobby_admission::JoinCacheFailure failure{source,admission_proxy,{1,0,{"player","type"},0x24680,0x12345},0};
   if(admission_case==8)++failure.event.context;
   join_object=source;join_identity=identity;join_mode=admission_case==4?1:0;join_status=static_cast<int>(0x80004005u);join_calls=0;
   admission_fallbacks=admission_observed=clears=0;admission_context=0;bad=false;throw_clear=false;join_action=admission_error_action;
   int caught=0;bool recovered=false;
   admission_cache_fail=true;
   try {
    if(!outer)recovered=recovery.recover(failure);
    else {
     unsigned char closure_storage[64]{};auto* closure=outer==2?static_cast<unsigned char*>(allocate(0x40)):closure_storage;
     auto* source_ptr=source;auto* event_ptr=&failure.event;
     void* table[5]{nullptr,nullptr,base+0x387a0,nullptr,base+0x38570};auto* table_ptr=table;memcpy(closure,&table_ptr,4);
     memcpy(closure+8,&admission_proxy,4);memcpy(closure+0x34,&source_ptr,4);
     if(outer==2) {
      auto* context=static_cast<unsigned char*>(allocate(0x38));memcpy(context+0x24,&closure,4);context[0x28]=2;
      admission_owned[0]=source;admission_owned[1]=closure;admission_owned[2]=context;
      for(auto& count:admission_frees)count=0;track_admission_frees=true;
      reinterpret_cast<void(__fastcall*)(void*,void*,void*,int)>(dispatcher_entry)(closure,context,event_ptr,failure.dispatch_status);
     } else reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(base+0x387a0)(closure,&event_ptr,&failure.dispatch_status);
     recovered=true;
    }
   }catch(int value){caught=value;}
   admission_cache_fail=false;join_action=nullptr;track_admission_frees=false;
   if(outer==2)for(auto count:admission_frees)if(count!=1)return 85;
   if(outer==2 && (allocated!=3 || freed!=3 || registry().find(reinterpret_cast<std::uintptr_t>(source))))return 84;
   if(bad || caught!=(admission_case==3?82:admission_case==4?79:(outer && admission_case==8)?719:0) || !recovery.healthy())return 78;
   if(join_calls!=unsigned(admission_case!=8) || recovered!=(admission_case!=3 && admission_case!=4 && admission_case!=8))return 79;
   const bool fallback=admission_case==0 || admission_case==4 || admission_case>=9;
   if(admission_fallbacks!=unsigned(fallback) || admission_observed!=unsigned(admission_case>=1 && admission_case<=3))return 80;
   // Complete an old SDK Leave after retirement or after a newer accepted Join.
   // Native address AND handle are reused; only generation may authorize cleanup.
   if(admission_case>=12) {
    if(admission_case==12)notify_service_retiring(address);
    else {
     admission_next=registry().begin(admission_proxy+0x900,address);
     recovery.started(admission_next);*game=0x12345;admission_next->bind_handle(*game);
     recovery.accepted(admission_next,EntityKey{"next-player","type"},0x54321);
    }
    dispatch_leave(admission_context,0x12345,admission_proxy);
    dispatch_leave(admission_context,0x12345,admission_proxy);
    if(*game!=0x12345u)return 102;
   }
   if(fallback && admission_case<10)dispatch_leave(admission_context,0x12345,admission_proxy);
   const bool should_clear=fallback && admission_case<12;
   if(clears!=unsigned(should_clear) || (should_clear && *game))return 81;
   if(admission_case==9 && recovery.recover(failure))return 82;
   if(admission_fallbacks!=unsigned(fallback) || join_calls!=unsigned(admission_case!=8))return 83;
   if(admission_case==6 || admission_case==13) {dispatch_leave(admission_context,0x12345,admission_proxy);registry().erase(admission_proxy+0x900);admission_next.reset();}
   registry().erase(reinterpret_cast<std::uintptr_t>(source));set_join_binding_observer(nullptr);
   admission_recovery=nullptr;admission_recovery_call={};return 0;
   };
   int result;
   if(binding) {
    rf::multiplayer_lobby_admission::ThreadBoundRecovery recovery(admission_fallback_leave,reinterpret_cast<ClearLobby>(base+0x372f0));
    result=run_recovery(recovery);
   } else {
    AdmissionRecovery recovery(GetCurrentThreadId(),admission_fallback_leave,reinterpret_cast<ClearLobby>(base+0x372f0));
    result=run_recovery(recovery);
   }
   if(result)return result;
  }
  admission_recovery=nullptr;rf::multiplayer_lobby_admission::set_join_cache_failure_handler(nullptr);
  hooks.remove("admission_recovery_outer");hooks.remove("admission_recovery_cache");hooks.remove("admission_recovery_events");hooks.remove("admission_context_lifetime");
  std::cout<<"PASS 84 admission recovery coordinator cases, native root/accepted hook entry, owned SDK key copy, explicit owner and delayed thread adapter, late completion after retirement/new accepted root, direct/original outer/detached dispatcher with three original destructors, with original Join callback and native Clear: fallback, observed accepted/rejected/throwing Leave, throwing error callback, retirement, newer root, changed handle, mismatched/duplicate completion, synchronous completion and native clear acknowledgement. SDK controlled.\n";
 }
 hooks.remove("join_identity");
 std::cout<<"PASS 6 Join tracking cases: root, independent copies, reused address, shared deletion, native allocation/copy exceptions and no Create observer notification.\n";
 // Automatic root registration, SDK-return binding, and both native child-construction hooks.
 for(unsigned chat=0;chat<2;++chat)for(unsigned failed=0;failed<2;++failed) {
  unsigned root[24]{};root[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b310));root[2]=0x12345678;
  unsigned char storage[0x600]{},proxy[0x500]{};auto frame=storage+0x300;
  ThreadBoundObserver caller_thread(nullptr,nullptr);set_observer(&caller_thread);
  fragment(base+0x1631b,frame,root,0);set_observer(nullptr);
  if(caller_thread.owner_thread()!=GetCurrentThreadId() || !caller_thread.healthy())return 61;
  expected=registry().find(reinterpret_cast<std::uintptr_t>(root));if(!expected)return 8;
  auto vt=reinterpret_cast<std::uintptr_t*>(root[0]);auto copy=reinterpret_cast<Copy>(vt[0])(root,nullptr);
  auto set=[&](int offset,std::uintptr_t value){memcpy(frame+offset,&value,4);};
  set(-0x30,reinterpret_cast<std::uintptr_t>(proxy));set(0x44,reinterpret_cast<std::uintptr_t>(copy));frame[-0x211]=static_cast<unsigned char>(chat);
  *reinterpret_cast<unsigned*>(proxy+0x46c)=0x20000026;
  fragment(base+0x327ff,frame,nullptr,failed?0x80004005:0);
  if(expected->handle()!=(!chat&&!failed?0x20000026u:0u))return 9;
  if(!chat&&!failed) {
   calls=0;follow_children=true;unsigned result=17;
   reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(copy,&result);
   follow_children=false;
   if(calls!=3 || bad || Invocation::current(registry()))return 10;
  }
  reinterpret_cast<Delete>(vt[4])(copy,1);reinterpret_cast<Delete>(vt[4])(root,0);expected.reset();
  if(!healthy())return 11;
 }
 unsigned exception_cases=0;
 auto parent=registry().begin(0xfff000,0x12345678);
 {
  Invocation outer(registry(),0xfff000);
  for(unsigned stage=0;stage<3;++stage)for(unsigned operation=0;operation<2;++operation)for(unsigned failure=1;failure<=4;++failure) {
   if((operation==0&&failure==4) || (operation==1&&(failure==1 || (stage==2&&failure!=4))))continue;
   unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+tables[stage]));object[2]=0x12345678;
   for(unsigned offset:{4u,14u}) {object[offset]=unsigned(reinterpret_cast<std::uintptr_t>(inner_vtable));object[offset+1]=offset;object[offset+9]=unsigned(reinterpret_cast<std::uintptr_t>(object+offset));}
   expected=registry().begin(reinterpret_cast<std::uintptr_t>(object),object[2]);
   allocated=freed=inner_copies=inner_deletes=calls=0;last_outer=nullptr;bad=false;fault=failure;int caught=0;
   auto vt=reinterpret_cast<std::uintptr_t*>(object[0]);unsigned result=17,success=1;
   try {
    if(!operation)reinterpret_cast<Copy>(vt[0])(object,nullptr);
    else if(stage==1)reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(object,&success,reinterpret_cast<void*>(0x123),reinterpret_cast<void*>(0x456));
    else reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(object,&result);
   } catch(int value) {caught=value;}
   fault=0;
   if(caught!=(failure==1?71:failure==4?74:72) || bad || Invocation::current(registry())!=parent)return 12;
   if(last_outer && registry().find(reinterpret_cast<std::uintptr_t>(last_outer)))return 13;
   if(allocated!=freed || registry().find(reinterpret_cast<std::uintptr_t>(object))!=expected || !healthy())return 14;
   reinterpret_cast<Delete>(vt[4])(object,0);expected.reset();++exception_cases;
  }
 }
 registry().erase(0xfff000);
 if(Invocation::current(registry()) || exception_cases!=16)return 15;
 // Negative completion must still notify rollback if upper handling throws.
 for(unsigned stage=0;stage<3;++stage)for(bool failed:{false,true}) {
  unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+tables[stage]));object[2]=unsigned(expected_service);
  expected=registry().begin(reinterpret_cast<std::uintptr_t>(object),expected_service);
  auto vt=reinterpret_cast<std::uintptr_t*>(object[0]);
  pf_status=update_status=failed?0x80004005u:17u;party_status=!failed;
  unsigned result=pf_status,success=party_status;calls=0;bad=false;fault=4;
  FailureObserver observer;set_observer(&observer);int caught=0;
  try {
   if(stage==1)reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(object,&success,reinterpret_cast<void*>(0x123),reinterpret_cast<void*>(0x456));
   else reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(object,&result);
  }catch(int value){caught=value;}
  set_observer(nullptr);fault=0;pf_status=update_status=17;party_status=true;
  if(caught!=74 || bad || calls!=1 || Invocation::current(registry()) || observer.pf!=(failed&&stage==0?1u:0u) || observer.party!=(failed&&stage==1?1u:0u) || observer.update!=(failed&&stage==2?1u:0u)) {
   std::cerr<<"failure observer exception case stage="<<stage<<" failed="<<failed<<" counts="<<observer.pf<<","<<observer.party<<","<<observer.update<<"\n";return 101;
  }
  reinterpret_cast<Delete>(vt[4])(object,0);expected.reset();
 }
 // Real root/SDK-return/child/invoke/event hooks through the rollback controller.
 auto events=event_hooks();hooks.install("creation_events",events);
 for(unsigned scenario=0;scenario<10;++scenario) {
  alignas(16) unsigned char service[0x900]{};expected_service=reinterpret_cast<std::uintptr_t>(service);
  event_proxy=expected_service+0x2c8;auto game=reinterpret_cast<unsigned*>(event_proxy+0x46c);*game=0x20000026;
  auto version=reinterpret_cast<unsigned*>(event_proxy+0x474);auto updating=reinterpret_cast<unsigned*>(event_proxy+0x498);*version=7;*updating=1;
  std::uintptr_t control[]={reinterpret_cast<std::uintptr_t>(base+0x9c0fc),1,1,0x654321};network_control=control;
  auto bridge_owner=std::make_unique<CreationBridge>(GetCurrentThreadId(),leave_lobby,reinterpret_cast<ClearLobby>(base+0x372f0),control[0]);
  auto& bridge=*bridge_owner;set_observer(&bridge);capture_network=true;
  unsigned root[24]{};root[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b310));root[2]=unsigned(expected_service);
  unsigned char storage[0x600]{};auto frame=storage+0x300;
  fragment(base+0x1631b,frame,root,0);expected=registry().find(reinterpret_cast<std::uintptr_t>(root));
  char id[]="player-id",type[]="title_player_account";EntityKey key{id,type};
  auto set=[&](int offset,std::uintptr_t value){memcpy(frame+offset,&value,4);};
  set(-0x30,event_proxy);set(0x44,reinterpret_cast<std::uintptr_t>(root));set(-0x220,reinterpret_cast<std::uintptr_t>(&key));
  fragment(base+0x327ff,frame,nullptr,0);
  // Borrowed SDK input may change after return; rollback must use its owned copy.
  memset(id,'x',sizeof(id)-1);memset(type,'y',sizeof(type)-1);
  calls=leaves=clears=0;bad=false;rollback_mode=scenario<4?scenario:scenario==9?4:0;throw_clear=false;update_status=0x892362f3;follow_children=true;
  unsigned result=17;auto vt=reinterpret_cast<std::uintptr_t*>(root[0]);
  reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(root,&result);follow_children=false;
  capture_network=false;
  if(!bridge.healthy() || !healthy() || bad || calls!=3 || leaves!=1)return 16;
  auto slot=reinterpret_cast<std::uintptr_t*>(expected_service+0x208);
  if(scenario==1 || scenario==9) {
   // Synchronous Clear retires the generation before the callback returns.
   // A delayed binding must not reacquire its weak client reference.
   if(control[1]!=1 || control[2]!=1 || bridge.network_matches(expected))return 32;
   bridge.network_bound(expected,slot);
   if(control[1]!=1 || control[2]!=1 || bridge.network_matches(expected) || !bridge.healthy())return 34;
  }else {
   if(control[1]!=1 || control[2]!=2 || !bridge.network_matches(expected))return 32;
   auto original_control=slot[1];
   std::uintptr_t replacement[]={control[0],1,1,control[3]};slot[1]=reinterpret_cast<std::uintptr_t>(replacement);
   if(bridge.network_matches(expected))return 33;slot[1]=original_control;
   bridge.network_bound(expected,slot);if(control[2]!=2 || !bridge.network_matches(expected))return 34;
  }
  auto request=bridge.last_request();using O=RollbackController::Outcome;using E=RollbackController::Event;
  if(request.context!=leave_context)return 17;
  bridge.update_failed(expected,static_cast<std::int32_t>(update_status));if(leaves!=1)return 18;
  if(scenario==1 || scenario==9) {if(request.outcome!=O::cleared || clears!=1 || *game)return 19;}
  else if(scenario==2 || scenario==3) {
   if(request.outcome!=(scenario==2?O::rejected:O::unknown))return 20;
   dispatch_leave(leave_context,*game,event_proxy);if(clears || !*game)return 21;
  }else {
   if(request.outcome!=O::pending || clears)return 22;
   dispatch_leave(0x1234,*game,event_proxy);dispatch_leave(leave_context,0x20000066,event_proxy);
   dispatch_leave(leave_context,*game,event_proxy+4);if(clears)return 23;
   if(scenario>=6 && scenario<=8) {
    throw_clear=scenario==7;int caught=0;
    try {dispatch_disconnected(*game,event_proxy);}catch(int value){caught=value;}
    throw_clear=false;
    if(clears!=1 || *game || caught!=(scenario==7?75:0))return 29;
    if(scenario==8) {
     auto newer=registry().begin(0xfff100,expected_service);newer->bind_handle(0x20000026);*game=0x20000026;
     EntityKey fresh{"player-id","title_player_account"};bridge.bound(newer,&fresh);registry().erase(0xfff100);
    }
    dispatch_leave(leave_context,0x20000026,event_proxy);
    if(clears!=1 || bridge.last_event()!=(scenario==6?E::cleared:E::not_current))return 30;
    if(scenario==7 && !*version)return 31; // Native clear threw before its final store.
   }else if(scenario==5) {
    reinterpret_cast<Delete>(vt[4])(root,0);expected.reset();
    if(registry().find(reinterpret_cast<std::uintptr_t>(root)))return 28;
   }
   if(scenario>=6 && scenario<=8) { /* handled above */ }
   else if(scenario==4) {
    auto newer=registry().begin(0xfff100,expected_service);newer->bind_handle(*game);
    EntityKey fresh{"player-id","title_player_account"};bridge.bound(newer,&fresh);
    dispatch_leave(leave_context,*game,event_proxy);
    if(bridge.last_event()!=E::not_current || clears || !*game)return 24;
    registry().erase(0xfff100);
   }else {
    dispatch_leave(leave_context,*game,event_proxy);
    if(bridge.last_event()!=E::cleared || clears!=1 || *game || *version || *updating)return 25;
    dispatch_leave(leave_context,0x20000026,event_proxy);if(clears!=1)return 26;
   }
  }
  if(scenario!=5)reinterpret_cast<Delete>(vt[4])(root,0);
  expected.reset();set_observer(nullptr);
  if(bad || !bridge.healthy())return 27;
  bridge_owner.reset();if(control[1]!=1 || control[2]!=1)return 35;
 }
 hooks.remove("creation_events");
 hooks.remove("creation_constructors");
 hooks.remove("creation_identity");
 // Combine actual Do_call with native service frame, error-stop hook and rollback bridge.
 for(const auto& segment:eh_segments)memcpy(base+segment.rva,segment.bytes.data(),segment.bytes.size());
 for(auto r:eh_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 rf_create_test_original_handler=reinterpret_cast<std::uintptr_t>(base+0x89c98);
 *reinterpret_cast<void**>(base+0x16b86)=reinterpret_cast<void*>(rf_create_test_handler);
 jump(0x16bad,reinterpret_cast<void*>(party_frame));jump(0x16cc3,reinterpret_cast<void*>(party_success));
 party_hook=reinterpret_cast<std::uintptr_t>(base+0x16cb7);party_cleanup=reinterpret_cast<std::uintptr_t>(base+0x1708b);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 auto bundle=rollback_hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("creation_rollback",bundle);
 if(bundle.size()!=16)return 36;
 for(unsigned success=0;success<2;++success)for(party_stage=0;party_stage<3;++party_stage) {
  alignas(16) unsigned char service[0x900]{};auto service_address=reinterpret_cast<std::uintptr_t>(service);
  auto game=reinterpret_cast<unsigned*>(service+0x2c8+0x46c);*game=0x20000026;
  unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b284));object[2]=unsigned(service_address);
  auto identity=registry().begin(reinterpret_cast<std::uintptr_t>(object),service_address);identity->bind_handle(*game);
  CreationBridge bridge(GetCurrentThreadId(),party_leave,reinterpret_cast<ClearLobby>(base+0x372f0));EntityKey key{"player","type"};bridge.bound(identity,&key);set_observer(&bridge);
  party_errors=party_updates=leaves=clears=0;bad=false;throw_clear=false;int caught=0;
  auto vt=reinterpret_cast<std::uintptr_t*>(object[0]);
  try {reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(object,&success,nullptr,nullptr);}catch(int value){caught=value;}
  int expected_exception=party_stage==1?71:success&&party_stage==2?72:0;
  unsigned failed=!success; // Failure is already known even if upper handling throws.
  if(caught!=expected_exception || party_updates!=unsigned(success&&party_stage!=1) || leaves!=failed || !bridge.healthy() || !healthy() || bad)return 37;
  if(failed) {
   // A repeated/delayed Party error remains associated with the same request.
   reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(object,&success,nullptr,nullptr);
   if(leaves!=1 || party_updates || bridge.last_request().outcome!=RollbackController::Outcome::pending)return 38;
   dispatch_leave(leave_context,*game,service_address+0x2c8);
   if(*game || clears!=1 || bridge.last_event()!=RollbackController::Event::cleared)return 39;
  }
  reinterpret_cast<Delete>(vt[4])(object,0);set_observer(nullptr);
 }
 for(unsigned kind=0;kind<2;++kind)for(unsigned scenario=0;scenario<4;++scenario) {
  if(kind==1&&scenario==3)continue;
  alignas(16) unsigned char service[0x900]{};expected_service=reinterpret_cast<std::uintptr_t>(service);
  auto game=reinterpret_cast<unsigned*>(service+0x2c8+0x46c);*game=0x20000026;
  unsigned object[24]{};object[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+0x9b310));object[2]=unsigned(expected_service);
  expected=registry().begin(reinterpret_cast<std::uintptr_t>(object),expected_service);
  CreationBridge bridge(GetCurrentThreadId(),pf_error_leave,reinterpret_cast<ClearLobby>(base+0x372f0));EntityKey key{"player","type"};
  if(scenario!=1){expected->bind_handle(*game);bridge.bound(expected,&key);}
  if(scenario==2){auto next=std::make_shared<Attempt>(expected->generation+1,expected_service);next->bind_handle(*game);bridge.bound(next,&key);}
  set_observer(&bridge);calls=leaves=clears=0;bad=false;pf_status=kind?0:0x80004005;inject_client_null=kind!=0;fault=scenario==3?4:0;
  auto vt=reinterpret_cast<std::uintptr_t*>(object[0]);int caught=0;
  try {reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(object,&pf_status);}catch(int e){caught=e;}
  fault=0;
  if(caught!=(scenario==3?74:0) || calls!=unsigned(scenario!=2) || bad || !healthy() || !bridge.healthy() || leaves!=unsigned(scenario==0 || scenario==3))return 40;
  if(scenario==0 || scenario==3) {
   bridge.party_failed(expected);bridge.update_failed(expected,-1);bridge.pf_failed(expected,-1);bridge.client_failed(expected);
   if(leaves!=1)return 41;
   dispatch_leave(leave_context,*game,expected_service+0x2c8);if(*game || clears!=1)return 42;
  }else if(!*game || clears)return 43;
  reinterpret_cast<Delete>(vt[4])(object,0);set_observer(nullptr);expected.reset();inject_client_null=false;pf_status=17;
 }
 for(unsigned stage=0;stage<3;++stage)for(unsigned condition=0;condition<7;++condition) {
  alignas(16) unsigned char service[0x900]{};expected_service=reinterpret_cast<std::uintptr_t>(service);
  auto game=reinterpret_cast<unsigned*>(service+0x2c8+0x46c);*game=0x20000026;
  unsigned source[24]{};source[0]=unsigned(reinterpret_cast<std::uintptr_t>(base+tables[stage]));source[2]=unsigned(expected_service);
  for(unsigned offset:{4u,14u}){source[offset]=unsigned(reinterpret_cast<std::uintptr_t>(inner_vtable));source[offset+1]=offset;source[offset+9]=unsigned(reinterpret_cast<std::uintptr_t>(source+offset));}
  calls=party_updates=party_errors=allocated=freed=inner_copies=inner_deletes=0;bad=false;party_stage=0;update_status=pf_status=17;
  expected=registry().begin(reinterpret_cast<std::uintptr_t>(source),expected_service);
  auto vt=reinterpret_cast<std::uintptr_t*>(source[0]);auto copy=reinterpret_cast<Copy>(vt[0])(source,nullptr);reinterpret_cast<Delete>(vt[4])(source,0);
  CreationBridge bridge(GetCurrentThreadId(),guard_leave,reinterpret_cast<ClearLobby>(base+0x372f0));EntityKey key{"player","type"};
  if(condition!=5){expected->bind_handle(*game);bridge.bound(expected,&key);}
  if(condition==1){auto newer=std::make_shared<Attempt>(expected->generation+1,expected_service);newer->bind_handle(*game);bridge.bound(newer,&key);}
  if(condition==2)bridge.party_failed(expected);
  if(condition==3)*game=0x20000066;
  if(condition==4)*game=0;
  set_observer(&bridge);
  if(condition==6){reinterpret_cast<ClearLobby>(base+0x372f0)(service+0x2c8,*game);*game=0x20000026;}
  unsigned prior_copies=inner_copies;unsigned success=1,result=17;
  if(stage==1)reinterpret_cast<void(__thiscall*)(void*,void*,void*,void*)>(vt[2])(copy,&success,nullptr,nullptr);
  else reinterpret_cast<void(__thiscall*)(void*,void*)>(vt[2])(copy,&result);
  bool accepted=condition==0||condition==5;
  if((stage==1?party_updates:calls)!=unsigned(accepted) || inner_copies-prior_copies!=(accepted&&stage!=2?2u:0u) || Invocation::current(registry()) || bad || !bridge.healthy())return 44;
  reinterpret_cast<Delete>(vt[4])(copy,1);
  if(allocated!=freed || inner_deletes!=inner_copies+2 || registry().find(reinterpret_cast<std::uintptr_t>(copy)))return 45;
  set_observer(nullptr);expected.reset();
 }
 hooks.remove("creation_rollback");VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" native callback chains plus 4 automatic construction/handle cases with 13 real hooks: copy-of-copy, old generation after address reuse, invoke context, nested callback ownership and deletion. SDK bodies and allocation replaced; 16 C++ exception cases use native EH cleanup and restore invocation context. Ten integrated initial-update rollback cases use 15 hooks, owned entity snapshots, native Disconnected callback, ClearLobbyData and weak client capture; SDK/cache/string callees remain stubs. Six additional native Party-frame/Do_call cases use the full 16-hook bundle: failure stops before update, rollback is once-only, native exceptions propagate and known failed completions still roll back. Six additional throwing-handler observer cases verify one failure notification and unchanged exception propagation, with no rollback for successful status. Seven PF/client-null cases cover owned/unbound/stale attempts and PF exceptions; all failure sources share one request. Twenty-one callback-entry gate cases verify current/unbound forwarding and stale/rollback/changed-handle/retired suppression before native copies, with original callback destruction.\n";
 return 0;
} catch(const std::exception& error) {std::cerr<<"Fixture failure: "<<error.what()<<"\n";return 100;}
