#include <windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <functional>
void dispatch_pair(void(*)(),void(*)(),bool);
std::function<void()> native_left,native_start;
void pump_left(){native_left();}
void pump_start(){native_start();}
#include "leave_start_fixture.hpp"
void require(bool v){if(!v)throw std::runtime_error("leave/start completion contract");}
unsigned char* manager;unsigned char* connection;unsigned leave_calls,key_calls,send_calls,enable_calls;
bool cleared(){return !manager[0xc8]&&!manager[0xcd]&&*reinterpret_cast<int*>(manager+0xc4)==-1&&!*reinterpret_cast<unsigned*>(manager+0xa4)&&!*reinterpret_cast<unsigned*>(manager+0xbc);}
void* __fastcall current_lobby(void*,void*,int index){require(index==-1);return nullptr;}
void __fastcall left(void*,void*){require(cleared());++leave_calls;}
void __fastcall key(const char* name,const char* value){require(cleared()&&leave_calls==1);require(!strcmp(name,"lobby_type")&&!strcmp(value,"playing"));++key_calls;}
void __fastcall send(void* self,void*,unsigned slot,bool force){require(self==connection&&connection[0x3a]==2&&slot==0&&!force);++send_calls;}
void* __fastcall window(void*,void*,void*,int arg){require(arg==0);return connection;}
void __fastcall enable(void* self,void*,int enabled){require(self==connection&&enabled==1);++enable_calls;}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
int main(){try{
 constexpr unsigned size=0xc00000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 auto delta=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 memcpy(image+0xff600,leave_body,sizeof(leave_body));memcpy(image+0x61ba0,start_body,sizeof(start_body));
 for(auto r:leave_relocations)*reinterpret_cast<unsigned*>(image+r)+=delta;
 for(auto r:start_relocations)*reinterpret_cast<unsigned*>(image+r)+=delta;
 jump(image+0x630b70,reinterpret_cast<void*>(key));jump(image+0x54ec40,reinterpret_cast<void*>(send));jump(image+0x654110,reinterpret_cast<void*>(enable));
 strcpy_s(reinterpret_cast<char*>(image+0x6d49a8),16,"lobby_type");strcpy_s(reinterpret_cast<char*>(image+0x6d4988),16,"playing");
 alignas(4) unsigned char mgr[0xd0]{},conn[0x40]{},setup[0x25d8]{},strings[0x14]{};
 manager=mgr;connection=conn;void* mt[25]{};mt[24]=reinterpret_cast<void*>(current_lobby);*reinterpret_cast<void***>(mgr)=mt;
 void* wt[266]{};wt[265]=reinterpret_cast<void*>(window);*reinterpret_cast<void***>(setup+0x25d4)=wt;
 void* ct[3]={nullptr,nullptr,reinterpret_cast<void*>(left)};void** receiver=ct;
 alignas(4) unsigned char capture[0x30]{};*reinterpret_cast<void**>(capture)=mgr;*reinterpret_cast<void**>(capture+0x2c)=&receiver;
 *reinterpret_cast<void**>(image+0x8ab3a0)=setup;*reinterpret_cast<void**>(image+0x80622c)=conn;*reinterpret_cast<void**>(image+0x806378)=strings;
 *reinterpret_cast<void**>(strings+0x10)=image+0x900000;
 auto leave=reinterpret_cast<void(__thiscall*)(void*)>(image+0xff600);
 auto start=reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x61ba0);
 FlushInstructionCache(GetCurrentProcess(),image,size);
 unsigned cases=0;
 for(unsigned mode=0;mode<3;++mode)for(bool joined_heap:{false,true})for(bool pending_heap:{false,true})for(unsigned supplied_id:{0u,1u}){
  wchar_t old_joined[16]=L"old",old_pending[16]=L"pending";
  for(auto offset:{0x94u,0xacu}){bool heap=offset==0x94?joined_heap:pending_heap;memset(mgr+offset,0,24);*reinterpret_cast<unsigned*>(mgr+offset+16)=3;*reinterpret_cast<unsigned*>(mgr+offset+20)=heap?15:7;if(heap)*reinterpret_cast<void**>(mgr+offset)=offset==0x94?old_joined:old_pending;else *reinterpret_cast<wchar_t*>(mgr+offset)=L'x';}
  mgr[0xc8]=mgr[0xcd]=1;*reinterpret_cast<int*>(mgr+0xc4)=0;conn[0x3a]=0;leave_calls=key_calls=send_calls=enable_calls=0;
  native_left=[&]{leave(capture);require(cleared()&&leave_calls==1&&conn[0x3a]==0);};
  native_start=[&]{start(nullptr,reinterpret_cast<void*>(supplied_id));};
  if(!mode){pump_left();pump_start();}else dispatch_pair(pump_left,pump_start,mode==2);
  require(cleared()&&conn[0x3a]==2&&key_calls==1&&send_calls==1&&enable_calls==1);++cases;
 }
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" composed native leave/start cases: leave clears IDs/flags before callback, subsequent start still writes ready=2, requests playing and reenables Start with current SetupWin present. ID argument is unused. Both input orders also run through the complete native proxy Update, which delivers Leave before deferred PostUpdate. SDK input, subscription lookup, context storage and allocation helpers are adapters; actual Steam timing is not executed.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
