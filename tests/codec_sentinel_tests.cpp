#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/sentinel.hpp"
#include <windows.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <iostream>
#include <cstring>
#include <stdexcept>
using Map=std::unordered_map<std::wstring,std::wstring>;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
struct Properties { char** keys; char** values; unsigned count; };
unsigned word(const void* p,unsigned offset){unsigned n;memcpy(&n,(const char*)p+offset,4);return n;}
std::string read_string(const void* p){auto n=word(p,16),cap=word(p,20);check(n<=1024&&cap>=n,"output string layout");auto data=cap<16?(const char*)p:*(const char*const*)p;return std::string(data,n);}
void decode(void* fn,void* output,char** keys,char** values,unsigned count){
 __asm { push count
 push values
 mov edx,keys
 mov ecx,output
 call fn
 add esp,8 }
}
int main(int argc,char** argv){try{
 check(argc==2,"DLL path required");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto identity=rf::inspect_binary(argv[1]);
 check(identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1&&identity.machine==0x14c,"unsupported proxy identity");
 auto dll=LoadLibraryExA(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(dll!=nullptr,"DLL load failed");auto base=(unsigned char*)dll;
 auto ctor=reinterpret_cast<void*(__thiscall*)(Properties*,const Map*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(base+0x2e430);
 auto dtor=reinterpret_cast<void(__thiscall*)(Properties*)>(base+0x2ff90);
 const std::wstring invite=L"",visibility=L"public",fallback=L"";const std::string owner="codec-test";unsigned cases=0;
 rf::HookManager hooks(base,0xd0000);
 auto raw=[&](const std::vector<std::string>& names,const std::vector<std::string>& values){
  std::vector<char*> k,v;for(auto& x:names)k.push_back(const_cast<char*>(x.c_str()));for(auto& x:values)v.push_back(const_cast<char*>(x.c_str()));
  alignas(8) unsigned char output[40];memset(output,0xa5,sizeof output);decode(base+0xee10,output,k.data(),v.data(),static_cast<unsigned>(k.size()));
  check(word(output,32)==0xa5a5a5a5&&word(output,36)==0xa5a5a5a5,"raw map bounds");
  auto head=(unsigned char*)word(output,4);std::unordered_map<std::string,std::string> result;unsigned n=0;
  for(auto node=*(unsigned char**)head;node!=head;node=*(unsigned char**)node){check(++n<=30,"raw list bound");result.emplace(read_string(node+8),read_string(node+32));}
  return result; // Native maps are bounded and retained until process exit.
 };
 unsigned raw_cases=0;
 for(unsigned phase=0;phase<3;++phase){
 if(phase==1)hooks.install("sentinel",rf::multiplayer_text_codec::sentinel_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 if(phase==2)hooks.remove("sentinel");
 for(const auto& name:{L"EOP",L"eop",L"a;b:c;",L""}){
  Map input{{L"name",name},{L"mod_name",L"ok"}};Properties props{};
  ctor(&props,&input,7,1,1,0,&invite,&visibility,&owner,&fallback,8);check(props.count<=30,"property capacity");
  alignas(8) unsigned char output[40];memset(output,0xa5,sizeof output);decode(base+0xee10,output,props.keys,props.values,props.count);
  check(word(output,32)==0xa5a5a5a5&&word(output,36)==0xa5a5a5a5,"output canaries");
  auto head=(unsigned char*)word(output,4);auto node=*(unsigned char**)head;std::unordered_map<std::string,std::string> observed;
  for(unsigned n=0;node!=head;node=*(unsigned char**)node){check(++n<=30,"node bound");observed.emplace(read_string(node+8),read_string(node+32));}
  const bool terminates=phase!=1&&std::wstring(name)==L"EOP";const bool empty=*name==0;
  check(observed.count("mod_name")==unsigned(!terminates),"payload termination observation differs");
  if(!terminates)check(observed.at("mod_name")=="ok","payload value changed");
  check(observed.count("string_key10")==unsigned(!terminates&&!empty),"name presence observation differs");
  if(!terminates&&!empty){std::string expected;for(auto c:std::wstring(name)){check(c<128,"ASCII fixture");expected.push_back(static_cast<char>(c));}check(observed.at("string_key10")==expected,"name changed");}
  std::cout<<"case="<<cases++<<" EOP_name="<<terminates<<" empty_name="<<empty<<" decoded_mod_name="<<observed.count("mod_name")<<" decoded_name="<<observed.count("string_key10")<<std::endl;
  dtor(&props);
 }
 for(const auto* key:{"number_key1","number_key2","number_key3","string_key4","string_key5","string_key6","string_key7","string_key8","number_key9","string_key10"})
 for(const auto* value:{"EOP","eop","a;b:c;"}){
  const auto got=raw({key,"string_key11","string_key12","string_key13"},{value,"desc:ok;","EOP","late:must-not-appear;"});
  const bool stopped=phase!=1&&std::string(value)=="EOP";
  check(got.size()==(stopped?0u:2u),"reserved/terminal result size");
  if(!stopped)check(got.at(key)==value&&got.at("desc")=="ok","reserved value or later payload changed");
  check(!got.count("late"),"true packet EOP ignored");++raw_cases;
 }
 for(const auto* key:{"1","string_key11","number_key10","STRING_KEY10"}){
  check(raw({key},{"EOP"}).empty(),"nonreserved EOP no longer terminates");++raw_cases;
 }
 }
 auto scratch=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x10000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));check(scratch!=nullptr,"scratch allocation");
 std::memcpy(scratch+0xef79,base+0xef79,24);unsigned rejected=0;
 for(unsigned i=0;i<24;++i){scratch[0xef79+i]^=1;bool refused=false;try{rf::multiplayer_text_codec::sentinel_hooks_at(reinterpret_cast<std::uintptr_t>(scratch));}catch(const std::runtime_error&){refused=true;}
 check(refused,"changed guard accepted");scratch[0xef79+i]^=1;++rejected;}
 check(rf::multiplayer_text_codec::sentinel_hooks_at(reinterpret_cast<std::uintptr_t>(scratch)).size()==1,"restored guard rejected");VirtualFree(scratch,0,MEM_RELEASE);
 std::cout<<"PASS expanded raw="<<raw_cases<<" guard_refusals="<<rejected<<"\n";
 std::cout<<"PASS12 full public writer/reader cases; baseline and rollback lose EOP name; real hook preserves name and subsequent properties. No SDK/game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
