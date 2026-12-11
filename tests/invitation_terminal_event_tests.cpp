#include <windows.h>
#include "game/ee2024/build.hpp"
#include <iostream>
#include "fixes/multiplayer_update_completion/lifetime.hpp"
#include <cstring>
#include "fixes/multiplayer_text_codec/native_update_registration.hpp"
#include <stdexcept>
#include "fixes/multiplayer_invitation_completion/native_event.hpp"
#include "fixes/multiplayer_invitation_completion/native_registration.hpp"
#include "fixes/multiplayer_invitation_completion/bindings.hpp"
#include "fixes/multiplayer_invitation_completion/observer.hpp"
#include "fixes/multiplayer_invitation_completion/native_pump.hpp"
#ifdef TEST_INVITATION_INTENT
#include "fixes/multiplayer_invitation_completion/native_intent.hpp"
#endif
#include "fixes/multiplayer_text_codec/update_entry.hpp"
#include "fixes/multiplayer_context_retention/module.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_update.hpp"
using byte=unsigned char;
template<class T>T& at(void*p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b,const char*s){if(!b)throw std::runtime_error(s);}
unsigned sdkCalls=0;void* sdkToken=nullptr;bool rejectSdk=false;std::string submittedInvitation;
long __stdcall sdkStub(void*,void*,void* lobby,void*,void* token){
 check(lobby!=nullptr,"invitation owner submission");++sdkCalls;sdkToken=token;
 submittedInvitation.clear();auto keys=at<char**>(lobby,0x14),values=at<char**>(lobby,0x18);
 for(unsigned i=0;i<at<unsigned>(lobby,0x10);++i)if(std::string_view(keys[i])=="string_key5")submittedInvitation=values[i];
 return rejectSdk?static_cast<long>(0x8007000eUL):0;
}
void patchPointer(void* address,void* value){DWORD old,tmp;check(VirtualProtect(address,4,PAGE_READWRITE,&old)!=0,"protect IAT");memcpy(address,&value,4);check(VirtualProtect(address,4,old,&tmp)!=0,"restore IAT protection");}
void* originalInvitationResult=nullptr;unsigned delivered=0;long lastResult=0;
void* ordinaryUpdateAddress{};unsigned ordinaryLive=0;
unsigned preSubmitCancellations=0;
void observeCancellation(std::uintptr_t,std::uintptr_t,std::int32_t)noexcept;
void* __fastcall ordinaryCopy(void* self,void*,void*){++ordinaryLive;return new void*(*static_cast<void**>(self));}
void __fastcall ordinaryDestroy(void* self,void*,bool heap){if(heap){--ordinaryLive;delete static_cast<void**>(self);}}
unsigned ordinaryResults=0;long ordinaryLastResult=0;
void __fastcall ordinaryResult(void*,void*,long* result){++ordinaryResults;ordinaryLastResult=*result;}
// Copy only a heap-backed or empty caller callback; no inline self-pointer exists.
__declspec(naked)void ordinaryUpdate(void*,void*){__asm{
 push ebp
 mov ebp,esp
 push esi
 push edi
 sub esp,48h
 mov edi,esp
 mov esi,[ebp+12]
 mov ecx,18
 rep movsd
 mov ecx,[ebp+8]
 call dword ptr[ordinaryUpdateAddress]
 pop edi
 pop esi
 pop ebp
 ret
}}

