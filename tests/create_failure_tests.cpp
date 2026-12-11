#include "core/module.hpp"
#include "create_failure_fixture.hpp"
#include <windows.h>
#include <array>
#include <cstring>
#include <iostream>
namespace rf::multiplayer_create_failure_stop { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); }
std::uintptr_t cleanup_address;
unsigned updates,freed,destructs;
unsigned order[2],deletion_flags[2]; bool bad;
void __fastcall destroy_callback(void* object,void*,unsigned heap) {
 auto p=static_cast<unsigned*>(object);
 if(destructs>=2) {bad=true;return;}
 order[destructs]=p[1];deletion_flags[destructs++]=heap;
}
void __cdecl destroy_error(void*,unsigned) {++freed;}
void __cdecl saw_update() {++updates;}
__declspec(naked) void success_path() { __asm {
 call saw_update
 jmp dword ptr [cleanup_address]
}}
// A private frame supplies native argument/local offsets. The SEH epilogue is outside this test.
__declspec(naked) void __cdecl invoke(void*,void*) { __asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 push ebx
 mov eax,[ebp+8]
 mov edx,[ebp+0ch]
 push ebp
 mov ebp,edx
 mov edi,12345678h
 mov esi,23456789h
 mov ebx,3456789ah
 call eax
 cmp edi,12345678h
 jne changed
 cmp esi,23456789h
 jne changed
 cmp ebx,3456789ah
 je unchanged
 changed:
 mov byte ptr [bad],1
 unchanged:
 pop ebp
 pop ebx
 pop edi
 pop esi
 mov esp,ebp
 pop ebp
 ret
}}
int main() {
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
 if(!base)return 2;
 memcpy(base+0x16cb7,entry,sizeof(entry));memcpy(base+0x16c71,error_tail,sizeof(error_tail));
 memcpy(base+0x1708b,cleanup,sizeof(cleanup));base[0x170c2]=0xc3;
 cleanup_address=reinterpret_cast<std::uintptr_t>(base+0x1708b);
 auto jump=[&](unsigned rva,void* dest) { auto p=base+rva; *p=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(p+5));memcpy(p+1,&rel,4);};
 jump(0x16cc3,reinterpret_cast<void*>(success_path));jump(0x864c6,reinterpret_cast<void*>(destroy_error));
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 rf::HookManager hooks(base,0x100000);
 bool rejected=false;base[0x170c1]^=1;
 try {rf::multiplayer_create_failure_stop::hooks_at(reinterpret_cast<std::uintptr_t>(base));}catch(const std::exception&){rejected=true;}
 base[0x170c1]^=1;if(!rejected)return 3;
 auto requests=rf::multiplayer_create_failure_stop::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 rejected=false;base[0x16cc2]^=1;
 try {hooks.install("tampered",requests);}catch(const std::exception&){rejected=true;}
 base[0x16cc2]^=1;if(!rejected || hooks.count())return 4;
 std::uintptr_t vtable[5]{};vtable[4]=reinterpret_cast<std::uintptr_t>(destroy_callback);
 unsigned cases=0;
 for(unsigned pass=0;pass<2;++pass) {
  if(pass)hooks.install("create_failure_stop",requests);
  for(unsigned success=0;success<2;++success)for(unsigned capacity:{7u,8u,40u,2048u})for(unsigned first=0;first<3;++first)for(unsigned second=0;second<3;++second) {
   alignas(16) unsigned char storage[512]{};auto frame=storage+256;
   auto set=[&](int offset,std::uintptr_t value){memcpy(frame+offset,&value,4);};
   unsigned outside[2][2]{};
   for(unsigned i=0;i<2;++i) {
    unsigned mode=i?second:first;int offset=i?0x3c:0x14;
    outside[i][0]=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(vtable));outside[i][1]=i+1;
    set(offset,reinterpret_cast<std::uintptr_t>(vtable));set(offset+4,i+1);
    set(offset+0x24,mode==0?0:reinterpret_cast<std::uintptr_t>(mode==1?frame+offset:reinterpret_cast<unsigned char*>(outside[i])));
   }
   alignas(16) std::uintptr_t error_buffer[16]{};error_buffer[0]=reinterpret_cast<std::uintptr_t>(error_buffer);
   set(-0xb4,reinterpret_cast<std::uintptr_t>(error_buffer+1));set(-0xa0,capacity);set(8,success);set(-4,success?1:3);
   updates=freed=destructs=0;bad=false;memset(order,0,sizeof(order));memset(deletion_flags,0,sizeof(deletion_flags));
   invoke(base+(success?0x16cb7:0x16c71),frame);
   if(bad || updates!=(pass?success:1) || freed!=unsigned(!success && capacity>=8) || destructs!=unsigned(first!=0)+unsigned(second!=0))return 5;
   unsigned index=0;
   for(unsigned i=0;i<2;++i) {unsigned mode=i?second:first;if(mode && (order[index]!=i+1 || deletion_flags[index++]!=unsigned(mode==2)))return 6;}
   unsigned state;memcpy(&state,frame-4,4);if(state!=1)return 7;
   unsigned pointer;memcpy(&pointer,frame+0x38,4);if(pointer)return 8;
   ++cases;
  }
 }
 hooks.remove("create_failure_stop");if(hooks.count() || memcmp(base+0x16cb7,entry,sizeof(entry)))return 9;
 VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" cases: original error-string cleanup and callback destructor dispatch; real hook; SDK/update body stubbed, SEH epilogue not executed.\n";
 return cases==144?0:10;
}
