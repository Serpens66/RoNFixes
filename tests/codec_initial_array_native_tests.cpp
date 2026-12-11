#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <filesystem>
using byte=unsigned char;
struct Segment{unsigned rva;std::vector<byte> bytes;};
#include "codec-array-hooks-fixture.hpp"
#include "fixes/multiplayer_text_codec/receiver_hooks.hpp"
extern "C" {uintptr_t party_update_original_handler;void party_update_handler();void __CxxFrameHandler3();}
byte* native_base;byte* active_frame;byte* destination;byte* source;
bool consume_active;byte* image;void* allocation;unsigned mode,path,allocs,frees,dtors;uintptr_t branch;const char* keys[]={"string_key1"};byte event_data[32],lobby[512];
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int l){if(!b){std::printf("FAIL line%d\n",l);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* dest){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(dest)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked) void guard(){__asm ret}
void* __cdecl allocate(unsigned n){require(n==4&&!allocation);++allocs;return allocation=std::malloc(n);}
void __cdecl release(void* p){require(p==allocation&&p);++frees;std::free(p);allocation=nullptr;}
void native_decode(void* output){void* fn=native_base+0xee10;__asm {
 push 0
 push 0
 xor edx,edx
 mov ecx,output
 call fn
 add esp,8
}}
void native_destroy(void* p){reinterpret_cast<void(__thiscall*)(void*)>(native_base+0x6290)(p);}
void __fastcall destroy(void* p,void*){++dtors;if(p==source){if(consume_active)require(at<unsigned>(p,8)==0);native_destroy(p);}}
int __stdcall getter(void*,const char*,const char** out){*out="x:y;";return 0;}
void __cdecl fail(){
 require(allocation==nullptr&&frees==1);
 auto head=at<byte*>(destination,4);auto node=at<byte*>(head,0);
 require(at<unsigned>(destination,8)==1&&node!=head&&at<byte*>(node,0)==head);
 require(at<unsigned>(node,24)==1&&node[8]=='x'&&at<unsigned>(node,48)==1&&node[32]=='y');
 native_destroy(destination);throw int(mode);
}
void __cdecl prepare(byte* frame){active_frame=frame;
 destination=frame-(path?0xbcu:0x9cu);source=frame-(path?0x36cu:0x348u);
 native_decode(destination);
}
// Prepare only the prerequisites of the selected original allocation path.
// Local map destruction is counted through adapters; no synthetic map is freed.
__declspec(naked) void bootstrap(){__asm {
 push ebp
 call prepare
 add esp,4
 mov dword ptr [ebp-4],0
 mov eax,offset keys
 mov esi,offset event_data
 cmp path,0
 jne private_data
 mov [ebp-30ch],eax
 mov dword ptr [ebp-304h],1
 jmp branch
private_data:
 mov [ebp-310h],eax
 mov dword ptr [ebp-308h],1
 jmp branch
}}
int main(int argc,char** argv){
 setvbuf(stdout,nullptr,_IONBF,0);require(argc==2);
 auto dll_path=std::filesystem::absolute(argv[1]).lexically_normal().make_preferred();
 native_base=reinterpret_cast<byte*>(LoadLibraryExW(dll_path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));require(native_base);
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xd0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 party_update_original_handler=reinterpret_cast<uintptr_t>(image+0x887fe);at<void*>(image,0xbc69)=reinterpret_cast<void*>(party_update_handler);
 jump(0x8789f,reinterpret_cast<void*>(__CxxFrameHandler3));jump(0x86488,reinterpret_cast<void*>(guard));
 jump(0xbc91,reinterpret_cast<void*>(bootstrap));jump(0x868f6,reinterpret_cast<void*>(allocate));jump(0x86811,reinterpret_cast<void*>(release));
 jump(0xbb20,reinterpret_cast<void*>(destroy));jump(0x6280,reinterpret_cast<void*>(destroy));jump(0x6290,reinterpret_cast<void*>(destroy));jump(0xee10,native_base+0xee10);
 // Preserve the original move body and redirect its sole clear call.
 std::memcpy(image+0x10660,native_base+0x10660,0x73);jump(0x7030,native_base+0x7030);
 jump(0xb430,native_base+0xb430);jump(0x106e0,native_base+0x106e0);
 at<void*>(image,0x98200)=reinterpret_cast<void*>(getter);at<void*>(image,0x981e8)=reinterpret_cast<void*>(getter);
 // After original delete[] and stack adjustment, terminate through a controlled exception.
 jump(0xc0a2,reinterpret_cast<void*>(fail));jump(0xc17a,reinterpret_cast<void*>(fail));
 FlushInstructionCache(GetCurrentProcess(),image,0xd0000);
 rf::HookManager manager(image,0xd0000);auto hooks=rf::multiplayer_text_codec::receiver_hooks_at(reinterpret_cast<uintptr_t>(image),true);
 for(unsigned phase=0;phase<3;++phase){consume_active=phase==1;if(phase==1)manager.install("array",hooks);if(phase==2)manager.remove("array");
 for(path=0;path<2;++path)for(mode=3;mode<=3;++mode){
  branch=reinterpret_cast<uintptr_t>(image+(path?0xc0e1:0xc002));allocs=frees=dtors=0;require(!allocation);int caught=0;
  try{reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0xbc50)(lobby,event_data,false);}catch(int n){caught=n;}
  require(caught==int(mode)&&allocs==1);require(frees==((phase==1||mode==3)?1u:0u));require(dtors==(mode==1?1u:2u));
  require(bool(allocation)==(phase!=1&&mode!=3));
  std::printf("PASS phase=%u path=%u stage=%u alloc=%u free=%u retained=%u dtors=%u\n",phase,path,mode,allocs,frees,allocation?1:0,dtors);
  // Release the confirmed original-code leak in the test harness itself.
  if(allocation){std::free(allocation);allocation=nullptr;}
 }
 }
 VirtualFree(image,0,MEM_RELEASE);std::puts("PASS6 original callees through installed/removed hooks and original initial-lobby EH: normal transferred data and cleanup preserved; source destroyed before destination verification; adapted prerequisites/callees, no game/network.");
}