namespace ic=rf::multiplayer_invitation_completion;
ic::Bindings bindings;
ic::Observer* invitationObserver{};
std::uint64_t retryNow=0;
std::uint64_t retryClock(){return retryNow;}
unsigned resolvedCount=0;
ic::TerminalEvent resolvedEvent{};
void resolved(ic::TerminalEvent event)noexcept{++resolvedCount;resolvedEvent=event;}
unsigned contractOutputs=0;
void contractSink(ic::TerminalEvent)noexcept{++contractOutputs;}
void observerFailureContracts(rf::multiplayer_update_completion::Observer& lifetime,ic::Registration r){
 // Metadata-only identities: no extra SDK operation or native memory access.
 const ic::TerminalEvent good{r.proxy,r.token,r.handle,0};
 contractOutputs=0;
 {ic::Observer test(lifetime,1,contractSink);test.registered(r);
  test.registered({r.proxy,r.token+1,r.handle});
  check(!test.healthy(),"capacity exhaustion disables observer");test.completed(good);
  check(contractOutputs==0,"capacity failure cannot emit retained result");}
 {ic::Observer test(lifetime,2,contractSink);test.registered(r);test.registered(r);
  check(!test.healthy(),"duplicate registration disables observer");test.completed(good);
  check(contractOutputs==0,"duplicate failure cannot emit result");}
 {ic::Observer test(lifetime,2,contractSink);test.registered(r);
  test.completed({r.proxy,r.token,r.handle+1,0});
  check(!test.healthy(),"mismatched known handle disables observer");test.completed(good);
  check(contractOutputs==0,"mismatch cannot be repaired by later event");}
 {ic::Observer test(lifetime,2,contractSink);test.registered(r);
  std::thread worker([&]{test.completed(good);});worker.join();
  check(!test.healthy(),"foreign thread disables observer");test.completed(good);
  check(contractOutputs==0,"foreign thread produces no result");}
 {ic::Observer test(lifetime,2,contractSink);test.registered(r);
  test.completed({r.proxy,r.token+1,r.handle,0});
  test.cancelled(r.proxy+0x30,r.token+1,static_cast<std::int32_t>(0x80070057UL));
  check(test.healthy()&&test.pending()==1,"unrelated updates are harmless");
  test.completed(good);test.completed(good);
  check(test.healthy()&&test.pending()==0&&contractOutputs==1,"valid result delivered once after unrelated events");}
 {ic::Observer test(lifetime,2,contractSink);test.registered({r.proxy,r.token,r.handle+1});
  check(!test.healthy(),"unmatched lobby handle cannot bind");}
 bool invalid=false;try{ic::Observer test(lifetime,0,contractSink);}catch(const std::invalid_argument&){invalid=true;}
 check(invalid&&lifetime.healthy(),"invalid capacity rejected without harming lifetime observer");
 std::cout<<"PASS 7 observer failure contracts (expected invariant diagnostics)\n";
}

rf::multiplayer_update_completion::Observer* epochObserver{};
bool bindingHealthy=true;
std::int32_t cancellationStatus{};
void observeCancellation(std::uintptr_t dispatcher,std::uintptr_t token,std::int32_t result)noexcept{
 ++preSubmitCancellations;cancellationStatus=result;invitationObserver->cancelled(dispatcher,token,result);
 try{if(!bindings.cancel(dispatcher-0x30,token))bindingHealthy=false;}catch(...){bindingHealthy=false;}
}
unsigned faultKind=0;
void __cdecl failInvitationWriter(){switch(faultKind){
 case 0:throw std::length_error("fixture capacity");
 case 1:throw std::range_error("fixture Unicode");
 case 2:throw std::invalid_argument("fixture layout");
 default:throw std::bad_alloc();
}}
void patchCode(void* p,const void* source,unsigned size){
 DWORD old,tmp;check(VirtualProtect(p,size,PAGE_EXECUTE_READWRITE,&old)!=0,"protect code");
 std::memcpy(p,source,size);FlushInstructionCache(GetCurrentProcess(),p,size);
 check(VirtualProtect(p,size,old,&tmp)!=0,"restore code protection");
}
ic::Bindings::Outcome terminalOutcome=ic::Bindings::Outcome::unknown;
struct Witness:ic::EventObserver {ic::TerminalEvent values[2]{};unsigned count=0;bool overflow=false;
 void completed(ic::TerminalEvent event)noexcept override{invitationObserver->completed(event);try{terminalOutcome=bindings.consume(event);}catch(...){bindingHealthy=false;}if(count<2)values[count++]=event;else overflow=true;}
} witness;
struct RegistrationWitness:ic::RegistrationObserver {
 ic::Registration value{},rejectedValue{};unsigned count=0,rejections=0;std::int32_t rejectedResult=0;
 void registered(ic::Registration r)noexcept override{invitationObserver->registered(r);value=r;++count;try{if(!bindings.bind(r,epochObserver->epoch(static_cast<unsigned>(r.proxy),r.handle)))bindingHealthy=false;}catch(...){bindingHealthy=false;}}
 void rejected(ic::Registration r,std::int32_t hr)noexcept override{invitationObserver->rejected(r,hr);rejectedValue=r;rejectedResult=hr;++rejections;try{if(!bindings.cancel(r.proxy,r.token))bindingHealthy=false;}catch(...){bindingHealthy=false;}}
} registrationWitness;
void* eventArray[1]{};unsigned finishes=0,eventCount=1;
long __stdcall startEvents(void*,unsigned* count,void*** events){*count=eventCount;*events=eventArray;return 0;}
long __stdcall finishEvents(void*,unsigned count,void** events){check(count==eventCount&&events==eventArray,"SDK batch returned intact");++finishes;if(count)std::memset(events[0],0xcd,32);return 0;}
void __fastcall skipKick(void*,void*){}
void __fastcall invitationResult(void* self,void*,long* hr){++delivered;lastResult=*hr;reinterpret_cast<void(__thiscall*)(void*,long*)>(originalInvitationResult)(self,hr);}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 ordinaryUpdateAddress=b+0x34880;
 // Full original invitation -> UpdateLobby -> SDK -> original completion chain.
 // The synthetic member is only borrowed by the native tree during this call.
 auto originalSdk=at<void*>(b,0x981d4);
 patchPointer(b+0x981d4,reinterpret_cast<void*>(&sdkStub));
 auto originalStart=at<void*>(b,0x981b8),originalFinish=at<void*>(b,0x981b0);
 patchPointer(b+0x981b8,reinterpret_cast<void*>(&startEvents));patchPointer(b+0x981b0,reinterpret_cast<void*>(&finishEvents));
 namespace up=rf::multiplayer_update_completion;
 up::Observer observer(reinterpret_cast<unsigned>(b),up::retain_native,up::Observer::system_clock,nullptr);
 epochObserver=&observer;
 ic::RetryController recovery({3,10,25},retryClock);
 ic::Observer candidate(observer,64,resolved,&recovery);invitationObserver=&candidate;
 up::prepare_native(reinterpret_cast<uintptr_t>(b),&observer);up::prepare_lifetime(&observer);
 rf::HookManager manager(b,id.image_size);auto hooks=up::native_hooks();hooks.pop_back();manager.install("update",hooks);
