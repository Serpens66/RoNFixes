#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_update_completion/lifetime.hpp"
#include <set>
#include <unordered_map>
#include "fixes/multiplayer_text_codec/native_transport_writer.hpp"
#include "fixes/multiplayer_text_codec/native_result.hpp"
#include "fixes/multiplayer_text_codec/native_update_registration.hpp"
#include <cstring>
#include "fixes/multiplayer_text_codec/update_submission.hpp"
#include "fixes/multiplayer_update_completion/callback_owner.hpp"
#include <iostream>
#include <thread>
#include <stdexcept>
using byte=unsigned char;
void check(bool b,const char*s){if(!b){std::cerr<<"CHECK FAILED: "<<s<<"\n";throw std::runtime_error(s);}}
template<class T>T& at(void*p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
unsigned calls=0,writerHits=0,destroys=0;long result=0;
unsigned liveCallbacks=0;bool throwNotification=false;bool failCopy=false;unsigned writerKind=0;
struct Payload {void** table;unsigned marker;unsigned heap;};
void* __fastcall copySpy(void* self,void*,void* storage){
 auto source=static_cast<Payload*>(self);check(source->marker==0x12345678,"copy live callable");
 auto target=source->heap?new Payload:static_cast<Payload*>(storage);check(target,"inline destination provided");
 *target=*source;++liveCallbacks;return target;
}
void __fastcall destroySpy(void* self,void*,bool heap){
 auto payload=static_cast<Payload*>(self);check(payload->marker==0x12345678&&heap==bool(payload->heap),"native storage destruction contract");
 payload->marker=0;--liveCallbacks;++destroys;if(heap)delete payload;
}
void __fastcall notify(void* self,void*,const long* error){
 check(static_cast<Payload*>(self)->marker==0x12345678,"notification live callable");
 ++calls;result=*error;if(throwNotification){if(writerKind==8)throw std::range_error("early recipient");throw 719;}
}
using Owner=rf::multiplayer_update_completion::CallbackOwner;
void* serviceInvoke;
void deliver(Owner retained){long error=static_cast<long>(0x8007000eUL);
 reinterpret_cast<void(__thiscall*)(void*,long*)>(serviceInvoke)(retained.get(),&error);
}
int __cdecl noop(void*){return 0;}
using Submission=rf::multiplayer_text_codec::UpdateSubmission;
void* registrationReturn;
void __cdecl registered(void* dispatcher,void* token){Submission::registered(dispatcher,token);}
__declspec(naked)void registrationEntry(){__asm {
 pushfd
 pushad
 push eax
 push dword ptr[ebp-530h]
 call registered
 add esp,8
 popad
 popfd
 mov dword ptr[ebp-510h],eax
 jmp dword ptr[registrationReturn]
}}
namespace codec=rf::multiplayer_text_codec;
codec::ArrayAllocator nativeAllocator;
unsigned privateHits=0,privateAllocations=0;void* originalArrayFree;void* (__cdecl* originalArrayAllocate)(size_t);
std::set<void*> transportAllocations;
void __cdecl arrayFree(void* p){transportAllocations.erase(p);reinterpret_cast<void(__cdecl*)(void*)>(originalArrayFree)(p);}
void* __cdecl arrayAllocate(size_t n){if(privateHits&&writerKind>=6&&++privateAllocations==2){if(writerKind==7)return nullptr;throw std::bad_alloc();}auto p=originalArrayAllocate(n);if(p){try{transportAllocations.insert(p);}catch(...){arrayFree(p);throw;}}return p;}
codec::Properties* __fastcall privateWriter(codec::Properties* output,void*,const void* map){
 ++privateHits;return codec::write_native_transport(output,map,codec::PacketSpace::private_data,codec::TransportOperation::update,{},nativeAllocator);
}
codec::Properties* __fastcall publicWriter(codec::Properties* output,void*,const void* map,
 int first,int second,int third,int type,const void* a,const void* c,const void* owner,const void* d,int ninth){
 ++writerHits;
 return codec::write_native_transport_public_arguments(output,map,first,second,third,type,a,c,owner,d,ninth,codec::TransportOperation::update,nativeAllocator);
}

// Only the new populated-cache cases use these ordinary synthetic player fields.
constexpr unsigned firstPopulatedMemberCase = 18;
constexpr unsigned lastPopulatedMemberCase = 21;
using MemberFields = std::unordered_map<std::string,std::string>;
using MemberCache = std::unordered_map<std::string,MemberFields>;
byte* nativeBase;
unsigned populatedMemberCases=0,memberBufferChecks=0;

void nativeAssign(void* target,const char* text,unsigned length){
 reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(nativeBase+0x2770)(target,text,length);
}
void nativeDestroyPair(void* target){
 reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0x9510)(target);
}
void* nativeMemberIndex(void* map,const void* key){
 return reinterpret_cast<void*(__thiscall*)(void*,const void*)>(nativeBase+0x6dd0)(map,key);
}

