#include <windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "lock_completion_fixture.hpp"
void require(bool v){if(!v)throw std::runtime_error("lock completion contract");}
unsigned calls;long observed;unsigned char* service;
void __fastcall completed(void*,void*,long* result){require(service[0x498]==0);observed=*result;++calls;}
int main(){try{
 constexpr unsigned size=0xc0000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 memcpy(image+0x38470,lock_body,sizeof(lock_body));
 for(auto r:lock_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x10000000);
 image[0x86488]=0xc3; // Cookie verifier adapter; native completion body otherwise unchanged.
 FlushInstructionCache(GetCurrentProcess(),image,size);
 void* table[3]={nullptr,nullptr,reinterpret_cast<void*>(completed)};void** receiver=table;
 alignas(4) unsigned char owner[0x49c]{};service=owner;
 alignas(4) unsigned char capture[0x38]{};
 *reinterpret_cast<void**>(capture+8)=service;*reinterpret_cast<void**>(capture+0x34)=&receiver;
 auto call=reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(image+0x38470);
 unsigned cases=0;
 for(long dispatcher:{0L,1L,static_cast<long>(0x80040201u)})for(long result:{0L,1L,static_cast<long>(0x89236223u)})for(unsigned pending:{0u,1u}){
  unsigned event[6]={8,static_cast<unsigned>(result),0x12345678,0,0,0};
  // Negative dispatcher status must not dereference the event (native timeout uses null).
  void* supplied=dispatcher<0?nullptr:event;
  service[0x498]=static_cast<unsigned char>(pending);calls=0;observed=99;
  call(capture,&supplied,&dispatcher);
  require(service[0x498]==0&&calls==1&&observed==(dispatcher<0?dispatcher:result));++cases;
 }
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" native lock completions: pending flag clears before delivery, dispatcher failure bypasses null event, nonnegative dispatcher status forwards SDK result. Cookie verifier and final receiver are adapters; no timing, leave ordering or stale-lobby reachability established.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
