#include "fixes/multiplayer_name_slot/module.hpp"
#include <windows.h>
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
using byte=unsigned char;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void* originalArrayDelete{};
void* originalNew{};void* originalDelete{};unsigned calls{},failAt{},live{};void* owned[128]{};
void* __cdecl allocate(unsigned n){
 if(++calls==failAt)throw std::bad_alloc();
 auto p=reinterpret_cast<void*(__cdecl*)(unsigned)>(originalNew)(n);
 if(live==128)std::terminate();owned[live++]=p;return p;
}
void __cdecl release(void* p,unsigned n){
 if(p){unsigned i=0;while(i<live&&owned[i]!=p)++i;if(i==live)std::terminate();owned[i]=owned[--live];}
 reinterpret_cast<void(__cdecl*)(void*,unsigned)>(originalDelete)(p,n);
}
void __cdecl release_array(void* p){
 if(p){unsigned i=0;while(i<live&&owned[i]!=p)++i;if(i==live)std::terminate();owned[i]=owned[--live];}
 reinterpret_cast<void(__cdecl*)(void*)>(originalArrayDelete)(p);
}
void* nativeInsert{};
unsigned insertionFailure{},insertionCalls{},bridgeCalls{};
void* __fastcall measured_insert(void* map,void*,unsigned* key){
 if(*key!=6)return reinterpret_cast<void*(__thiscall*)(void*,unsigned*)>(nativeInsert)(map,key);
 ++bridgeCalls;const auto before=calls;
 failAt=insertionFailure?calls+insertionFailure:0;
 try{auto value=reinterpret_cast<void*(__thiscall*)(void*,unsigned*)>(nativeInsert)(map,key);
 insertionCalls=calls-before;failAt=0;return value;
 }catch(...){insertionCalls=calls-before;failAt=0;throw;}
}
struct Properties{char**keys;char**values;unsigned count;};
using Map=std::unordered_map<std::wstring,std::wstring>;
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 rf::HookManager hooks(b,id.image_size);
 hooks.install("fixture-allocation",std::vector<rf::HookRequest>{
 {"new",0x86496,{0x55,0x8b,0xec,0xeb,0x0d},rf::HookKind::inline_hook,reinterpret_cast<void*>(allocate),&originalNew},
 {"delete",0x864c6,{0x55,0x8b,0xec,0xff,0x75,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(release),&originalDelete},
 {"delete-array",0x86811,{0xe9,0xd9,0x0b,0x00,0x00},rf::HookKind::inline_hook,reinterpret_cast<void*>(release_array),&originalArrayDelete}});
 auto site=b+0x2eb02;const byte original[6]={0x0f,0x84,0x29,0x01,0x00,0x00};
 check(memcmp(site,original,6)==0,"branch contract");
 hooks.install("fixture-insertion",std::vector<rf::HookRequest>{{"insert",0x30690,{0x55,0x8b,0xec,0x83,0xe4,0xf8},rf::HookKind::inline_hook,reinterpret_cast<void*>(measured_insert),&nativeInsert}});
 check(rf::multiplayer_name_slot::supported(id),"production identity gate");
 auto requests=rf::multiplayer_name_slot::hooks_at(reinterpret_cast<std::uintptr_t>(b));
 hooks.install("production-name-slot",requests);
 auto writer=reinterpret_cast<void*(__thiscall*)(Properties*,const Map*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(b+0x2e430);
 auto destroy=reinterpret_cast<void(__thiscall*)(Properties*)>(b+0x2ff90);
 unsigned total=0;
 for(unsigned width:{0u,40u,300u}){
  Map input{{L"mod_name",std::wstring(width,L'x')}};const auto before=input;
  std::wstring invite=L"invite",visibility=L"public",fallback=L"fallback";std::string owner="owner";
  unsigned allocationCount=0;
  for(unsigned failure=0;failure<=allocationCount;++failure){
   calls=0;failAt=0;insertionFailure=failure;insertionCalls=0;bridgeCalls=0;
   Properties output{};bool caught=false;
   try{writer(&output,&input,-1,0,8,3,&invite,&visibility,&owner,&fallback,8);}
   catch(const std::bad_alloc&){caught=true;}
   check(bridgeCalls==1,"bridge exercised exactly once");
   if(!failure){check(!caught,"successful baseline");allocationCount=insertionCalls;check(allocationCount>0,"insertion allocation observed");destroy(&output);}
   else{check(caught&&insertionCalls==failure,"requested allocation exception reached caller");check(output.keys==nullptr&&output.values==nullptr&&output.count==0,"output not published before insertion");}
   std::cout<<"OBSERVE width="<<width<<" failure="<<failure<<" caught="<<caught<<" live="<<live<<" calls="<<calls<<"\n";check(live==0,"full writer unwound all tracked native allocations");check(input==before,"input preserved");
   std::cout<<"PASS writer width="<<width<<" insertion_failure="<<failure<<" allocations="<<insertionCalls<<" live="<<live<<"\n";++total;
  }
  insertionFailure=0;Properties retry{};writer(&retry,&input,-1,0,8,3,&invite,&visibility,&owner,&fallback,8);destroy(&retry);check(live==0,"retry cleanup");
 }
 hooks.remove("production-name-slot");check(memcmp(site,original,6)==0,"branch restored");
 hooks.remove("fixture-insertion");check(nativeInsert==nullptr,"insertion trampoline cleared");
 hooks.remove("fixture-allocation");check(hooks.count()==0,"all hooks removed");
 std::cout<<"PASS "<<total<<" production adapter writer allocation cases plus successful retries\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
