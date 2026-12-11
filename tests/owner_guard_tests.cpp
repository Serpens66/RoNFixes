#include "fixes/multiplayer_owner_guard/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "owner_guard_fixture.hpp"
void require(bool v){if(!v)throw std::runtime_error("owner guard contract");}
bool balanced;void* fault_ip;ULONG_PTR fault_address;unsigned faults;
__declspec(naked) unsigned invoke(void*,void*,long){
 __asm {
  push ebp
  mov ebp,esp
  sub esp,0x100
  push ebx
  push esi
  push edi
  mov eax,[ebp+12]
  mov [ebp-0x9c],eax
  mov eax,[ebp+16]
  call dword ptr [ebp+8]
  lea ecx,[ebp-0x10c]
  cmp esp,ecx
  sete balanced
  pop edi
  pop esi
  pop ebx
  mov esp,ebp
  pop ebp
  ret
 }
}
int filter(EXCEPTION_POINTERS* e){
 if(e->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION)return EXCEPTION_CONTINUE_SEARCH;
 fault_ip=e->ExceptionRecord->ExceptionAddress;fault_address=e->ExceptionRecord->ExceptionInformation[1];++faults;
 return EXCEPTION_EXECUTE_HANDLER;
}
unsigned checked_invoke(void* code,void* owner,long hr){
 __try{return invoke(code,owner,hr);}__except(filter(GetExceptionInformation())){return 2;}
}
int main(){try{
 constexpr unsigned size=0x330000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 auto base=reinterpret_cast<std::uintptr_t>(image);
 memcpy(image+0x381b0,owner_getter_body,sizeof(owner_getter_body));
 memcpy(image+0xeca0,owner_consumer_body,sizeof(owner_consumer_body));
 for(auto r:owner_getter_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(base-0x10000000);
 // Disable SDK tracing as in its native uninitialized tracing state.
 *reinterpret_cast<void**>(image+0x324000)=image+0x324000;
 // Stop after the original owner dereference or at the shared no-refresh continuation.
 const unsigned char present[]={0xb8,1,0,0,0,0xc3},skipped[]={0x31,0xc0,0xc3};
 memcpy(image+0xecd0,present,sizeof(present));memcpy(image+0xed5e,skipped,sizeof(skipped));
 FlushInstructionCache(GetCurrentProcess(),image,size);
 auto get=reinterpret_cast<long(__thiscall*)(void*,void**)>(image+0x381b0);
 unsigned cases=0;
 for(bool patched:{false,true}){
  rf::HookManager hooks(image,size);if(patched)hooks.install("owner_guard",rf::multiplayer_owner_guard::hooks_at(base));
  for(bool initialized:{false,true})for(bool present_owner:{false,true}){
   alignas(4) unsigned char lobby[0x124]{};
   lobby[0x120]=initialized;lobby[0x10c]=present_owner;
   *reinterpret_cast<const char**>(lobby+0x104)="owner";
   void* owner=nullptr;auto hr=get(lobby,&owner);
   require(hr==(initialized?0:static_cast<long>(0x89236205u)));
   require(owner==(initialized&&present_owner?lobby+0x104:nullptr));
   faults=0;balanced=false;fault_ip=nullptr;fault_address=99;
   auto result=checked_invoke(image+0xeca0,owner,hr);
   const bool crash=initialized&&!present_owner&&!patched;
   require(result==(crash?2u:initialized&&present_owner?1u:0u));
   require(faults==(crash?1u:0u));
   if(crash)require(fault_ip==image+0xeccc&&fault_address==0);
   else require(balanced);
   ++cases;
  }
 }
 require(!memcmp(image+0xeca0,owner_consumer_body,sizeof(owner_consumer_body)));
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" native SDK getter / proxy consumer cases: successful absent owner faults at original dereference; guard skips it, error/present-owner paths and stack preserved. Hooks restore original bytes. Handle lookup, SDK publication and downstream cache/UI processing are not executed.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