void addCachedMember(void* lobby,std::string_view id,const MemberFields& attributes){
 struct Member {
  alignas(8) byte storage[0xe8]{};
  Member(){reinterpret_cast<void*(__thiscall*)(void*)>(nativeBase+0x6780)(storage);}
  ~Member(){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0x6110)(storage);}
 } member;
 nativeAssign(member.storage+0x84,id.data(),static_cast<unsigned>(id.size()));
 // The native member owns this map before and after the helper borrows it.
 codec::NativeResult fields(member.storage+0x64,{nullptr,nativeDestroyPair,nativeAssign,nativeMemberIndex});
 try{
  for(const auto& [key,value]:attributes)fields.set(key,value);
 }catch(...){
  fields.release_to_native();
  throw;
 }
 fields.release_to_native();
 reinterpret_cast<void(__thiscall*)(void*,void*)>(nativeBase+0x5050)(lobby,member.storage);
}

std::string readNativeString(byte* data){
 const auto size=at<unsigned>(data,16);
 check(size<100,"fixture native short text");
 const auto text=at<unsigned>(data,20)<16?reinterpret_cast<const char*>(data):at<const char*>(data,0);
 return {text,size};
}

void readMemberNode(byte* node,byte* sentinel,MemberCache& members){
 if(node==sentinel)return;
 check(members.size()<2,"fixture member tree bound");
 auto [member,added]=members.try_emplace(readNativeString(node+0x94));
 check(added,"unique cached member identity");
 const auto listHead=at<byte*>(node,0x78);
 for(auto field=at<byte*>(listHead,0);field!=listHead;field=at<byte*>(field,0)){
  auto& attrs=member->second;
  check(attrs.size()<3&&attrs.emplace(readNativeString(field+8),readNativeString(field+32)).second,"fixture member attribute bound");
 }
 readMemberNode(at<byte*>(node,0),sentinel,members);
 readMemberNode(at<byte*>(node,8),sentinel,members);
}

MemberCache readMemberCache(void* lobby){
 auto head=at<byte*>(lobby,0x114);
 MemberCache members;
 readMemberNode(at<byte*>(head,4),head,members);
 check(members.size()==at<unsigned>(lobby,0x118),"complete cache snapshot");
 return members;
}

