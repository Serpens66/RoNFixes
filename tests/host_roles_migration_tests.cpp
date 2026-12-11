#include <windows.h>
#include <cstring>
#include <iostream>
#include "host-migrate-role-fixture.hpp"
#include "fixes/multiplayer_host_roles/module.hpp"
using byte=unsigned char;byte* image;
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int line){if(!b){std::cerr<<"FAIL line "<<line<<std::endl;ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
void id(void* p,unsigned v){memset(p,0,24);at<unsigned>(p,0)=v;at<unsigned>(p,16)=1;at<unsigned>(p,20)=7;}
void* __fastcall copy_vector(void* out,void*,void* src){memcpy(out,src,12);return out;}
void __fastcall tidy(void*,void*){}
void* __fastcall assign(void* out,void*,void* src,unsigned pos,unsigned count){require(pos==0&&count==~0u);require(at<unsigned>(src,20)==7);memcpy(out,src,24);return out;}
int __fastcall compare(void* a,void*,void* b){require(at<unsigned>(a,20)==7&&at<unsigned>(b,20)==7);return int(at<unsigned>(a,0)!=at<unsigned>(b,0));}
void* __fastcall log_ctor(void* p,void*,const char*){memset(p,0,20);return p;}
void __fastcall log_line(void*,void*,void*){}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x120000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 memcpy(image+start,code,sizeof(code));for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 jump(0x1c770,reinterpret_cast<void*>(copy_vector));jump(0x1d230,reinterpret_cast<void*>(tidy));
 jump(0x1d610,reinterpret_cast<void*>(assign));jump(0x21050,reinterpret_cast<void*>(compare));
 jump(0x33a0,reinterpret_cast<void*>(log_ctor));jump(0x35a0,reinterpret_cast<void*>(tidy));
 rf::HookManager manager(image,0x120000);
 auto all_requests=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<uintptr_t>(image));
 std::vector<rf::HookRequest> requests{all_requests[1]};
 manager.install("host_roles",requests);require(manager.count()==1);
 unsigned cases=0,demotions=0;
 for(unsigned old=0;old<3;++old)for(unsigned next=0;next<3;++next)for(unsigned local=0;local<3;++local){
  byte sys[0x400]{},players[3][0xb0]{},members[3][0x60]{},packet[5]{};void* table[48]{};
  table[0xb4/4]=reinterpret_cast<void*>(log_line);at<void*>(sys,0)=table;
  for(unsigned i=0;i<3;++i){id(players[i]+0x2c,i+1);id(members[i],i+1);at<void*>(sys,8+i*4)=players[i];at<unsigned>(players[i],0x20)=0xa0u|unsigned(i==old)|(i==local?4u:0u);}
  at<unsigned>(sys,4)=3;at<void*>(sys,0x28)=players[local];at<void*>(sys,0x2c)=players[old];at<unsigned>(sys,0x58)=0xa0u|unsigned(old==local);
  at<void*>(sys,0x12c)=members;at<void*>(sys,0x130)=members+3;at<void*>(sys,0x134)=members+3;at<unsigned>(packet,1)=next;
  reinterpret_cast<void(__thiscall*)(void*,void*)>(image+start)(sys,packet);
  require(at<void*>(sys,0x2c)==players[next]);
  for(unsigned i=0;i<3;++i)require(at<unsigned>(players[i],0x20)==(0xa0u|unsigned(i==next)|(i==local?4u:0u)));
  require(at<unsigned>(sys,0x58)==(0xa0u|unsigned(next==local)));
  if(old==local&&old!=next)++demotions;++cases;
 }
 require(cases==27&&demotions==6);
 std::cout<<"PASS candidate migrate roles: cases=27 old_host_cleared=18 local_demotions=6 same_owner=9\n";
 std::cout<<"LIMIT synthetic DTO vector and SSO/string adapters; session and messenger null; no SDK or game execution.\n";
 manager.remove("host_roles");require(manager.count()==0);
 std::cout<<"PASS actual RoNFixes migration hooks installed and removed\n";
 VirtualFree(image,0,MEM_RELEASE);return 0;
}
