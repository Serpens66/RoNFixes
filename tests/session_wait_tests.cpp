#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "session_wait_fixture.hpp"
void require(bool value){if(!value)throw std::runtime_error("session wait contract");}
void* service;bool connected,has_error;unsigned login_calls;void* login_return;
void* __cdecl get_service(){return service;}
bool __fastcall hub(void*,void*){return connected;}
int __fastcall compare(void*,void*,const wchar_t*){return has_error?1:0;}
__declspec(naked) void login_adapter(){__asm{inc login_calls} __asm{jmp dword ptr [login_return]}}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
int main(){try{
 constexpr unsigned size=0x800000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 memcpy(image+0x5a3b0,wait_body,sizeof(wait_body));memcpy(image+0x14f50,status_body,sizeof(status_body));
 for(auto r:wait_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 *reinterpret_cast<void**>(image+0x6c503c)=reinterpret_cast<void*>(get_service);
 jump(image+0x2a0e0,reinterpret_cast<void*>(compare));
 // Keep the native retry decision and called_login store; replace only login construction/call/destruction.
 jump(image+0x5a438,reinterpret_cast<void*>(login_adapter));login_return=image+0x5a4ff;
 void* table[54]{};table[7]=image+0x14f50;table[53]=reinterpret_cast<void*>(hub);
 alignas(4) unsigned char object[0x934]{};*reinterpret_cast<void***>(object)=table;service=object;
 auto call=reinterpret_cast<int(__thiscall*)(void*)>(image+0x5a3b0);
 FlushInstructionCache(GetCurrentProcess(),image,size);
 unsigned cases=0;
 for(unsigned status=0;status<4;++status)for(bool network:{false,true})for(bool error:{false,true})for(bool previous:{false,true}){
  *reinterpret_cast<unsigned*>(object+0x930)=status;connected=network;has_error=error;login_calls=0;
  unsigned observed=99;bool observed_hub=false,called=previous;void* capture[]={&observed,&observed_hub,&called,nullptr,nullptr};
  unsigned expected=status==2?2:status==1?1:0;
  for(unsigned repetition=0;repetition<100;++repetition){
   int result=call(capture);
   require(observed==expected&&observed_hub==network);
   require(result==((expected==2&&network)||error?0:1));
   require(login_calls==(expected==0&&!previous?1u:0u));
   require(called==(previous||expected==0));++cases;
  }
 }
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" native wait iterations. Starting status with empty error keeps waiting and never requests login; logged-out/stopping may request login once; connected success/error exits. Service lookup, hub, string comparison and login body are adapters; no SDK faults or real popup loop executed.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