#ifdef TEST_INVITATION_INTENT
 manager.install("invitation-intent",ic::intent_hooks_at(reinterpret_cast<uintptr_t>(b)));
#endif
 auto lh=up::lifetime_hooks();manager.install("increment",std::vector<rf::HookRequest>{lh.at(6)});
 manager.install("invitation-witness",std::vector<rf::HookRequest>{{"invitation-result",0x38190,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(&invitationResult),&originalInvitationResult}});
 manager.install("rejected-context",rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<uintptr_t>(b)));
#ifdef TEST_COMPOSED_ENTRY
 manager.install("registration",ic::registration_hooks_at(reinterpret_cast<uintptr_t>(b),&registrationWitness,false));
 manager.install("codec-entry",rf::multiplayer_text_codec::update_entry_hooks_at(reinterpret_cast<uintptr_t>(b),ic::observe_registration,observeCancellation));
#else
 manager.install("registration",ic::registration_hooks_at(reinterpret_cast<uintptr_t>(b),&registrationWitness));
#endif
#ifdef TEST_AUTO_REARM
 manager.install("invitation-pump",ic::pump_hooks_at(reinterpret_cast<uintptr_t>(b),&candidate));
#endif
 manager.install("terminal",ic::terminal_event_hooks_at(reinterpret_cast<uintptr_t>(b),&witness));
 manager.install("retention",rf::multiplayer_context_retention::hooks_at(reinterpret_cast<uintptr_t>(b)));
 manager.install("fixture-kick",std::vector<rf::HookRequest>{{"skip-unrelated-kick",0x35f90,{0x53,0x8b,0xdc,0x83,0xec,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(&skipKick)}});
 for(unsigned mode=0;mode<3;++mode)for(long failure:{static_cast<long>(0x8007000eUL),static_cast<long>(0x80040201UL),static_cast<long>(0x801901f7UL),0L}){
  if(failure==0&&mode!=2)continue;
  const bool stale=mode==1,expired=mode==2;
  alignas(8) byte proxy[0x500]{},node[0x108]{};
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0x139d0)(proxy);
  auto lobby=proxy+0xa0;
  // Replace the global invalid-lobby sentinel with a default local DTO whose
  // ID remains consistent when native Update copies/rebuilds the lobby.
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  auto head=at<byte*>(proxy,0x1b4);auto originalFirst=at<void*>(head,0);
  at<void*>(head,0)=node;
  for(unsigned o:{0u,4u,8u})at<void*>(node,o)=head;
  for(unsigned o:{0x94u,0xacu,0xc4u,0xdcu})at<unsigned>(node,o+20)=15;
  check(at<unsigned>(proxy,0x1e8)<16,"fixture host uses inline native string");
  proxy[0x1d4]=0;at<unsigned>(proxy,0x1e4)=0;
  at<const char*>(proxy,0x478)="";at<const char*>(proxy,0x47c)="title_player_account";
  auto address=reinterpret_cast<unsigned>(proxy);observer.constructed(address);auto epoch=observer.begin(address);check(epoch.has_value(),"begin epoch");
  at<void*>(proxy,0x46c)=reinterpret_cast<void*>(1);observer.returned(address,*epoch,0);lobby[0xd0]=0;proxy[0x499]=1;
  reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(b+0x7b70)(proxy+0x480,L"111",3);
#ifdef TEST_INVITATION_INTENT
  const auto beforeMissing=sdkCalls;
  at<void*>(head,0)=head;
  for(unsigned tick=0;tick<3;++tick){
   eventCount=0;reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);eventCount=1;
   check(proxy[0x499]&&!proxy[0x498]&&sdkCalls==beforeMissing&&candidate.pending()==0,"composed pump preserves missing-member intent without registration");
  }
  at<void*>(head,0)=node;
  check(observer.healthy()&&candidate.healthy(),"deferred initial invitation leaves observers healthy");
