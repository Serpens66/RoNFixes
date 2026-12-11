#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_lobby_admission/join_recovery.hpp"
#include <windows.h>
#include <string>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <new>
#include <cstdlib>
#include <thread>
#include <functional>
namespace {
thread_local unsigned fail_allocation = 0;
}
void* operator new(std::size_t count) {
 if(fail_allocation && --fail_allocation==0)throw std::bad_alloc();
 if(auto* memory=std::malloc(count?count:1))return memory;
 throw std::bad_alloc();
}
void operator delete(void* memory) noexcept {std::free(memory);}
void operator delete(void* memory,std::size_t) noexcept {std::free(memory);}
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
unsigned char* base;unsigned notifications,getters;const char* incomingId;const char* numeric;
struct Entity{const char* id;const char* type;};Entity owner{"owner","title_player_account"};
long __stdcall id_get(void*,const char** out){++getters;*out=incomingId;return 0;}
long __stdcall owner_get(void*,const Entity** out){++getters;*out=&owner;return 0;}
long __stdcall members_get(void*,unsigned* n,const Entity** out){++getters;*n=0;*out=nullptr;return 0;}
long __stdcall max_get(void*,unsigned* n){++getters;*n=8;return 0;}
long __stdcall connection_get(void*,const char** out){++getters;*out="connection";return 0;}
const char* searchKeys[]={"number_key1","string_key10","string_key11"};const char* privateKeys[]={"1"};
long __stdcall search_keys(void*,unsigned* n,const char*** out){++getters;*n=3;*out=searchKeys;return 0;}
long __stdcall private_keys(void*,unsigned* n,const char*** out){++getters;*n=1;*out=privateKeys;return 0;}
long __stdcall search_value(void*,const char* k,const char** out){++getters;*out=!strcmp(k,"number_key1")?numeric:!strcmp(k,"string_key10")?"Lobby":"EOP";return 0;}
long __stdcall private_value(void*,const char*,const char** out){++getters;*out="EOP";return 0;}
void __fastcall completed(void*,void*,long* result){check(*result==0,"completion result");++notifications;}
struct Patch{void** slot;void* saved;Patch(unsigned n,void* f):slot((void**)(base+n)),saved(*slot){set(f);}void set(void*f){DWORD old,tmp;check(VirtualProtect(slot,4,PAGE_READWRITE,&old)!=0,"protect");*slot=f;check(VirtualProtect(slot,4,old,&tmp)!=0,"restore protection");}~Patch(){set(saved);}};

