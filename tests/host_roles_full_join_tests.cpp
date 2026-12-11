#include "core/config.hpp"
#include <windows.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include "capacity_fixture.hpp"
#include "host_player_lifetime_fixture.hpp"
#include "host_join_eh_fixture.hpp"
extern "C" {uintptr_t host_join_original_handler;void host_join_handler();void __CxxFrameHandler3();}
unsigned fault_mode,releases,unwind_closes;
#include "fixes/multiplayer_host_roles/module.hpp"
#include "fixes/multiplayer_capacity/module.hpp"
#include "fixes/multiplayer_join_lifetime/module.hpp"
using byte=unsigned char;
byte* image;void* player_table[16]{};unsigned allocations,constructions,loopbacks,destructions;
std::vector<void*> owned;
std::vector<void*> id_storage;unsigned heap_mode;
bool shared_names;unsigned name_guts[4]{};wchar_t name_chars[2]={L'A',0};
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int line){if(!b){std::printf("FAIL line %d\n",line);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
void id(void* p,unsigned v){std::memset(p,0,24);at<unsigned>(p,0)=v;at<unsigned>(p,16)=1;at<unsigned>(p,20)=7;}
void* __fastcall assign(void* p,void*,void* q,unsigned pos,unsigned count){require(pos==0&&count==~0u);if(!owned.empty()){unsigned offset=fault_mode==1?0x2c:fault_mode==4?0x5c:fault_mode==5?0x44:0;if(offset&&p==static_cast<byte*>(owned.back())+4+offset)throw int(100+fault_mode);}require(at<unsigned>(q,20)==7);std::memcpy(p,q,24);
 if(heap_mode&&!owned.empty())for(unsigned off:{0x2cu,0x44u,0x5cu})if(p==static_cast<byte*>(owned.back())+4+off){
  const unsigned cap=heap_mode==1?15:2055;auto raw=std::calloc(1,(cap+1)*2+64);require(raw);id_storage.push_back(raw);
  auto data=reinterpret_cast<uintptr_t>(raw);if(heap_mode==2){data=(data+4+31)&~uintptr_t(31);*reinterpret_cast<void**>(data-4)=raw;}
  std::memcpy(reinterpret_cast<void*>(data),q,4);at<void*>(p,0)=reinterpret_cast<void*>(data);at<unsigned>(p,20)=cap;
 }
 return p;}
void* __fastcall empty_native(void* p,void*,void*){if(fault_mode==3&&!owned.empty()&&p==static_cast<byte*>(owned.back())+4+0x74)throw 103;std::memset(p,0,20);return p;}
void* __fastcall make_name(void* p,void*,void*){
 std::memset(p,0,20);if(shared_names){at<void*>(p,0)=name_guts;at<unsigned short>(p,8)=1;static_cast<byte*>(p)[11]=1;++at<unsigned short>(name_guts,12);}return p;
}
void __fastcall unwind_native(void* p,void*){++unwind_closes;reinterpret_cast<void(__thiscall*)(void*)>(image+0x35a0)(p);}
void* __fastcall empty_wide(void* p,void*,void*,unsigned){std::memset(p,0,24);at<unsigned>(p,20)=7;return p;}
void* __fastcall append_wide(void* p,void*,void*,unsigned,unsigned){return p;}
void __fastcall log_line(void*,void*,void*){}
void __cdecl log_format(void*,void*,...){}
void* __fastcall guid(void* p,void*){if(fault_mode==2)throw 102;return static_cast<byte*>(p)+4;}
void* __fastcall player_guid(void* p,void*,void* out){auto source=static_cast<byte*>(p)+0x2c;if(at<unsigned>(source,20)>=8)id(out,at<unsigned>(at<void*>(source,0),0));else std::memcpy(out,source,24);return out;}
void __fastcall loopback(void*,void*){++loopbacks;}
void __fastcall cancel(void* p,void*){at<unsigned>(p,0x58)&=~0x80u;}
void* __cdecl allocate(unsigned n){require(n==0xb0);++allocations;auto p=std::calloc(1,n);require(p);owned.push_back(p);return p;}
void __stdcall construct(void* p,unsigned size,unsigned count,void* ctor,void* dtor){require(size==0xac&&count==1);require(ctor==image+0x273a0&&dtor==image+0x27540);++constructions;reinterpret_cast<void*(__thiscall*)(void*)>(ctor)(p);require(at<unsigned>(p,0x20)==0&&at<unsigned>(p,0xa8)==~0u);}
unsigned __stdcall tick(){return 12345;}
unsigned array_releases;
void __stdcall destroy_array(void* p,unsigned size,unsigned count,void* dtor){require(size==0xac&&count==1&&dtor==image+0x27540);reinterpret_cast<void(__thiscall*)(void*)>(dtor)(p);}
void __cdecl delete_array(void* p,unsigned bytes){require(bytes==0xb0&&at<unsigned>(p,0)==1);++array_releases;for(auto& slot:owned)if(slot==p)slot=nullptr;std::free(p);}
void __cdecl release(void* p){bool found=false;for(auto& slot:id_storage)if(slot==p){slot=nullptr;found=true;break;}require(found);++releases;std::free(p);}
void __fastcall unwind_close(void*,void*){++unwind_closes;}
int main(int argc,char**){
 shared_names=argc>1;name_guts[0]=reinterpret_cast<unsigned>(name_chars);name_guts[1]=name_guts[2]=1;name_guts[3]=1;
 require(!rf::Config{}.enabled("multiplayer_host_roles")&&!rf::Config{}.enabled("multiplayer_join_lifetime"));
 require(rf::parse_config("[fixes]\nmultiplayer_host_roles=true\nmultiplayer_join_lifetime=true\n").enabled("multiplayer_join_lifetime"));
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x130000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 for(const auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(const auto& s:player_segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:player_relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 at<void*>(image,0x6f050)=reinterpret_cast<void*>(tick);
 at<void*>(image,0x77c98+0x24)=reinterpret_cast<void*>(player_guid);
 for(const auto& s:join_eh_segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:join_eh_relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 host_join_original_handler=reinterpret_cast<uintptr_t>(image+0x6679a);
 jump(0x64080,reinterpret_cast<void*>(__CxxFrameHandler3));
 jump(0x3590,reinterpret_cast<void*>(unwind_native));jump(0x1ca50,reinterpret_cast<void*>(unwind_close));
 at<void*>(image,0x6f210)=reinterpret_cast<void*>(release);
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 at<void*>(image,0x18c76)=reinterpret_cast<void*>(host_join_handler);
 jump(0x39763,reinterpret_cast<void*>(destroy_array));jump(0x39750,reinterpret_cast<void*>(delete_array));
 jump(0x9670,reinterpret_cast<void*>(make_name));if(!shared_names)jump(0x9060,reinterpret_cast<void*>(empty_native));jump(0x33a0,reinterpret_cast<void*>(empty_native));
 jump(0x1d610,reinterpret_cast<void*>(assign));jump(0x1d510,reinterpret_cast<void*>(empty_wide));jump(0x1e500,reinterpret_cast<void*>(empty_wide));jump(0x1e5e0,reinterpret_cast<void*>(append_wide));jump(0x39c86,reinterpret_cast<void*>(construct));
 at<void*>(image,0x6f20c)=reinterpret_cast<void*>(allocate);player_table[0x24/4]=reinterpret_cast<void*>(player_guid);
 rf::HookManager manager(image,0x130000);auto all=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<uintptr_t>(image));
 std::vector<rf::HookRequest> role_hooks{all[2],all[3]};manager.install("roles",role_hooks);manager.install("capacity",rf::multiplayer_capacity::hooks_at(reinterpret_cast<uintptr_t>(image)));
 auto lifetime_hooks=rf::multiplayer_join_lifetime::hooks_at(reinterpret_cast<uintptr_t>(image));manager.install("join_lifetime",lifetime_hooks);
 unsigned sequences=0,duplicates=0,rejections=0;
 for(unsigned owner=1;owner<=8;++owner)for(unsigned local=1;local<=8;++local){
  byte sys[0x400]{},service[28]{},owner_id[24]{};void* table[48]{};void* svc[57]{};
  table[0xb4/4]=reinterpret_cast<void*>(log_line);table[0xbc/4]=reinterpret_cast<void*>(log_format);table[0x70/4]=reinterpret_cast<void*>(cancel);
  svc[0xe0/4]=reinterpret_cast<void*>(guid);svc[0xd8/4]=reinterpret_cast<void*>(loopback);
  at<void*>(sys,0)=table;at<void*>(sys,0xcc)=service;at<void*>(service,0)=svc;id(service+4,local);id(owner_id,owner);at<unsigned>(sys,0x58)=0xa1;
  allocations=constructions=loopbacks=0;
  using Entry=void(__thiscall*)(void*,void*,void*);auto enter=reinterpret_cast<Entry>(image+0x18c70);
  for(unsigned member=1;member<=8;++member){
   byte dto[0x60]{};for(unsigned o=0;o<0x60;o+=24)id(dto+o,member);
   enter(sys,dto,owner_id);require(at<unsigned>(sys,4)==member&&allocations==member&&constructions==member);
   require(loopbacks==unsigned(local<=member));
   for(unsigned i=0;i<member;++i){auto p=at<void*>(sys,8+i*4);require(at<unsigned>(p,0x20)==(2u|unsigned(i+1==owner)|(i+1==local?4u:0u)));}
   require((at<unsigned>(sys,0x58)&1)==(local<=member?unsigned(local==owner):1u));
   byte before[sizeof sys];std::memcpy(before,sys,sizeof sys);enter(sys,dto,owner_id);
   require(std::memcmp(before,sys,sizeof sys)==0&&allocations==member&&constructions==member&&loopbacks==unsigned(local<=member));++duplicates;
  }
  byte extra[0x60]{};for(unsigned o=0;o<0x60;o+=24)id(extra+o,9);
  byte before[sizeof sys];std::memcpy(before,sys,sizeof sys);enter(sys,extra,owner_id);
  require(std::memcmp(before,sys,sizeof sys)==0&&allocations==8&&constructions==8);++rejections;
  for(auto p:owned){auto player=static_cast<byte*>(p)+4;reinterpret_cast<void*(__thiscall*)(void*,unsigned)>(image+0x194a0)(player,3);++destructions;}owned.clear();require(at<unsigned short>(name_guts,12)==1);++sequences;
 }
 manager.remove("join_lifetime");
 // Compare original and hooked main bodies under the same injected native dependency failures.
 for(unsigned hooked=0;hooked<3;++hooked){
  if(!hooked)manager.remove("roles");else if(hooked==1)manager.install("roles",role_hooks);else manager.install("join_lifetime",rf::multiplayer_join_lifetime::hooks_at(reinterpret_cast<uintptr_t>(image)));
  for(fault_mode=1;fault_mode<=5;++fault_mode)for(heap_mode=0;heap_mode<3;++heap_mode){
   if(shared_names&&fault_mode==3)continue; // Shared native assignment has no allocating call on this path.
   byte sys[0x400]{},service[28]{},owner_id[24]{},dto[0x60]{};void* table[48]{};void* svc[57]{};
   table[0xb4/4]=reinterpret_cast<void*>(log_line);table[0xbc/4]=reinterpret_cast<void*>(log_format);
   svc[0xe0/4]=reinterpret_cast<void*>(guid);at<void*>(service,0)=svc;id(service+4,1);
   at<void*>(sys,0)=table;at<void*>(sys,0xcc)=service;id(owner_id,1);for(unsigned o=0;o<0x60;o+=24)id(dto+o,1);
   allocations=constructions=releases=unwind_closes=0;int caught=0;const auto prior_array_releases=array_releases;
   try{reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(image+0x18c70)(sys,dto,owner_id);}catch(int value){caught=value;}
   require(caught==int(100+fault_mode)&&allocations==1&&constructions==1&&unwind_closes==4);
   require(at<unsigned>(sys,4)==(fault_mode==2?1u:0u));
   require(array_releases==prior_array_releases+unsigned(hooked==2&&fault_mode!=2));
   const unsigned copied=fault_mode==4?1u:fault_mode==5?2u:fault_mode==2?3u:0u;
   require(releases==((heap_mode&&hooked==2&&fault_mode!=2)?copied:0u));
   require(at<void*>(sys,0x2c)==(fault_mode!=2?nullptr:static_cast<byte*>(owned.back())+4));
   for(auto p:owned){if(!p)continue;reinterpret_cast<void*(__thiscall*)(void*,unsigned)>(image+0x194a0)(static_cast<byte*>(p)+4,3);}owned.clear();require(releases==(heap_mode?copied:0u));for(auto p:id_storage)require(!p);id_storage.clear();require(at<unsigned short>(name_guts,12)==1);
  }
 }
 fault_mode=0;require(array_releases==(shared_names?548u:557u));manager.remove("join_lifetime");
 for(const auto& hook:lifetime_hooks)require(std::memcmp(image+hook.rva,hook.expected.data(),hook.expected.size())==0);
 if(shared_names)std::puts("PASS shared-name mode: native assignment/refcount close; 36 exception cases; external name reference preserved");
 std::puts("PASS native unwind: original/roles/cleanup x 5 exceptions x 3 storage modes; all four unpublished copy failures freed exactly once only with cleanup; published service failure retained");
 manager.remove("capacity");manager.remove("roles");VirtualFree(image,0,MEM_RELEASE);
 require(sequences==64&&duplicates==512&&rejections==64&&destructions==512);
 std::puts("PASS full OnPlayerJoined body: sequences=64 new_players=512 duplicates=512 full_roster_rejections=64 native_constructions=512 native_destructions=512 native_array_deletes=verified");
 std::puts("LIMIT allocator/string/log/service/timer and constructor-iterator adapters; original join exception handler/unwind map execute with runtime bridge and short-ID destructor adapters; player ID heap storage and aligned deallocation covered; actual allocating copy dependency remains adapted.");
}