#endif
  // Negative controls execute ordinary native UpdateLobby with both an empty
  // receiver and an unrelated nonempty callable, through the same registration site.
  for(bool nonempty:{false,true}){
   alignas(8) byte args[72]{},member[72]{};
   for(unsigned offset:{0u,24u,48u})at<unsigned>(member,offset+20)=15;
   const char* entity[2]={"","title_player_account"};
   at<void*>(args,0)=entity;at<void*>(args,4)=lobby;
   at<unsigned>(args,8)=1;at<unsigned>(args,16)=2;
   at<void*>(args,20)=lobby+0x68;at<void*>(args,24)=member;at<unsigned>(args,28)=3;
   void* table[5]{reinterpret_cast<void*>(&ordinaryCopy),reinterpret_cast<void*>(&ordinaryCopy),reinterpret_cast<void*>(&ordinaryResult),nullptr,reinterpret_cast<void*>(&ordinaryDestroy)};
   if(nonempty){auto cb=new void*(table);++ordinaryLive;at<void*>(args,68)=cb;}
   rejectSdk=false;sdkCalls=0;sdkToken=nullptr;registrationWitness={};
   ordinaryUpdate(proxy,args);
   check(sdkCalls==1&&sdkToken,"ordinary update reached SDK through native registration");
   check(registrationWitness.count==0,"ordinary update not classified as invitation");
   check(rf::multiplayer_text_codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),proxy+0x30,sdkToken),"fixture releases accepted ordinary registration");
   check(ordinaryLive==0&&observer.healthy(),"ordinary callbacks released and observer healthy");
   // Local SDK stub cannot complete this cancelled fixture request.
   proxy[0x498]=0;
  }
#ifdef TEST_COMPOSED_ENTRY
  for(faultKind=0;faultKind<4;++faultKind){
   const byte expected[]{0xe8,0x8b,0x93,0xff,0xff};
   check(std::memcmp(b+0x350a0,expected,5)==0,"native writer call contract");
   byte faultCall[5]{0xe8};at<unsigned>(faultCall,1)=unsigned(reinterpret_cast<uintptr_t>(&failInvitationWriter)-reinterpret_cast<uintptr_t>(b+0x350a5));
   proxy[0x499]=1;sdkCalls=0;sdkToken=nullptr;delivered=0;registrationWitness={};preSubmitCancellations=0;
   patchCode(b+0x350a0,faultCall,5);
   try{reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);}catch(...){patchCode(b+0x350a0,expected,5);throw;}
   patchCode(b+0x350a0,expected,5);
   check(sdkCalls==0&&registrationWitness.count==1&&registrationWitness.rejections==0,"invitation failed before SDK submission");
   const auto expectedError=faultKind==3?0x8007000eUL:0x80070057UL;
   check(preSubmitCancellations==1&&static_cast<unsigned>(cancellationStatus)==expectedError&&delivered==1&&static_cast<unsigned>(lastResult)==expectedError,"pre-submit cancellation and original result agree");
   check(bindingHealthy&&bindings.size()==0&&at<unsigned>(proxy,0x64)==0&&observer.healthy()&&proxy[0x498]==0,"pre-submit invitation cleaned without pending binding");
   reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
   check(delivered==1,"no late duplicate after invitation cancellation");
  }
  preSubmitCancellations=0;proxy[0x499]=1;