// Native Update copies public count/keys/values to SDK DTO +0x10/+0x14/+0x18
// at RVAs 35236..3524b; inspect while original stack-owned buffers are alive.
unsigned sdkCalls=0;void* sdkToken=nullptr;
long __stdcall sdkAdapter(void*,void*,void* dto,void* memberDto,void* token){
 ++sdkCalls;sdkToken=token;
 if(writerKind>=14){
  check(!dto&&memberDto,"non-owner submits member data only");auto n=at<unsigned>(memberDto,0);check(n>0&&n<100,"native member property count");
  auto keys=at<char**>(memberDto,4),values=at<char**>(memberDto,8);
  if(writerKind>=firstPopulatedMemberCase){
   MemberFields emitted;
   check(transportAllocations.contains(keys)&&transportAllocations.contains(values),"native member output pointer arrays tracked");
   memberBufferChecks+=2;
   for(unsigned i=0;i<n;++i){
    check(keys[i]&&values[i],"ordinary populated member fields are present");
    check(transportAllocations.contains(keys[i])&&transportAllocations.contains(values[i]),"native member output string buffers tracked");
    memberBufferChecks+=2;
    check(emitted.emplace(keys[i],values[i]).second,"unique emitted member key");
   }
   check(emitted.at("_steam_ready_3")=="1"&&emitted.at("_team_3")=="2","caller data reaches native member submission");
   if(writerKind%2==0){check(emitted.at("_elo_3")=="1050","matching cached member field retained");}
   else{check(!emitted.contains("_elo_3"),"unrelated member attributes excluded");}
   check(emitted.size()==(writerKind%2==0?7u:6u),"only caller, matching cached and native metadata fields submitted");
   return 0;
  }
  unsigned present=0,deleted=0;
  for(unsigned i=0;i<n;++i){check(keys[i],"member property key");if(values[i])++present;else ++deleted;check(std::string_view(keys[i])!=codec::private_protocol_key&&std::string_view(keys[i])!=codec::search_protocol_key,"member data not routed through lobby transport");}
  check(present>0&&deleted>0,"native member values and deletions preserved");
  return 0;
 }
 check(dto,"owner SDK DTO");
 if(writerKind>=11){
  for(unsigned offset:{0x10u,0x1cu}){
   auto n=at<unsigned>(dto,offset);auto keys=at<char**>(dto,offset+4),values=at<char**>(dto,offset+8);check(n>0&&n<=30,"legacy property count");
   std::vector<codec::TextField> fields;std::string joined;
   for(unsigned i=0;i<n;++i)if(values[i]){fields.emplace_back(keys[i],values[i]);joined+=values[i];}
   auto space=offset==0x10?codec::PacketSpace::search_data:codec::PacketSpace::private_data;
   check(codec::select_protocol(fields,space,true)==codec::Protocol::legacy,"legacy output has no new marker");
   check(joined.find(offset==0x10?"mod_name:plain;":"desc:private;")!=std::string::npos,"legacy text reaches original SDK DTO");
  }
  return 0;
 }
 const auto count=at<unsigned>(dto,0x10);check(count==30,"complete marked update slots");
 auto keys=at<char**>(dto,0x14),values=at<char**>(dto,0x18);
 std::vector<codec::TextField> fields;
 unsigned deletions=0;
 for(unsigned i=0;i<count;++i){if(values[i])fields.emplace_back(keys[i],values[i]);else ++deletions;}
 check(deletions>0,"unused packet slots submitted as deletions");
 auto decoded=codec::decode_transport(fields,codec::PacketSpace::search_data);
 bool payload=false,name=false;
 for(auto [key,value]:decoded.fields)if(key=="mod_name")payload=value=="EOP;alpha;\xc3\xa4";
 for(auto [key,value]:decoded.reserved)if(key=="string_key10")name=value==(writerKind==3?"Host;Name":"");
 check(payload&&name,"semicolon UTF8 sentinel and name survive native SDK boundary");
 const auto privateCount=at<unsigned>(dto,0x1c);check(privateCount==30,"complete private update slots");
 auto privateKeys=at<char**>(dto,0x20),privateValues=at<char**>(dto,0x24);fields.clear();deletions=0;
 for(unsigned i=0;i<privateCount;++i){if(privateValues[i])fields.emplace_back(privateKeys[i],privateValues[i]);else ++deletions;}
 auto privateDecoded=codec::decode_transport(fields,codec::PacketSpace::private_data);
 check(deletions>0&&privateDecoded.fields.size()==1&&privateDecoded.fields[0].first=="desc"&&privateDecoded.fields[0].second=="private;EOP:\xf0\x9f\x98\x80","private payload and deletion markers");
 return 0;
}

