#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_update_completion/lifetime.hpp"
#include <set>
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
unsigned cancellationCount=0,registrationCount=0;std::uintptr_t registeredDispatcher=0,registeredToken=0;
std::int32_t cancellationResult=0;bool cancellationValid=false;
void registrationTap(std::uintptr_t dispatcher,std::uintptr_t token)noexcept{
 ++registrationCount;registeredDispatcher=dispatcher;registeredToken=token;
}
void cancellationTap(std::uintptr_t dispatcher,std::uintptr_t token,std::int32_t error)noexcept{
 ++cancellationCount;cancellationResult=error;
 // Do not read freed token storage. Inspect only the still-live dispatcher.
 cancellationValid=dispatcher==registeredDispatcher&&token==registeredToken&&at<unsigned>(reinterpret_cast<void*>(dispatcher),0x34)==0;
}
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
 ++calls;result=*error;if(throwNotification)throw 719;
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
void __cdecl writerFailure(){++writerHits;switch(writerKind){
 case 0:throw std::length_error("capacity");case 1:throw std::range_error("Unicode");
 case 2:throw std::invalid_argument("native layout");default:throw std::bad_alloc();}}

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
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(dllPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");updateAddress=b+0x34880;serviceInvoke=b+0x24d00;
 void* lock=at<void*>(b,0x98058),*unlock=at<void*>(b,0x98054),*replacement=reinterpret_cast<void*>(&noop);
 patch(b+0x98058,&replacement,4);patch(b+0x98054,&replacement,4);

 up::Observer realObserver(reinterpret_cast<std::uint32_t>(b),up::retain_native,up::Observer::system_clock,nullptr);
 Observed observed(realObserver);up::prepare_native(reinterpret_cast<uintptr_t>(b),&observed);up::prepare_lifetime(&realObserver);

 rf::HookManager manager(b,identity.image_size);
 manager.install("entry",rf::multiplayer_text_codec::update_entry_hooks_at(reinterpret_cast<std::uintptr_t>(b),registrationTap,cancellationTap));auto nh=up::native_hooks();nh.pop_back();manager.install("native",nh);
 auto lh=up::lifetime_hooks();std::vector<rf::HookRequest> increment{lh.at(6)};manager.install("increment",increment);
 for(unsigned site:{0x350a0u,0x35212u})for(unsigned pending:{0u,1u})for(bool throwing:{false,true})for(unsigned storage=0;storage<3;++storage)for(unsigned kind=0;kind<4;++kind){
  if(storage==0&&throwing)continue;
  const bool early=false;writerKind=kind;
  alignas(8) byte proxy[0x500]{},head[12]{},member[72]{},args[72]{};
  auto lobby=proxy+0xa0;auto dispatcher=proxy+0x30;
  auto proxyAddress=reinterpret_cast<std::uint32_t>(proxy);realObserver.constructed(proxyAddress);
  auto epoch=realObserver.begin(proxyAddress);check(epoch.has_value(),"epoch begins");at<unsigned>(proxy,0x46c)=1;
  realObserver.returned(proxyAddress,*epoch,0);check(realObserver.healthy(),"observer starts healthy");
  observed.captures=observed.copies=observed.deletes=0;
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  // Use the initialized cached DTO; GetLobbyDTO otherwise rebuilds it from placeholder attributes.
  lobby[0xd0]=0;
  at<void*>(dispatcher,0x30)=head;at<void*>(head,0)=head;at<void*>(head,4)=head;
  for(unsigned o:{0u,24u,48u})at<unsigned>(member,o+20)=15;
  const char* entity[2]={"","title_player_account"};
  void* vt[5]{};vt[0]=reinterpret_cast<void*>(&copySpy);vt[1]=vt[0];vt[2]=reinterpret_cast<void*>(&notify);vt[4]=reinterpret_cast<void*>(&destroySpy);void* spy=vt;
  at<void*>(args,0)=entity;at<void*>(args,4)=lobby;
  at<unsigned>(args,8)=1;at<unsigned>(args,12)=0;at<unsigned>(args,16)=2;
  at<void*>(args,20)=lobby+0x68;at<void*>(args,24)=member;at<unsigned>(args,28)=3;auto source=reinterpret_cast<Payload*>(args+32);source->table=vt;source->marker=0x12345678;source->heap=storage==2;
  at<void*>(args,68)=storage?source:nullptr;
  throwNotification=throwing;
  byte original[5];memcpy(original,b+site,5);byte call[5]{0xe8};at<unsigned>(call,1)=unsigned(reinterpret_cast<uintptr_t>(&writerFailure)-reinterpret_cast<uintptr_t>(b+site+5));
  cancellationCount=registrationCount=0;cancellationValid=false;
  calls=writerHits=destroys=0;proxy[0x498]=static_cast<byte>(pending);Submission submission(dispatcher);
  patch(b+site,call,5);int caught=0;
  failCopy=early;
  try{invoke(proxy,reinterpret_cast<NativeArguments*>(args));}catch(int n){caught=n;}catch(const std::length_error&){caught=800;}catch(const std::range_error&){caught=801;}catch(const std::invalid_argument&){caught=802;}catch(const std::bad_alloc&){caught=803;}
  patch(b+site,original,5);
  check(caught==(storage==0?int(800+kind):throwing?719:0),"entry delivers error and preserves recipient exception");
  check(writerHits==1&&calls==unsigned(storage!=0)&&liveCallbacks==0,"entry recovers or rethrows with balanced callback storage");
  if(storage)check(static_cast<unsigned long>(result)==(kind==3?0x8007000eUL:0x80070057UL),"mapped HRESULT");
  check(at<unsigned>(dispatcher,0x34)==0&&proxy[0x498]==pending,"entry cleaned registration without changing pending");
  check(registrationCount==1&&cancellationCount==1&&cancellationValid,"cancellation tap sees matching identity after native removal");
  check(static_cast<unsigned>(cancellationResult)==(kind==3?0x8007000eUL:0x80070057UL),"cancellation result matches converted error");
  check(at<unsigned>(proxy,0x474)==unsigned(!early)&&realObserver.healthy()&&observed.live.empty(),"entry keeps version and observer state consistent");
  check(submission.claim_failed_pre_submit()==nullptr,"outer fixture owns no registration");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(dispatcher);
  check(calls==unsigned(storage!=0),"no delayed duplicate after entry recovery");
  check(liveCallbacks==0,"all callback copies released");
  realObserver.destructed(proxyAddress);check(realObserver.healthy(),"observer completes healthy");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  std::cout<<"PASS full Update site="<<std::hex<<site<<" storage="<<storage<<" error-kind="<<kind<<" entry-recovery=1 observer-bindings=0 observer-healthy=1 tracked-at-registration=1 cancelled=1 repeated-cancel=0 late-callback=0 receiver-checked=1 callback-live=0 pending-preserved\n";
 }

 patch(b+0x98058,&lock,4);patch(b+0x98054,&unlock,4);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
