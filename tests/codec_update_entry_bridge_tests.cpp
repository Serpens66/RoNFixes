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
void check(bool b,const char*s){if(!b)throw std::runtime_error(s);}
template<class T>T& at(void*p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
unsigned calls=0,writerHits=0,destroys=0;long result=0;
unsigned liveCallbacks=0;bool throwNotification=false;bool failCopy=false;
void* __fastcall copySpy(void* self,void*,void*){if(std::exchange(failCopy,false))throw std::bad_alloc();++liveCallbacks;return new void*(*static_cast<void**>(self));}
void __fastcall destroySpy(void* self,void*,bool heap){++destroys;if(heap){--liveCallbacks;delete static_cast<void**>(self);}}
void __fastcall notify(void*,void*,const void* nativeText){
 ++calls;auto text=static_cast<const byte*>(nativeText);
 const auto size=*reinterpret_cast<const unsigned*>(text+16);
 check(size>0,"native error text populated");
 if(throwNotification)throw 719;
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
void __cdecl writerFailure(){++writerHits;throw 777;}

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
#include "codec_update_entry_fixture.hpp"
void* updateAddress;
__declspec(naked)void invoke(void*,void*){__asm{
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
 byte regOriginal[6];memcpy(regOriginal,b+0x34ba3,6);
 const byte expected[6]{0x89,0x85,0xf0,0xfa,0xff,0xff};check(memcmp(regOriginal,expected,6)==0,"registration hook contract");
 byte regPatch[6]{0xe9,0,0,0,0,0x90};at<unsigned>(regPatch,1)=unsigned(reinterpret_cast<uintptr_t>(&registrationEntry)-reinterpret_cast<uintptr_t>(b+0x34ba8));
 registrationReturn=b+0x34ba9;patch(b+0x34ba3,regPatch,6);
 up::Observer realObserver(reinterpret_cast<std::uint32_t>(b),up::retain_native,up::Observer::system_clock,nullptr);
 Observed observed(realObserver);up::prepare_native(reinterpret_cast<uintptr_t>(b),&observed);up::prepare_lifetime(&realObserver);
 nativeBase=reinterpret_cast<std::uintptr_t>(b);
 rf::HookManager manager(b,identity.image_size);
 std::vector<rf::HookRequest> entryHook{{"candidate_update_entry",0x34880,{0x53,0x8b,0xdc,0x83,0xec,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(entryBridge),&originalUpdate}};
 manager.install("entry",entryHook);auto nh=up::native_hooks();nh.pop_back();manager.install("native",nh);
 auto lh=up::lifetime_hooks();std::vector<rf::HookRequest> increment{lh.at(6)};manager.install("increment",increment);
 for(unsigned site:{0x350a0u,0x35212u})for(unsigned pending:{0u,1u})for(bool throwing:{false,true})for(bool early:{false,true}){
  if(early&&(site!=0x350a0||pending||throwing))continue;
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
  at<void*>(args,20)=lobby+0x68;at<void*>(args,24)=member;at<unsigned>(args,28)=3;auto serviceCallback=static_cast<byte*>(reinterpret_cast<void*(__cdecl*)(unsigned)>(b+0x86496)(96));
  memset(serviceCallback,0,96);at<void*>(serviceCallback,0)=b+0x9b118;
  at<void*>(serviceCallback,0x5c)=copySpy(&spy,nullptr,nullptr);
  // This error is not the special connection-loss case; no service dereference occurs.
  at<void*>(args,68)=serviceCallback;
  Owner retained(serviceCallback,reinterpret_cast<Owner::Copy>(b+0x24d20),reinterpret_cast<Owner::Destroy>(b+0x23a10));
  throwNotification=throwing;
  byte original[5];memcpy(original,b+site,5);byte call[5]{0xe8};at<unsigned>(call,1)=unsigned(reinterpret_cast<uintptr_t>(&writerFailure)-reinterpret_cast<uintptr_t>(b+site+5));
  calls=writerHits=destroys=0;proxy[0x498]=static_cast<byte>(pending);Submission submission(dispatcher);
  patch(b+site,call,5);int caught=0;
  failCopy=early;
  try{invoke(proxy,args);}catch(int n){caught=n;}catch(const std::bad_alloc&){caught=778;}
  patch(b+site,original,5);
  if(early){
   check(caught==778&&writerHits==0&&calls==0&&liveCallbacks==1,"entry copy failure releases incoming callback");
   check(at<unsigned>(dispatcher,0x34)==0&&at<unsigned>(proxy,0x474)==0&&observed.live.empty()&&realObserver.healthy(),"copy failure precedes native Update and registration");
   check(submission.claim_failed_pre_submit()==nullptr,"no registration to cancel on copy failure");
   retained.reset();check(liveCallbacks==0,"early failure callback ownership balanced");
   realObserver.destructed(proxyAddress);reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
   std::cout<<"PASS entry-copy failure before native Update; no registration, version=0, callback-live=0\n";continue;
  }
  std::cout<<"OBS site="<<std::hex<<site<<" caught="<<caught<<" writer="<<writerHits<<" calls="<<calls<<" result="<<result<<" registered="<<at<unsigned>(dispatcher,0x34)<<" version="<<at<unsigned>(proxy,0x474)<<"\n";
  check(caught==777&&writerHits==1,"writer exception through complete native Update");
  check(calls==0&&at<unsigned>(dispatcher,0x34)==1,"registration retained without immediate completion");
  check(at<unsigned>(proxy,0x474)==1&&proxy[0x498]==pending,"issued version and pre-existing pending preserved");
  std::cout<<"OBSERVER healthy="<<realObserver.healthy()<<" live="<<observed.live.size()<<" captured="<<observed.captures<<" copied="<<observed.copies<<" destroyed="<<observed.deletes<<"\n";
  check(realObserver.healthy()&&observed.live.size()==1&&observed.captures==1&&observed.copies==2&&observed.deletes==2,"original unwind removes local binding only");
  check(liveCallbacks==2,"retained notification and dispatcher callback survive native unwind");
  auto failedToken=submission.claim_failed_pre_submit();void* failedDispatcher=dispatcher;
  check(failedToken&&submission.claim_failed_pre_submit()==nullptr,"registration captured and claimed once");
  check(rf::multiplayer_text_codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),failedDispatcher,failedToken),"cancel owns registration");
  check(!rf::multiplayer_text_codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),failedDispatcher,failedToken),"second cancel has no ownership");
  check(at<unsigned>(dispatcher,0x34)==0&&calls==0&&proxy[0x498]==pending,"cancellation has no notification or pending side effect");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(dispatcher);
  check(realObserver.healthy()&&observed.live.empty()&&observed.deletes==3,"cancellation removes final observer binding");
  check(calls==0&&proxy[0x498]==pending&&liveCallbacks==1,"no late completion; only retained notification remains");
  int notifyException=0;try{deliver(std::move(retained));}catch(int n){notifyException=n;}
  check(notifyException==(throwing?719:0)&&calls==1&&liveCallbacks==0,"notify exactly once and release even on throw");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(dispatcher);
  check(calls==1&&proxy[0x498]==pending,"no second notification or status change");
  realObserver.destructed(proxyAddress);check(realObserver.healthy(),"observer completes healthy");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  std::cout<<"PASS full Update site="<<std::hex<<site<<" caught=777 entry-bridge=1 observer-bindings=0 observer-healthy=1 tracked-at-registration=1 cancelled=1 repeated-cancel=0 late-callback=0 native-service-error=1 callback-live=0 pending-preserved\n";
 }
 check(entryCalls==9,"all calls passed through real entry bridge");
 patch(b+0x34ba3,regOriginal,6);
 patch(b+0x98058,&lock,4);patch(b+0x98054,&unlock,4);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
