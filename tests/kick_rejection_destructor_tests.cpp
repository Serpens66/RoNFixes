#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <stdexcept>
#include "callback_context_fixture.hpp"
#include "kick-delete-fixture.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_kick.hpp"
using byte=unsigned char;
byte* image;void* node;void* ctx;unsigned node_frees,context_frees,notifications,destroys;long observed;unsigned storage;bool nested_mode,in_notification,expect_clean;void* active_frame;void* active_owner;
void* outer_address;void* inner_addresses[2];unsigned inner_kinds[2],inner_destroys[2],outer_frees;
void run(void*,void*,void*,long);
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b){if(!b){puts("FAIL");ExitProcess(2);}}
int __cdecl lock(void*){return 0;}
int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else if(p==ctx&&n==56){check(outer_frees==1);++context_frees;}else if(p==outer_address&&n==88)++outer_frees;else check(false);}
void __fastcall destroy(void* self,void*,unsigned heap){
 unsigned i=self==inner_addresses[0]?0:1;check(self==inner_addresses[i]&&inner_kinds[i]!=0&&heap==unsigned(inner_kinds[i]==2));
 if(i==0)check(inner_destroys[1]==unsigned(inner_kinds[1]!=0));
 check(++inner_destroys[i]==1);++destroys;
}
void __fastcall notify(void* self,void*,void* event,long result){
 check(self==static_cast<byte*>(active_frame)-0x64&&event==nullptr);
 observed=result;++notifications;
 if(expect_clean)check(context_frees==1&&destroys==unsigned(inner_kinds[0]!=0)+unsigned(inner_kinds[1]!=0));
 if(nested_mode&&!in_notification){
  in_notification=true;
  // Same detached key is absent during reentry; no second cleanup is permitted.
  const long saved_status=result;
  *reinterpret_cast<void**>(static_cast<byte*>(active_frame)-0x14)=ctx;
  run(image+0x365cb,active_frame,active_owner,saved_status);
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
 mov edi,[esp+32]
 mov esi,dword ptr[ctx]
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
 for(auto& s:kick_deletes)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 // Fresh original fragment extracted and verified by the companion driver.
 FILE* f=nullptr;fopen_s(&f,argv[1],"rb");check(f);check(fread(image+0x365cb,1,0x13,f)==0x13);fclose(f);image[0x365de]=0xc3;
 at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 jump(0x864c6,reinterpret_cast<void*>(release));jump(0x36680,reinterpret_cast<void*>(notify));
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(reinterpret_cast<uintptr_t>(image));
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");
 for(unsigned present=0;present<2;++present)for(inner_kinds[0]=0;inner_kinds[0]<3;++inner_kinds[0])for(inner_kinds[1]=0;inner_kinds[1]<3;++inner_kinds[1])for(storage=2;storage<3;++storage)for(unsigned nesting=0;nesting<2;++nesting)for(long hr:{long(0x8007000e),long(0x80070057),long(0x892356f3),-1L}){
 byte frame[0x600]{},owner[0x60]{},proxy[0x500]{},dispatcher[0x40]{},head[12]{},entry[12]{},context[56]{},callback[4]{};
 byte separate_callback[88]{},inners[2][4]{};void* vt[5]{};vt[4]=reinterpret_cast<void*>(destroy);at<void*>(separate_callback,0)=image+0x9c5cc;at<void*>(image+0x9c5cc,16)=image+0x38ba0;
 for(unsigned i=0;i<2;++i){auto base=separate_callback+8+i*40;inner_addresses[i]=inner_kinds[i]==0?nullptr:inner_kinds[i]==1?base:inners[i];if(inner_addresses[i])at<void*>(inner_addresses[i],0)=vt;at<void*>(base,0x24)=inner_addresses[i];inner_destroys[i]=0;}
 outer_address=separate_callback;outer_frees=0;vt[2]=reinterpret_cast<void*>(notify);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
 auto bp=frame+0x580;*reinterpret_cast<void**>(bp-0x4fc)=proxy;*reinterpret_cast<void**>(bp-0x530)=dispatcher;*reinterpret_cast<void**>(bp-0x510)=context;
 at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=present;
 at<void*>(head,0)=present?entry:head;at<void*>(head,4)=present?entry:head;
 at<void*>(entry,0)=head;at<void*>(entry,4)=head;at<void*>(entry,8)=context;
 *reinterpret_cast<void**>(bp-0x14)=context;*reinterpret_cast<long*>(bp-0x18)=hr;*reinterpret_cast<void**>(bp+0x38)=callback;
 memcpy(proxy+0x30,dispatcher,sizeof dispatcher);
 at<void*>(context,0)=vt;void* owned=storage==0?nullptr:storage==1?static_cast<void*>(context):separate_callback;at<void*>(context,0x24)=owned;context[0x28]=6;proxy[0x498]=1;node=entry;ctx=context;node_frees=context_frees=notifications=destroys=0;
 active_frame=bp;active_owner=dispatcher;expect_clean=phase==1&&present;nested_mode=nesting!=0;in_notification=false;
 run(image+0x365cb,bp,dispatcher,hr);
 check(notifications==(nesting?2u:1u)&&observed==hr&&proxy[0x498]==1);
 const bool cleaned=phase==1&&present;check(node_frees==present&&context_frees==unsigned(cleaned)&&destroys==(cleaned?(unsigned(inner_kinds[0]!=0)+unsigned(inner_kinds[1]!=0)):0));
  check(at<void*>(context,0x24)==(cleaned?nullptr:owned));check(at<void*>(callback,0)==vt);
 check(outer_frees==unsigned(cleaned));
 for(unsigned i=0;i<2;++i){check(inner_destroys[i]==unsigned(cleaned&&inner_kinds[i]!=0));check(at<void*>(separate_callback,8+i*40+0x24)==(cleaned?nullptr:inner_addresses[i]));}
 check(at<unsigned>(dispatcher,0x34)==0&&at<void*>(head,0)==head&&at<void*>(head,4)==head);
 printf("case=%u phase=%u present=%u status=%08lx context_frees=%u destroys=%u notified=1\n",cases++,phase,present,hr,context_frees,destroys);
 }
 }
 check(!memcmp(image+0x365ce,hooks[0].expected.data(),5));
 unsigned refused=0;
 for(unsigned i=0;i<11;++i){
  auto& value=image[0x365ce+i];value^=1;bool denied=false;
  try{rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){denied=true;}
  value^=1;check(denied);++refused;
 }
 check(rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(reinterpret_cast<uintptr_t>(image)).size()==1);
 check(cases==432&&refused==11);
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 432 Kick rejection cases with original outer destructor, all two-inner empty/inline/heap combinations, ordering and ownership checks, nested notifications and 11 guard refusals; synthetic inner destroy/allocator; no SDK/game/network.");
}
