#include <windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include "fixes/multiplayer_update_completion/member_snapshot.hpp"
#include "update_completion_fixture.hpp"
void require(bool ok){if(!ok)throw std::runtime_error("native update completion result");}
unsigned calls;long received;bool unexpected;
void __fastcall deliver(void*,void*,long* value){++calls;received=*value;}
void __cdecl empty_function(){unexpected=true;throw std::runtime_error("unexpected empty function");}
bool __cdecl equal_text(const char* a,unsigned an,const char* b,unsigned bn){return an==bn&&!memcmp(a,b,an);}
void jump(unsigned char* p,void* target){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(p+5));}
template<class T> void put(unsigned char* p,unsigned offset,T value){memcpy(p+offset,&value,sizeof(value));}
int main(){try{
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xc0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 memcpy(image+0x35910,completion_body,sizeof(completion_body));for(auto r:completion_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x10000000);
 image[0x86488]=0xc3; // Test-only cookie checker; no altered callback branches.
 jump(image+0x9320,reinterpret_cast<void*>(equal_text));put(image,0x98074,reinterpret_cast<void*>(empty_function));
 FlushInstructionCache(GetCurrentProcess(),image,0xc0000);
 auto invoke=reinterpret_cast<void(__thiscall*)(void*,void*,long)>(image+0x35910);
 void* table[3]={nullptr,nullptr,reinterpret_cast<void*>(deliver)};void** function=table;
 unsigned cases=0;
 for(bool member:{false,true})for(bool chat:{false,true})for(unsigned expected:{0u,1u,99u})for(unsigned observed:{0u,1u,99u})for(long transport:{0x40200L,static_cast<long>(0x80040201u)})for(long result:{0L,static_cast<long>(0x80004005u)}){
  alignas(4) unsigned char proxy[0x4a0]{},capture[0x38]{},head[0xf8]{},node[0xf8]{},event[24]{};
  put(head,0,member?node:head);put(proxy,0x1b4,head);put(proxy,0x478,"self");proxy[0x498]=1;
  memcpy(node+0x94,"self",5);put(node,0xa4,4u);put(node,0xa8,15u);put(node,0xf4,observed);
  put(capture,0,proxy);put(capture,0x2c,&function);capture[0x30]=chat;put(capture,0x34,expected);put(event,4,result);
  calls=0;received=0;invoke(capture,transport<0?nullptr:event,transport);
  long want=transport<0?transport:chat?result:!member?static_cast<long>(0x892356cdu):observed!=expected?static_cast<long>(0x892356f3u):result;
  require(calls==1&&received==want&&!proxy[0x498]&&!unexpected);++cases;
 }
 auto read=[](std::uint32_t address,void* out,std::size_t size){SIZE_T count{};return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),out,size,&count)&&count==size;};
 unsigned lookup_cases=0;
 for(unsigned shape:{0u,1u,2u})for(unsigned target:{0u,1u,2u,3u})for(bool heap:{false,true}){
  alignas(4) unsigned char proxy[0x4a0]{},capture[0x38]{},head[0xf8]{},nodes[3][0xf8]{},event[24]{};
  std::string names[3]={"a","b","c"};if(heap)for(auto& name:names)name+="-long-member-identity";
  const char* self=target<3?names[target].c_str():"absent";
  unsigned root=shape==0?1:shape==1?0:2;
  put(head,0,nodes[0]);put(head,4,nodes[root]);put(head,8,nodes[2]);head[0xd]=1;
  for(unsigned n=0;n<3;++n){
   put(nodes[n],0,head);put(nodes[n],4,head);put(nodes[n],8,head);
   if(heap)put(nodes[n],0x94,names[n].c_str());else memcpy(nodes[n]+0x94,names[n].c_str(),2);
   put(nodes[n],0xa4,static_cast<unsigned>(names[n].size()));put(nodes[n],0xa8,heap?31u:15u);put(nodes[n],0xf4,2u);
  }
  if(shape==0){put(nodes[1],0,nodes[0]);put(nodes[1],8,nodes[2]);put(nodes[0],4,nodes[1]);put(nodes[2],4,nodes[1]);}
  if(shape==1)for(unsigned n=0;n<2;++n){put(nodes[n],8,nodes[n+1]);put(nodes[n+1],4,nodes[n]);}
  if(shape==2)for(unsigned n=1;n<3;++n){put(nodes[n],0,nodes[n-1]);put(nodes[n-1],4,nodes[n]);}
  put(proxy,0x1b4,head);put(proxy,0x478,self);proxy[0x498]=1;
  auto snapshot=rf::multiplayer_update_completion::member_version(reinterpret_cast<std::uint32_t>(proxy),read);
  require(proxy[0x498]==1 && snapshot.has_value()==(target<3));if(snapshot)require(*snapshot==2);
  put(capture,0,proxy);put(capture,0x2c,&function);put(capture,0x34,2u);
  calls=0;received=0;invoke(capture,event,0x40200);
  require(calls==1&&received==(target<3?0L:static_cast<long>(0x892356cdu))&&!unexpected);
  ++lookup_cases;
 }
 // Lobby with four people: a different version per member catches accidental
 // use of the host's version, an adjacent member's version, or the largest one.
 for(unsigned target=0;target<4;++target)for(bool version_matches:{false,true}){
  alignas(4) unsigned char proxy[0x4a0]{},capture[0x38]{},head[0xf8]{},nodes[4][0xf8]{},event[24]{};
  const char* names[]={"alice","bob","carol","dave"};
  constexpr unsigned versions[]={4,7,2,9};
  put(head,0,nodes[0]);put(head,4,nodes[1]);put(head,8,nodes[3]);head[0xd]=1;
  for(unsigned n=0;n<4;++n){
   put(nodes[n],0,head);put(nodes[n],4,head);put(nodes[n],8,head);
   const auto length=static_cast<unsigned>(std::strlen(names[n]));
   std::memcpy(nodes[n]+0x94,names[n],length+1);
   put(nodes[n],0xa4,length);put(nodes[n],0xa8,15u);put(nodes[n],0xf4,versions[n]);
  }
  put(nodes[1],0,nodes[0]);put(nodes[0],4,nodes[1]);
  put(nodes[1],8,nodes[3]);put(nodes[3],4,nodes[1]);
  put(nodes[3],0,nodes[2]);put(nodes[2],4,nodes[3]);
  put(proxy,0x1b4,head);put(proxy,0x478,names[target]);proxy[0x498]=1;
  auto snapshot=rf::multiplayer_update_completion::member_version(reinterpret_cast<std::uint32_t>(proxy),read);
  require(proxy[0x498]==1 && snapshot==versions[target]);
  put(capture,0,proxy);put(capture,0x2c,&function);
  put(capture,0x34,versions[version_matches?target:(target+1)%4]);
  calls=0;received=0;invoke(capture,event,0x40200);
  require(calls==1&&received==(version_matches?0L:static_cast<long>(0x892356f3u))&&!unexpected);
  ++lookup_cases;
 }
 // Malformed memory is not classified as a legitimately absent member.
 bool rejected=false;try{rf::multiplayer_update_completion::member_version(0,read);}catch(const std::runtime_error&){rejected=true;}require(rejected);
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<lookup_cases<<" snapshot/original multi-node comparisons plus unreadable-cache rejection.\n";
 std::cout<<"PASS "<<cases<<" original completion cases: timeout/null event, empty member cache, matching/mismatching update counter, chat bypass, and SDK result propagation. Function delivery/string comparison/cookie check are test adapters; SDK event ordering and lobby recreation are not executed.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
