#include <windows.h>
#include "game/ee2024/build.hpp"
#include <cstdio>
#include <string>
#include <vector>
#include <unordered_map>
#include "fixes/multiplayer_text_codec/property_buffer.hpp"
namespace codec=rf::multiplayer_text_codec;
using Alloc=void*(__cdecl*)(std::size_t);using Free=void(__cdecl*)(void*);
Alloc native_alloc;Free native_free;void* allocations[64];unsigned live,calls,fail_at;bool null_failure;
void check(bool b,int line){if(!b){std::printf("FAIL line%d\n",line);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void* __cdecl allocate(std::size_t n){++calls;if(calls==fail_at){if(null_failure)return nullptr;throw std::bad_alloc();}
 auto p=native_alloc(n);require(p&&live<64);allocations[live++]=p;return p;}
void __cdecl release(void* p){unsigned i=0;while(i<live&&allocations[i]!=p)++i;require(i<live);allocations[i]=allocations[--live];native_free(p);}
#include "fixes/multiplayer_text_codec/native_search_writer.hpp"
int main(int argc,char** argv){
 require(argc==2);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto dllPath=std::filesystem::canonical(argv[1]);
 const auto identity=rf::inspect_binary(dllPath);
 if(identity.machine!=IMAGE_FILE_MACHINE_I386||identity.sha256!="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"||identity.guid!="d36f6bf3-9aa0-4388-895e-f3e8f776e191"||identity.age!=1)throw std::runtime_error("Unsupported proxy identity");
  auto dll=LoadLibraryExW(dllPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);require(dll);
 auto b=reinterpret_cast<unsigned char*>(dll);native_alloc=reinterpret_cast<Alloc>(b+0x868f6);native_free=reinterpret_cast<Free>(b+0x86811);
 auto destroy=reinterpret_cast<void(__thiscall*)(codec::Properties*)>(b+0x2ff90);
 using Map=std::unordered_map<std::wstring,std::wstring>;
 static_assert(sizeof(Map)==32&&sizeof(std::wstring)==24&&sizeof(wchar_t)==2);
 unsigned cases=0;
 for(unsigned mode=0;mode<13;++mode){
  Map input;
  if(mode==1)input.emplace(L"1234567",L"1234567");
  if(mode==2)input.emplace(L"12345678",L"12345678");
  if(mode==3)input.emplace(L"emoji",L"\xd83d\xde00;\x00e4");
  if(mode==4)input.emplace(std::wstring(40,L'k'),std::wstring(4096,L'v'));
  if(mode==5){input.emplace(L"k;:",L"a;b:c;EOP");input.emplace(L"empty",L"");}
  if(mode==6)input.emplace(L"bad",std::wstring(1,wchar_t(0xd800)));
  if(mode==7)input.emplace(L"bad",std::wstring(L"a\0b",3));
  if(mode==8)input.emplace(L"name",L"");
  if(mode==9){input.emplace(L"name",L"EOP");input.emplace(L"Name",L"Case-sensitive");}
  if(mode==10)input.emplace(L"name",L"\xd83d\xde00;name:colon");
  if(mode>=11)for(unsigned i=0;i<(mode==11?19u:20u);++i)input.emplace(L"attribute"+std::to_wstring(i),std::wstring(300,L'x'));
  const std::array<std::string_view,9> reserved={"-1","0","8","Game","invite","public","owner","fallback","8"};
  const auto before=input;
  auto head=codec::detail::native_pointer(&input,4);unsigned nodes=0;
  for(auto n=codec::detail::native_pointer(head,0);n!=head;n=codec::detail::native_pointer(n,0))++nodes;
  require(nodes==input.size());
  struct Output{codec::Properties data;unsigned canary;} output;
  memset(&output,0xa5,sizeof output);calls=live=fail_at=0;bool invalid=false;
  try{require(codec::write_native_search_properties(&output.data,&input,reserved,256,{allocate,release})==&output.data);}
  catch(const std::length_error&){invalid=true;}catch(const std::range_error&){invalid=true;}catch(const std::invalid_argument&){invalid=true;}
  require(output.canary==0xa5a5a5a5);
  if(mode==6||mode==7||mode==12){require(invalid&&calls==0&&live==0);for(auto x:std::span(reinterpret_cast<unsigned char*>(&output),sizeof output))require(x==0xa5);++cases;continue;}
  require(!invalid);
  std::vector<codec::TextField> wire;for(unsigned i=0;i<output.data.count;++i)wire.emplace_back(output.data.keys[i],output.data.values[i]);
  auto parts=codec::decode_search_properties(wire);auto decoded=parts.fields;
  require(parts.reserved.size()==10&&output.data.count<=30&&input==before);
  for(unsigned i=0;i<9;++i)require(parts.reserved[i].first==codec::reserved_search_keys[i]&&parts.reserved[i].second==reserved[i]);
  require(parts.reserved[9].first=="string_key10");
  auto name=input.find(L"name");
  require(parts.reserved[9].second==(name==input.end()?std::string{}:codec::detail::native_wide_utf8(reinterpret_cast<const unsigned char*>(&name->second))));
  require(decoded.size()==input.size()-input.count(L"name"));
  if(mode==11)require(output.data.count==30);
  for(const auto& [k,v]:decoded){auto key=codec::utf8_to_utf16(k),value=codec::utf8_to_utf16(v);std::wstring wk(key.begin(),key.end()),wv(value.begin(),value.end());require(input.at(wk)==wv);}
  const auto total=calls;destroy(&output.data);live=0;++cases;
  for(unsigned ordinal=1;ordinal<=total;++ordinal)for(unsigned kind=0;kind<2;++kind){
   memset(&output,0xa5,sizeof output);calls=live=0;fail_at=ordinal;null_failure=kind!=0;bool caught=false;
   try{codec::write_native_search_properties(&output.data,&input,reserved,256,{allocate,release});}catch(const std::bad_alloc&){caught=true;}
   require(caught&&live==0&&calls==ordinal);for(auto x:std::span(reinterpret_cast<unsigned char*>(&output),sizeof output))require(x==0xa5);++cases;
  }
 }
 std::printf("PASS %u native-map public writer cases; original allocations/destructor; no SDK/game.\n",cases);
}