void patch(void* p,const void* bytes,unsigned n){DWORD old,tmp;check(VirtualProtect(p,n,PAGE_EXECUTE_READWRITE,&old)!=0,"protect");memcpy(p,bytes,n);FlushInstructionCache(GetCurrentProcess(),p,n);check(VirtualProtect(p,n,old,&tmp)!=0,"restore protection");}
namespace up=rf::multiplayer_update_completion;
struct Observed:up::NativeObserver{
 up::Observer& real;std::set<void*> live;unsigned captures=0,copies=0,deletes=0;
 explicit Observed(up::Observer& value):real(value){}
 void captured(void* c)noexcept override{real.captured(c);live.insert(c);++captures;}
 void copied(void* a,void* b)noexcept override{real.copied(a,b);live.insert(b);++copies;}
 void destroying(void* c)noexcept override{real.destroying(c);live.erase(c);++deletes;}
 bool completion(void*c,void**e,std::int32_t*h)override{return real.completion(c,e,h);}
 void after_update(void*p)override{real.after_update(p);}
};
#include "fixes/multiplayer_text_codec/update_entry.hpp"
#include "fixes/multiplayer_text_codec/sender_hooks.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
struct NativeCallback {unsigned char bytes[40];};
struct NativeArguments {unsigned words[8];NativeCallback callback;};
void* updateAddress;
__declspec(naked)void invoke(void*,NativeArguments*){__asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 sub esp,48h
 mov edi,esp
 mov esi,[ebp+12]
 mov ecx,8
 rep movsd
 mov dword ptr[esp+44h],0
 mov eax,[ebp+12]
 mov ecx,[eax+44h]
 test ecx,ecx
 jz forward_empty
 mov eax,[ecx]
 lea edx,[esp+20h]
 push edx
 call dword ptr[eax]
 mov [esp+44h],eax
forward_empty:
 mov ecx,[ebp+8]
 call dword ptr[updateAddress]
 pop edi
 pop esi
 pop ebp
 ret
}}
void trackingContracts(){
 int dispatcher,other,one,two;
 {Submission outer(&dispatcher);Submission::registered(&dispatcher,&one);
  {Submission inner(&dispatcher);Submission::registered(&dispatcher,&two);check(inner.claim_failed_pre_submit()==&two,"nested own token");}
  check(outer.claim_failed_pre_submit()==&one,"nested restores outer token");}
 {Submission frame(&dispatcher);Submission::registered(&other,&two);Submission::registered(&dispatcher,&one);
  check(frame.claim_failed_pre_submit()==&one,"unrelated dispatcher ignored");}
 {Submission frame(&dispatcher);Submission::registered(&dispatcher,&one);Submission::submitted(&dispatcher);
  check(frame.claim_failed_pre_submit()==nullptr,"submitted request never cancelled");}
 {Submission frame(&dispatcher);Submission::registered(&dispatcher,&one);Submission::registered(&dispatcher,&two);
  check(frame.claim_failed_pre_submit()==nullptr,"ambiguous registration never guessed");}
 {Submission frame(&dispatcher);Submission::registered(&dispatcher,&one);
  std::thread worker([&]{Submission::registered(&dispatcher,&two);Submission::submitted(&dispatcher);});worker.join();
  check(frame.claim_failed_pre_submit()==&one,"thread local scope isolation");}
 {Submission frame(&dispatcher);check(frame.claim_failed_pre_submit()==nullptr,"before registration has no cancellation");}
 std::cout<<"PASS 6 tracking contracts: nested, unrelated, submitted, ambiguous, other-thread, pre-registration\n";
}
int main(int argc,char**argv){try{trackingContracts();
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 const auto dllPath=std::filesystem::canonical(argv[1]);auto identity=rf::inspect_binary(dllPath);
 check(identity.machine==IMAGE_FILE_MACHINE_I386&&identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(dllPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");nativeBase=b;updateAddress=b+0x34880;serviceInvoke=b+0x24d00;nativeAllocator={reinterpret_cast<void*(__cdecl*)(size_t)>(b+0x868f6),reinterpret_cast<void(__cdecl*)(void*)>(b+0x86811)};
 void* lock=at<void*>(b,0x98058),*unlock=at<void*>(b,0x98054),*replacement=reinterpret_cast<void*>(&noop);
 patch(b+0x98058,&replacement,4);patch(b+0x98054,&replacement,4);
 void* sdkOriginal=at<void*>(b,0x981d4),*sdkReplacement=reinterpret_cast<void*>(&sdkAdapter);patch(b+0x981d4,&sdkReplacement,4);

 up::Observer realObserver(reinterpret_cast<std::uint32_t>(b),up::retain_native,up::Observer::system_clock,nullptr);
 Observed observed(realObserver);up::prepare_native(reinterpret_cast<uintptr_t>(b),&observed);up::prepare_lifetime(&realObserver);

 rf::HookManager manager(b,identity.image_size);
 originalArrayAllocate=nullptr;
 const std::vector<rf::HookRequest> trackingHooks{{"transport_array_free",0x86811,{b+0x86811,b+0x86816},rf::HookKind::inline_hook,reinterpret_cast<void*>(&arrayFree),&originalArrayFree}};
 manager.install("transport_array_tracking",trackingHooks);
 manager.install("array_allocate",std::vector<rf::HookRequest>{{"array_allocate",0x868f6,{b+0x868f6,b+0x868ff},rf::HookKind::inline_hook,reinterpret_cast<void*>(&arrayAllocate),reinterpret_cast<void**>(&originalArrayAllocate)}});
 manager.install("protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(b)));
 manager.install("senders",codec::sender_hooks_at(reinterpret_cast<std::uintptr_t>(b)));
 nativeAllocator={arrayAllocate,arrayFree};
 manager.install("entry",rf::multiplayer_text_codec::update_entry_hooks_at(reinterpret_cast<std::uintptr_t>(b)));auto nh=up::native_hooks();nh.pop_back();manager.install("native",nh);
 auto lh=up::lifetime_hooks();std::vector<rf::HookRequest> increment{lh.at(6)};manager.install("increment",increment);
 for(unsigned site:{0x350a0u})for(unsigned pending:{0u,1u})for(bool throwing:{false,true})for(unsigned storage=0;storage<3;++storage)for(unsigned kind=0;kind<=lastPopulatedMemberCase;++kind){
  if(storage==0&&(throwing||kind==8))continue;
  if(kind==6||kind==7)continue; // Allocation fault injection remains in the constructor fixture.
  if((kind==2||kind==3||kind>=11)&&(pending||throwing))continue;
  const bool early=kind==8;const bool succeeds=kind==2||kind==3||kind>=11;writerKind=kind;
  alignas(8) byte proxy[0x500]{},head[12]{},member[72]{},args[72]{};
  const bool populated=kind>=firstPopulatedMemberCase;
  const bool chat=kind==12||kind==13||kind==16||kind==17;
  auto lobby=proxy+(chat?0x20c:0xa0);auto dispatcher=proxy+0x30;
  auto proxyAddress=reinterpret_cast<std::uint32_t>(proxy);realObserver.constructed(proxyAddress);
  auto epoch=realObserver.begin(proxyAddress);check(epoch.has_value(),"epoch begins");at<unsigned>(proxy,0x46c)=1;
  realObserver.returned(proxyAddress,*epoch,0);check(realObserver.healthy(),"observer starts healthy");
  observed.captures=observed.copies=observed.deletes=0;
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  MemberCache beforeCache;
  if(populated){
   beforeCache.emplace("another-player",MemberFields{{"team_3","4"},{"elo_3","1400"}});
   if(kind%2==0)beforeCache.emplace("client",MemberFields{{"team_3","1"},{"elo_3","1050"},{"steam_ready_3","0"}});
   for(const auto& [id,attributes]:beforeCache)addCachedMember(lobby,id,attributes);
   check(readMemberCache(lobby)==beforeCache,"native source cache seeded with ordinary member data");
  }
  // Use the initialized cached DTO; the selection and member merge read the native lobby.
  lobby[0xd0]=0;
  const bool markedMember=kind==14||(populated&&kind<20);
  if((kind!=10&&kind<11)||markedMember)codec::mark_native_cache_protocol(lobby+0xd4);
  if((kind!=9&&kind<11)||markedMember)codec::mark_native_cache_protocol(lobby+0xf4);
  at<void*>(dispatcher,0x30)=head;at<void*>(head,0)=head;at<void*>(head,4)=head;
  for(unsigned o:{0u,24u,48u})at<unsigned>(member,o+20)=15;
  const char* entity[2]={kind>=14?"client":"","title_player_account"};
  if(kind>=14)at<const char*>(proxy,0x478)="client";
  void* vt[5]{};vt[0]=reinterpret_cast<void*>(&copySpy);vt[1]=vt[0];vt[2]=reinterpret_cast<void*>(&notify);vt[4]=reinterpret_cast<void*>(&destroySpy);void* spy=vt;
  std::wstring differentLobby=L"different-lobby";
  at<void*>(args,0)=entity;at<void*>(args,4)=early?static_cast<void*>(&differentLobby):lobby;
  at<unsigned>(args,8)=1;at<unsigned>(args,12)=0;at<unsigned>(args,16)=2;
  std::unordered_map<std::wstring,std::wstring> input;
  if(kind==0)for(unsigned i=0;i<20;++i)input.emplace(L"attribute"+std::to_wstring(i)+L"x",std::wstring(300,L'x'));
  else if(kind==1)input.emplace(L"mod_name",std::wstring(1,wchar_t(0xd800)));
  else {input.emplace(L"mod_name",L"EOP;alpha;\u00e4");if(kind==3)input.emplace(L"name",L"Host;Name");}
  if(kind>=2)input.emplace(L"desc",kind==4?std::wstring(5000,L'x'):kind==5?std::wstring(1,wchar_t(0xd800)):std::wstring(L"private;EOP:\xd83d\xde00"));
  if(kind>=11){input.clear();input.emplace(L"mod_name",L"plain");input.emplace(L"desc",L"private");}
  std::string populatedMemberData[]{"Player Three","Steam","76561198000000003"};
  if(populated){input.clear();input.emplace(L"steam_ready_3",L"1");input.emplace(L"team_3",L"2");}
  const auto before=input;
  at<void*>(args,20)=&input;at<void*>(args,24)=populated?static_cast<void*>(populatedMemberData):member;at<unsigned>(args,28)=chat?(kind==12||kind==16?1:2):3;auto source=reinterpret_cast<Payload*>(args+32);source->table=vt;source->marker=0x12345678;source->heap=storage==2;
  at<void*>(args,68)=storage?source:nullptr;
  throwNotification=throwing;
  calls=writerHits=privateHits=privateAllocations=destroys=sdkCalls=0;sdkToken=nullptr;proxy[0x498]=static_cast<byte>(pending);Submission submission(dispatcher);
  int caught=0;
  failCopy=early;
  try{invoke(proxy,reinterpret_cast<NativeArguments*>(args));}catch(int n){caught=n;}catch(const std::length_error&){caught=800;}catch(const std::range_error&){caught=801;}catch(const std::invalid_argument&){caught=802;}catch(const std::bad_alloc&){caught=803;}
  check(input==before,"caller attributes unchanged");
  if(populated){
   check(readMemberCache(lobby)==beforeCache,"member submission leaves source cache unchanged");
   ++populatedMemberCases;
  }
  check(transportAllocations.empty(),"original Update cleanup leaked transport arrays");
  if(succeeds){
   check(caught==0&&sdkCalls==1&&calls==0,"successful submission without immediate notification");
   check(at<unsigned>(dispatcher,0x34)==1&&proxy[0x498]==1,"accepted request remains pending");
   check(codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),dispatcher,sdkToken),"fixture tears down accepted request");
  }else if(early){
   check(sdkCalls==0&&calls==1,"early rejection must notify exactly once without writers or SDK");
   check(caught==(throwing?801:0),"early recipient exception preserved");
   check(static_cast<unsigned long>(result)==0x892356ceUL,"original early rejection HRESULT preserved");
   check(at<unsigned>(dispatcher,0x34)==0&&proxy[0x498]==pending,"early rejection leaves dispatcher and pending unchanged");
  }else{
   check(sdkCalls==0,"invalid data never submitted");
  check(caught==(storage==0?(kind>=9?802:kind>=6?803:int(800+(kind%2))):throwing?719:0),"entry delivers error and preserves recipient exception");
  check(calls==unsigned(storage!=0)&&liveCallbacks==0,"entry recovers or rethrows with balanced callback storage");
  if(storage)check(static_cast<unsigned long>(result)==(kind==6||kind==7?0x8007000eUL:0x80070057UL),"mapped HRESULT");
  check(at<unsigned>(dispatcher,0x34)==0&&proxy[0x498]==pending,"entry cleaned registration without changing pending");
  }
  check(at<unsigned>(proxy,0x474)==unsigned(!early&&!chat)&&realObserver.healthy()&&observed.live.empty(),"entry keeps version and observer state consistent");
  check(submission.claim_failed_pre_submit()==nullptr,"outer fixture owns no registration");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(dispatcher);
  check(calls==(succeeds?0u:unsigned(storage!=0)),"no delayed duplicate after entry recovery");
  check(liveCallbacks==0,"all callback copies released");
  realObserver.destructed(proxyAddress);check(realObserver.healthy(),"observer completes healthy");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  check(codec::native_cache_protocol_count()==0,"snapshot and source metadata released");
  std::cout<<"PASS full Update site="<<std::hex<<site<<" storage="<<storage<<" error-kind="<<kind<<" sdk-calls="<<sdkCalls<<" real-writer="<<!early<<" observer-bindings=0 observer-healthy=1 callback-live=0 mode="<<(succeeds?"accepted-fixture-cleanup":"pre-submit-error-recovery")<<"\n";
 }

 check(populatedMemberCases==12&&memberBufferChecks==180,"all populated-cache cases and native buffers checked");
 std::cout<<std::dec<<"PASS "<<populatedMemberCases<<" ordinary populated member-cache submissions, "<<memberBufferChecks<<" native output buffers checked\n";
 patch(b+0x981d4,&sdkOriginal,4);
 patch(b+0x98058,&lock,4);patch(b+0x98054,&unlock,4);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
