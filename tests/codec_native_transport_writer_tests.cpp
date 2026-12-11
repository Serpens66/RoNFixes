#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/native_transport_writer.hpp"
#include <unordered_map>
#include <iostream>
namespace c=rf::multiplayer_text_codec;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
c::ArrayAllocator native;std::vector<void*> live;unsigned calls,failAt;bool nullFailure;
void* __cdecl allocate(std::size_t n){if(++calls==failAt){if(nullFailure)return nullptr;throw std::bad_alloc();}auto p=native.allocate(n);if(p)live.push_back(p);return p;}
void __cdecl release(void* p){auto it=std::find(live.begin(),live.end(),p);check(it!=live.end(),"unknown/double free");live.erase(it);native.release(p);}
int main(int argc,char**argv){try{
 check(argc==2,"Proxy path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);live.reserve(100);
 auto path=std::filesystem::canonical(argv[1]);auto i=rf::inspect_binary(path);
 check(i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1,"Proxy identity");
 auto b=reinterpret_cast<unsigned char*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 native={reinterpret_cast<void*(__cdecl*)(std::size_t)>(b+0x868f6),reinterpret_cast<void(__cdecl*)(void*)>(b+0x86811)};
 auto destroy=reinterpret_cast<void(__thiscall*)(c::Properties*)>(b+0x2ff90);c::ArrayAllocator tracked{allocate,release};unsigned failures=0,successes=0;
 for(auto space:{c::PacketSpace::private_data,c::PacketSpace::search_data})for(bool update:{false,true})for(unsigned width:{0u,7u,8u,700u}){
  c::OwnedFields reserved;if(space==c::PacketSpace::search_data)for(auto key:c::reserved_search_keys)reserved.emplace_back(key,"0");
  std::string text(width,'x');text+=";:EOP\xf0\x9f\x98\x80";const c::TextField fields[]{{"a",text},{"empty",""}};auto reservedViews=c::field_views(reserved);
  using Map=std::unordered_map<std::wstring,std::wstring>;
  static_assert(sizeof(Map)==32&&sizeof(std::wstring)==24&&sizeof(wchar_t)==2);
  Map input{{L"a",std::wstring(width,L'x')+L";:EOP\xd83d\xde00"},{L"empty",L""}};
  if(space==c::PacketSpace::search_data)input.emplace(L"name",L"0");
  const auto before=input;
  const std::array<std::string_view,9> arguments{"0","0","0","0","0","0","0","0","0"};
  auto build=[&](c::Properties& output){
   c::write_native_transport(&output,&input,space,update?c::TransportOperation::update:c::TransportOperation::create,
      space==c::PacketSpace::search_data?std::span<const std::string_view>(arguments):std::span<const std::string_view>{},tracked);
   check(input==before,"native input changed");};
  calls=failAt=0;c::Properties output{};build(output);const auto allocations=calls;
  c::TransportUpdate expected;
  if(update)expected=c::encode_transport_update(fields,space,reservedViews);
  else for(auto& p:c::encode_transport(fields,space,reservedViews))expected.emplace_back(std::move(p.first),std::move(p.second));
  check(output.count==expected.size(),"count");
  for(unsigned n=0;n<output.count;++n){check(output.keys[n]==expected[n].first,"key");if(expected[n].second)check(output.values[n]&&output.values[n]==*expected[n].second,"value");else check(!output.values[n],"deletion");}
  destroy(&output);live.clear();++successes; // Native destructor bypasses tracking; no success heap-profiler claim.
  for(bool returnNull:{false,true})for(unsigned failure=1;failure<=allocations;++failure){
   calls=0;failAt=failure;nullFailure=returnNull;c::Properties guarded{reinterpret_cast<char**>(1),reinterpret_cast<char**>(2),777};bool caught=false;
   try{build(guarded);}catch(const std::bad_alloc&){caught=true;}
   check(caught&&live.empty()&&guarded.keys==reinterpret_cast<char**>(1)&&guarded.values==reinterpret_cast<char**>(2)&&guarded.count==777,"failed construction leaked or published");++failures;
  }
 }
 // Compare the real public-constructor argument mapping against Vanilla.
 using PublicMap=std::unordered_map<std::wstring,std::wstring>;
 auto originalPublic=reinterpret_cast<void*(__thiscall*)(c::Properties*,const PublicMap*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(b+0x2e430);
 unsigned publicCases=0;
 for(int number:{INT_MIN,-1,0,INT_MAX})for(unsigned width:{0u,7u,8u,16u,40u})for(auto operation:{c::TransportOperation::create,c::TransportOperation::update}){
  PublicMap input{{L"name",L"Lobby"},{L"mod_name",L"plain"}};const auto before=input;
  std::wstring a(width,L'a'),d(width,L'd'),e(width,L'e');std::string owner(width,'o');
  c::Properties original{},marked{};
  originalPublic(&original,&input,number,0,8,3,&a,&d,&owner,&e,number);
  c::write_native_transport_public_arguments(&marked,&input,number,0,8,3,&a,&d,&owner,&e,number,operation,native);
  std::unordered_map<std::string,std::string> expected;
  for(unsigned n=0;n<original.count;++n)expected.emplace(original.keys[n],original.values[n]);
  for(unsigned n=0;n<10;++n){check(marked.keys[n]==c::reserved_search_keys[n],"public reserved order");check(marked.values[n]&&expected.at(marked.keys[n])==marked.values[n],"public reserved argument mismatch");}
  check(input==before,"public constructor input changed");destroy(&original);destroy(&marked);++publicCases;
 }
 for(int type:{0,1,2,4}){
  PublicMap input;std::wstring text;std::string owner;c::Properties output{reinterpret_cast<char**>(1),reinterpret_cast<char**>(2),777};
  calls=failAt=0;bool caught=false;
  try{c::write_native_transport_public_arguments(&output,&input,0,0,8,type,&text,&text,&owner,&text,8,c::TransportOperation::create,tracked);}
  catch(const std::invalid_argument&){caught=true;}
  check(caught&&!calls&&output.keys==reinterpret_cast<char**>(1)&&output.values==reinterpret_cast<char**>(2)&&output.count==777,"non-game public write accepted/published");
 }
 std::cout<<"PASS "<<publicCases<<" original public argument comparisons and four non-game rejection controls.\n";
 // Bad input must fail before allocating native arrays or touching output.
 for(auto space:{c::PacketSpace::private_data,c::PacketSpace::search_data})for(unsigned bad=0;bad<5;++bad){
  using Map=std::unordered_map<std::wstring,std::wstring>;
  Map input{{L"name",L"\xd83d\xde00;name"},{L"Name",L"case"}};
  if(bad==0)input.emplace(L"bad",std::wstring(1,wchar_t(0xd800)));
  if(bad==1)input.emplace(L"bad",std::wstring(L"a\0b",3));
  if(bad==2)input.emplace(L"big",std::wstring(5000,L'x'));
  const std::array<std::string_view,9> arguments{"0","0","0","Game","0","0","0","0","0"};
  auto args=space==c::PacketSpace::search_data?std::span<const std::string_view>(arguments):std::span<const std::string_view>{};
  if(bad==3)args=space==c::PacketSpace::search_data?std::span<const std::string_view>{}:std::span<const std::string_view>(arguments);
  c::Properties output{reinterpret_cast<char**>(1),reinterpret_cast<char**>(2),777};calls=failAt=0;bool caught=false;
  try{c::write_native_transport(&output,&input,space,bad==4?static_cast<c::TransportOperation>(99):c::TransportOperation::create,args,tracked);}
  catch(const std::logic_error&){caught=true;}catch(const std::range_error&){caught=true;}
  check(caught&&!calls&&live.empty()&&output.keys==reinterpret_cast<char**>(1)&&output.values==reinterpret_cast<char**>(2)&&output.count==777,"invalid input published/allocated");
 }
 failAt=0;calls=0;const c::NullableProperty special[]{{"empty",std::string_view{}},{"deleted",std::nullopt}};
 c::PropertyBuffer specialBuffer(special,tracked);auto specialOutput=specialBuffer.release_to_native();check(specialOutput.values[0]&&!*specialOutput.values[0]&&!specialOutput.values[1],"empty distinct from null");destroy(&specialOutput);live.clear();
 std::cout<<"PASS "<<successes<<" native wide-map transport outputs and "<<failures<<" null/throw allocation failures; no partial publication, failure allocations balanced; empty/deleted values distinct. No game/SDK network.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
