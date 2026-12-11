#include "fixes/multiplayer_session_failure/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "session_failure_fixture.hpp"
void require(bool value){if(!value)throw std::runtime_error("session failure contract");}
unsigned char* current;unsigned party_handle;bool user_fail,chat_fail,unsetup_ok;unsigned errors,cleanups,reinitializations,unsets,error_status;void* success_return;
void* __cdecl singleton(){return &party_handle;}
long __stdcall token(void*,void*,void*){return 0;}
unsigned __stdcall user(unsigned,void*,void*,unsigned* out){if(!user_fail)*out=17;return user_fail?1:0;}
unsigned __stdcall device(unsigned,unsigned* out){*out=19;return 0;}
unsigned __stdcall chat(unsigned,unsigned,void*,void*,unsigned* out){if(!chat_fail)*out=18;return chat_fail?1:0;}
bool __fastcall unsetup(void*,void*){++unsets;if(unsetup_ok){*reinterpret_cast<unsigned*>(current+0x21c)=0;*reinterpret_cast<unsigned*>(current+0x220)=0;}return unsetup_ok;}
unsigned __stdcall cleanup(unsigned){++cleanups;return 0;}
void __fastcall clear(void*,void*){}
void __fastcall initialize(void*,void*,unsigned){++reinitializations;party_handle=20;}
void __fastcall construct(void*,void*,const wchar_t*,unsigned){}
void __fastcall error(void*,void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned){++errors;error_status=*reinterpret_cast<unsigned*>(current+0x930);}
__declspec(naked) void success_adapter(){__asm{add esp,8} __asm{jmp dword ptr [success_return]}}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
template<class T>void put(unsigned char* p,unsigned r,T v){memcpy(p+r,&v,sizeof(v));}
int main(){try{
 constexpr unsigned size=0xc0000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 auto base=reinterpret_cast<std::uintptr_t>(image);memcpy(image+0x148e0,auth_body,sizeof(auth_body));
 for(auto r:auth_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(base-0x10000000);
 image[0x86488]=0xc3;jump(image+0x2bd50,reinterpret_cast<void*>(singleton));jump(image+0x2be30,reinterpret_cast<void*>(unsetup));jump(image+0x2ca70,reinterpret_cast<void*>(clear));jump(image+0x2bdb0,reinterpret_cast<void*>(initialize));jump(image+0x8980,reinterpret_cast<void*>(construct));jump(image+0x20d70,reinterpret_cast<void*>(error));
 jump(image+0x14b5b,reinterpret_cast<void*>(success_adapter));success_return=image+0x14ce6;
 put(image,0x981d8,reinterpret_cast<void*>(token));put(image,0x9817c,reinterpret_cast<void*>(user));put(image,0x9816c,reinterpret_cast<void*>(device));put(image,0x9815c,reinterpret_cast<void*>(chat));put(image,0x9819c,reinterpret_cast<void*>(cleanup));
 FlushInstructionCache(GetCurrentProcess(),image,size);
 auto call=reinterpret_cast<void(__thiscall*)(void*,bool)>(image+0x148e0);
 unsigned cases=0;
 for(bool patched:{false,true}){
  rf::HookManager hooks(image,size);if(patched)hooks.install("session_failure",rf::multiplayer_session_failure::hooks_at(base));
  for(bool authenticated:{false,true})for(bool uf:{false,true})for(bool cf:{false,true})for(bool teardown:{false,true})for(bool callback:{false,true})for(unsigned initial:{0u,1u,2u,3u}){
   alignas(4) unsigned char service[0xa00]{},capture[0x58]{};current=service;party_handle=20;
   put(capture,0,service);put(capture,0x54,callback?1u:0u);put(service,0x930,initial);put(service,0x730,23u);
   user_fail=uf;chat_fail=cf;unsetup_ok=teardown;errors=cleanups=reinitializations=unsets=0;error_status=99;
   call(capture,authenticated);
   const bool failed=authenticated&&(uf||cf);
   unsigned expected=!authenticated?0:!failed?2:patched&&initial==1?0:initial;
   require(*reinterpret_cast<unsigned*>(service+0x930)==expected);
   require(errors==((!authenticated||failed)&&callback?1u:0u));if(errors)require(error_status==expected);
   require(unsets==(failed?1u:0u)&&cleanups==(failed&&!teardown?1u:0u)&&reinitializations==cleanups);
   require(*reinterpret_cast<unsigned*>(service+0x730)==23);
   if(failed)require(!*reinterpret_cast<unsigned*>(service+0x21c)&&!*reinterpret_cast<unsigned*>(service+0x220));++cases;
  }
 }
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" original/patched authentication completion cases: setup failure exits Starting before error delivery, other pre-existing statuses preserved, native auth failure/success unchanged, both native cleanup branches retained. SDK, cleanup bodies, string delivery and post-status success body are adapters; no real network retry.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
