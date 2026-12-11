#include <windows.h>
#include <string>
#include <vector>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "core/module.hpp"
#include "core/config.hpp"
#include "game/ee2024/mod_description.hpp"
namespace rf::multiplayer_mod_description { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); rf::ModuleCheck check(const rf::BuildIdentity&); }
void check(bool ok){if(!ok)throw std::runtime_error("capacity contract mismatch");}
__declspec(naked) unsigned __stdcall invoke(void*,void*){__asm {
 push ebp
 push ebx
 mov ebp,dword ptr [esp+16]
 xor eax,eax
 call dword ptr [esp+12]
 pop ebx
 pop ebp
 ret 8
}}
int main(){try{
 static_assert(sizeof(void*)==4&&sizeof(std::wstring)==24,"x86 layout");
 constexpr unsigned image_size=0x890000;
 auto image=(unsigned char*)VirtualAlloc(nullptr,image_size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);check(image!=nullptr);
 const unsigned branches[]={rf::ee2024::mod_description_branch,rf::ee2024::scenario_description_branch};
 const unsigned fields[]={0x59e,0x2ea};
 unsigned char saved[2][86];
 for(unsigned which=0;which<2;++which){auto code=image+branches[which];
 const auto& bytes=which?rf::ee2024::scenario_description_bytes:rf::ee2024::mod_description_bytes;
 memcpy(code,bytes.data(),86);code[86]=0xc3;
 *reinterpret_cast<void**>(code+9)=image+0x88dc5c;memcpy(saved[which],code,86);}
 auto restored=[&](){return !memcmp(saved[0],image+branches[0],86)&&!memcmp(saved[1],image+branches[1],86);};
 *reinterpret_cast<void**>(image+0x88dc5c)=reinterpret_cast<void*>(WideCharToMultiByte);
 auto base=reinterpret_cast<std::uintptr_t>(image);
 rf::HookManager manager(image,image_size);
 auto hooks=rf::multiplayer_mod_description::hooks_at(base);
 check(hooks.size()==4);
 check(rf::multiplayer_mod_description::check({}).status==rf::Status::unsupported_build);
 check(!rf::Config{}.enabled("multiplayer_mod_description"));
 check(rf::parse_config("[fixes]\nmultiplayer_mod_description=true\n").enabled("multiplayer_mod_description"));
 unsigned corruptions=0,rollbacks=0;
 for(unsigned branch:branches)for(unsigned i=0;i<86;++i){
  auto code=image+branch;
  code[i]^=1;bool rejected=false;
  try{rf::multiplayer_mod_description::hooks_at(base);}catch(const std::exception&){rejected=true;}
  code[i]^=1;check(rejected&&manager.count()==0);++corruptions;
 }
 for(unsigned i=0;i<4;++i){bool rejected=false;
  try{manager.install_test_failure("capacity",hooks,i);}catch(const std::exception&){rejected=true;}
  check(rejected&&manager.count()==0&&restored());++rollbacks;
 }
 std::vector<std::wstring> cases;
 for(unsigned n:{0u,7u,8u,179u,180u,246u,247u,300u,511u})cases.emplace_back(n,L'a');
 cases.emplace_back(60,L'\x20ac');cases.emplace_back(170,L'\x20ac');
 unsigned total=0;
 for(unsigned pass=0;pass<3;++pass){
  unsigned capacity=pass==1?512u:180u;
  if(pass==1)manager.install("capacity",hooks);
  if(pass==2){manager.remove("capacity");check(manager.count()==0&&restored());}
  for(unsigned which=0;which<2;++which)for(const auto& input:cases){
   auto code=image+branches[which];unsigned field=fields[which];
   std::vector<unsigned char> a(field+512+16,0x5a),b=a;
   alignas(8) unsigned char storage[160]{};auto frame=storage+128;
   memcpy(frame-0x30,&input,24);
   auto ap=a.data(),bp=b.data();memcpy(frame-0x10,&ap,4);memcpy(frame-0x14,&bp,4);
   int needed=WideCharToMultiByte(CP_UTF8,0,input.c_str(),-1,nullptr,0,nullptr,nullptr);check(needed>0);
   SetLastError(0);unsigned result=invoke(code,frame);DWORD error=GetLastError();
   if(static_cast<unsigned>(needed)>capacity){check(result==0&&error==ERROR_INSUFFICIENT_BUFFER);}
   else {std::string expected(needed,'\0');check(WideCharToMultiByte(CP_UTF8,0,input.c_str(),-1,&expected[0],needed,nullptr,nullptr)==needed);check(result==static_cast<unsigned>(needed));check(!memcmp(ap+field,expected.data(),needed)&&!memcmp(bp+field,expected.data(),needed));}
   for(auto buffer:{ap,bp}){check(buffer[field-1]==0x5a);for(unsigned i=0;i<16;++i)check(buffer[field+512+i]==0x5a);}
   std::cout<<"field="<<which<<" capacity="<<capacity<<" utf8_bytes_with_nul="<<needed<<" result="<<result<<" error="<<error<<'\n';++total;
  }
 }
 VirtualFree(image,0,MEM_RELEASE);std::cout<<"PASS "<<total<<" native/four-hooks/restored cases; "<<corruptions<<" byte guards; "<<rollbacks<<" activation rollbacks; two destinations and UTF8; no game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
