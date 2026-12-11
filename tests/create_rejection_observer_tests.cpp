#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <stdexcept>
#include "callback_context_fixture.hpp"
#include "create-delete-fixture.hpp"
#include "fixes/multiplayer_creation_attempt/native.hpp"
#include "fixes/multiplayer_update_completion/native.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_create.hpp"
using byte=unsigned char;
byte* image;void* node;void* ctx;unsigned node_frees,context_frees,notifications,destroys;long observed;unsigned storage;bool nested_mode,in_notification,expect_clean;void* active_frame;void* active_owner;
namespace cr=rf::multiplayer_creation_attempt;
namespace up=rf::multiplayer_update_completion;
void* outer_address;void* inner_address;unsigned inner_frees;
void run(void*,void*,void*,long);
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b){if(!b){puts("FAIL");ExitProcess(2);}}
struct Observer:up::NativeObserver {
 void captured(void*)noexcept override{check(false);}
 void copied(void*,void*)noexcept override{check(false);}
 void destroying(void*)noexcept override{check(false);}
 bool completion(void*,void**,std::int32_t*)override{check(false);return false;}
 void after_update(void*)override{check(false);}
} observer;
int __cdecl lock(void*){return 0;}
int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else if(p==ctx&&n==56)++context_frees;else if(p==outer_address&&n==64)++destroys;else if(p==inner_address&&n==96)++inner_frees;else check(false);}

void __fastcall notify(void*,void*,long* result){
 observed=*result;++notifications;
 if(expect_clean)check(context_frees==1&&destroys==1&&inner_frees==1);
 if(nested_mode&&!in_notification){
  in_notification=true;
  // Same detached key is absent during reentry; no second cleanup is permitted.
  *reinterpret_cast<void**>(static_cast<byte*>(active_frame)-0x14)=ctx;
  run(image+0x3280d,active_frame,active_owner,*result);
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
 check(argc==2);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));check(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 for(auto& s:create_deletes)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 // Fresh original fragment extracted and verified by the companion driver.
 FILE* f=nullptr;fopen_s(&f,argv[1],"rb");check(f);check(fread(image+0x3280d,1,0x29,f)==0x29);fclose(f);image[0x32836]=0xc3;
 at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 jump(0x864c6,reinterpret_cast<void*>(release));
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::rejected_create_hooks_at(reinterpret_cast<uintptr_t>(image));
 up::prepare_native(reinterpret_cast<uintptr_t>(image),&observer);
 auto update_hooks=up::native_hooks();std::vector<rf::HookRequest> update_delete{update_hooks[3]};manager.install("update_observer",update_delete);
 auto creation_hooks=cr::callback_hooks_at(reinterpret_cast<uintptr_t>(image));std::vector<rf::HookRequest> creation_delete{creation_hooks[6]};manager.install("creation_observer",creation_delete);
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");
 for(unsigned present=0;present<2;++present)for(unsigned kind=0;kind<3;++kind)for(unsigned nesting=0;nesting<2;++nesting)for(long hr:{long(0x8007000e),long(0x80070057),long(0x892356f3),-1L}){
 byte frame[0x600]{},owner[0x60]{},proxy[0x500]{},dispatcher[0x40]{},head[12]{},entry[12]{},context[56]{},callback[4]{};
 byte separate_callback[64]{},inner[96]{};void* vt[5]{};
 const unsigned types[]{0x9b310,0x9b284,0x9b4b4};
 at<void*>(image+0x9c700,16)=image+0x38570;at<void*>(image+types[kind],16)=image+0x23a10;
 at<void*>(separate_callback,0)=image+0x9c700;at<void*>(separate_callback,0x34)=inner;at<void*>(inner,0)=image+types[kind];
 vt[2]=reinterpret_cast<void*>(notify);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
 outer_address=separate_callback;inner_address=inner;inner_frees=0;
 auto caller_id=reinterpret_cast<uintptr_t>(callback),copy_id=reinterpret_cast<uintptr_t>(inner);
 check(bool(cr::registry().begin(caller_id,1)));check(cr::registry().copy(caller_id,copy_id));
 auto bp=frame+0x580;*reinterpret_cast<void**>(bp-0x4fc)=proxy;*reinterpret_cast<void**>(bp-0x530)=dispatcher;*reinterpret_cast<void**>(bp-0x510)=context;
 at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=present;
 at<void*>(head,0)=present?entry:head;at<void*>(head,4)=present?entry:head;
 at<void*>(entry,0)=head;at<void*>(entry,4)=head;at<void*>(entry,8)=context;
 *reinterpret_cast<void**>(bp-0x14)=context;*reinterpret_cast<void**>(bp+0x44)=callback;*reinterpret_cast<long*>(bp-0x218)=hr;
 at<void*>(context,0)=vt;void* owned=separate_callback;at<void*>(context,0x24)=owned;context[0x28]=0;proxy[0x498]=1;node=entry;ctx=context;node_frees=context_frees=notifications=destroys=0;
 active_frame=bp;active_owner=dispatcher;expect_clean=phase==1&&present;nested_mode=nesting!=0;in_notification=false;
 run(image+0x3280d,bp,dispatcher,hr);
 check(notifications==(nesting?2u:1u)&&observed==hr&&proxy[0x498]==1);
 const bool cleaned=phase==1&&present;check(node_frees==present&&context_frees==unsigned(cleaned)&&destroys==unsigned(cleaned)&&inner_frees==unsigned(cleaned));
  check(at<void*>(context,0x24)==(cleaned?nullptr:owned));check(at<void*>(callback,0)==vt);
 check(bool(cr::registry().find(caller_id)));check(bool(cr::registry().find(copy_id))==!cleaned);check(cr::healthy());
 cr::registry().erase(copy_id);cr::registry().erase(caller_id);
 check(at<unsigned>(dispatcher,0x34)==0&&at<void*>(head,0)==head&&at<void*>(head,4)==head);
 printf("case=%u phase=%u present=%u status=%08lx context_frees=%u destroys=%u notified=1\n",cases++,phase,present,hr,context_frees,destroys);
 }
 }
 check(!memcmp(image+0x32812,hooks[0].expected.data(),5));
 unsigned refused=0;
 for(unsigned i=0;i<14;++i){
  auto& value=image[0x32812+i];value^=1;bool denied=false;
  try{rf::multiplayer_callback_lifetime::rejected_create_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){denied=true;}
  value^=1;check(denied);++refused;
 }
 check(rf::multiplayer_callback_lifetime::rejected_create_hooks_at(reinterpret_cast<uintptr_t>(image)).size()==1);
 check(cases==144&&refused==14);
 manager.remove("creation_observer");manager.remove("update_observer");
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 144 native immediate-create-rejection fragment cases with hook install/removal, three tracked nested callback types, actual creation/update delete adapters and original native deleters, nested notifications and 14 guard refusals; mutex and node deletion adapters; no SDK/game/network.");
}
