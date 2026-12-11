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
std::string read_string(const void* p){auto n=word(p,16),cap=word(p,20);check(n<=16384&&cap>=n,"output string layout");auto data=cap<16?(const char*)p:*(const char*const*)p;return std::string(data,n);}
void decode(void* fn,void* output,char** keys,char** values,unsigned count){
 __asm { push count
 push values
 mov edx,keys
 mov ecx,output
 call fn
 add esp,8 }
}
#include "fixes/multiplayer_text_codec/native_result.hpp"
using namespace rf::multiplayer_text_codec;
unsigned char* module_base;
unsigned calls,fail_at,maps_destroyed,pairs_destroyed;
void checkpoint(){if(++calls==fail_at)throw std::bad_alloc();}
void destroy_map(void* p){++maps_destroyed;reinterpret_cast<void(__thiscall*)(void*)>(module_base+0x6290)(p);}
void destroy_pair(void* p){++pairs_destroyed;reinterpret_cast<void(__thiscall*)(void*)>(module_base+0x9510)(p);}
void assign_native(void* p,const char* text,unsigned n){checkpoint();reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(module_base+0x2770)(p,text,n);}
void* index_native(void* p,const void* key){checkpoint();return reinterpret_cast<void*(__thiscall*)(void*,const void*)>(module_base+0x6dd0)(p,key);}
#include "fixes/multiplayer_text_codec/decode_result.hpp"
unsigned init_calls;bool fail_init;
void initialize(void* output){
 ++init_calls;if(fail_init)throw std::bad_alloc();float load=0;
 reinterpret_cast<void*(__thiscall*)(void*,const float*,const void*)>(module_base+0x7a30)(output,&load,nullptr);
}
#include "fixes/multiplayer_text_codec/tracked_transport_result.hpp"
#include "fixes/multiplayer_text_codec/native_cache_consume.hpp"
#include "hooks/manager.hpp"
unsigned publishMode;
void publish(const void* map){if(publishMode==1)throw std::bad_alloc();mark_native_cache_protocol(map);if(publishMode==2)throw std::bad_alloc();}
#include "game/ee2024/build.hpp"
int main(int argc,char**argv){try{
 check(argc==2,"DLL path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto identity=rf::inspect_binary(path);
 check(identity.machine==IMAGE_FILE_MACHINE_I386&&identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1,"Proxy identity");
 module_base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(module_base,"load");
 rf::HookManager hooks(module_base,identity.image_size);hooks.install("protocol",cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(module_base)));
 ResultApi api{destroy_map,destroy_pair,assign_native,index_native};unsigned cases=0;
 for(auto space:{PacketSpace::private_data,PacketSpace::search_data}){
  OwnedFields reserved;if(space==PacketSpace::search_data)for(auto key:reserved_search_keys)reserved.emplace_back(key,key=="string_key8"?"":"reserved");
  OwnedFields input{{"string_key10","override;:"},{std::string(40,'k'),std::string(400,'v')+";EOP\xf0\x9f\x98\x80"},{"desc",""}};
  auto wire=encode_transport(field_views(input),space,field_views(reserved));auto views=field_views(wire);
  unsigned writes=static_cast<unsigned>(input.size());for(auto& p:reserved)if(!p.second.empty())++writes;
  for(unsigned mode=0;mode<=writes*3+2;++mode){
   alignas(8) unsigned char output[40];memset(output,0xa5,sizeof output);
   calls=maps_destroyed=pairs_destroyed=init_calls=0;fail_at=mode<=writes*3?mode:0;fail_init=mode==writes*3+1;
   auto tested=wire;if(mode==writes*3+2)tested.pop_back();bool caught=false;
   try{
    check(decode_tracked_transport_result(output,field_views(tested),space,initialize,api)==output,"return storage");
    auto head=(unsigned char*)word(output,4);auto node=*(unsigned char**)head;std::unordered_map<std::string,std::string> actual,expected;
    for(auto& p:reserved)if(!p.second.empty())expected[p.first]=p.second;for(auto& p:input)expected[p.first]=p.second;
    for(unsigned count=0;node!=head;node=*(unsigned char**)node){check(++count<=writes,"node bound");actual[read_string(node+8)]=read_string(node+32);}
    check(actual==expected,"mapped values/precedence/metadata removal");destroy_map(output);
   }catch(const std::bad_alloc&){check(mode>0&&mode<=writes*3+1,"allocation boundary");caught=true;}
   catch(const std::invalid_argument&){check(mode==writes*3+2,"malformed framing");caught=true;}
   check(native_cache_protocol_count()==0,"no metadata after decoder failure or result destruction");
   check(caught==(mode!=0),"expected failure");
   if(mode>writes*3){check(!maps_destroyed&&!pairs_destroyed&&!calls,"unconstructed cleanup");for(auto b:output)check(b==0xa5,"invalid input changed output");}
   else check(init_calls==1&&maps_destroyed==1,"native map lifetime");
   check(word(output,32)==0xa5a5a5a5&&word(output,36)==0xa5a5a5a5,"output bounds");++cases;
  }
 }
 // Exercise the actual cache ownership chain separately from packet decoding.
 // c3b0 is the optimized assignment from the global empty lobby, not a generic copy.
 unsigned cacheCases=0;
 for(auto space:{PacketSpace::private_data,PacketSpace::search_data})for(bool supplementary:{false,true}){
  struct Lobby {
   alignas(8) unsigned char bytes[0x16c]{};bool alive=false;
   ~Lobby(){if(alive)reinterpret_cast<void(__thiscall*)(void*)>(module_base+0xbb20)(bytes);}
  } source,copy,target;
  auto construct=[&](Lobby& x){reinterpret_cast<void*(__thiscall*)(void*)>(module_base+0xb830)(x.bytes);x.alive=true;};
  construct(source);construct(target);
  const unsigned offset=space==PacketSpace::private_data?0xd4:0xf4;
  OwnedFields reserved;
  if(space==PacketSpace::search_data)for(auto key:reserved_search_keys)reserved.emplace_back(key,"");
  const std::string payload=supplementary?"cache;EOP:\xf0\x9f\x98\x80":"cache;EOP:\xc3\xa4";
  OwnedFields input{{"desc",payload}};
  auto wire=encode_transport(field_views(input),space,field_views(reserved));
  alignas(8) unsigned char decoded[32]{};fail_at=0;fail_init=false;
  decode_tracked_transport_result(decoded,field_views(wire),space,initialize,api);
  {
   NativeResult owned(decoded,api);
   if(space==PacketSpace::private_data)consume_native_private_cache(reinterpret_cast<std::uintptr_t>(module_base),source.bytes,decoded);
   else consume_native_search_cache(reinterpret_cast<std::uintptr_t>(module_base),source.bytes+offset,decoded);
  }
  auto contents=[&](const Lobby& x){
   std::unordered_map<std::string,std::string> actual;
   auto head=reinterpret_cast<const unsigned char*>(word(x.bytes+offset,4));auto node=*reinterpret_cast<const unsigned char*const*>(head);
   for(unsigned n=0;node!=head;node=*reinterpret_cast<const unsigned char*const*>(node)){
    check(++n<=30,"cached node bound");actual.emplace(read_string(node+8),read_string(node+32));
   }
   return actual;
  };
  const std::unordered_map<std::string,std::string> expected{{"desc",payload}};
  check(native_cache_protocol_marked(source.bytes+offset),"received cache retains decoder metadata");
  check(contents(source)==expected,"decoded map copied into persistent cache after temporary destruction");
  reinterpret_cast<void*(__thiscall*)(void*,const void*)>(module_base+0xce70)(copy.bytes,source.bytes);copy.alive=true;
  check(native_cache_protocol_marked(copy.bytes+offset),"lobby copy inherits decoder metadata");
  check(contents(copy)==expected,"native lobby copy preserves payload");
  {
   NativeResult borrowed(source.bytes+offset,api);borrowed.set("desc","changed");borrowed.release_to_native();
  }
  check(contents(copy)==expected,"copied cache independent of original mutation");
  reinterpret_cast<void*(__thiscall*)(void*,void*)>(module_base+0xc5e0)(target.bytes,copy.bytes);
  check(native_cache_protocol_marked(target.bytes+offset)&&!native_cache_protocol_marked(copy.bytes+offset),"move transfers decoder metadata");
  check(contents(target)==expected&&contents(copy).empty(),"native move transfers cache and empties source");
  reinterpret_cast<void*(__thiscall*)(void*,void*)>(module_base+0xc3b0)(target.bytes,nullptr);
  check(!native_cache_protocol_marked(target.bytes+offset),"reset removes decoder metadata");
  check(contents(target).empty()&&word(target.bytes+0xd4,8)==0&&word(target.bytes+0xf4,8)==0,"global empty assignment clears both caches");
  ++cacheCases;
 }
 check(native_cache_protocol_count()==0,"no metadata after lobby lifetimes");
 unsigned publicationCases=0;
 for(auto space:{PacketSpace::private_data,PacketSpace::search_data})for(unsigned mode:{0u,1u,2u}){
  OwnedFields reserved;if(space==PacketSpace::search_data)for(auto key:reserved_search_keys)reserved.emplace_back(key,"");
  OwnedFields input{{"desc","value;EOP"}};auto wire=encode_transport(field_views(input),space,field_views(reserved));
  alignas(8) unsigned char output[32]{};calls=maps_destroyed=pairs_destroyed=init_calls=0;fail_at=0;fail_init=false;publishMode=mode;bool caught=false;
  try{
   decode_tracked_transport_result(output,field_views(wire),space,initialize,api,publish);
   check(native_cache_protocol_marked(output),"completed result tagged before ownership transfer");destroy_map(output);
  }catch(const std::bad_alloc&){caught=true;}
  check(caught==(mode!=0)&&maps_destroyed==1,"publication failure destroys native result once");
  check(native_cache_protocol_count()==0,"publication failure leaves no stale marker");++publicationCases;
 }
 std::cout<<"PASS "<<publicationCases<<" decoder publication ownership cases, including failure before and after metadata insertion.\n";
 std::cout<<"PASS "<<cacheCases<<" original cache copy/move/reset cases; BMP and supplementary UTF8 remain narrow bytes, no DTO conversion claimed.\n";
 std::cout<<"PASS "<<cases<<" marked transport to original native map cases; metadata exclusion, reserved omission, payload precedence, UTF8 content, boundary exceptions and malformed-input isolation. No SDK/game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
