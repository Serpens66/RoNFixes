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
void* insertName{};void* resumeWriter{};void* nativeInsert{};
unsigned insertionFailure{},insertionCalls{},bridgeCalls{};
void* __fastcall measured_insert(void* map,void*,unsigned* key){
 ++bridgeCalls;const auto before=calls;
 failAt=insertionFailure?calls+insertionFailure:0;
 try{auto value=reinterpret_cast<void*(__thiscall*)(void*,unsigned*)>(nativeInsert)(map,key);
 insertionCalls=calls-before;failAt=0;return value;
 }catch(...){insertionCalls=calls-before;failAt=0;throw;}
}
// No new EH frame: preserve the original writer frame across the branch adapter.
__declspec(naked) void reserve_name(){__asm {
 push 6
 mov eax,esp
 push eax
 lea ecx,[ebp-130h]
 call dword ptr [insertName]
 add esp,4
 jmp dword ptr [resumeWriter]
}}
void redirect(byte* site,const byte* bytes){
 DWORD old{};check(VirtualProtect(site,6,PAGE_EXECUTE_READWRITE,&old)!=0,"protect");
 memcpy(site,bytes,6);FlushInstructionCache(GetCurrentProcess(),site,6);
 DWORD ignored{};check(VirtualProtect(site,6,old,&ignored)!=0,"restore protection");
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
 nativeInsert=b+0x30690;insertName=reinterpret_cast<void*>(measured_insert);resumeWriter=b+0x2ec31;
 byte replacement[6]={0x0f,0x84};auto rel=static_cast<unsigned>(reinterpret_cast<uintptr_t>(reserve_name)-reinterpret_cast<uintptr_t>(site+6));memcpy(replacement+2,&rel,4);
 redirect(site,replacement);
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
 redirect(site,original);check(memcmp(site,original,6)==0,"branch restored");
 std::cout<<"PASS "<<total<<" full writer bridge allocation cases plus successful retries\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