namespace ca=rf::multiplayer_creation_attempt;
namespace admission=rf::multiplayer_lobby_admission;
admission::JoinRecovery* activeRecovery;unsigned failures,leaves,clears;std::uintptr_t pending;
unsigned fail_preparation_at;
bool recover(const admission::JoinCacheFailure& failure){
 struct ClearFault {~ClearFault(){fail_allocation=0;}} clear;
 fail_allocation=fail_preparation_at;
 return activeRecovery->recover(failure);
}
std::function<void()> failureAction;
void __fastcall failure_callback(void*,void*,std::int32_t* result){check(*result<0,"one error result");++failures;if(failureAction)failureAction();}
std::int32_t __stdcall leave_boundary(std::uintptr_t handle,const ca::EntityKey* key,void* context){
 check(handle==0x5678&&!strcmp(key->id,"owner")&&!strcmp(key->type,"title_player_account"),"owned leave identity");++leaves;pending=(std::uintptr_t)context;return 0;
}
void __fastcall clear_boundary(void* proxy,void*,std::uintptr_t handle){
 check(handle==0x5678,"clear old handle");++clears;
 ((void(__thiscall*)(void*,std::uintptr_t))(base+0x372f0))(proxy,handle);
}
// Only the SDK event source, absent internal receiver and unrelated ticks are controlled.
void* eventBatch[1];unsigned eventStarts,eventFinishes;
long __stdcall start_events(void*,unsigned* count,void*** events){++eventStarts;*count=1;*events=eventBatch;return 0;}
long __stdcall finish_events(void*,unsigned count,void** events){check(count==1&&events==eventBatch,"same event batch returned");++eventFinishes;return 0;}
int __cdecl mutex_stub(void*){return 0;}
unsigned __cdecl hash_stub(void*){return 0;}
void* __fastcall lookup_stub(void*,void*,unsigned* out,void*,unsigned){out[0]=out[1]=0;return out;}
void __fastcall tick_stub(void*,void*){}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);auto path=std::filesystem::canonical(argv[1]);auto identity=rf::inspect_binary(path);
 check(identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1&&identity.machine==0x14c,"identity");
 base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 Patch a(0x9820c,(void*)id_get),b(0x981e0,(void*)owner_get),c(0x98204,(void*)members_get),d(0x981f8,(void*)max_get),e(0x98208,(void*)connection_get),f(0x981e4,(void*)search_keys),g(0x981e8,(void*)search_value),h(0x981ec,(void*)private_keys),i(0x98200,(void*)private_value);
 auto ctor=(void*(__thiscall*)(void*))(base+0xb830);auto dtor=(void(__thiscall*)(void*))(base+0xbb20);
 unsigned cases=0;
 for(bool chat:{false,true})for(unsigned fault=0;fault<4;++fault){
  alignas(4) unsigned char storage[0x500]{};auto manager=storage+0x88;auto game=manager+0x18;auto room=manager+0x184;ctor(game);ctor(room);
  *reinterpret_cast<std::string*>(game+0x11c)="old-game";*reinterpret_cast<std::string*>(room+0x11c)="old-chat";game[0xd0]=room[0xd0]=1;
  auto selected=chat?room:game;auto other=chat?game:room;const std::string prior=chat?"old-chat":"old-game",untouched=chat?"old-game":"old-chat";
  std::string invalid(1,char(0xff));incomingId=fault==3?invalid.c_str():"incoming";numeric=fault==1?"not-a-number":fault==2?"2147483648":"8";
  unsigned closure[16]{};closure[2]=(unsigned)storage;closure[14]=chat;
  void* table[]={nullptr,nullptr,(void*)completed};void** callback=table;closure[13]=(unsigned)&callback;
  unsigned event[6]={1,0,(unsigned)owner.id,(unsigned)owner.type,0x1234,0x5678};void* eventPtr=event;long status=0;
  notifications=getters=0;unsigned caught=0;
  try{((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&eventPtr,&status);}
  catch(const std::invalid_argument&){caught=1;}catch(const std::out_of_range&){caught=2;}catch(const std::range_error&){caught=3;}
  check(caught==fault,"actual native conversion exception class");check(getters==11,"controlled successful getter path");
  check(notifications==(fault?0u:1u),"failed refresh skips completion");
  check(*reinterpret_cast<std::string*>(selected+0x11c)==(fault?prior:"incoming"),"prior snapshot retained on conversion failure");
  check(*reinterpret_cast<std::string*>(other+0x11c)==untouched,"other lobby untouched");
  incomingId="incoming";numeric="8";notifications=0;
  ((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&eventPtr,&status);
  check(notifications==1&&*reinterpret_cast<std::string*>(selected+0x11c)=="incoming","repaired retry publishes");
  dtor(game);dtor(room);++cases;
 }

 rf::HookManager hooks(base,identity.image_size);
 hooks.install("cache_boundary",admission::cache_boundary_hooks_at((std::uintptr_t)base));
 hooks.install("completion",admission::completion_boundary_hooks_at((std::uintptr_t)base));
 admission::set_join_cache_failure_handler(recover);
 hooks.install("event_observation",ca::event_hooks());
 Patch start(0x981b8,(void*)start_events),finish(0x981b0,(void*)finish_events),hash(0x98234,(void*)hash_stub),lock(0x98058,(void*)mutex_stub),unlock(0x98054,(void*)mutex_stub);
 std::vector<rf::HookRequest> boundaries;
 for(auto [rva,target]:{std::pair<unsigned,void*>{0x38b00,(void*)lookup_stub},{0x39170,(void*)tick_stub},{0x37880,(void*)tick_stub},{0x35f90,(void*)tick_stub}})
  boundaries.push_back({"offline_"+std::to_string(rva),rva,{base+rva,base+rva+6},rf::HookKind::inline_hook,target});
 hooks.install("offline_boundaries",boundaries);
 unsigned composed=0;
 for(bool disconnectedFirst:{false,true})for(bool nativeDispatch:{false,true})for(unsigned fault=1;fault<=3;++fault)for(bool replace:{false,true}){
  alignas(4) unsigned char service[0xa00]{};auto proxy=service+0x2c8;auto manager=proxy+0x88;auto game=manager+0x18;auto room=manager+0x184;ctor(game);ctor(room);
  *reinterpret_cast<std::string*>(game+0x11c)="old-game";game[0xd0]=1;
  auto handle=(std::uintptr_t*)(proxy+0x46c);*handle=0x5678;
  // Construct the native string field before exercising actual ClearLobbyData.
  auto invitation=new(proxy+0x480) std::wstring(L"pending");
  auto version=reinterpret_cast<unsigned*>(proxy+0x474);*version=42;proxy[0x498]=1;
  auto chatHandle=reinterpret_cast<std::uintptr_t*>(proxy+0x470);*chatHandle=0x2468;
  *reinterpret_cast<std::string*>(room+0x11c)="old-chat";
  unsigned closure[16]{};closure[2]=(unsigned)proxy;
  void* table[]={nullptr,nullptr,(void*)failure_callback};void** callback=table;closure[13]=(unsigned)&callback;
  unsigned event[6]={1,0,(unsigned)owner.id,(unsigned)owner.type,0x1234,0x5678};void* ptr=event;long status=0;
  admission::JoinRecovery coordinator(GetCurrentThreadId(),leave_boundary,(ca::ClearLobby)clear_boundary);activeRecovery=&coordinator;
  ca::set_join_binding_observer(&coordinator);
  unsigned sentinel[3]{};sentinel[0]=sentinel[1]=(unsigned)sentinel;
  *reinterpret_cast<unsigned*>(proxy+0x60)=(unsigned)sentinel;
  eventStarts=eventFinishes=0;
  auto identity=ca::registry().begin((std::uintptr_t)&callback,(std::uintptr_t)service);check(identity&&identity->bind_handle(0x5678),"bound attempt");
  coordinator.started(identity);coordinator.accepted(identity,ca::EntityKey{owner.id,owner.type},0x1234);
  std::string invalid(1,char(0xff));incomingId=fault==3?invalid.c_str():"incoming";numeric=fault==1?"not-a-number":fault==2?"2147483648":"8";
  failures=leaves=clears=0;pending=0;
  ((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&ptr,&status);
  check(coordinator.healthy()&&failures==1&&leaves==1&&clears==0&&pending&&*handle==0x5678,"one error and pending leave");
  check(*reinterpret_cast<std::string*>(game+0x11c)=="old-game","failed incoming snapshot not published");
  const auto nextAddress=(std::uintptr_t)(service+0x900);
  if(replace){auto next=ca::registry().begin(nextAddress,(std::uintptr_t)service);check(next&&next->bind_handle(0x9abc),"new attempt");coordinator.started(next);*handle=0x9abc;*reinterpret_cast<std::string*>(game+0x11c)="new-game";coordinator.accepted(next,ca::EntityKey{owner.id,owner.type},0x9876);}
  // Native Disconnected independently clears the handle and acknowledges through the shared hook.
  unsigned disconnectedClosure[2]={0,(unsigned)proxy};unsigned disconnectedEvent[2]={0,0x5678};
  void* disconnectedPtr=disconnectedEvent;long disconnectedStatus=0;
  auto disconnected=[&]{((void(__thiscall*)(void*,void**,long*))(base+0x38fc0))(disconnectedClosure,&disconnectedPtr,&disconnectedStatus);};
  if(disconnectedFirst)disconnected();
  std::uintptr_t completion[]={6,0x5678,0,pending};
  eventBatch[0]=completion;
  if(nativeDispatch)((void(__thiscall*)(void*))(base+0x31500))(proxy);
  else coordinator.event((std::uintptr_t)proxy,completion);
  check(clears==((replace||disconnectedFirst)?0u:1u)&&*handle==(replace?0x9abcu:0u),"late result respects new owner");
  check(*reinterpret_cast<std::string*>(game+0x11c)==(replace?std::string("new-game"):*reinterpret_cast<std::string*>(base+0xc359c)),"original cache reset or newer snapshot retained");
  check(*version==(replace?42u:0u)&&proxy[0x498]==(replace?1:0),"original version and updating flag reset");
  check(*invitation==(replace?std::wstring(L"pending"):*reinterpret_cast<std::wstring*>(base+0xc381c)),"original invitation reset");
  check(*chatHandle==0x2468&&*reinterpret_cast<std::string*>(room+0x11c)=="old-chat","chat handle and cache untouched");
  eventBatch[0]=completion;
  if(nativeDispatch)((void(__thiscall*)(void*))(base+0x31500))(proxy);
  else coordinator.event((std::uintptr_t)proxy,completion);check(clears==((replace||disconnectedFirst)?0u:1u),"duplicate event no extra clear");
  disconnected();
  check(*handle==(replace?0x9abcu:0u)&&*reinterpret_cast<std::string*>(game+0x11c)==(replace?std::string("new-game"):*reinterpret_cast<std::string*>(base+0xc359c)),"late original Disconnected preserves newer root or cleared state");
  check(eventStarts==(nativeDispatch?2u:0u)&&eventFinishes==eventStarts,"original Update returns each event batch once");
  check(*reinterpret_cast<unsigned*>(proxy+0x64)==0&&sentinel[0]==(unsigned)sentinel&&sentinel[1]==(unsigned)sentinel,"unregistered recovery context leaves dispatcher empty");
  check(coordinator.healthy(),"observer remains healthy");
  ca::set_join_binding_observer(nullptr);
  ca::registry().erase((std::uintptr_t)&callback);if(replace)ca::registry().erase(nextAddress);
  activeRecovery=nullptr;invitation->~basic_string();dtor(game);dtor(room);++composed;
 }
 unsigned retiredCases=0;
 for(bool duringCallback:{false,true})for(bool callbackThrows:{false,true})for(bool crossThread:{false,true})for(unsigned fault=1;fault<=3;++fault){
  auto service=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));check(service,"retirement service storage");
  auto proxy=service+0x2c8;auto manager=proxy+0x88;auto game=manager+0x18;auto room=manager+0x184;ctor(game);ctor(room);
  *reinterpret_cast<std::string*>(game+0x11c)="old-game";game[0xd0]=1;*reinterpret_cast<std::uintptr_t*>(proxy+0x46c)=0x5678;
  unsigned closure[16]{};closure[2]=(unsigned)proxy;void* table[]={nullptr,nullptr,(void*)failure_callback};void** callback=table;closure[13]=(unsigned)&callback;
  unsigned event[6]={1,0,(unsigned)owner.id,(unsigned)owner.type,0x1234,0x5678};void* ptr=event;long status=0;
  admission::JoinRecovery coordinator(GetCurrentThreadId(),leave_boundary,(ca::ClearLobby)clear_boundary);activeRecovery=&coordinator;ca::set_join_binding_observer(&coordinator);
  auto identity=ca::registry().begin((std::uintptr_t)&callback,(std::uintptr_t)service);check(identity&&identity->bind_handle(0x5678),"retirement bound attempt");
  coordinator.started(identity);coordinator.accepted(identity,ca::EntityKey{owner.id,owner.type},0x1234);
  std::string invalid(1,char(0xff));incomingId=fault==3?invalid.c_str():"incoming";numeric=fault==1?"not-a-number":fault==2?"2147483648":"8";
  failures=leaves=clears=0;pending=0;
  DWORD previous{},unused{};
  auto retire=[&]{ca::notify_service_retiring((std::uintptr_t)service);};
  auto retireAndProtect=[&]{
   if(crossThread){std::thread worker(retire);worker.join();}else retire();
   check(VirtualProtect(service,0x1000,PAGE_NOACCESS,&previous)!=0,"protect retired service");
  };
  // The upper callback may destroy the service before recovery regains control.
  failureAction=[&]{if(duringCallback)retireAndProtect();if(callbackThrows)throw 73;};
  int caught=0;try{((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&ptr,&status);}catch(int e){caught=e;}
  failureAction={};check(caught==(callbackThrows?73:0),"upper exception preserved after retirement");
  check(failures==1&&leaves==(duringCallback?0u:1u)&&bool(pending)==!duringCallback&&!clears,"fallback revoked by retirement inside error callback");
  if(!duringCallback)retireAndProtect();
  std::uintptr_t completion[]={6,0x5678,0,pending};coordinator.event((std::uintptr_t)proxy,completion);coordinator.event((std::uintptr_t)proxy,completion);
  admission::JoinCacheFailure retry{&callback,(std::uintptr_t)proxy,{1,0,{owner.id,owner.type},0x1234,0x5678},0};
  check(!coordinator.recover(retry)&&failures==1&&leaves==(duringCallback?0u:1u)&&clears==0,"retired service receives no reads/callouts/duplicate notification");
  check(coordinator.healthy()==!crossThread,"cross-thread retirement latches failure after revocation");
  check(VirtualProtect(service,0x1000,previous,&unused)!=0,"restore fixture storage");
  ca::set_join_binding_observer(nullptr);ca::registry().erase((std::uintptr_t)&callback);activeRecovery=nullptr;dtor(game);dtor(room);check(VirtualFree(service,0,MEM_RELEASE)!=0,"free retired fixture");++retiredCases;
 }
 std::cout<<"PASS "<<retiredCases<<" original refresh failures with retirement during/after returning/throwing error callback; same/cross-thread retirement and inaccessible storage; revoked fallback and late/duplicate recovery avoid retired memory\n";
 for(unsigned preparationAllocation=1;preparationAllocation<=3;++preparationAllocation){
  alignas(4) unsigned char service[0xa00]{};
  auto* proxy=service+0x2c8;
  auto* game=proxy+0xa0;
  auto* room=proxy+0x20c;
  ctor(game);ctor(room);
  *reinterpret_cast<std::string*>(game+0x11c)="old-game";
  game[0xd0]=1;
  *reinterpret_cast<std::uintptr_t*>(proxy+0x46c)=0x5678;
  unsigned closure[16]{};closure[2]=(unsigned)proxy;
  void* table[]={nullptr,nullptr,(void*)failure_callback};void** callback=table;closure[13]=(unsigned)&callback;
  unsigned event[6]={1,0,(unsigned)owner.id,(unsigned)owner.type,0x1234,0x5678};void* ptr=event;long status=0;
  admission::JoinRecovery coordinator(GetCurrentThreadId(),leave_boundary,(ca::ClearLobby)clear_boundary);
  activeRecovery=&coordinator;
  const auto attempt=ca::registry().begin((std::uintptr_t)&callback,(std::uintptr_t)service);
  check(attempt&&attempt->bind_handle(0x5678),"allocation fault bound attempt");
  coordinator.started(attempt);coordinator.accepted(attempt,ca::EntityKey{owner.id,owner.type},0x1234);
  incomingId="incoming";numeric="not-a-number";
  failures=leaves=clears=0;pending=0;
  fail_preparation_at=preparationAllocation;
  bool original_exception=false;
  try {((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&ptr,&status);}
  catch(const std::invalid_argument&) {original_exception=true;}
  fail_preparation_at=0;
  ca::registry().erase((std::uintptr_t)&callback);activeRecovery=nullptr;
  dtor(game);dtor(room);
  check(original_exception,"pre-claim recovery failure preserves original cache exception");
  check(!coordinator.healthy()&&!failures&&!leaves&&!clears&&!pending,"failed preparation sent no notification or SDK request");
 }
 std::cout<<"PASS three recovery preparation allocation faults preserve the native cache exception\n";
 admission::set_join_cache_failure_handler(nullptr);hooks.remove("offline_boundaries");hooks.remove("event_observation");hooks.remove("completion");hooks.remove("cache_boundary");check(hooks.count()==0,"hooks removed");
 std::cout<<"PASS "<<composed<<" original-refresh recovery cases: one error/leave, delayed and duplicate completion, newer root protected; original ClearLobbyData/cache/flags/invitation and full Update event observation plus original Disconnected before/after Leave verified; SDK controlled\n";
 std::cout<<"PASS "<<cases<<" original Join and initial refresh cases plus repaired retries; SDK getters controlled; no game/network\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
