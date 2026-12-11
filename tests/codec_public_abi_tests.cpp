#include <windows.h>
#include "game/ee2024/build.hpp"
#include <string>
#include <unordered_map>
#include <iostream>
#include <climits>
#include "fixes/multiplayer_text_codec/native_public_arguments.hpp"
namespace codec=rf::multiplayer_text_codec;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
codec::ArrayAllocator nativeAllocator;
codec::Properties* __fastcall bridge(codec::Properties* output,void*,const void* map,
 int first,int second,int third,int type,const void* a,const void* c,const void* owner,const void* d,int ninth){
 return codec::write_native_public_arguments(output,map,first,second,third,type,a,c,owner,d,ninth,256,nativeAllocator);
}
void patch(void* target,const void* bytes){DWORD old,ignored;check(VirtualProtect(target,6,PAGE_EXECUTE_READWRITE,&old)!=0,"protect");memcpy(target,bytes,6);FlushInstructionCache(GetCurrentProcess(),target,6);check(VirtualProtect(target,6,old,&ignored)!=0,"restore");}
int main(int argc,char**argv){try{
 check(argc==2,"DLL path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto dllPath=std::filesystem::canonical(argv[1]);
 const auto identity=rf::inspect_binary(dllPath);
 if(identity.machine!=IMAGE_FILE_MACHINE_I386||identity.sha256!="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"||identity.guid!="d36f6bf3-9aa0-4388-895e-f3e8f776e191"||identity.age!=1)throw std::runtime_error("Unsupported proxy identity");
  auto b=reinterpret_cast<unsigned char*>(LoadLibraryExW(dllPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"DLL load");
 using Map=std::unordered_map<std::wstring,std::wstring>;
 auto original=reinterpret_cast<void*(__thiscall*)(codec::Properties*,const Map*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(b+0x2e430);
 auto destroy=reinterpret_cast<void(__thiscall*)(codec::Properties*)>(b+0x2ff90);
 codec::ArrayAllocator alloc{reinterpret_cast<void*(__cdecl*)(size_t)>(b+0x868f6),reinterpret_cast<void(__cdecl*)(void*)>(b+0x86811)};
 nativeAllocator=alloc;
 const unsigned char originalBytes[6]={0x53,0x8b,0xdc,0x83,0xec,0x08};
 check(memcmp(b+0x2e430,originalBytes,6)==0,"original constructor prologue");
 unsigned char jump[6]={0xe9,0,0,0,0,0x90};auto rel=static_cast<unsigned>(reinterpret_cast<uintptr_t>(&bridge)-reinterpret_cast<uintptr_t>(b+0x2e435));memcpy(jump+1,&rel,4);
 unsigned cases=0;
 for(int type=0;type<4;++type)for(int number:{INT_MIN,-1,0,INT_MAX})for(unsigned width:{0u,7u,8u,16u,40u}){
  Map input{{L"name",L"Lobby"},{L"mod_name",L"plain"}};const auto before=input;
  std::wstring a(width,L'a'),c(width,L'c'),d(width,L'd');std::string owner(width,'o');
  codec::Properties legacy{},candidate{};
  original(&legacy,&input,number,0,8,type,&a,&c,&owner,&d,number);
  patch(b+0x2e430,jump);
  unsigned stackBefore,stackAfter;
  __asm mov stackBefore,esp
  auto returned=original(&candidate,&input,number,0,8,type,&a,&c,&owner,&d,number);
  __asm mov stackAfter,esp
  check(returned==&candidate&&stackBefore==stackAfter,"constructor ABI return and stack");
  patch(b+0x2e430,originalBytes);
  std::unordered_map<std::string,std::string> values;
  for(unsigned i=0;i<legacy.count;++i)values.emplace(legacy.keys[i],legacy.values[i]);
  for(unsigned i=0;i<10;++i){check(candidate.keys[i]==codec::reserved_search_keys[i],"reserved key order");check(values.at(candidate.keys[i])==candidate.values[i],"original reserved value equivalence");}
  check(input==before,"input retained");destroy(&legacy);destroy(&candidate);++cases;
 }
 patch(b+0x2e430,jump);
 for(unsigned mode=0;mode<2;++mode){
  Map input{{L"name",L"Lobby"}};
  if(mode==0)input.emplace(L"bad",std::wstring(1,wchar_t(0xd800)));
  else for(unsigned i=0;i<20;++i)input.emplace(L"key"+std::to_wstring(i),std::wstring(300,L'x'));
  codec::Properties output;memset(&output,0xa5,sizeof output);std::wstring text=L"test";std::string owner="owner";bool caught=false;
  try{original(&output,&input,0,0,8,3,&text,&text,&owner,&text,8);}
  catch(const std::range_error&){check(mode==0,"unicode exception kind");caught=true;}
  catch(const std::length_error&){check(mode==1,"capacity exception kind");caught=true;}
  check(caught,"exception crossed constructor ABI");
  for(auto byte:std::span(reinterpret_cast<unsigned char*>(&output),sizeof output))check(byte==0xa5,"unpublished output");++cases;
 }
 patch(b+0x2e430,originalBytes);
 std::cout<<"PASS "<<cases<<" native constructor-entry bridge cases; no SDK/game\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
