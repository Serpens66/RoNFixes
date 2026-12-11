#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "callback_context_fixture.hpp"
#include "leave-rejection-unwind-fixture.hpp"
#include "fixes/multiplayer_lobby_admission/leave_native.hpp"
using namespace rf::multiplayer_lobby_admission;
using namespace rf::multiplayer_creation_attempt;
extern "C" {uintptr_t party_update_original_handler;void party_update_handler();void __CxxFrameHandler3();}
using byte=unsigned char;
byte* image;byte* frame;uintptr_t continuation;
byte owner[0x60],proxy[0x500],dispatcher[0x40],head[12],node[12],context[56],callback[4];
unsigned node_frees,context_frees,callback_destroys,notifications,unwinds,guard_count;unsigned seen[2];bool enabled,present;unsigned mode,sdk_calls;EntityKey key{"player","type"};
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok){if(!ok){puts("FAIL rejection unwind");ExitProcess(2);}}
int __cdecl lock(void*){return 0;}int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else{check(p==context&&n==56);++context_frees;}}
void __fastcall destroy(void*,void*,unsigned heap){check(heap==1);++callback_destroys;}
void __fastcall notify(void*,void*,long* result){check(*result==long(0x8007000e));++notifications;check(context_frees==0);throw 720;}
void __fastcall cleanup(void* p,void*){
 void* expected[]{frame-0x74,frame+0x10};
 check(unwinds<2&&p==expected[unwinds]);++seen[unwinds++];
}
void jump(unsigned r,void* p){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(p)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked)void cookie(){__asm ret}
std::int32_t __stdcall sdk(std::uintptr_t handle,const EntityKey* actual,void* opaque){
 ++sdk_calls;check(handle==0x2345&&actual==&key&&opaque==context);if(mode==0)throw 719;return static_cast<std::int32_t>(0x8007000e);
}
void __cdecl prepare(byte* bp){frame=bp;
 *reinterpret_cast<unsigned*>(bp-4)=5;
 *reinterpret_cast<void**>(bp-0x14)=dispatcher;
 *reinterpret_cast<void**>(bp-0x18)=context;
 *reinterpret_cast<void**>(bp-0x1c)=&key;
 *reinterpret_cast<void**>(bp+0x34)=callback;
}
__declspec(naked)void bootstrap(){__asm{
 push ebp
 call prepare
 add esp,4
 lea ebx,proxy
 mov ecx,2345h
 lea eax,context
 jmp dword ptr[continuation]
}}
struct Guard{~Guard(){++guard_count;}};
__declspec(noinline)void invoke(){Guard g;using Create=void(__thiscall*)(void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);reinterpret_cast<Create>(image+0x329e0)(proxy,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0);check(false);}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));check(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto& s:unwind_segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 for(auto r:unwind_relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 party_update_original_handler=reinterpret_cast<uintptr_t>(image+0x8ce95);at<void*>(image,0x329e6)=reinterpret_cast<void*>(party_update_handler);
 jump(0x8789f,reinterpret_cast<void*>(__CxxFrameHandler3));jump(0x86488,reinterpret_cast<void*>(cookie));
 jump(0x864c6,reinterpret_cast<void*>(release));at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 for(auto r:{0xa870u})jump(r,reinterpret_cast<void*>(cleanup));
 jump(0x32a0b,reinterpret_cast<void*>(bootstrap));continuation=reinterpret_cast<uintptr_t>(image+0x32b6e);at<void*>(image,0x981bc)=reinterpret_cast<void*>(sdk);
 rf::HookManager manager(image,0xc0000);auto hooks=leave_hooks_at(reinterpret_cast<uintptr_t>(image));
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");enabled=phase==1;
 for(mode=0;mode<2;++mode){unsigned has_context=1;present=true;
  memset(context,0,sizeof context);void* vt[5]{};vt[2]=reinterpret_cast<void*>(notify);vt[4]=reinterpret_cast<void*>(destroy);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
  at<void*>(context,0x24)=callback;context[0x28]=1;proxy[0x498]=1;
  at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=has_context;at<void*>(head,0)=present?node:head;at<void*>(head,4)=present?node:head;
  at<void*>(node,0)=head;at<void*>(node,4)=head;at<void*>(node,8)=context;
  node_frees=context_frees=callback_destroys=notifications=unwinds=guard_count=0;memset(seen,0,sizeof seen);int caught=0;
  auto identity=std::make_shared<Attempt>(cases+1,reinterpret_cast<uintptr_t>(proxy)-0x2c8);check(identity->bind_handle(0x2345));
  LeaveScope observed(identity,key);sdk_calls=0;
  try{invoke();}catch(int n){caught=n;}
  check(sdk_calls==1);
  check(observed.state()==(!enabled?LeaveObservation::State::none:mode==0?LeaveObservation::State::unknown:LeaveObservation::State::rejected));
  if(enabled)check(!observed.claim_fallback(identity));
  check(caught==(mode==0?719:720)&&guard_count==1&&unwinds==2&&notifications==mode&&proxy[0x498]==1);
  check(node_frees==mode&&context_frees==0&&callback_destroys==0);
  printf("case=%u phase=%u mode=%u caught=%d unwind_actions=2 outer_guard=1 sdk_calls=1\n",cases++,phase,mode,caught);
 }}
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 6 original Leave frame/EH submission paths; before/install/remove hook; SDK throw versus negative return and notification throw; cleanup callees are measurement adapters.");
}
