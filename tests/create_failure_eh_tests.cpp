#include "core/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <vector>
#include "create_failure_eh_fixture.hpp"
namespace rf::multiplayer_create_failure_stop { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); }
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" { std::uintptr_t rf_create_test_original_handler; void rf_create_test_handler(); }
struct NativeFunction { unsigned words[10]; };
static_assert(sizeof(NativeFunction)==40);
std::uintptr_t hook_entry,cleanup_entry,vtable[5];
unsigned cookie=0x519fc287,stage,modes[2],outside[2][2],updates,destructs,order[2],flags[2];
bool bad;
void __fastcall destroy_callback(void* object,void*,unsigned heap) {
 if(destructs>=2){bad=true;return;}
 order[destructs]=static_cast<unsigned*>(object)[1];flags[destructs++]=heap;
}
void __cdecl prepare(void* raw) {
 auto frame=static_cast<unsigned char*>(raw);
 for(unsigned i=0;i<2;++i) {
  auto object=reinterpret_cast<unsigned*>(frame+(i?0x3c:0x14));
  object[0]=unsigned(reinterpret_cast<std::uintptr_t>(vtable));object[1]=i+1;
  outside[i][0]=object[0];outside[i][1]=i+1;
  object[9]=modes[i]==0?0:unsigned(reinterpret_cast<std::uintptr_t>(modes[i]==1?object:outside[i]));
 }
 *reinterpret_cast<unsigned*>(frame-4)=1;
 if(stage==1)throw 71;
}
void __cdecl update() {++updates;if(stage==2)throw 72;}
__declspec(naked) void setup_frame() {__asm {
 push ebp
 call prepare
 add esp,4
 jmp dword ptr [hook_entry]
}}
__declspec(naked) void success_path() {__asm {
 call update
 jmp dword ptr [cleanup_entry]
}}
__declspec(naked) void check_cookie() {__asm {
 cmp ecx,cookie
 jne invalid_cookie
 ret
 invalid_cookie:
 int 3
 ret
}}
int main() {
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 for(const auto& s:eh_segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:eh_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 // Keep SafeSEH enabled: the image entry forwards to the copied original handler.
 rf_create_test_original_handler=reinterpret_cast<std::uintptr_t>(base+0x89c98);
 *reinterpret_cast<void**>(base+0x16b86)=reinterpret_cast<void*>(rf_create_test_handler);
 auto jump=[&](unsigned rva,void* dest){auto p=base+rva;*p=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(p+5));memcpy(p+1,&rel,4);};
 jump(0x16bad,reinterpret_cast<void*>(setup_frame));jump(0x16cc3,reinterpret_cast<void*>(success_path));
 jump(0x86488,reinterpret_cast<void*>(check_cookie));
 *reinterpret_cast<unsigned*>(base+0xb2024)=cookie;
 *reinterpret_cast<void**>(base+0x9821c)=reinterpret_cast<void*>(__CxxFrameHandler3);
 const unsigned char thunk[]={0xff,0x25,0,0,0,0};memcpy(base+0x8789f,thunk,6);
 *reinterpret_cast<std::uintptr_t*>(base+0x878a1)=reinterpret_cast<std::uintptr_t>(base+0x9821c);
 hook_entry=reinterpret_cast<std::uintptr_t>(base+0x16cb7);cleanup_entry=reinterpret_cast<std::uintptr_t>(base+0x1708b);
 vtable[4]=reinterpret_cast<std::uintptr_t>(destroy_callback);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 rf::HookManager hooks(base,0x100000);auto requests=rf::multiplayer_create_failure_stop::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 unsigned cases=0;
 for(unsigned pass=0;pass<2;++pass) {
  if(pass)hooks.install("create_failure_stop",requests);
  for(unsigned success=0;success<2;++success)for(stage=0;stage<3;++stage)for(modes[0]=0;modes[0]<3;++modes[0])for(modes[1]=0;modes[1]<3;++modes[1]) {
   updates=destructs=0;bad=false;memset(order,0,sizeof(order));memset(flags,0,sizeof(flags));int caught=0;
   // PODs provide the exact original by-value stack layout; native code owns their cleanup.
   try {reinterpret_cast<void(__fastcall*)(void*,void*,unsigned,void*,void*,NativeFunction,NativeFunction)>(base+0x16b80)(nullptr,nullptr,success,nullptr,nullptr,{},{});}
   catch(int e){caught=e;}
   unsigned expected_updates=stage==1?0:(!pass||success);
   int expected_exception=stage==1?71:(stage==2&&expected_updates?72:0);
   if(bad || caught!=expected_exception || updates!=expected_updates || destructs!=unsigned(modes[0]!=0)+unsigned(modes[1]!=0)) {
    std::cerr<<"Failure pass="<<pass<<" success="<<success<<" stage="<<stage<<" caught="<<caught<<" destructs="<<destructs<<"\n";return 3;
   }
   unsigned index=0;
   for(unsigned i=0;i<2;++i)if(modes[i]) {if(order[index]!=i+1 || flags[index]!=unsigned(modes[i]==2))return 4;++index;}
   ++cases;
  }
 }
 hooks.remove("create_failure_stop");VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" original-frame cases: normal return and C++ unwind, exact callback cleanup; original SEH, cookies and ret 0x5c executed. SDK/body stubbed.\n";
 return cases==108?0:5;
}
