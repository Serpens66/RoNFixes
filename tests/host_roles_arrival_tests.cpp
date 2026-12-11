#include <windows.h>
#include <cstring>
#include <iostream>
#include <algorithm>
#include "fixes/multiplayer_host_roles/module.hpp"
#include "host-join-role-fixture.hpp"

using byte=unsigned char;byte* image;void* entry;
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int line){if(!b){std::cerr<<"FAIL line "<<line<<std::endl;ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
void id(void* p,unsigned v){memset(p,0,24);at<unsigned>(p,0)=v;at<unsigned>(p,16)=1;at<unsigned>(p,20)=7;}
void* __fastcall assign(void* out,void*,void* src,unsigned pos,unsigned count){require(pos==0&&count==~0u);memcpy(out,src,24);return out;}
void* __fastcall log_ctor(void* p,void*,const char*){memset(p,0,20);return p;}
void __fastcall log_line(void*,void*,void*){}
void __fastcall close_string(void*,void*){}
void* __fastcall get_guid(void* service,void*){return static_cast<byte*>(service)+4;}
unsigned loopbacks;
void __fastcall loopback(void*,void*){++loopbacks;}
void __fastcall cancel_join(void* sys,void*){at<unsigned>(sys,0x58)&=~0x80u;}
__declspec(naked) void __stdcall run_block(void* member,void* owner,void* sys,void* player){__asm {
 push ebp
 mov ebp,esp
 sub esp,0x100
 push ebx
 push esi
 push edi
 mov ebx,[ebp+0x10]
 mov edi,[ebp+0x14]
 mov [ebp-0x2c],ebx
 mov eax,[ebp+0xc]
 jmp dword ptr [entry]
}}
__declspec(naked) void finish_block(){__asm {
 lea esp,[ebp-0x10c]
 pop edi
 pop esi
 pop ebx
 mov esp,ebp
 pop ebp
 ret 16
}}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x120000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 memcpy(image+start,code,sizeof(code));for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 entry=image+start;jump(0x1925b,reinterpret_cast<void*>(finish_block));
 jump(0x1d610,reinterpret_cast<void*>(assign));jump(0x33a0,reinterpret_cast<void*>(log_ctor));jump(0x35a0,reinterpret_cast<void*>(close_string));
 rf::HookManager manager(image,0x120000);
 auto all_requests=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<uintptr_t>(image));
 std::vector<rf::HookRequest> requests{all_requests[2],all_requests[3]};
 manager.install("host_roles",requests);require(manager.count()==2);
 unsigned cases=0,missing_promotions=0,retained_demotions=0;
 for(unsigned member=1;member<=3;++member)for(unsigned owner=1;owner<=4;++owner)
 for(unsigned local=1;local<=3;++local)for(unsigned hosting=0;hosting<=1;++hosting){
  byte sys[0x400]{},player[0xb0]{},oldplayer[0xb0]{},member_id[24]{},owner_id[24]{},service[28]{};
  void* table[48]{};void* svc_table[57]{};
  table[0xb4/4]=reinterpret_cast<void*>(log_line);table[0x70/4]=reinterpret_cast<void*>(cancel_join);
  svc_table[0xe0/4]=reinterpret_cast<void*>(get_guid);svc_table[0xd8/4]=reinterpret_cast<void*>(loopback);
  at<void*>(sys,0)=table;at<void*>(sys,0xcc)=service;at<void*>(service,0)=svc_table;
  id(service+4,local);id(member_id,member);id(owner_id,owner);id(player+0x2c,member);
  at<unsigned>(player,0x20)=2;at<void*>(sys,0x2c)=oldplayer;at<unsigned>(sys,0x58)=0xa0u|hosting;
  loopbacks=0;run_block(member_id,owner_id,sys,player);
  require(at<unsigned>(player,0x20)==(2u|unsigned(member==owner)|(member==local?4u:0u)));
  require(at<void*>(sys,0x2c)==(member==owner?player:oldplayer));
  require(at<void*>(sys,0x28)==(member==local?player:nullptr));
  require(at<unsigned>(sys,0x58)==((member==local?0x20u:0xa0u)|(member==local?unsigned(member==owner):hosting)));
  require(loopbacks==unsigned(member==local));
  if(member==local&&member==owner&&!hosting)++missing_promotions;
  if(member==local&&member!=owner&&hosting)++retained_demotions;
  ++cases;
 }
 require(cases==72&&missing_promotions==3&&retained_demotions==9);
 std::cout<<"PASS candidate join role block: cases=72 local_owner_promotions=3 local_nonowner_demotions=9\n";
 std::cout<<"LIMIT original role block only; new player and stack supplied, short IDs, service/log/string adapters; excludes allocation, duplicate detection, actual SDK and full-function exception cleanup.\n";
 unsigned sequences=0,steps=0;
 for(unsigned owner=1;owner<=3;++owner)for(unsigned local=1;local<=3;++local)
 for(unsigned initial_hosting=0;initial_hosting<=1;++initial_hosting)for(unsigned dirty=0;dirty<=1;++dirty){
  unsigned order[]={1,2,3};
  do {
   byte sys[0x400]{},players[3][0xb0]{},owner_id[24]{},service[28]{};
   void* table[48]{};void* svc_table[57]{};
   table[0xb4/4]=reinterpret_cast<void*>(log_line);table[0x70/4]=reinterpret_cast<void*>(cancel_join);
   svc_table[0xe0/4]=reinterpret_cast<void*>(get_guid);svc_table[0xd8/4]=reinterpret_cast<void*>(loopback);
   at<void*>(sys,0)=table;at<void*>(sys,0xcc)=service;at<void*>(service,0)=svc_table;
   id(service+4,local);id(owner_id,owner);at<unsigned>(sys,0x58)=0xa0u|initial_hosting;
   bool local_seen=false,owner_seen=false;loopbacks=0;
   for(unsigned j=0;j<3;++j){
    unsigned member=order[j];byte member_id[24]{};id(member_id,member);
    byte* player=players[member-1];id(player+0x2c,member);at<unsigned>(player,0x20)=2;
    at<void*>(sys,8+j*4)=player;at<unsigned>(sys,4)=j+1;
    // Simulate old host marks surviving an owner change before local creation.
    if(dirty&&(owner_seen||member==owner))for(unsigned k=0;k<j;++k)at<unsigned>(players[order[k]-1],0x20)|=1u;
    run_block(member_id,owner_id,sys,player);
    local_seen|=member==local;owner_seen|=member==owner;
    require(at<void*>(sys,0x28)==(local_seen?players[local-1]:nullptr));
    require(at<void*>(sys,0x2c)==(owner_seen?players[owner-1]:nullptr));
    const unsigned hosting=local_seen?unsigned(owner==local):initial_hosting;
    require(at<unsigned>(sys,0x58)==((local_seen?0x20u:0xa0u)|hosting));
    for(unsigned k=0;k<=j;++k){unsigned known=order[k];require(at<unsigned>(players[known-1],0x20)==(2u|unsigned(known==owner)|(known==local?4u:0u)));}
    require(loopbacks==unsigned(local_seen));++steps;
   }
   ++sequences;
  }while(std::next_permutation(order,order+3));
 }
 require(sequences==216&&steps==648);
 std::cout<<"PASS combined role arrival orders: sequences=216 native_steps=648 permutations=6 initial_hosting=0/1 stale_marks=covered\n";
 // Exercise all eight slots with each possible owner/local identity and cyclic arrival orders.
 unsigned full_capacity_sequences=0,full_capacity_steps=0;
 for(unsigned owner=1;owner<=8;++owner)for(unsigned local=1;local<=8;++local)
 for(unsigned initial_hosting=0;initial_hosting<=1;++initial_hosting)for(unsigned dirty=0;dirty<=1;++dirty){
  for(unsigned rotation=0;rotation<8;++rotation){
   unsigned order[8];for(unsigned i=0;i<8;++i)order[i]=(i+rotation)%8+1;
   byte sys[0x400]{},players[8][0xb0]{},owner_id[24]{},service[28]{};
   void* table[48]{};void* svc_table[57]{};
   table[0xb4/4]=reinterpret_cast<void*>(log_line);table[0x70/4]=reinterpret_cast<void*>(cancel_join);
   svc_table[0xe0/4]=reinterpret_cast<void*>(get_guid);svc_table[0xd8/4]=reinterpret_cast<void*>(loopback);
   at<void*>(sys,0)=table;at<void*>(sys,0xcc)=service;at<void*>(service,0)=svc_table;
   id(service+4,local);id(owner_id,owner);at<unsigned>(sys,0x58)=0xa0u|initial_hosting;
   bool local_seen=false,owner_seen=false;loopbacks=0;
   for(unsigned j=0;j<8;++j){
    unsigned member=order[j];byte member_id[24]{};id(member_id,member);
    byte* player=players[member-1];id(player+0x2c,member);at<unsigned>(player,0x20)=2;
    at<void*>(sys,8+j*4)=player;at<unsigned>(sys,4)=j+1;
    // Simulate old host marks surviving an owner change before local creation.
    if(dirty&&(owner_seen||member==owner))for(unsigned k=0;k<j;++k)at<unsigned>(players[order[k]-1],0x20)|=1u;
    run_block(member_id,owner_id,sys,player);
    local_seen|=member==local;owner_seen|=member==owner;
    require(at<void*>(sys,0x28)==(local_seen?players[local-1]:nullptr));
    require(at<void*>(sys,0x2c)==(owner_seen?players[owner-1]:nullptr));
    const unsigned hosting=local_seen?unsigned(owner==local):initial_hosting;
    require(at<unsigned>(sys,0x58)==((local_seen?0x20u:0xa0u)|hosting));
    for(unsigned k=0;k<=j;++k){unsigned known=order[k];require(at<unsigned>(players[known-1],0x20)==(2u|unsigned(known==owner)|(known==local?4u:0u)));}
    require(loopbacks==unsigned(local_seen));++full_capacity_steps;
   }
   ++full_capacity_sequences;
  }
 }
 require(full_capacity_sequences==2048&&full_capacity_steps==16384);
 std::cout<<"PASS full capacity role arrival orders: sequences=2048 native_steps=16384 cyclic_orders=8 initial_hosting=0/1 stale_marks=covered\n";
 manager.remove("host_roles");require(manager.count()==0);
 std::cout<<"PASS actual RoNFixes arrival hooks installed and removed\n";
 VirtualFree(image,0,MEM_RELEASE);return 0;
}
