#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_update.hpp"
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
unsigned liveCallbacks=0;bool throwNotification=false;
void* __fastcall copySpy(void* self,void*,void*){++liveCallbacks;return new void*(*static_cast<void**>(self));}
void __fastcall destroySpy(void* self,void*,bool heap){++destroys;if(heap){--liveCallbacks;delete static_cast<void**>(self);}}
void __fastcall notify(void*,void*,const void* nativeText){
 ++calls;auto text=static_cast<const byte*>(nativeText);
 const auto size=*reinterpret_cast<const unsigned*>(text+16);
 check(size>0,"native error text populated");
 if(throwNotification)throw std::bad_alloc();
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
bool sdkRejectBranch;
void* sdkToken;unsigned sdkCalls;bool sdkReject;void* expectedDispatcher;
long __stdcall sdkAdapter(void*,void*,void* lobbyUpdate,void*,void* token){
 ++sdkCalls;sdkToken=token;
 check((lobbyUpdate!=nullptr)==!sdkRejectBranch,"SDK owner/member branch");
 return sdkReject?static_cast<long>(0x8007000eUL):0;
}
void __cdecl markSubmitted(void* dispatcher){check(dispatcher==expectedDispatcher,"native submission dispatcher");Submission::submitted(dispatcher);}
__declspec(naked)void sdkEntry(){__asm {
 pushfd
 pushad
 push dword ptr[ebp-530h]
 call markSubmitted
 add esp,4
 popad
 popfd
 jmp sdkAdapter
}}


void patch(void* p,const void* bytes,unsigned n){DWORD old,tmp;check(VirtualProtect(p,n,PAGE_EXECUTE_READWRITE,&old)!=0,"protect");memcpy(p,bytes,n);FlushInstructionCache(GetCurrentProcess(),p,n);check(VirtualProtect(p,n,old,&tmp)!=0,"restore protection");}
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
 const auto dllPath=std::filesystem::canonical(argv[1]);const auto identity=rf::inspect_binary(dllPath);
 check(identity.machine==IMAGE_FILE_MACHINE_I386&&identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1,"proxy identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(dllPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");updateAddress=b+0x34880;serviceInvoke=b+0x24d00;
 void* lock=at<void*>(b,0x98058),*unlock=at<void*>(b,0x98054),*replacement=reinterpret_cast<void*>(&noop);
 patch(b+0x98058,&replacement,4);patch(b+0x98054,&replacement,4);
 byte regOriginal[6];memcpy(regOriginal,b+0x34ba3,6);
 const byte expected[6]{0x89,0x85,0xf0,0xfa,0xff,0xff};check(memcmp(regOriginal,expected,6)==0,"registration hook contract");
 byte regPatch[6]{0xe9,0,0,0,0,0x90};at<unsigned>(regPatch,1)=unsigned(reinterpret_cast<uintptr_t>(&registrationEntry)-reinterpret_cast<uintptr_t>(b+0x34ba8));
 registrationReturn=b+0x34ba9;patch(b+0x34ba3,regPatch,6);
 void* originalSdk=at<void*>(b,0x981d4);void* sdkReplacement=reinterpret_cast<void*>(&sdkEntry);patch(b+0x981d4,&sdkReplacement,4);
 nativeBase=reinterpret_cast<std::uintptr_t>(b);recoverEntry=true;
 rf::HookManager manager(b,identity.image_size);
 std::vector<rf::HookRequest> entryHook{{"candidate_update_entry",0x34880,{0x53,0x8b,0xdc,0x83,0xec,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(entryBridge),&originalUpdate}};
 manager.install("entry",entryHook);
 auto rejectionHooks=rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<uintptr_t>(b));
 for(unsigned phase=0;phase<3;++phase){
  if(phase==1)manager.install("rejection",rejectionHooks);
  if(phase==2)manager.remove("rejection");
 for(bool memberOnly:{false,true})for(bool reject:{false,true})for(bool throwing:{false,true}){
  if(!reject&&throwing)continue;
  alignas(8) byte proxy[0x500]{},head[12]{},member[72]{},args[72]{};
  auto lobby=proxy+0xa0;auto dispatcher=proxy+0x30;
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  // Use the initialized cached DTO; GetLobbyDTO otherwise rebuilds it from placeholder attributes.
  lobby[0xd0]=0;
  at<void*>(dispatcher,0x30)=head;at<void*>(head,0)=head;at<void*>(head,4)=head;
  for(unsigned o:{0u,24u,48u})at<unsigned>(member,o+20)=15;
  const char* entity[2]={memberOnly?"member":"","title_player_account"};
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
  calls=writerHits=destroys=0;proxy[0x498]=0;sdkCalls=0;sdkToken=nullptr;
  sdkReject=reject;sdkRejectBranch=memberOnly;expectedDispatcher=dispatcher;
  Submission submission(dispatcher);int caught=0;
  try{invoke(proxy,args);}catch(int n){caught=n;}catch(const std::bad_alloc&){caught=719;}
  check(sdkCalls==1&&sdkToken,"original Update reaches SDK adapter once");
  check(submission.claim_failed_pre_submit()==nullptr,"submitted operation cannot be claimed for pre-submit cancellation");
  check(caught==(throwing?719:0),"native rejection recipient exception propagated");
  if(reject){
   check(calls==1&&proxy[0x498]==0&&at<unsigned>(dispatcher,0x34)==0,"original rejection handled once");
   // Vanilla rejection detaches without destroying its Context (already fixed in Update23).
   // Dispose that known leftover explicitly in this vanilla-only fixture.
   if(phase==1){check(liveCallbacks==1,"installed rejection hook already destroyed context callback");}
   else{
    check(liveCallbacks==2,"vanilla detached context still owns callback");
    reinterpret_cast<void(__thiscall*)(void*)>(b+0xa870)(sdkToken);
    reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(sdkToken,56);
   }
  }else{
   check(calls==0&&proxy[0x498]==1&&at<unsigned>(dispatcher,0x34)==1,"accepted request left pending");
   check(rf::multiplayer_text_codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),dispatcher,sdkToken),"fixture teardown pending context");
  }
  retained.reset();check(liveCallbacks==0,"all tracked receiver copies freed");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  std::cout<<"PASS SDK boundary phase="<<phase<<" member-only="<<memberOnly<<" rejected="<<reject<<" recipient-throws="<<throwing<<" pre-submit-claim=0\n";
 }
 }
 check(entryCalls==18,"all normal and rejection calls used entry bridge");
 patch(b+0x981d4,&originalSdk,4);
 patch(b+0x34ba3,regOriginal,6);
 patch(b+0x98058,&lock,4);patch(b+0x98054,&unlock,4);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
