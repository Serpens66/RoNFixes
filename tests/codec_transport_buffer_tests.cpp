#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/transport_buffer.hpp"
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
 for(auto space:{c::PacketSpace::private_data,c::PacketSpace::search_data})for(bool update:{false,true})for(unsigned width:{0u,700u}){
  c::OwnedFields reserved;if(space==c::PacketSpace::search_data)for(auto key:c::reserved_search_keys)reserved.emplace_back(key,"0");
  std::string text(width,'x');text+=";:EOP";const c::TextField fields[]{{"a",text},{"empty",""}};auto reservedViews=c::field_views(reserved);
  auto build=[&]{return update?c::write_transport_update(fields,space,reservedViews,tracked):c::write_transport(fields,space,reservedViews,tracked);};
  calls=failAt=0;auto output=build();const auto allocations=calls;
  c::TransportUpdate expected;
  if(update)expected=c::encode_transport_update(fields,space,reservedViews);
  else for(auto& p:c::encode_transport(fields,space,reservedViews))expected.emplace_back(std::move(p.first),std::move(p.second));
  check(output.count==expected.size(),"count");
  for(unsigned n=0;n<output.count;++n){check(output.keys[n]==expected[n].first,"key");if(expected[n].second)check(output.values[n]&&output.values[n]==*expected[n].second,"value");else check(!output.values[n],"deletion");}
  destroy(&output);live.clear();++successes; // Native destructor bypasses tracking; no success heap-profiler claim.
  for(bool returnNull:{false,true})for(unsigned failure=1;failure<=allocations;++failure){
   calls=0;failAt=failure;nullFailure=returnNull;c::Properties guarded{reinterpret_cast<char**>(1),reinterpret_cast<char**>(2),777};bool caught=false;
   try{guarded=build();}catch(const std::bad_alloc&){caught=true;}
   check(caught&&live.empty()&&guarded.keys==reinterpret_cast<char**>(1)&&guarded.values==reinterpret_cast<char**>(2)&&guarded.count==777,"failed construction leaked or published");++failures;
  }
 }
 failAt=0;calls=0;const c::NullableProperty special[]{{"empty",std::string_view{}},{"deleted",std::nullopt}};
 c::PropertyBuffer specialBuffer(special,tracked);auto specialOutput=specialBuffer.release_to_native();check(specialOutput.values[0]&&!*specialOutput.values[0]&&!specialOutput.values[1],"empty distinct from null");destroy(&specialOutput);live.clear();
 std::cout<<"PASS "<<successes<<" native allocator/destructor transport outputs and "<<failures<<" null/throw allocation failures; no partial publication, failure allocations balanced; empty/deleted values distinct. No game/SDK network.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
