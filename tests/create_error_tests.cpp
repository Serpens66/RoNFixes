#include "fixes/multiplayer_create_error/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "create_error_fixture.hpp"
unsigned step,observations;bool bad,balanced;void* popup;void* message;
void require(bool ok){if(!ok)throw std::runtime_error("create error dialog contract");}
void __fastcall init(void* self,void*,unsigned flags){if(self!=popup||flags||step++!=0)bad=true;}
void __fastcall text(void* self,void*,void* value){if(self!=popup||value!=message||step++!=1)bad=true;}
void __fastcall exec(void* self,void*,unsigned,unsigned){if(self!=popup||step++!=2)bad=true;}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
void observe(safetyhook::Context&){if(step)bad=true;++observations;}
__declspec(naked) unsigned invoke(void*,void*,unsigned){
 __asm {
  push ebp
  mov ebp,esp
  sub esp,16
  mov eax,[ebp+16]
  mov [ebp-16],eax
  push edi
  push esi
  push ebx
  mov edi,[ebp+12]
  call dword ptr [ebp+8]
  lea ecx,[ebp-28]
  cmp esp,ecx
  sete balanced
  pop ebx
  pop esi
  pop edi
  mov esp,ebp
  pop ebp
  ret
 }
}
int main(){try{
 constexpr unsigned size=0xc00000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 auto base=reinterpret_cast<std::uintptr_t>(image);
 memcpy(image+0x55f031,branch_bytes,sizeof(branch_bytes));memcpy(image+0x55f1a6,dialog_bytes,sizeof(dialog_bytes));
 for(auto r:dialog_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(base-0x400000);
 // Only downstream UI calls and branch endpoints are adapters; branch/dialog bodies are original.
 const unsigned char success[]={0xb8,1,0,0,0,0xc3},failure[]={0xb8,2,0,0,0,0xc3};
 memcpy(image+0x55f03b,success,sizeof(success));memcpy(image+0x55f0cc,failure,sizeof(failure));
 jump(image+0x3c1c10,reinterpret_cast<void*>(init));jump(image+0x12ca60,reinterpret_cast<void*>(text));jump(image+0x12d970,reinterpret_cast<void*>(exec));
 *reinterpret_cast<void**>(image+0x88cd00)=image+0x900000;popup=image+0xab4fd0;message=image+0x90706c;
 FlushInstructionCache(GetCurrentProcess(),image,size);
 unsigned cases=0;
 for(unsigned mode=0;mode<3;++mode){
  const bool patched=mode!=0;
  rf::HookManager hooks(image,size);if(patched)hooks.install("create_error",rf::multiplayer_create_error::hooks_at(base,mode==2?observe:nullptr));
  for(unsigned state=0;state<=4;++state)for(unsigned result:{0u,1u,2u}){
   unsigned char object[12]{};object[8]=static_cast<unsigned char>(result);step=0;observations=0;bad=false;balanced=false;
   auto endpoint=invoke(image+0x55f031,object,state);
   require(endpoint==(result?1u:2u)&&balanced&&!bad&&observations==(mode==2?1u:0u));
   require(step==((patched&&state==4&&!result)?3u:0u));++cases;
  }
 }
 require(!memcmp(image+0x55f031,branch_bytes,sizeof(branch_bytes)));
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" original/patched native create-result cases: completed failure gets localized dialog sequence; success and incomplete states retain original endpoints; balanced stack and hook restoration checked. UI rendering and complete cleanup are not executed.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
