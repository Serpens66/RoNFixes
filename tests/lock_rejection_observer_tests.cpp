#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <stdexcept>
#include "callback_context_fixture.hpp"
#include "lock-delete-fixture.hpp"
#include "fixes/multiplayer_start_attempt/native.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_lock.hpp"
using byte=unsigned char;
byte* image;void* node;void* ctx;unsigned node_frees,context_frees,notifications,destroys;long observed;unsigned storage;bool nested_mode,in_notification,expect_clean;void* active_frame;void* active_owner;
void run(void*,void*,void*,long);
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b){if(!b){puts("FAIL");ExitProcess(2);}}
namespace st=rf::multiplayer_start_attempt;
byte* game;byte service[0x1000]{};void* outer_address;void* copied_address;unsigned outer_frees,claims;
std::vector<rf::HookRequest> adapters;
rf::HookRequest& adapter(const char* name){for(auto& h:adapters)if(h.name==name)return h;check(false);return adapters[0];}
void capture(const char* name,void* p){safetyhook::Context c{};c.esi=reinterpret_cast<uintptr_t>(p);reinterpret_cast<safetyhook::MidHookFn>(adapter(name).destination)(c);}
void* __fastcall copy_target(void* self,void*,void*){memcpy(copied_address,self,120);return copied_address;}
void __fastcall claim_target(void*,void*,void*){++claims;}
void __fastcall delete_target(void*,void*,unsigned heap){check(heap==1);++destroys;}
void dispose_inner(void* p){reinterpret_cast<void(__fastcall*)(void*,void*,unsigned)>(adapter("start_delete").destination)(p,nullptr,1);}
int __cdecl lock(void*){return 0;}
int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else if(p==ctx&&n==56)++context_frees;else if(p==outer_address&&n==56)++outer_frees;else check(false);}
void __fastcall destroy(void*,void*,unsigned heap){check(heap==unsigned(storage==2));++destroys;}
void __fastcall notify(void*,void*,long* result){
 observed=*result;++notifications;
 if(expect_clean)check(context_frees==1&&destroys==unsigned(storage!=0));
 if(nested_mode&&!in_notification){
  in_notification=true;
  // Same detached key is absent during reentry; no second cleanup is permitted.
  const long saved_status=*result;
  *reinterpret_cast<void**>(static_cast<byte*>(active_frame)-0x14)=ctx;
  run(image+0x35e4a,active_frame,active_owner,saved_status);
  in_notification=false;
 }
}
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked)void run(void*,void*,void*,long){__asm{
 push ebp
 push ebx
 push esi
 push edi
 mov eax,[esp+20]
 mov ebp,[esp+24]
 mov ebx,[esp+28]
 mov esi,[esp+32]
 mov edi,ebx
 call eax
 pop edi
 pop esi
 pop ebx
 pop ebp
 ret
}}
int main(int argc,char**argv){
 setvbuf(stdout,nullptr,_IONBF,0);check(argc==2);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));check(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 for(auto& s:lock_deletes)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 // Fresh original fragment extracted and verified by the companion driver.
 FILE* f=nullptr;fopen_s(&f,argv[1],"rb");check(f);check(fread(image+0x35e4a,1,0x2e,f)==0x2e);fclose(f);image[0x35e78]=0xc3;
 at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 jump(0x864c6,reinterpret_cast<void*>(release));
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::rejected_lock_hooks_at(reinterpret_cast<uintptr_t>(image));
 game=static_cast<byte*>(VirtualAlloc(nullptr,0x900000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));check(game);
 at<unsigned>(game,0x8ab3a0)=0x12340;at<void*>(service,0)=image+0x9adc4;at<unsigned>(service,0x734)=1;service[0x484]='a';at<unsigned>(service,0x494)=1;at<unsigned>(service,0x498)=15;
 st::prepare(reinterpret_cast<uintptr_t>(game),reinterpret_cast<uintptr_t>(image));adapters=st::game_hooks();auto more=st::proxy_hooks();adapters.insert(adapters.end(),more.begin(),more.end());
 for(auto name:{"start_copy","cancel_copy"})*adapter(name).original_out=reinterpret_cast<void*>(copy_target);
 *adapter("start_invoke").original_out=reinterpret_cast<void*>(claim_target);*adapter("start_delete").original_out=reinterpret_cast<void*>(delete_target);
 std::vector<rf::HookRequest> obs{adapter("start_outer_delete")};manager.install("observer",obs);
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");
 for(unsigned present=0;present<2;++present)for(unsigned cancel=0;cancel<2;++cancel)for(storage=2;storage<3;++storage)for(unsigned nesting=0;nesting<2;++nesting)for(long hr:{long(0x8007000e),long(0x80070057),long(0x892356f3),-1L}){
 byte frame[0x600]{},owner[0x60]{},proxy[0x500]{},dispatcher[0x40]{},head[12]{},entry[12]{},context[56]{},callback[4]{};
 byte separate_callback[56]{},inner[120]{},root[120]{};void* vt[5]{};vt[4]=reinterpret_cast<void*>(destroy);at<void*>(root,0)=image+(cancel?0x9ada8:0x9ad54);at<void*>(root,8)=service;*reinterpret_cast<wchar_t*>(root+0xc)=L'a';at<unsigned>(root,0x1c)=1;at<unsigned>(root,0x20)=7;
 capture(cancel?"cancel_capture":"start_capture",root);copied_address=inner;
 reinterpret_cast<void*(__fastcall*)(void*,void*,void*)>(adapter(cancel?"cancel_copy":"start_copy").destination)(root,nullptr,nullptr);
 at<void*>(image+(cancel?0x9ada8:0x9ad54),16)=adapter("start_delete").destination;
 at<void*>(image+0x9c6e4,16)=image+0x26130;at<void*>(separate_callback,0)=image+0x9c6e4;at<void*>(separate_callback,8)=service+0x2c8;at<void*>(separate_callback,0x34)=inner;outer_address=separate_callback;outer_frees=claims=0;capture("start_outer_capture",separate_callback);vt[2]=reinterpret_cast<void*>(notify);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
 auto bp=frame+0x580;*reinterpret_cast<void**>(bp-0x4fc)=proxy;*reinterpret_cast<void**>(bp-0x530)=dispatcher;*reinterpret_cast<void**>(bp-0x510)=context;
 at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=present;
 at<void*>(head,0)=present?entry:head;at<void*>(head,4)=present?entry:head;
 at<void*>(entry,0)=head;at<void*>(entry,4)=head;at<void*>(entry,8)=context;
 *reinterpret_cast<void**>(bp-0x14)=context;*reinterpret_cast<long*>(bp-0x18)=hr;*reinterpret_cast<void**>(bp+0x38)=callback;
 memcpy(proxy+0x30,dispatcher,sizeof dispatcher);
 at<void*>(context,0)=vt;void* owned=storage==0?nullptr:storage==1?static_cast<void*>(context):separate_callback;at<void*>(context,0x24)=owned;context[0x28]=4;proxy[0x498]=1;node=entry;ctx=context;node_frees=context_frees=notifications=destroys=0;
 active_frame=bp;active_owner=proxy;expect_clean=phase==1&&present;nested_mode=nesting!=0;in_notification=false;
 run(image+0x35e4a,bp,proxy,hr);
 check(notifications==(nesting?2u:1u)&&observed==hr&&proxy[0x498]==0);
 const bool cleaned=phase==1&&present;check(node_frees==present&&context_frees==unsigned(cleaned)&&destroys==unsigned(cleaned&&storage!=0));
  check(at<void*>(context,0x24)==(cleaned?nullptr:owned));check(at<void*>(callback,0)==vt);
 check(st::healthy()&&outer_frees==unsigned(cleaned));
 // Disposing the copied callback must not retire the caller's shared attempt.
 long delivered=hr;auto invoke=reinterpret_cast<void(__fastcall*)(void*,void*,void*)>(adapter("start_invoke").destination);invoke(root,nullptr,&delivered);invoke(root,nullptr,&delivered);check(claims==1&&st::healthy());
 if(!cleaned)reinterpret_cast<void(__fastcall*)(void*,void*,unsigned)>(adapter("start_outer_delete").destination)(separate_callback,nullptr,1);
 dispose_inner(root);check(st::healthy());
 check(at<unsigned>(proxy+0x30,0x34)==0&&at<void*>(head,0)==head&&at<void*>(head,4)==head);
 printf("case=%u phase=%u present=%u status=%08lx context_frees=%u destroys=%u notified=1\n",cases++,phase,present,hr,context_frees,destroys);
 }
 }
 check(!memcmp(image+0x35e57,hooks[0].expected.data(),5));
 unsigned refused=0;
 for(unsigned i=0;i<14;++i){
  auto& value=image[0x35e57+i];value^=1;bool denied=false;
  try{rf::multiplayer_callback_lifetime::rejected_lock_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){denied=true;}
  value^=1;check(denied);++refused;
 }
 check(rf::multiplayer_callback_lifetime::rejected_lock_hooks_at(reinterpret_cast<uintptr_t>(image)).size()==1);
 check(cases==96&&refused==14);
 manager.remove("observer");VirtualFree(game,0,MEM_RELEASE);
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 96 Lock rejection cases with actual registered start/cancel tracking, original outer destructor, caller claim preserved and duplicate suppressed; 14 guard refusals; synthetic copy/inner targets and allocator; no SDK/game/network.");
}
