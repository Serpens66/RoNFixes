#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <thread>
#include <string>
#include <algorithm>
#include "fixes/multiplayer_cache_replay/module.hpp"
#include "fixes/multiplayer_cache_session_reset/module.hpp"
#include "hooks/manager.hpp"
#include "cache_replay_fixture.hpp"
using byte=unsigned char;
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" {uintptr_t cache_original_handler;void cache_handler();}
byte* image;
thread_local unsigned stage,mode,new_count,cases,logs,received,closed,patched,freed,member_allocations;
thread_local bool disconnecting,inside;
thread_local byte replacement[8][34]{};
unsigned player_table[4]{},messenger_table[3]{};void* messenger=messenger_table;
thread_local std::vector<unsigned> joined;
thread_local void* nested_sys;
thread_local HANDLE own_event,peer_event;
thread_local bool heap_cache_mode;
thread_local void* live_cache;
thread_local unsigned dto_constructed,dto_destroyed;
thread_local std::vector<void*> owned_strings,grown_caches;
thread_local unsigned growth_allocations;
unsigned service_table[57]{},local_id[6]{};void* service=service_table;
thread_local unsigned serialized;
const unsigned fifos[]={0x220,0x1d8,0x1fc,0x244};
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok,unsigned line){if(!ok){std::cerr<<"FAIL case="<<cases<<" patched="<<patched<<" stage="<<stage<<" mode="<<mode<<" line="<<line<<std::endl;ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
LONG WINAPI exception_report(EXCEPTION_POINTERS* p){std::cerr<<"EXCEPTION "<<std::hex<<p->ExceptionRecord->ExceptionCode<<" at="<<p->ExceptionRecord->ExceptionAddress<<" image="<<static_cast<void*>(image)<<std::dec<<" case="<<cases<<std::endl;return EXCEPTION_EXECUTE_HANDLER;}
void jump(unsigned rva,void* target){image[rva]=0xe9;at<unsigned>(image,rva+1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(image+rva+5));}
void __fastcall close_string(void*,void*){++closed;}
void __fastcall log_line(void*,void*,void*){if(!disconnecting){if(logs++==stage&&stage<2)throw 42;}}
void* __fastcall make_string(void* d,void*,const char*){return d;}
const char* __fastcall string_chars(void*,void*){return "fixture";}
void __cdecl observe_free(void* p){
 require(p);++freed;
 for(auto* owned:{&owned_strings,&grown_caches}){
  auto it=std::find(owned->begin(),owned->end(),p);
  if(it!=owned->end()){std::free(p);owned->erase(it);return;}
 }
 if(heap_cache_mode){require(p==live_cache);std::free(p);live_cache=nullptr;}
} // Earlier matrices retain storage; lifetime cases really free owned cache buffers.
// These adapters isolate empty SDK DTO containers and game Strings. They do not
// stand in for the Sys constructor/destructor or their cache/FIFO cleanup.
void* __fastcall empty_dto_construct(void* p,void*){memset(p,0,0xd0);++dto_constructed;return p;}
void __fastcall empty_dto_destroy(void* p,void*){require(!at<void*>(p,0x5c));++dto_destroyed;}
void* __fastcall assign_empty_string(void* p,void*,void*){memset(p,0,20);return p;}
void construct_sys(void* sys){require(reinterpret_cast<void*(__thiscall*)(void*)>(image+0x14c40)(sys)==sys);require(!at<void*>(sys,0x334)&&!at<unsigned>(sys,0x328)&&at<unsigned>(sys,0x58)==0x40);}
void destroy_sys(void* sys){reinterpret_cast<void(__thiscall*)(void*)>(image+0x152c0)(sys);require(!at<void*>(sys,0x334)&&!at<unsigned>(sys,0x328)&&!live_cache);}
void heap_publish(void* sys,unsigned count,unsigned first){
 require(!live_cache);live_cache=std::calloc(8,34);require(live_cache);
 for(unsigned i=0;i<count;++i){at<byte>(live_cache,i*34)=0x80;at<byte>(live_cache,i*34+1)=static_cast<byte>(first+i);}
 at<void*>(sys,0x334)=live_cache;at<unsigned>(sys,0x328)=count;at<unsigned>(sys,0x32c)=8;at<unsigned>(sys,0x58)=0x18;
}
void* __cdecl allocate_cache(unsigned bytes){
 require(bytes&&bytes<=34*32);auto p=std::malloc(bytes);require(p);grown_caches.push_back(p);++growth_allocations;return p;
}
void* __cdecl copy_bytes(void* d,const void* s,unsigned bytes){return std::memcpy(d,s,bytes);}
void borrowed_id(void* d,const std::wstring& text){
 memset(d,0,24);at<unsigned>(d,16)=static_cast<unsigned>(text.size());at<unsigned>(d,20)=text.size()<8?7:static_cast<unsigned>(text.size());
 if(text.size()<8)memcpy(d,text.c_str(),(text.size()+1)*2);else at<const wchar_t*>(d,0)=text.c_str();
}
void* __fastcall copy_members(void* out,void*,void* in){
 auto size=at<byte*>(in,4)-at<byte*>(in,0);require(size>0&&size<=8*0x60);
 auto p=std::malloc(size);require(p);memcpy(p,at<void*>(in,0),size);++member_allocations;
 at<void*>(out,0)=p;at<void*>(out,4)=static_cast<byte*>(p)+size;at<void*>(out,8)=at<void*>(out,4);return out;
}
void __fastcall tidy_members(void* v,void*){require(at<void*>(v,0)&&member_allocations);std::free(at<void*>(v,0));--member_allocations;}
void* __fastcall assign_id(void* d,void*,void* s,unsigned begin,unsigned count){
 require(begin==0&&count==0xffffffff);memcpy(d,s,24);
 if(at<unsigned>(s,20)>=8){
  unsigned bytes=(at<unsigned>(s,16)+1)*2;require(bytes<=4098);
  auto raw=std::malloc(bytes+(bytes>=4096?35:0));require(raw);
  auto data=bytes>=4096?reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(raw)+35)&~uintptr_t(31)):raw;
  if(bytes>=4096)*reinterpret_cast<void**>(static_cast<byte*>(data)-4)=raw;
  memcpy(data,at<void*>(s,0),bytes);at<void*>(d,0)=data;owned_strings.push_back(raw);
 }
 return d;
}
int __fastcall is_joining(void* p,void*){return at<unsigned>(p,0x20)&2;}
void __fastcall on_joined(void*,void*,void* p){joined.push_back(at<unsigned>(p,0xa4));}
void* __fastcall get_local_id(void*,void*){return local_id;}
void __fastcall serialize_id(void*,void*,void* id,unsigned* out){require(id==local_id);*out=0;++serialized;}
void enable(void* sys,int value=1){reinterpret_cast<void(__thiscall*)(void*,int)>(image+0x158c0)(sys,value);}
void disconnect(void* sys){disconnecting=true;require(reinterpret_cast<unsigned(__thiscall*)(void*,bool)>(image+0x15c20)(sys,false)==0);disconnecting=false;}
void publish(void* sys){for(unsigned i=0;i<8;++i){replacement[i][0]=0x80;replacement[i][1]=static_cast<byte>(100+i);}at<unsigned>(sys,0x328)=new_count;at<void*>(sys,0x334)=replacement;at<unsigned>(sys,0x58)=0x18;}
void __fastcall receive(void* sys,void*,void* packet){
 ++received;
 if(stage==2){if(mode)disconnect(sys);if(mode==2)publish(sys);throw 42;}
 require(at<byte>(packet,0)==0x80);
 if(stage==6){
  // Both distinct Sys invocations must be active before either completes.
  require(SetEvent(own_event));require(WaitForSingleObject(peer_event,5000)==WAIT_OBJECT_0);return;
 }
 if(stage==7&&inside)throw 42;
 if(inside)return;inside=true;
 if(stage==8){
  destroy_sys(sys);construct_sys(sys);heap_publish(sys,new_count,100);
  if(mode)enable(sys);
 }
 if(stage==7){
  if(mode){disconnect(sys);publish(sys);nested_sys=sys;}
  bool caught=false;try{enable(nested_sys);}catch(int value){require(value==42);caught=true;}
  require(caught);
 }
 if(stage==3){if(mode)disconnect(sys);if(mode>=2){publish(sys);if(mode==3)enable(sys);}}
 if(stage==4){
  auto array=static_cast<byte*>(sys)+0x324;
  if(mode<3){unsigned addr=mode==0?0x1fda0:mode==1?0x20db0:0x1c2a0;reinterpret_cast<void(__thiscall*)(void*)>(image+addr)(array);publish(sys);}
  if(mode==3)reinterpret_cast<int(__thiscall*)(void*,int)>(image+0x1fdd0)(array,0);
  if(mode==4){enable(sys,0);enable(sys);}
  if(mode==5){
   auto old=at<void*>(sys,0x334);auto count=at<unsigned>(sys,0x328);
   memcpy(replacement,old,count*34);at<void*>(sys,0x334)=replacement;memset(old,0xcc,count*34);
   require(at<byte>(packet,0)==(patched?0x80:0xcc));
  }
 }
 inside=false;
}
struct Fixture {
 byte sys[0x400]{},packets[9][34]{};
 explicit Fixture(unsigned count){
  at<void*>(sys,0)=image+0x7637c;at<void*>(sys,0xcc)=sys;at<unsigned>(sys,0x58)=0x10;
  at<unsigned>(sys,0x328)=count;at<unsigned>(sys,0x32c)=9;at<void*>(sys,0x334)=packets;
  for(unsigned i=0;i<count;++i){packets[i][0]=0x80;packets[i][1]=static_cast<byte>(i+1);}
  for(auto offset:fifos)InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(sys+offset+0xc));
  logs=received=closed=freed=0;disconnecting=inside=false;
 }
 ~Fixture(){for(auto offset:fifos)DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(sys+offset+0xc));}
};
struct NativeLifetimeFixture {
 byte sys[0x400]{};
 explicit NativeLifetimeFixture(unsigned count){
  require(!live_cache);logs=received=closed=freed=dto_constructed=dto_destroyed=0;inside=disconnecting=false;
  heap_cache_mode=true;construct_sys(sys);heap_publish(sys,count,1);
 }
 ~NativeLifetimeFixture(){destroy_sys(sys);require(freed==2&&dto_constructed==2&&dto_destroyed==2);heap_cache_mode=false;}
};
int main(){try{
 rf::BuildIdentity identity;identity.machine=IMAGE_FILE_MACHINE_I386;
 identity.sha256="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60";
 identity.guid="51c234a4-72ac-40a1-9c6e-752f236961d7";identity.age=1;
 require(rf::multiplayer_cache_replay::supported(identity));
 require(rf::multiplayer_cache_session_reset::supported(identity));
 auto wrong=identity;wrong.age=2;require(!rf::multiplayer_cache_replay::supported(wrong));require(!rf::multiplayer_cache_session_reset::supported(wrong));
 wrong=identity;wrong.guid[0]='0';require(!rf::multiplayer_cache_replay::supported(wrong));require(!rf::multiplayer_cache_session_reset::supported(wrong));
 wrong=identity;wrong.sha256[0]='0';require(!rf::multiplayer_cache_replay::supported(wrong));require(!rf::multiplayer_cache_session_reset::supported(wrong));
 wrong=identity;wrong.machine=IMAGE_FILE_MACHINE_AMD64;require(!rf::multiplayer_cache_replay::supported(wrong));require(!rf::multiplayer_cache_session_reset::supported(wrong));
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);SetUnhandledExceptionFilter(exception_report);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x140000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x10000000);
 cache_original_handler=reinterpret_cast<uintptr_t>(image+0x65fa8);
 at<void*>(image,0x158cc)=reinterpret_cast<void*>(cache_handler);jump(0x64080,reinterpret_cast<void*>(__CxxFrameHandler3));
 jump(0x35a0,reinterpret_cast<void*>(close_string));jump(0x1a8c0,reinterpret_cast<void*>(receive));
 jump(0x33a0,reinterpret_cast<void*>(make_string));jump(0x13ad0,reinterpret_cast<void*>(string_chars));
 jump(0x1c770,reinterpret_cast<void*>(copy_members));jump(0x1d230,reinterpret_cast<void*>(tidy_members));jump(0x1d610,reinterpret_cast<void*>(assign_id));
 jump(0x15090,reinterpret_cast<void*>(empty_dto_construct));jump(0x151a0,reinterpret_cast<void*>(empty_dto_destroy));
 jump(0x9060,reinterpret_cast<void*>(assign_empty_string));
 at<void*>(image,0x7637c+0x14)=image+0x15a30;at<void*>(image,0x7637c+0x7c)=image+0x15c20;
 at<void*>(image,0x6f20c)=reinterpret_cast<void*>(allocate_cache);jump(0x6408c,reinterpret_cast<void*>(copy_bytes));
 at<void*>(image,0x6f050)=reinterpret_cast<void*>(GetTickCount64);
 at<void*>(image,0x6f044)=reinterpret_cast<void*>(InitializeCriticalSection);at<void*>(image,0x6f048)=reinterpret_cast<void*>(DeleteCriticalSection);
 player_table[3]=reinterpret_cast<unsigned>(is_joining);messenger_table[2]=reinterpret_cast<unsigned>(on_joined);
 at<void*>(image,0x7637c+0xb4)=reinterpret_cast<void*>(log_line);at<void*>(image,0x6f210)=reinterpret_cast<void*>(observe_free);
 at<void*>(image,0x6f03c)=reinterpret_cast<void*>(EnterCriticalSection);at<void*>(image,0x6f040)=reinterpret_cast<void*>(LeaveCriticalSection);
 rf::HookManager manager(image,0x140000);auto requests=rf::multiplayer_cache_replay::hooks_at(reinterpret_cast<uintptr_t>(image));require(requests.size()==8);
 unsigned transitions=0,exceptions=0,mutations=0,deferred=0,applied=0,lifetimes=0,growth_cases=0;
 for(patched=0;patched<2;++patched){
  if(patched)manager.install("cache_replay",requests);
  stage=3;
  for(mode=0;mode<4;++mode)for(unsigned count=1;count<=8;++count)for(new_count=0;new_count<=8;++new_count){
   Fixture f(count);enable(f.sys);
   unsigned expected=mode<2?count-1:(new_count?new_count-1:0);
   if(mode==3&&expected)--expected;
   if(patched&&mode)expected=mode==1?count:mode==2?new_count:(new_count?new_count-1:0);
   require(at<unsigned>(f.sys,0x328)==expected&&received==(mode==3&&new_count?2u:1u));
   if(mode>=2&&expected)require(replacement[0][1]==(mode==2?(patched?100:101):(patched?101:102)));
   ++cases;++transitions;
  }
  for(stage=0;stage<3;++stage)for(mode=0;mode<(stage==2?3u:1u);++mode)
  for(unsigned count=1;count<=8;++count)for(new_count=0;new_count<(mode==2?9u:1u);++new_count){
   Fixture f(count);bool caught=false;try{enable(f.sys);}catch(int value){require(value==42);caught=true;}
   require(caught&&received==(stage==2?1u:0u));require(at<unsigned>(f.sys,0x328)==(mode==2?new_count:count));
   require(at<unsigned>(f.sys,0x58)==(mode==2?0x18u:mode==1?0u:stage==0?0x10u:0x14u));
   if(mode==0){require(closed==(stage==0?1u:2u));if(stage){unsigned before=logs;enable(f.sys);require(logs==before);}}
   ++cases;++exceptions;
  }
  stage=4;new_count=2;
  for(mode=0;mode<6;++mode)for(unsigned count=1;count<=8;++count){
   Fixture f(count);enable(f.sys);
   unsigned expected=mode<3?(patched?2u:1u):mode==5?count-1:patched?count-1:count>1?count-2:0;
   require(at<unsigned>(f.sys,0x328)==expected);
   require(received==(mode==4&&!patched?2u:1u));require(freed==(mode<3?1u:0u));
   ++cases;++mutations;
  }
  stage=8;
  for(mode=0;mode<2;++mode)for(unsigned count=1;count<=8;++count)for(new_count=0;new_count<=8;++new_count){
   NativeLifetimeFixture f(count);enable(f.sys);
   unsigned expected=new_count;
   if(mode&&expected)--expected;
   if(!patched&&expected)--expected;
   require(at<unsigned>(f.sys,0x328)==expected&&freed==1);
   require(received==(mode&&new_count?2u:1u));
   if(expected)require(at<byte>(live_cache,1)==100+new_count-expected);
   require(dto_constructed==2&&dto_destroyed==1);++lifetimes;
  }
  // Restore the complete original receiver for actual defer and apply paths.
  for(auto& segment:segments)if(segment.rva==0x1a8c0){
   memcpy(image+segment.rva,segment.bytes.data(),segment.bytes.size());
   for(auto r:relocs)if(r>=segment.rva&&r<segment.rva+segment.bytes.size())
    at<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x10000000);
  }
  FlushInstructionCache(GetCurrentProcess(),image,0x140000);stage=5;
  for(unsigned count=1;count<=8;++count){
   Fixture f(0);byte packet[34]{};packet[0]=0x80;packet[1]=1;
   for(unsigned i=0;i<count;++i){packet[2]=static_cast<byte>(i+1);reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x1a8c0)(f.sys,packet);}
   require(at<unsigned>(f.sys,0x328)==count);
   for(unsigned round=1;round<=8;++round){
    enable(f.sys,0);enable(f.sys);require(at<unsigned>(f.sys,0x328)==count);
    for(unsigned i=0;i<count;++i)require(f.packets[i][2]==((i+round)%count)+1);
    ++cases;++deferred;
   }
  }
  // Start empty and use original growth/copy/free while the original receiver
  // re-defers the active head. At full capacity replay forces real relocation.
  for(unsigned count=1;count<=8;++count){
   Fixture f(0);at<void*>(f.sys,0x334)=nullptr;at<unsigned>(f.sys,0x32c)=0;at<short>(f.sys,0x330)=-1;growth_allocations=0;
   byte packet[34]{};packet[0]=0x80;packet[1]=1;
   for(unsigned i=0;i<count;++i){packet[2]=static_cast<byte>(i+1);reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x1a8c0)(f.sys,packet);}
   require(growth_allocations==(count<=4?1u:2u)&&grown_caches.size()==1);
   unsigned before_allocations=growth_allocations;void* old=at<void*>(f.sys,0x334);
   for(unsigned round=1;round<=8;++round){
    enable(f.sys,0);enable(f.sys);require(at<unsigned>(f.sys,0x328)==count&&grown_caches.size()==1);
    for(unsigned i=0;i<count;++i)require(at<byte>(at<void*>(f.sys,0x334),i*34+2)==((i+round)%count)+1);
    if(round==1&&count%4==0)require(at<void*>(f.sys,0x334)!=old&&growth_allocations==before_allocations+1);
    ++growth_cases;
   }
   reinterpret_cast<void(__thiscall*)(void*)>(image+0x1fda0)(f.sys+0x324);require(grown_caches.empty());
  }
  for(unsigned length:{1u,7u,8u,16u,2047u,2048u})
  for(unsigned count=1;count<=8;++count)for(bool reverse:{false,true}){
   Fixture f(1);byte players[8][0xac]{},members[8][0x60]{};
   std::wstring ids[8];for(unsigned i=0;i<count;++i)ids[i]=std::wstring(length,static_cast<wchar_t>(L'A'+i));
   at<unsigned>(f.sys,4)=count;at<unsigned>(f.sys,0x58)=0x18;at<void*>(f.sys,0x5c)=&messenger;
   at<void*>(f.sys,0x12c)=members;at<void*>(f.sys,0x130)=reinterpret_cast<byte*>(members)+count*0x60;at<void*>(f.sys,0x134)=at<void*>(f.sys,0x130);
   f.packets[0][1]=static_cast<byte>(count);
   for(unsigned i=0;i<count;++i){
    borrowed_id(members[i],ids[i]);
    memcpy(players[i]+0x2c,members[i],24);at<void*>(players[i],0)=player_table;at<unsigned>(players[i],0x20)=2;at<unsigned>(players[i],0xa4)=i;at<void*>(f.sys,8+4*i)=players[i];
    at<unsigned>(f.packets[0],2+4*i)=reverse?count-1-i:i;
   }
   joined.clear();enable(f.sys);require(owned_strings.empty()&&joined.size()==count&&!member_allocations&&at<unsigned>(f.sys,0x328)==0&&(at<unsigned>(f.sys,0x58)&8)==0);
   for(unsigned i=0;i<count;++i){auto p=at<void*>(f.sys,8+4*i);require(at<unsigned>(p,0xa4)==(reverse?count-1-i:i));require(!(at<unsigned>(p,0x20)&2));}
   ++cases;++applied;
  }
  jump(0x1a8c0,reinterpret_cast<void*>(receive));FlushInstructionCache(GetCurrentProcess(),image,0x140000);
 }
 require(lifetimes==288&&growth_cases==128&&owned_strings.empty()&&grown_caches.empty());
 require(transitions==576&&exceptions==208&&mutations==96&&deferred==128&&applied==192&&cases==1200);
 unsigned nested_exceptions=0,overlapping=0;
 // Catch a child exception inside the receiver, then complete the parent.
 // Distinct Sys restores the valid parent; same-address successor cancels it.
 patched=1;
 for(mode=0;mode<2;++mode)for(unsigned count=1;count<=8;++count){
  Fixture outer(count),child(count);nested_sys=child.sys;new_count=count;stage=7;
  enable(outer.sys);require(received==2);
  require(at<unsigned>(outer.sys,0x328)==(mode?count:count-1));
  require(at<unsigned>(child.sys,0x328)==count);
  void* retry=mode?outer.sys:child.sys;
  // Retry after both invocation scopes have unwound, without inherited state.
  unsigned saved_mode=mode;stage=3;mode=0;enable(retry,0);enable(retry);mode=saved_mode;
  require(at<unsigned>(retry,0x328)==count-1&&received==3);
  if(mode&&count>1)require(replacement[0][1]==101);
  ++nested_exceptions;
 }
 for(unsigned round=0;round<32;++round){
  HANDLE events[]={CreateEventW(nullptr,TRUE,FALSE,nullptr),CreateEventW(nullptr,TRUE,FALSE,nullptr)};
  require(events[0]&&events[1]);
  auto worker=[&](unsigned lane){
   patched=1;stage=6;cases=round;own_event=events[lane];peer_event=events[1-lane];
   unsigned count=(round+lane)%8+1;Fixture f(count);enable(f.sys);
   require(received==1&&at<unsigned>(f.sys,0x328)==count-1);
   if(count>1)require(f.packets[0][1]==2);
  };
  std::thread first(worker,0),second(worker,1);first.join();second.join();
  require(CloseHandle(events[0])&&CloseHandle(events[1]));overlapping+=2;
 }
 require(nested_exceptions==16&&overlapping==64);
 manager.remove("cache_replay");
 for(auto& h:requests){require(memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);if(h.original_out)require(!*h.original_out);}
 for(auto& h:requests){image[h.rva]^=1;bool refused=false;try{manager.validate(requests);}catch(const std::exception&){refused=true;}image[h.rva]^=1;require(refused);}
 for(unsigned failure=0;failure<requests.size();++failure){
  bool refused=false;try{manager.install_test_failure("cache_replay",requests,failure);}catch(const std::exception&){refused=true;}
  require(refused&&manager.count()==0);
  for(auto& h:requests){require(memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);if(h.original_out)require(!*h.original_out);}
 }
 // A failed activation must not poison the next full installation.
 manager.install("cache_replay",requests);stage=3;mode=0;
 {Fixture f(2);enable(f.sys);require(at<unsigned>(f.sys,0x328)==1&&received==1);}
 manager.remove("cache_replay");
 // Isolate session discard from completion ownership: keep replay protection
 // enabled in both arms, then compare native disconnect with/without reset.
 for(auto& segment:segments)if(segment.rva==0x1a8c0){
  memcpy(image+segment.rva,segment.bytes.data(),segment.bytes.size());
  for(auto r:relocs)if(r>=segment.rva&&r<segment.rva+segment.bytes.size())
   at<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x10000000);
 }
 FlushInstructionCache(GetCurrentProcess(),image,0x140000);
 auto session_hooks=rf::multiplayer_cache_session_reset::hooks_at(reinterpret_cast<uintptr_t>(image));
 require(session_hooks.size()==1&&rf::multiplayer_cache_session_reset::supported(identity));
 service_table[0xe0/4]=reinterpret_cast<unsigned>(get_local_id);jump(0x175b0,reinterpret_cast<void*>(serialize_id));
 manager.install("cache_replay",requests);unsigned session_cases=0;
 for(unsigned reset=0;reset<2;++reset){
  if(reset)manager.install("cache_session_reset",session_hooks);
  for(bool notify:{false,true})for(unsigned bypass=0;bypass<3;++bypass)for(unsigned count=1;count<=8;++count){
   stage=9;mode=bypass;Fixture f(count);byte players[2][0xac]{},members[2][0x60]{};
   for(unsigned i=0;i<count;++i){f.packets[i][1]=2;at<unsigned>(f.packets[i],2)=1;at<unsigned>(f.packets[i],6)=0;}
   at<void*>(f.sys,0xcc)=&service;serialized=0;
   if(bypass==1)at<void*>(f.sys,0xcc)=nullptr;
   if(bypass==2)at<unsigned>(f.sys,0x58)=0;
   const auto old_data=at<void*>(f.sys,0x334);const auto old_capacity=at<unsigned>(f.sys,0x32c);
   int result=reinterpret_cast<int(__thiscall*)(void*,bool)>(image+0x15c20)(f.sys,notify);
   require(serialized==(notify&&bypass==0?1u:0u));
   require((result==0)==(bypass==0));
   bool discarded=reset&&bypass==0;
   require(at<unsigned>(f.sys,0x328)==(discarded?0:count));
   require(at<void*>(f.sys,0x334)==old_data&&at<unsigned>(f.sys,0x32c)==old_capacity&&!freed);
   // A later session has a fresh roster but has received no new player list yet.
   at<unsigned>(f.sys,4)=2;at<unsigned>(f.sys,0x58)=0x18;at<void*>(f.sys,0x5c)=&messenger;
   at<void*>(f.sys,0x12c)=members;at<void*>(f.sys,0x130)=members+2;at<void*>(f.sys,0x134)=members+2;
   for(unsigned i=0;i<2;++i){
    at<wchar_t>(members[i],0)=static_cast<wchar_t>(L'X'+i);at<unsigned>(members[i],16)=1;at<unsigned>(members[i],20)=7;
    memcpy(players[i]+0x2c,members[i],24);at<void*>(players[i],0)=player_table;at<unsigned>(players[i],0x20)=2;at<unsigned>(players[i],0xa4)=i;at<void*>(f.sys,8+4*i)=players[i];
   }
   joined.clear();enable(f.sys);
   require(joined.size()==(discarded?0u:2u));
   require((at<unsigned>(f.sys,0x58)&8)==(discarded?8u:0u));
   require(at<void*>(f.sys,8)==players[discarded?0:1]);
   // The real new list still completes normally after a successful discard.
   byte fresh[34]{};fresh[0]=0x80;fresh[1]=2;at<unsigned>(fresh,2)=0;at<unsigned>(fresh,6)=1;
   joined.clear();reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x1a8c0)(f.sys,fresh);
   require(joined.size()==(discarded?2u:0u)&&at<void*>(f.sys,8)==players[0]&&!(at<unsigned>(f.sys,0x58)&8));
   require(!member_allocations&&owned_strings.empty());++session_cases;
  }
 }
 manager.remove("cache_session_reset");manager.remove("cache_replay");
 require(session_cases==96);
 auto& reset_hook=session_hooks[0];image[reset_hook.rva]^=1;
 bool refused=false;try{manager.validate(session_hooks);}catch(const std::exception&){refused=true;}
 image[reset_hook.rva]^=1;require(refused);
 refused=false;try{manager.install_test_failure("cache_session_reset",session_hooks,0);}catch(const std::exception&){refused=true;}
 require(refused&&manager.count()==0);
 for(auto& h:session_hooks)require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()));
 jump(0x1a8c0,reinterpret_cast<void*>(receive));FlushInstructionCache(GetCurrentProcess(),image,0x140000);
 manager.install("cache_replay",requests);manager.install("cache_session_reset",session_hooks);
 unsigned combined=0;patched=1;stage=3;
 for(mode=1;mode<=3;++mode)for(unsigned count=1;count<=8;++count)for(new_count=0;new_count<=8;++new_count){
  Fixture f(count);enable(f.sys);
  unsigned expected=mode==1?0:mode==2?new_count:(new_count?new_count-1:0);
  require(at<unsigned>(f.sys,0x328)==expected&&received==(mode==3&&new_count?2u:1u));
  if(mode>=2&&expected)require(replacement[0][1]==(mode==2?100:101));++combined;
 }
 require(combined==216);manager.remove("cache_session_reset");manager.remove("cache_replay");
 std::cout<<"PASS combined cache reset/replay: transitions="<<combined<<" successor_preserved=1\n";
 std::cout<<"PASS cache session reset: cases="<<session_cases<<" successful_disconnect=32 not_inited_bypasses=64 notify_variants=2 fresh_list_completes=1 storage_retained=1\n";
 std::cout<<"PASS cache heap: native_growth_rounds="<<growth_cases<<" id_lengths=1,7,8,16,2047,2048 native_string_deallocate=1\n";
 std::cout<<"PASS cache lifetime: cases="<<lifetimes<<" original=144 fixed=144 actual_cache_free=1 empty_dto_adapter=1\n";
 std::cout<<"PASS cache scope: nested_exceptions="<<nested_exceptions<<" overlapping_distinct_sys="<<overlapping<<" activation_failures=8 recovery=1\n";
 std::cout<<"PASS cache replay hooks: cases="<<cases<<" transitions="<<transitions<<" exceptions="<<exceptions<<" mutations="<<mutations<<" native_deferred="<<deferred<<" native_applied="<<applied<<"; all eight byte checks/rollback/trampoline reset\n";
 std::cout<<"LIMIT transition/exception receiver adapters; original receiver in defer/apply matrix with vector/String/log adapters, inline and heap IDs, original string deallocation; earlier matrices retain storage; lifetime matrix executes original Sys constructor/destructor/close and FIFO cleanup with actual cache free, empty DTO and String adapters; distinct-Sys thread overlap only, no concurrent mutation of one Sys or game proof.\n";
 VirtualFree(image,0,MEM_RELEASE);return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
