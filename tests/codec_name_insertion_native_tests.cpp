#include <windows.h>
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
using byte=unsigned char;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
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
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 rf::HookManager hooks(b,id.image_size);
 hooks.install("fixture-allocation",std::vector<rf::HookRequest>{
 {"new",0x86496,{0x55,0x8b,0xec,0xeb,0x0d},rf::HookKind::inline_hook,reinterpret_cast<void*>(allocate),&originalNew},
 {"delete",0x864c6,{0x55,0x8b,0xec,0xff,0x75,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(release),&originalDelete}});
 auto insert=reinterpret_cast<void*(__thiscall*)(void*,unsigned*)>(b+0x30690);
 for(unsigned failure:{0u,1u,2u}){
  alignas(8) byte map[32]{};byte emptyRange[28]{};
  failAt=0;calls=0;
  reinterpret_cast<void*(__thiscall*)(void*,void*,void*)>(b+0x305d0)(map,emptyRange,emptyRange);
  void* values[8]{};
  for(unsigned i=0;i<8;++i){unsigned key=100+i;values[i]=insert(map,&key);reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(b+0x2770)(values[i],"value",5);}
  check(at<unsigned>(map,8)==8&&at<unsigned>(map,28)==8,"force growth on ninth key");
  byte before[32];std::memcpy(before,map,32);const auto beforeLive=live;
  byte buckets[64];std::memcpy(buckets,at<void*>(map,12),64);
  calls=0;failAt=failure;unsigned key=6;bool caught=false;void* value{};
  try{value=insert(map,&key);}catch(const std::bad_alloc&){caught=true;}
  failAt=0;
  if(failure){check(caught&&calls==failure,"requested allocation failed");check(live==beforeLive,"temporary allocation released");check(std::memcmp(map,before,32)==0&&std::memcmp(at<void*>(map,12),buckets,64)==0,"table unchanged on allocation failure");}
  else{check(!caught&&value&&at<unsigned>(map,8)==9&&at<unsigned>(map,28)>8,"successful insertion grows table");check(at<unsigned>(value,16)==0&&at<unsigned>(value,20)==15&&at<char>(value,0)==0,"new reserved value empty");}
  for(unsigned i=0;i<8;++i){unsigned existing=100+i;auto v=insert(map,&existing);check(v==values[i]&&at<unsigned>(v,16)==5&&std::memcmp(v,"value",5)==0,"existing entries preserved");}
  if(failure){value=insert(map,&key);check(value&&at<unsigned>(map,8)==9,"retry after allocation failure");}
  const auto count=calls;check(insert(map,&key)==value&&calls==count,"duplicate insertion does not allocate");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x2e190)(map);check(live==0,"all native allocations released");
  std::cout<<"PASS native insertion failure="<<failure<<" preserved entries, retry and destruction\n";
 }
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
