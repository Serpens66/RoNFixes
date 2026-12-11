#include <windows.h>
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
#include "fixes/multiplayer_text_codec/native_cache_consume.hpp"
#include "fixes/multiplayer_text_codec/native_result.hpp"
#include <iostream>
#include <unordered_map>
#include <cstring>
using byte=unsigned char;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
byte* base;void* originalNew;void* originalDelete;unsigned calls,failAt,live;void* owned[1024]{};
void* __cdecl allocate(unsigned n){
 if(++calls==failAt)throw std::bad_alloc();
 auto p=reinterpret_cast<void*(__cdecl*)(unsigned)>(originalNew)(n);
 if(live==1024)std::terminate();owned[live++]=p;return p;
}
void __cdecl release(void* p,unsigned n){
 if(p){unsigned i=0;while(i<live&&owned[i]!=p)++i;if(i==live)std::terminate();owned[i]=owned[--live];}
 reinterpret_cast<void(__cdecl*)(void*,unsigned)>(originalDelete)(p,n);
}
void destroyMap(void* p){reinterpret_cast<void(__thiscall*)(void*)>(base+0x6290)(p);}
void destroyPair(void* p){reinterpret_cast<void(__thiscall*)(void*)>(base+0x9510)(p);}
void assign(void* p,const char* s,unsigned n){reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(base+0x2770)(p,s,n);}
void* index(void* p,const void* k){return reinterpret_cast<void*(__thiscall*)(void*,const void*)>(base+0x6dd0)(p,k);}
rf::multiplayer_text_codec::ResultApi api{destroyMap,destroyPair,assign,index};
struct Lobby {
 alignas(8) byte bytes[0x16c]{};bool alive=false;
 void construct(){reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(bytes);alive=true;}
 ~Lobby(){if(alive)reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(bytes);}
 void fill(const char* prefix,unsigned count){
  for(unsigned offset:{0xd4u,0xf4u}){
   rf::multiplayer_text_codec::NativeResult borrowed(bytes+offset,api);
   try{for(unsigned i=0;i<count;++i)borrowed.set(std::string(prefix)+std::to_string(i)+std::string(40,'k'),std::string(80,'v'));}
   catch(...){borrowed.release_to_native();throw;}
   borrowed.release_to_native();
  }
 }
};
unsigned word(const void* p,unsigned o){unsigned n;memcpy(&n,static_cast<const byte*>(p)+o,4);return n;}
std::string text(const void* p){auto n=word(p,16);check(n<4096,"string bound");auto s=word(p,20)<16?static_cast<const char*>(p):*static_cast<const char*const*>(p);return {s,n};}
auto contents(const Lobby& x,unsigned offset){
 std::unordered_map<std::string,std::string> result;
 auto head=reinterpret_cast<const byte*>(word(x.bytes+offset,4));auto node=*reinterpret_cast<const byte*const*>(head);
 for(unsigned n=0;node!=head;node=*reinterpret_cast<const byte*const*>(node)){
  check(++n<100,"node bound");result.emplace(text(node+8),text(node+32));
 }
 return result;
}
unsigned publicationCalls,publicationFailure;
void beforePublication(){if(++publicationCalls==publicationFailure)throw std::bad_alloc();}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 base=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(base,"load");
 rf::HookManager hooks(base,id.image_size);
 hooks.install("cache-allocation",std::vector<rf::HookRequest>{
 {"new",0x86496,{0x55,0x8b,0xec,0xeb,0x0d},rf::HookKind::inline_hook,reinterpret_cast<void*>(allocate),&originalNew},
 {"delete",0x864c6,{0x55,0x8b,0xec,0xff,0x75,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(release),&originalDelete}});
 namespace codec=rf::multiplayer_text_codec;
 hooks.install("cache-protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(base),beforePublication));
 unsigned cases=0;
 // Native operations only: copy construction, move assignment, empty reset,
 // private replacement and search-map replacement. No SDK calls or hooks in game.
 for(bool markedSource:{false,true})for(unsigned operation=0;operation<7;++operation){
  unsigned allocations=0;
  for(unsigned failure=0;failure<=allocations;++failure){
   {
    Lobby source,target;source.construct();source.fill("new",8);
    if(operation!=0){target.construct();target.fill("old",2);}
    if(markedSource){codec::mark_native_cache_protocol(source.bytes+0xd4);codec::mark_native_cache_protocol(source.bytes+0xf4);}
    // Also mark the destination to test replacement/removal of earlier state.
    if(operation!=0){codec::mark_native_cache_protocol(target.bytes+0xd4);codec::mark_native_cache_protocol(target.bytes+0xf4);}
    auto before=contents(source,0xd4),beforeSearch=contents(source,0xf4);
    auto old=operation?contents(target,0xd4):decltype(before){};
    calls=0;failAt=failure;bool caught=false;
    try{
     if(operation==0){reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xce70)(target.bytes,source.bytes);target.alive=true;}
     if(operation==1)reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xc5e0)(target.bytes,source.bytes);
     if(operation==2)reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xc3b0)(target.bytes,nullptr);
     if(operation==3)reinterpret_cast<void(__thiscall*)(void*,void*)>(base+0xb430)(target.bytes,source.bytes+0xd4);
     if(operation==4)reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0x106e0)(target.bytes+0xf4,source.bytes+0xf4);
     if(operation==5)rf::multiplayer_text_codec::consume_native_private_cache(reinterpret_cast<std::uintptr_t>(base),target.bytes,source.bytes+0xd4);
     if(operation==6)rf::multiplayer_text_codec::consume_native_search_cache(reinterpret_cast<std::uintptr_t>(base),target.bytes+0xf4,source.bytes+0xf4);
    }catch(const std::bad_alloc&){caught=true;}
    const auto operationCalls=calls;failAt=0;
    if(!failure)allocations=operationCalls;
    check(caught==(failure!=0),"each injected allocation failure propagates");
    if(operation!=1&&operation<5)check(contents(source,0xd4)==before&&contents(source,0xf4)==beforeSearch,"source remains unchanged");
    if(operation==0&&caught)check(codec::native_cache_protocol_count()==(markedSource?2u:0u),"failed copy retains only source metadata");
    if(!caught&&(operation==0||operation==1))check(codec::native_cache_protocol_marked(target.bytes+0xd4)==markedSource&&codec::native_cache_protocol_marked(target.bytes+0xf4)==markedSource,"copy or move preserves protocol");
    if(operation==1)check(!codec::native_cache_protocol_marked(source.bytes+0xd4)&&!codec::native_cache_protocol_marked(source.bytes+0xf4),"move source has no stale protocol");
    if(operation==2)check(!codec::native_cache_protocol_marked(target.bytes+0xd4)&&!codec::native_cache_protocol_marked(target.bytes+0xf4),"reset removes protocol");
    if(operation>=5){
     check(operationCalls==0,"receive move makes no allocation");
     const unsigned offset=operation==5?0xd4:0xf4;
     check(codec::native_cache_protocol_marked(target.bytes+offset)==markedSource&&!codec::native_cache_protocol_marked(source.bytes+offset),"receive move transfers protocol");
     check(contents(source,offset).empty(),"consumed temporary remains empty and destructible");
     check(contents(target,offset)==(operation==5?before:beforeSearch),"move replacement output");
     if(operation==5)check(target.bytes[0xd0]==1,"private cache dirty flag");
    }
    if(!caught){
     if(operation==0||operation==1)check(contents(target,0xd4)==before&&contents(target,0xf4)==beforeSearch,"copy/move output");
     if(operation==2)check(contents(target,0xd4).empty()&&contents(target,0xf4).empty(),"reset output");
     if(operation==3)check(contents(target,0xd4)==before,"private replacement output");
     if(operation==4)check(contents(target,0xf4)==beforeSearch,"search replacement output");
    }
    std::cout<<"case marked="<<markedSource<<" operation="<<operation<<" fail-at="<<failure<<" allocation-calls="<<operationCalls<<" caught="<<caught;
    if(target.alive)std::cout<<" target-private="<<contents(target,0xd4).size()<<" target-search="<<contents(target,0xf4).size()<<" old-private-preserved="<<(contents(target,0xd4)==old);
    std::cout<<'\n';
   }
   check(codec::native_cache_protocol_count()==0,"no protocol state after native destruction");
   check(live==0,"native allocation leak after full cleanup");++cases;
  }
 }
 // Force failure after each native map construction but before publishing its tag.
 // This exercises wrapper ownership cleanup, not the CRT allocator itself.
 for(unsigned failure:{1u,2u}){
  {
   Lobby source,target;source.construct();source.fill("tagged",8);
   codec::mark_native_cache_protocol(source.bytes+0xd4);codec::mark_native_cache_protocol(source.bytes+0xf4);
   publicationCalls=0;publicationFailure=failure;bool caught=false;
   try{reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xce70)(target.bytes,source.bytes);target.alive=true;}
   catch(const std::bad_alloc&){caught=true;}
   publicationFailure=0;
   check(caught&&!target.alive&&publicationCalls==failure,"publication failure propagates after native map construction");
   check(codec::native_cache_protocol_count()==2,"failed publication leaves source metadata only");
  }
  check(live==0&&codec::native_cache_protocol_count()==0,"publication failure cleanup balanced");++cases;
 }
 std::cout<<"PASS "<<cases<<" original cache allocation/cleanup cases; no SDK/game\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
