#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <stdexcept>
#include <memory>
#include "fixes/multiplayer_update_completion/native.hpp"
#include "fixes/multiplayer_update_completion/callback_bindings.hpp"
#include "callback_context_fixture.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_update.hpp"
using byte=unsigned char;
byte* image;void* node;void* ctx;unsigned node_frees,context_frees,notifications,destroys;long observed;unsigned storage;bool nested_mode,in_notification,expect_clean;void* active_frame;void* active_owner;
void run(void*,void*,void*,long);
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b){if(!b){puts("FAIL");ExitProcess(2);}}
namespace up=rf::multiplayer_update_completion;
struct Observer:up::NativeObserver {
 std::unique_ptr<up::CallbackBindings> bindings;unsigned removed{};
 void captured(void*)noexcept override{check(false);}
 void copied(void*,void*)noexcept override{check(false);}
 void destroying(void* p)noexcept override{bindings->destroyed(reinterpret_cast<uintptr_t>(p));++removed;}
 bool completion(void*,void**,std::int32_t*)override{check(false);return false;}
 void after_update(void*)override{check(false);}
};
Observer observer;
int __cdecl lock(void*){return 0;}
int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else if(p==ctx&&n==56)++context_frees;else check(false);}
void __fastcall destroy(void*,void*,unsigned heap){check(heap==unsigned(storage==2));++destroys;}
void __fastcall notify(void*,void*,long* result){
 observed=*result;++notifications;
 if(expect_clean)check(context_frees==1&&destroys==unsigned(storage!=0));
 if(nested_mode&&!in_notification){
  in_notification=true;
  // Same detached key is absent during reentry; no second cleanup is permitted.
  run(image+0x357b8,active_frame,active_owner,*result);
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
 call eax
 pop edi
 pop esi
 pop ebx
 pop ebp
 ret
}}
int main(int argc,char**argv){
 check(argc==2);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));check(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 // Fresh original fragment extracted and verified by the companion driver.
 FILE* f=nullptr;fopen_s(&f,argv[1],"rb");check(f);check(fread(image+0x357b8,1,0x37,f)==0x37);fclose(f);image[0x357ef]=0xc3;
 at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 jump(0x864c6,reinterpret_cast<void*>(release));
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<uintptr_t>(image));
 // Only the real update_delete adapter is installed. Its original callee is a
 // synthetic tail adapter; native variant destruction and pop remain original.
 const byte delete_body[]{0x55,0x8b,0xec,0x56,0x8b,0xf1,0x5e,0x5d};
 memcpy(image+0x38570,delete_body,sizeof delete_body);jump(0x38578,reinterpret_cast<void*>(destroy));
 up::prepare_native(reinterpret_cast<uintptr_t>(image),&observer);
 auto all=up::native_hooks();std::vector<rf::HookRequest> deletion{all[3]};manager.install("observer",deletion);
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");
 for(unsigned present=0;present<2;++present)for(unsigned chat=0;chat<2;++chat)for(storage=2;storage<3;++storage)for(unsigned nesting=0;nesting<2;++nesting)for(long hr:{long(0x8007000e),long(0x80070057),long(0x892356f3),-1L}){
 byte frame[0x600]{},owner[0x60]{},proxy[0x500]{},dispatcher[0x40]{},head[12]{},entry[12]{},context[56]{},callback[4]{};
 byte separate_callback[64]{};void* vt[5]{};vt[4]=reinterpret_cast<void*>(destroy);at<void*>(image+0x9c71c,16)=image+0x38570;at<void*>(separate_callback,0)=image+0x9c71c;separate_callback[0x38]=static_cast<byte>(chat);vt[2]=reinterpret_cast<void*>(notify);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
 auto bp=frame+0x580;*reinterpret_cast<void**>(bp-0x4fc)=proxy;*reinterpret_cast<void**>(bp-0x530)=dispatcher;*reinterpret_cast<void**>(bp-0x510)=context;
 at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=present;
 at<void*>(head,0)=present?entry:head;at<void*>(head,4)=present?entry:head;
 at<void*>(entry,0)=head;at<void*>(entry,4)=head;at<void*>(entry,8)=context;
 at<void*>(context,0)=vt;void* owned=storage==0?nullptr:storage==1?static_cast<void*>(context):separate_callback;at<void*>(context,0x24)=owned;context[0x28]=4;proxy[0x498]=1;node=entry;ctx=context;node_frees=context_frees=notifications=destroys=0;
 observer.bindings=std::make_unique<up::CallbackBindings>();observer.removed=0;
 check(observer.bindings->capture(reinterpret_cast<uintptr_t>(callback),1,std::make_shared<up::Epoch>(),1));
 check(observer.bindings->copy(reinterpret_cast<uintptr_t>(callback),reinterpret_cast<uintptr_t>(owned)));
 active_frame=bp;active_owner=owner;expect_clean=phase==1&&present;nested_mode=nesting!=0;in_notification=false;
 run(image+0x357b8,bp,owner,hr);
 check(notifications==(nesting?2u:1u)&&observed==hr&&proxy[0x498]==0);
 const bool cleaned=phase==1&&present;check(node_frees==present&&context_frees==unsigned(cleaned)&&destroys==unsigned(cleaned&&storage!=0));
  check(at<void*>(context,0x24)==(cleaned?nullptr:owned));check(at<void*>(callback,0)==vt);
 check(observer.removed==unsigned(cleaned&&!chat));
 check(observer.bindings->inspect(reinterpret_cast<uintptr_t>(callback)).status==up::CallbackBindings::Status::accepted);
 check(observer.bindings->inspect(reinterpret_cast<uintptr_t>(owned)).status==(cleaned&&!chat?up::CallbackBindings::Status::unknown:up::CallbackBindings::Status::accepted));
 check(at<unsigned>(dispatcher,0x34)==0&&at<void*>(head,0)==head&&at<void*>(head,4)==head);
 printf("case=%u phase=%u present=%u status=%08lx context_frees=%u destroys=%u notified=1\n",cases++,phase,present,hr,context_frees,destroys);
 }
 }
 check(!memcmp(image+0x357d1,hooks[0].expected.data(),5));
 unsigned refused=0;
 for(unsigned i=0;i<11;++i){
  auto& value=image[0x357d1+i];value^=1;bool denied=false;
  try{rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){denied=true;}
  value^=1;check(denied);++refused;
 }
 check(rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<uintptr_t>(image)).size()==1);
 check(cases==96&&refused==11);manager.remove("observer");
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 96 native immediate-update-rejection fragment cases with hook install/removal, actual update_delete observer, real CallbackBindings, game/chat classification, nested notifications and 11 guard refusals; mutex and node deletion adapters; no SDK/game/network.");
}
