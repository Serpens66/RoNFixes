#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "fixes/multiplayer_lobby_initialization/module.hpp"
#include "lobby-initialization-original.hpp"
void require(bool b){if(!b)throw std::runtime_error("lobby initialization contract");}
unsigned calls;
void __fastcall empty_range(void* begin,void* end){require(begin==end);++calls;}
void put(unsigned char* b,unsigned at,unsigned n){memcpy(b+at,&n,4);}
unsigned get(unsigned char* b,unsigned at){unsigned n;memcpy(&n,b+at,4);return n;}
// Supply the existing constructor frame and tail-jump into its original final instructions.
__declspec(naked) void* __cdecl finish_constructor(void*,void*){__asm{
 push ebp
 mov ebp,esp
 sub esp,0x18
 push esi
 push 0
 mov esi,[ebp+12]
 mov eax,fs:[0]
 mov [ebp-0xc],eax
 jmp dword ptr [ebp+8]
}}
int main(){try{
 using namespace rf::multiplayer_lobby_initialization;
 auto image=(unsigned char*)VirtualAlloc(nullptr,0x650000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);require(image!=nullptr);
 memcpy(image+0x642165,constructor_tail,sizeof(constructor_tail));memcpy(image+0x641d20,wipe_body,sizeof(wipe_body));
 image[0xe39c0]=0xe9;put(image,0xe39c1,static_cast<unsigned>(reinterpret_cast<unsigned char*>(empty_range)-(image+0xe39c5)));
 rf::HookManager manager(image,0x650000);auto base=reinterpret_cast<std::uintptr_t>(image);auto hooks=hooks_at(base);
 require(check({}).status==rf::Status::unsupported_build);unsigned refused=0;
 for(auto region:{std::pair{0x642165u,sizeof(constructor_tail)},std::pair{0x641d20u,sizeof(wipe_body)}})
  for(unsigned i=0;i<region.second;++i){image[region.first+i]^=1;bool rejected=false;try{hooks_at(base);}catch(const std::exception&){rejected=true;}image[region.first+i]^=1;require(rejected);++refused;}
 bool rejected=false;try{manager.install_test_failure("init",hooks,0);}catch(const std::exception&){rejected=true;}require(rejected&&manager.count()==0);
 auto wipe=reinterpret_cast<void(__thiscall*)(void*)>(image+0x641d20);unsigned constructors=0,live=0;
 for(unsigned pass=0;pass<3;++pass){
  if(pass==1)manager.install("init",hooks);if(pass==2)manager.remove("init");
  for(bool heap:{false,true})for(unsigned seed=0;seed<256;++seed){
   alignas(4) unsigned char object[0x120];memset(object,0xa5,sizeof(object));wchar_t joined[32]=L"joined",pending[32]=L"pending";
   put(object,0x88,0);put(object,0x8c,0);put(object,0x90,0);
   for(unsigned offset:{0x94u,0xacu}){put(object,offset+16,6);put(object,offset+20,heap?31:7);if(heap)put(object,offset,reinterpret_cast<unsigned>(offset==0x94?joined:pending));else memcpy(object+offset,L"abcdef",14);}
   object[0xcc]=static_cast<unsigned char>(seed);
   require(finish_constructor(image+0x642165,object)==object);
   require(object[0xcc]==(pass==1?0:seed));require(get(object,0xc8)==0&&object[0xcd]==0&&get(object,0xc4)==0xffffffff);
   require(get(object,0xa4)==0&&get(object,0xbc)==0&&object[0xce]==0xa5);++constructors;
   object[0xcc]=static_cast<unsigned char>(seed);wipe(object);require(object[0xcc]==seed);++live;
  }
 }
 require(calls==constructors+live&&manager.count()==0);require(!memcmp(image+0x642165,constructor_tail,sizeof(constructor_tail))&&!memcmp(image+0x641d20,wipe_body,sizeof(wipe_body)));
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<constructors<<" original/installed/restored constructor-tail cases and "<<live<<" later wipe cases; "<<refused<<" guard corruptions rejected; 1 activation rollback. Native constructor tail plus complete wipe body, empty-vector adapter; no full constructor/game/network run.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
