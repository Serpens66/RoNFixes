#include "fixes/multiplayer_name_slot/module.hpp"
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
void split(void* fn,void* entity,void* input,void* priv,void* pub,void* member){
 __asm { push member
 push pub
 push priv
 mov edx,input
 mov ecx,entity
 call fn
 add esp,12 }
}
int main(int argc,char** argv){try{
 check(argc==2,"DLL path required");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto path=std::filesystem::canonical(argv[1]);
 auto id=rf::inspect_binary(path);check(rf::multiplayer_name_slot::supported(id),"identity");
 auto dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(dll!=nullptr,"DLL load failed");auto base=(unsigned char*)dll;
 auto ctor=reinterpret_cast<void*(__thiscall*)(Properties*,const Map*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(base+0x2e430);
 auto dtor=reinterpret_cast<void(__thiscall*)(Properties*)>(base+0x2ff90);

 unsigned cases=0;
 unsigned char original[6]={0x0f,0x84,0x29,0x01,0x00,0x00};
 auto site=base+0x2eb02;check(memcmp(site,original,6)==0,"original branch bytes");
 rf::HookManager hooks(base,id.image_size);auto requests=rf::multiplayer_name_slot::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 hooks.validate(requests);
 for(unsigned phase=0;phase<3;++phase){
 if(phase==1)hooks.install("name-slot",requests);
 if(phase==2)hooks.remove("name-slot");
 check(hooks.count()==(phase==1?1u:0u),"hook count");
 for(int type=0;type<4;++type)for(unsigned mode=0;mode<5;++mode){
  Map input{{L"mod_name",L"plain"}};
  if(mode==1)input.emplace(L"name",L"");
  if(mode==2)input.emplace(L"name",L"EOP");
  if(mode==3)input.emplace(L"Name",L"upper");
  if(mode==4)input.emplace(L"name",L"a;b:c;");
  const auto before=input;
  std::wstring invite=L"invite",visibility=L"public",fallback=L"fallback-marker";std::string owner="owner";
  // Use original native allocation/destruction for every output container.
  Map empty;
  alignas(8) unsigned char priv[32]{},pub[32]{},member[32]{};
  auto copy=reinterpret_cast<void*(__thiscall*)(void*,const Map*)>(base+0x108f0);
  copy(priv,&empty);copy(pub,&empty);copy(member,&empty);
  const char* entity[2]={"owner","title_player_account"};
  split(base+0xc7f0,entity,&input,priv,pub,member);
  check(word(priv,8)==0&&word(member,8)==0,"plain/name fields not private or member");
  check(word(pub,8)==input.size(),"public classification retains every input field");
  Properties props{};ctor(&props,reinterpret_cast<const Map*>(pub),-1,0,8,type,&invite,&visibility,&owner,&fallback,8);
  check(props.count<=30&&props.count>=11,"property count");
  std::unordered_map<std::string,std::string> observed;
  for(unsigned i=0;i<props.count;++i)check(observed.emplace(props.keys[i],props.values[i]).second,"unique property");
  check(input==before,"input mutated");
  check(observed.at("number_key1")=="-1"&&observed.at("number_key2")=="0"&&observed.at("number_key3")=="8"&&observed.at("number_key9")=="8","numeric formatting");
  check(observed.at("string_key8")=="fallback-marker","independent fallback argument");
  std::string name=mode==2?"EOP":mode==4?"a;b:c;":"";
  std::cout<<"NAME type="<<type<<" mode="<<mode<<" value="<<observed.at("string_key10")<<"\n";
  const bool absent=(mode==0||mode==3)&&phase!=1;
  if(!absent)check(observed.at("string_key10")==name,"present name extraction");
  std::string packed;for(unsigned i=absent?10:11;i<=30;++i){auto it=observed.find("string_key"+std::to_string(i));if(it==observed.end()||it->second=="EOP")break;packed+=it->second;}
  check(packed.find("mod_name:plain;")!=std::string::npos,"generic attribute retained");
  check(!packed.starts_with("name:")&&packed.find(";name:")==std::string::npos,"exact name excluded");
  check((packed.find("Name:upper;")!=std::string::npos)==(mode==3),"case sensitive exclusion");
  if(mode==0)std::cout<<"TYPE "<<type<<"="<<observed.at("string_key4")<<"\n";
  alignas(8) unsigned char output[40];memset(output,0xa5,sizeof output);
  decode(base+0xee10,output,props.keys,props.values,props.count);
  std::unordered_map<std::string,std::string> actual;
  auto head=reinterpret_cast<unsigned char*>(word(output,4));
  for(auto node=*reinterpret_cast<unsigned char**>(head);node!=head;node=*reinterpret_cast<unsigned char**>(node))actual.emplace(read_string(node+8),read_string(node+32));
  if(absent){check(!actual.count("mod_name"),"missing-name payload swallowed");check(actual.at("string_key10")==packed,"payload misread as reserved name");}
  else if(mode!=2)check(actual.at("mod_name")=="plain","present name payload retained");
  check(word(output,32)==0xa5a5a5a5&&word(output,36)==0xa5a5a5a5,"decoder canaries");
  reinterpret_cast<void(__thiscall*)(void*)>(base+0x6290)(output);
  dtor(&props);
  auto destroy=reinterpret_cast<void(__thiscall*)(void*)>(base+0x3c90);
  destroy(member);destroy(pub);destroy(priv);++cases;
 }
 }
 check(memcmp(site,original,6)==0,"original branch restored");
 std::cout<<"PASS "<<cases<<" before/corrected/restored ParseAttributes + writer + decoder cases; no SDK/game\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
