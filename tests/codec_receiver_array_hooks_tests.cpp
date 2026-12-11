#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <stdexcept>
using byte=unsigned char;
struct Segment{unsigned rva;std::vector<byte> bytes;};
#include "codec-array-hooks-fixture.hpp"
#include "fixes/multiplayer_text_codec/receiver_hooks.hpp"
extern "C" {uintptr_t party_update_original_handler;void party_update_handler();void __CxxFrameHandler3();}
byte* image;void* allocation;unsigned mode,path,allocs,frees,dtors;uintptr_t branch;const char* keys[]={"string_key1"};byte event_data[32],lobby[512];
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int l){if(!b){std::printf("FAIL line%d\n",l);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* dest){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(dest)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked) void guard(){__asm ret}
void* __cdecl allocate(unsigned n){require(n==4&&!allocation);++allocs;return allocation=std::malloc(n);}
void __cdecl release(void* p){require(p==allocation&&p);++frees;std::free(p);allocation=nullptr;}
void __fastcall destroy(void*,void*){++dtors;}
int __stdcall getter(void*,const char*,const char** out){*out="x:y;";return 0;}
void __cdecl fail(){throw int(mode);}
__declspec(naked) void decode(){__asm {
 cmp mode,1
 je bad
 mov eax,ecx
 ret
bad: jmp fail
}}
void __fastcall consume(void*,void*,void*){if(mode==2)fail();}
// Prepare only the prerequisites of the selected original allocation path.
// Local map destruction is counted through adapters; no synthetic map is freed.
__declspec(naked) void bootstrap(){__asm {
 mov dword ptr [ebp-4],1
 mov eax,offset keys
 mov [ebp-14h],eax
 mov esi,offset event_data
 mov edi,offset lobby
 mov [ebp-9ch],edi
 cmp path,0
 jne search
 mov dword ptr [ebp-98h],1
 jmp branch
search:
 mov dword ptr [ebp-0a0h],1
 jmp branch
}}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xd0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 party_update_original_handler=reinterpret_cast<uintptr_t>(image+0x88c54);at<void*>(image,0xe916)=reinterpret_cast<void*>(party_update_handler);
 jump(0x8789f,reinterpret_cast<void*>(__CxxFrameHandler3));jump(0x86488,reinterpret_cast<void*>(guard));
 jump(0xe93d,reinterpret_cast<void*>(bootstrap));jump(0x868f6,reinterpret_cast<void*>(allocate));jump(0x86811,reinterpret_cast<void*>(release));
 jump(0x6280,reinterpret_cast<void*>(destroy));jump(0x6290,reinterpret_cast<void*>(destroy));jump(0xee10,reinterpret_cast<void*>(decode));
 jump(0xb430,reinterpret_cast<void*>(consume));jump(0x106e0,reinterpret_cast<void*>(consume));
 at<void*>(image,0x98200)=reinterpret_cast<void*>(getter);at<void*>(image,0x981e8)=reinterpret_cast<void*>(getter);
 // After original delete[] and stack adjustment, terminate through a controlled exception.
 jump(0xeb99,reinterpret_cast<void*>(fail));jump(0xec61,reinterpret_cast<void*>(fail));
 FlushInstructionCache(GetCurrentProcess(),image,0xd0000);
 unsigned rejected=0;
 for(unsigned r:{0xc066u,0xc145u,0xeb68u,0xec25u,0xc080u,0xc158u,0xeb77u,0xec3fu})for(unsigned offset=0;offset<14;++offset){
  image[r+offset]^=1;bool caught=false;
  try{rf::multiplayer_text_codec::receiver_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){caught=true;}
  image[r+offset]^=1;require(caught);++rejected;
 }
 require(rejected==112);std::puts("PASS112 call-site contract mutations rejected before binding.");
 rf::HookManager manager(image,0xd0000);auto hooks=rf::multiplayer_text_codec::receiver_hooks_at(reinterpret_cast<uintptr_t>(image));
 // Include failure after all eight hooks became active; destructor must roll back.
 const std::vector<byte> original(image,image+0xd0000);
 for(unsigned failure=0;failure<=hooks.size();++failure){
  bool caught=false;
  try{rf::HookManager transaction(image,0xd0000);
   if(failure<hooks.size())transaction.install_test_failure("array",hooks,failure);
   else{transaction.install("array",hooks);require(transaction.count()==8);throw std::runtime_error("after all hooks");}
  }catch(const std::runtime_error&){caught=true;}
  require(caught&&manager.count()==0);require(std::memcmp(image,original.data(),original.size())==0);
 }
 std::puts("PASS9 activation/terminal failure boundaries restore entire fixture before retry.");
 for(unsigned phase=0;phase<3;++phase){if(phase==1)manager.install("array",hooks);if(phase==2)manager.remove("array");
 for(path=0;path<2;++path)for(mode=1;mode<=3;++mode){
  branch=reinterpret_cast<uintptr_t>(image+(path?0xebbf:0xeb02));allocs=frees=dtors=0;require(!allocation);int caught=0;
  try{reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0xe910)(lobby,event_data);}catch(int n){caught=n;}
  require(caught==int(mode)&&allocs==1);require(frees==((phase==1||mode==3)?1u:0u));require(dtors==(mode==1?2u:3u));
  require(bool(allocation)==(phase!=1&&mode!=3));
  std::printf("PASS phase=%u path=%u stage=%u alloc=%u free=%u retained=%u dtors=%u\n",phase,path,mode,allocs,frees,allocation?1:0,dtors);
  // Release the confirmed original-code leak in the test harness itself.
  if(allocation){std::free(allocation);allocation=nullptr;}
 }
 }
 VirtualFree(image,0,MEM_RELEASE);std::puts("PASS18 installed/removed hooks with original receiver EH: enabled hooks release arrays; removal restores original exceptional leak; adapted prerequisites/callees, no game/network.");
}
