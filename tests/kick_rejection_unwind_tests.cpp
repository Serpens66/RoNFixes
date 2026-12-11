#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "callback_context_fixture.hpp"
#include "kick-rejection-unwind-fixture.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_kick.hpp"
extern "C" {uintptr_t party_update_original_handler;void party_update_handler();void __CxxFrameHandler3();}
using byte=unsigned char;
byte* image;byte* frame;uintptr_t continuation;
byte owner[0x60],proxy[0x500],dispatcher[0x40],head[12],node[12],context[56],callback[4];
unsigned node_frees,context_frees,callback_destroys,notifications,unwinds,guard_count;unsigned seen[3];bool enabled,present;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok){if(!ok){puts("FAIL rejection unwind");ExitProcess(2);}}
int __cdecl lock(void*){return 0;}int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else{check(p==context&&n==56);++context_frees;}}
void __fastcall destroy(void*,void*,unsigned heap){check(heap==1);++callback_destroys;}
void __fastcall notify(void* self,void*,void* event,long result){check(self==frame-0x64&&event==nullptr&&result==long(0x8007000e));++notifications;check(context_frees==unsigned(enabled&&present));throw 719;}
void __fastcall cleanup(void* p,void*){
 void* expected[]{frame-0x64,frame+0xc,frame+0x34};
 check(unwinds<3&&p==expected[unwinds]);++seen[unwinds++];
}
void jump(unsigned r,void* p){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(p)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked)void cookie(){__asm ret}
void __cdecl prepare(byte* bp){frame=bp;
 *reinterpret_cast<unsigned*>(bp-4)=5;
 // Keep the original security-cookie slot at EBP-14 intact.
}
__declspec(naked)void bootstrap(){__asm{
 push ebp
 call prepare
 add esp,4
 lea ebx,dispatcher
 lea esi,context
 mov edi,8007000eh
 jmp dword ptr[continuation]
}}
struct Guard{~Guard(){++guard_count;}};
__declspec(noinline)void invoke(){Guard g;using Create=void(__thiscall*)(void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);reinterpret_cast<Create>(image+0x364a0)(proxy,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0);check(false);}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));check(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto& s:unwind_segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 for(auto r:unwind_relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 party_update_original_handler=reinterpret_cast<uintptr_t>(image+0x8d41d);at<void*>(image,0x364a6)=reinterpret_cast<void*>(party_update_handler);
 jump(0x8789f,reinterpret_cast<void*>(__CxxFrameHandler3));jump(0x86488,reinterpret_cast<void*>(cookie));
 jump(0x36680,reinterpret_cast<void*>(notify));jump(0x864c6,reinterpret_cast<void*>(release));at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 for(auto r:{0xa870u,0x155b0u})jump(r,reinterpret_cast<void*>(cleanup));
 jump(0x364cb,reinterpret_cast<void*>(bootstrap));continuation=reinterpret_cast<uintptr_t>(image+0x365cb);
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(reinterpret_cast<uintptr_t>(image));
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("rejected",hooks);if(phase==2)manager.remove("rejected");enabled=phase==1;
 for(unsigned has_context=0;has_context<2;++has_context){present=has_context!=0;
  memset(context,0,sizeof context);void* vt[5]{};vt[2]=reinterpret_cast<void*>(notify);vt[4]=reinterpret_cast<void*>(destroy);at<void*>(callback,0)=vt;at<void*>(owner,0x4c)=callback;
  at<void*>(context,0x24)=callback;context[0x28]=6;proxy[0x498]=1;
  at<void*>(dispatcher,0x30)=head;at<unsigned>(dispatcher,0x34)=has_context;at<void*>(head,0)=present?node:head;at<void*>(head,4)=present?node:head;
  at<void*>(node,0)=head;at<void*>(node,4)=head;at<void*>(node,8)=context;
  memcpy(proxy+0x30,dispatcher,sizeof dispatcher);
  node_frees=context_frees=callback_destroys=notifications=unwinds=guard_count=0;memset(seen,0,sizeof seen);int caught=0;
  try{invoke();}catch(int n){caught=n;}
  check(caught==719&&guard_count==1&&unwinds==3&&notifications==1&&proxy[0x498]==1);
  check(node_frees==has_context&&context_frees==unsigned(enabled&&present)&&callback_destroys==context_frees);
  printf("case=%u phase=%u present=%u caught=719 unwind_actions=3 outer_guard=1 freed=%u\n",cases++,phase,has_context,context_frees);
 }}
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 6 original Kick frame/EH rejection paths; preamble skips to rejection with prepared locals; cleanup callees are measurement adapters.");
}