#endif
  rejectSdk=true;sdkCalls=0;sdkToken=nullptr;delivered=0;registrationWitness={};
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1&&sdkToken&&registrationWitness.count==1&&registrationWitness.rejections==1,"immediate invitation rejection observed once");
  check(registrationWitness.rejectedValue.token==reinterpret_cast<uintptr_t>(sdkToken)&&registrationWitness.rejectedValue.proxy==address&&registrationWitness.rejectedValue.handle==1,"rejection matches registration identity");
  check(static_cast<unsigned>(registrationWitness.rejectedResult)==0x8007000eUL&&delivered==1&&static_cast<unsigned>(lastResult)==0x8007000eUL,"native error notification preserved");
  check(at<unsigned>(proxy,0x64)==0&&proxy[0x498]==0&&observer.healthy(),"existing rejection fix drains registration and preserves observer");
  check(bindingHealthy&&bindings.size()==0,"rejected invitation binding removed");
  check(candidate.healthy()&&candidate.pending()==0,"candidate removed rejection binding");
  proxy[0x499]=1;
  rejectSdk=false;sdkCalls=0;sdkToken=nullptr;delivered=0;registrationWitness={};
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1&&sdkToken&&observer.healthy()&&submittedInvitation=="111","invitation submission bound to observer");
  check(bindingHealthy&&bindings.size()==1,"accepted invitation has lifetime binding");
  auto firstToken=sdkToken;
  if(mode==0&&failure==static_cast<long>(0x8007000eUL))observerFailureContracts(observer,registrationWitness.value);
  check(registrationWitness.rejections==0&&registrationWitness.count==1&&registrationWitness.value.proxy==address&&registrationWitness.value.token==reinterpret_cast<uintptr_t>(firstToken)&&registrationWitness.value.handle==1,"native invitation registration identity");
  if(stale){
   // Same pointer AND same SDK handle, new epoch: handle equality alone is insufficient.
   observer.retiring(address);auto next=observer.begin(address);check(next.has_value(),"replacement epoch");observer.returned(address,*next,0);
  }
  if(expired){
   at<unsigned long long>(firstToken,0x30)=0;
   reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
   check(delivered==1&&static_cast<unsigned long>(lastResult)==0x80040201UL,"native timeout delivered first");
  }
  alignas(8) byte event[32]{};at<unsigned>(event,0)=8;at<long>(event,4)=failure;
  at<void*>(event,8)=reinterpret_cast<void*>(1);at<void*>(event,0x14)=firstToken;
  eventArray[0]=event;finishes=0;witness={};resolvedCount=0;byte savedEvent[32];std::memcpy(savedEvent,event,32);
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
  check(observer.healthy()&&delivered==unsigned(!stale),"pump delivers current or preserves earlier timeout");
  check(bindingHealthy&&bindings.size()==0&&terminalOutcome==(stale?ic::Bindings::Outcome::stale:ic::Bindings::Outcome::accepted),"terminal binding distinguishes stale lobby without native reads");
  check(finishes==1&&at<unsigned>(proxy,0x64)==0,"pump finishes batch and registration absent");
  check(proxy[0x498]==stale&&proxy[0x499]==0,"pump pending and dirty state");
  check(witness.count==1&&!witness.overflow,"terminal event observed before Finish destroys input");
  check(witness.values[0].proxy==address&&witness.values[0].token==reinterpret_cast<uintptr_t>(firstToken)&&witness.values[0].handle==1&&witness.values[0].result==failure,"owned terminal fields match even after timeout");
  check(candidate.healthy()&&candidate.pending()==0&&resolvedCount==unsigned(!stale),"candidate emits only current terminal result");
  if(!stale)check(resolvedEvent.token==reinterpret_cast<uintptr_t>(firstToken)&&resolvedEvent.result==failure,"candidate forwards exact terminal identity and HRESULT");
  std::memcpy(event,savedEvent,32);
  if(!stale)check(lastResult==(expired?static_cast<long>(0x80040201UL):failure),"late SDK result is lost after timeout");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
  check(finishes==2&&witness.count==2&&witness.values[1].result==failure&&delivered==unsigned(!stale),"duplicate SDK event has no registered receiver");
  check(resolvedCount==unsigned(!stale),"candidate suppresses duplicate output");
  check(terminalOutcome==ic::Bindings::Outcome::unknown,"duplicate terminal event cannot consume binding twice");
  if(expired){
   // Test knows no real SDK can reference this token again; runtime retains it.
   reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(firstToken,56);
  }
  check(!candidate.claim_retry(address,1,proxy[0x498]!=0,proxy[0x499]!=0),"no immediate retry before delay");
  retryNow+=10;
  if(!stale&&failure==static_cast<long>(0x801901f7UL)){
   proxy[0x1d4]='x';at<unsigned>(proxy,0x1e4)=1;
   check(!candidate.rearm(address)&&proxy[0x499]==0,"nonhost does not consume retry or write dirty");
   proxy[0x1d4]=0;at<unsigned>(proxy,0x1e4)=0;
   at<void*>(head,0)=head;
   check(!candidate.rearm(address)&&proxy[0x499]==0,"missing self member does not consume retry");
   at<void*>(head,0)=node;proxy[0x498]=1;
   check(!candidate.rearm(address)&&proxy[0x499]==0,"busy native update delays rearm");proxy[0x498]=0;
   at<void*>(proxy,0x46c)=reinterpret_cast<void*>(2);
   check(!candidate.rearm(address)&&proxy[0x499]==0,"changed handle cannot rearm");at<void*>(proxy,0x46c)=reinterpret_cast<void*>(1);
  }
  auto before=sdkCalls;
