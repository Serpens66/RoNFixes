#include <windows.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include "core/platform.hpp"
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_mod_description/routing.hpp"
#include "fixes/multiplayer_mod_description/routing_contract.hpp"
namespace rf::multiplayer_diagnostics { bool is_proxy(const BuildIdentity&); }
using Map=std::unordered_map<std::wstring,std::wstring>;
struct Entity {const char* id;const char* type;};
void require(bool b,const char* s){if(!b)throw std::runtime_error(s);}
void parse(void* fn,const Entity* entity,const Map* input,Map* private_data,Map* public_data,Map* member_data){
 __asm { push member_data
 push public_data
 push private_data
 mov edx,input
 mov ecx,entity
 call fn
 add esp,12 }
}
struct Result {Map priv,pub,member;};
int wmain(int argc,wchar_t** argv){try{
 static_assert(sizeof(void*)==4&&sizeof(Map)==32&&sizeof(std::wstring)==24);
 require(argc==2,"DLL path required");auto dll_path=std::filesystem::canonical(argv[1]);dll_path.make_preferred();auto identity=rf::inspect_binary(dll_path);require(rf::multiplayer_diagnostics::is_proxy(identity),"proxy identity mismatch");
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto image=(unsigned char*)LoadLibraryExW(dll_path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);require(image!=nullptr,"load failed");
 auto base=reinterpret_cast<std::uintptr_t>(image);
 // Corrupt only a private buffer, never the loaded original DLL.
 auto copy=(unsigned char*)VirtualAlloc(nullptr,0xd000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);require(copy!=nullptr,"allocation");
 using namespace rf::multiplayer_mod_description;
 memcpy(copy+0xcda2,routing_contract,sizeof(routing_contract));
 unsigned corruptions=0;
 for(unsigned i=0;i<sizeof(routing_contract);++i){copy[0xcda2+i]^=1;bool rejected=false;
  try{proxy_hooks_at(reinterpret_cast<std::uintptr_t>(copy));}catch(const std::exception&){rejected=true;}
  copy[0xcda2+i]^=1;require(rejected,"altered contract accepted");++corruptions;
 }
 VirtualFree(copy,0,MEM_RELEASE);
 auto hooks=proxy_hooks_at(base);require(hooks.size()==1,"hook count");rf::HookManager manager(image,identity.image_size);
 bool rejected=false;try{manager.install_test_failure("routing",hooks,0);}catch(const std::exception&){rejected=true;}
 require(rejected&&manager.count()==0&&!memcmp(image+0xcda2,routing_contract,sizeof(routing_contract)),"rollback");
 std::vector<Result> original;unsigned cases=0;
 for(unsigned pass=0;pass<3;++pass){
  if(pass==1)manager.install("routing",hooks);
  if(pass==2)manager.remove("routing");
  unsigned index=0;
  for(bool heap_id:{false,true})for(unsigned length:{0u,8u,247u,511u})for(bool unicode:{false,true}){
   std::string id=heap_id?std::string(40,'u'):"user";Entity entity{id.c_str(),"title_player_account"};
   std::wstring value(length,unicode?L'\x00e4':L'm');
   Map input{{L"mod_desc",value},{L"desc",L"scenario"},{L"mod_name",L"Test Mod"},{L"name",L"Test Lobby"},
    {L"mod_desc_extra",L"unchanged"},{L"Mod_desc",L"case"},{L"mod_desc0",L"slot"},{L"mod_des",L"short"}};
   Result result;parse(image+0xc7f0,&entity,&input,&result.priv,&result.pub,&result.member);
   if(pass==0){require(result.pub.at(L"mod_desc")==value&&result.priv.count(L"mod_desc")==0,"baseline");original.push_back(result);}
   else {auto expected=original.at(index);if(pass==1){expected.pub.erase(L"mod_desc");expected.priv[L"mod_desc"]=value;}
    require(result.priv==expected.priv&&result.pub==expected.pub&&result.member==expected.member,"routing changed unrelated attributes");}
   require(input.at(L"mod_desc")==value&&input.size()==8,"input changed");++index;++cases;
  }
 }
 require(manager.count()==0&&!memcmp(image+0xcda2,routing_contract,sizeof(routing_contract)),"restore bytes");
 std::cout<<"PASS "<<cases<<" complete native ParseAttributes original/installed/restored cases; "<<corruptions<<" byte corruptions refused; one activation rollback; exact mod_desc private; other keys unchanged. No SDK/network/game call.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<" Win32="<<GetLastError()<<'\n';return 1;}}