#ifdef TEST_AUTO_REARM
#ifdef TEST_ORDINARY_BUSY
  if(!stale&&failure==static_cast<long>(0x801901f7UL)){
   // Submit an actual ordinary owner Update with an unrelated native callable.
   alignas(8) byte args[72]{},member[72]{};
   for(unsigned offset:{0u,24u,48u})at<unsigned>(member,offset+20)=15;
   const char* entity[2]={"","title_player_account"};
   at<void*>(args,0)=entity;at<void*>(args,4)=lobby;at<unsigned>(args,8)=1;at<unsigned>(args,16)=2;
   at<void*>(args,20)=lobby+0x68;at<void*>(args,24)=member;at<unsigned>(args,28)=3;
   void* table[5]{reinterpret_cast<void*>(&ordinaryCopy),reinterpret_cast<void*>(&ordinaryCopy),reinterpret_cast<void*>(&ordinaryResult),nullptr,reinterpret_cast<void*>(&ordinaryDestroy)};
   at<void*>(args,68)=new void*(table);++ordinaryLive;
   ordinaryResults=0;ordinaryUpdate(proxy,args);auto ordinaryToken=sdkToken;++before;
   check(sdkCalls==before&&proxy[0x498]&&candidate.pending()==0,"ordinary update owns busy state, not invitation binding");
   eventCount=0;reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);eventCount=1;
   check(sdkCalls==before&&proxy[0x499]==0&&proxy[0x498],"automatic retry waits while ordinary update is active");
#ifdef TEST_ORDINARY_TIMEOUT
   at<unsigned long long>(ordinaryToken,0x30)=0;
   eventCount=0;reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);eventCount=1;
   check(ordinaryResults==1&&static_cast<unsigned>(ordinaryLastResult)==0x80040201UL&&ordinaryLive==0,"ordinary timeout notifies once and releases receiver");
   check(sdkCalls==before+1&&proxy[0x498]&&candidate.pending()==1,"timeout pump submits retry without declaring SDK ordinary request cancelled");
#endif
   const auto ordinaryVersion=at<unsigned>(proxy,0x474);
   std::memset(event,0,32);at<unsigned>(event,0)=8;at<long>(event,4)=static_cast<long>(0x8007000eUL);
#ifdef TEST_ORDINARY_SUCCESS
   at<long>(event,4)=0;
   if(mode==0)at<unsigned>(node,0xf4)=ordinaryVersion;
#endif
#ifdef TEST_ORDINARY_TIMEOUT
   at<long>(event,4)=mode==0?0:static_cast<long>(0x8007000eUL);
#endif
   at<void*>(event,8)=reinterpret_cast<void*>(1);at<void*>(event,0x14)=ordinaryToken;
   witness={};reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
#ifdef TEST_ORDINARY_SUCCESS
   if(mode==2){
    check(ordinaryLive>0&&sdkCalls==before+1&&proxy[0x498],"ordinary success awaits publication while retry is already submitted");
    at<unsigned>(node,0xf4)=ordinaryVersion;
    observer.after_update(proxy);
    check(proxy[0x498]&&candidate.pending()==1,"older member publication does not clear newer invitation pending");
   }
#endif
#ifdef TEST_ORDINARY_TIMEOUT
   check(ordinaryResults==1&&static_cast<unsigned>(ordinaryLastResult)==0x80040201UL,"late ordinary success/failure cannot notify after timeout");
   check(sdkCalls==before+1&&proxy[0x498]&&candidate.pending()==1,"late ordinary terminal event preserves newer invitation pending");
   // Stub owns no future references; production keeps expired Context addresses reserved.
   reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(ordinaryToken,56);
#endif
   check(ordinaryLive==0&&observer.healthy()&&candidate.healthy(),"ordinary completion releases receiver without harming retry");
  }else
#endif
  {eventCount=0;reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);eventCount=1;}
  const bool retry=sdkCalls==before+1;
#else
  const bool retry=candidate.rearm(address);
#endif
  check(retry==(!stale&&failure==static_cast<long>(0x801901f7UL)),"only current terminal transient failure retries");
  if(retry){
   check(!candidate.claim_retry(address,1,false,false),"one claim per terminal failure");
#ifndef TEST_AUTO_REARM
   check(proxy[0x499]==1&&candidate.healthy(),"candidate rearmed native dirty flag");
   reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
#else
   check(proxy[0x499]==0&&candidate.healthy(),"native pump consumed automatically rearmed intent");
#endif
   check(sdkCalls==before+1&&candidate.pending()==1&&submittedInvitation=="111","retry submits exactly one native invitation update");
   std::memset(event,0,32);at<unsigned>(event,0)=8;at<void*>(event,8)=reinterpret_cast<void*>(1);at<void*>(event,0x14)=sdkToken;
   witness={};reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
   check(candidate.healthy()&&candidate.pending()==0&&observer.healthy(),"retry SDK completion consumed while publication is pending");
   // Simulate the separate member-cache publication, using the audited self
   // member version field. The real Update observer must then release success.
   at<unsigned>(node,0xf4)=at<unsigned>(proxy,0x474);
   observer.after_update(proxy);
   check(observer.healthy()&&lastResult==0,"retried native invitation completes after member publication");
   retryNow+=100;check(!candidate.claim_retry(address,1,false,false),"successful retry never repeats");
  }
  // No terminal SDK event: a native timeout alone must not drop the binding.
  // The local SDK stub guarantees that this fixture token will never be reused
  // by an external service, allowing explicit reserved-storage cleanup below.
  proxy[0x498]=0;proxy[0x499]=1;registrationWitness={};sdkCalls=0;sdkToken=nullptr;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1&&sdkToken&&bindings.size()==1&&bindingHealthy,"no-response invitation registered");
  auto missingToken=sdkToken;
  check(candidate.discard_retired()==0&&candidate.pending()==1&&candidate.healthy(),"candidate retains active missing result");
  check(bindings.discard_retired()==0&&bindings.size()==1,"active request retained without terminal result");
  at<unsigned long long>(missingToken,0x30)=0;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
  check(bindings.discard_retired()==0&&bindings.size()==1,"proxy timeout does not retire SDK identity");
  observer.retiring(address);
  check(candidate.discard_retired()==1&&candidate.pending()==0&&candidate.healthy(),"candidate retires missing result");
  check(bindings.discard_retired()==1&&bindings.size()==0,"retired lobby without terminal event releases metadata");
  check(bindings.discard_retired()==0,"retirement cleanup idempotent");
  reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(missingToken,56);
  observer.destructed(address);check(observer.healthy(),"observer teardown");
  at<void*>(head,0)=originalFirst;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
  std::cout<<"PASS terminal event adapter mode="<<mode<<" stale="<<stale<<" error="<<std::hex<<static_cast<unsigned long>(failure)<<" delivered="<<delivered<<" duplicate-suppressed=1\n";
 }
 check(preSubmitCancellations==0,"accepted and SDK-rejected submissions never report pre-submit cancellation");
 patchPointer(b+0x981b8,originalStart);patchPointer(b+0x981b0,originalFinish);
 patchPointer(b+0x981d4,originalSdk);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
