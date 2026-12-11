#include <windows.h>
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
#include "fixes/multiplayer_text_codec/dto_unicode_hooks.hpp"
#include "fixes/multiplayer_text_codec/native_result.hpp"
#include "fixes/multiplayer_text_codec/search_packets.hpp"
#include "fixes/multiplayer_text_codec/tracked_transport_result.hpp"
#include "fixes/multiplayer_text_codec/native_cache_consume.hpp"
#include "fixes/multiplayer_search_recovery/module.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <unordered_map>
using byte=unsigned char;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
byte* base;
void destroyMap(void* p){reinterpret_cast<void(__thiscall*)(void*)>(base+0x6290)(p);}
void destroyPair(void* p){reinterpret_cast<void(__thiscall*)(void*)>(base+0x9510)(p);}
void assign(void* p,const char* s,unsigned n){reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(base+0x2770)(p,s,n);}
void* index(void* p,const void* k){return reinterpret_cast<void*(__thiscall*)(void*,const void*)>(base+0x6dd0)(p,k);}
void initialize(void* output){float load=0;reinterpret_cast<void*(__thiscall*)(void*,const float*,const void*)>(base+0x7a30)(output,&load,nullptr);}
namespace codec=rf::multiplayer_text_codec;
codec::ResultApi api{destroyMap,destroyPair,assign,index};
void put(void* map,std::string_view key,std::string_view value){
 codec::NativeResult borrowed(map,api);try{borrowed.set(key,value);}catch(...){borrowed.release_to_native();throw;}borrowed.release_to_native();
}
unsigned word(const void* p,unsigned o){return *reinterpret_cast<const unsigned*>(static_cast<const byte*>(p)+o);}
std::wstring wide(const void* p){auto n=word(p,16);check(n<4096,"wide bound");auto data=word(p,20)<8?static_cast<const wchar_t*>(p):*static_cast<const wchar_t*const*>(p);return {data,n};}
auto attributes(const void* dto){
 std::unordered_map<std::wstring,std::wstring> out;auto map=static_cast<const byte*>(dto)+0x68;
 auto head=reinterpret_cast<const byte*>(word(map,4)),node=*reinterpret_cast<const byte*const*>(head);
 for(unsigned n=0;node!=head;node=*reinterpret_cast<const byte*const*>(node)){check(++n<100,"attribute bound");out.emplace(wide(node+8),wide(node+32));}
 return out;
}
struct Lobby {alignas(8) byte bytes[0x16c]{};Lobby(){reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(bytes);}~Lobby(){reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(bytes);}};
#include "fixes/multiplayer_text_codec/receive_routing.hpp"
struct Search {const char* id;const char* connection;void* owner;unsigned max,count,property_count;const char** keys;const char** values;unsigned friend_count;void* friends;unsigned lock;};
struct Properties{char** keys;char** values;unsigned count;};

namespace {
struct NativeErrorString { unsigned words[6]; };
unsigned error_calls, success_calls;
void __fastcall search_error(void*, void*, const NativeErrorString* error) {
    check(error->words[4] != 0, "native consumer provided an error message");
    ++error_calls;
}
void __fastcall search_success(void*, void*, const void*) { ++success_calls; }

void exercise_transport_limit(byte* service, byte* manager, Search valid,
                              const std::vector<const char*>& keys,
                              const std::vector<const char*>& values) {
    using Update = void(__thiscall*)(void*, const Search*, unsigned, bool);
    using Complete = void(__thiscall*)(void*, void**, long*);
    auto update = reinterpret_cast<Update>(base + 0xe1d0);
    auto complete = reinterpret_cast<Complete>(base + 0x38680);

    update(manager, &valid, 1, false);
    std::array<byte, 12> previous{};
    std::memcpy(previous.data(), manager, previous.size());

    auto replacement = values;
    const auto name = std::find_if(keys.begin(), keys.end(), [](const char* key) {
        return std::string_view(key) == "string_key10";
    });
    check(name != keys.end(), "marked bag contains native reserved name");
    const auto index = static_cast<std::size_t>(name - keys.begin());
    const std::string oversized_name(codec::value_limit(codec::PacketSpace::search_data) + 1, 'x');
    replacement[index] = oversized_name.c_str();
    Search input[]{valid, valid};
    input[1].id = "oversized-result";
    input[1].values = replacement.data();

    alignas(4) byte consumer[0x78]{};
    *reinterpret_cast<void**>(consumer) = base + 0x9b2a0;
    *reinterpret_cast<void**>(consumer + 8) = service;
    void* error_table[]{nullptr, nullptr, reinterpret_cast<void*>(search_error)};
    void** error_object = error_table;
    *reinterpret_cast<void**>(consumer + 0x5c) = &error_object;
    void* success_table[]{nullptr, nullptr, reinterpret_cast<void*>(search_success)};
    void** success_object = success_table;
    *reinterpret_cast<void**>(consumer + 0x34) = &success_object;

    unsigned closure[16]{}, event[8]{};
    closure[2] = reinterpret_cast<unsigned>(service + 0x2c8);
    closure[13] = reinterpret_cast<unsigned>(consumer);
    closure[14] = 3;
    event[5] = 2;
    event[6] = reinterpret_cast<unsigned>(input);
    void* event_address = event;
    long status = 0;
    error_calls = success_calls = 0;
    complete(closure, &event_address, &status);
    check(error_calls == 1 && success_calls == 0, "over-budget data reports one terminal error");
    check(std::memcmp(previous.data(), manager, previous.size()) == 0, "previous list restored byte-for-byte");
    check(codec::native_cache_protocol_count() == 0, "rejected marked result left no protocol tag");

    replacement[index] = values[index];
    error_calls = success_calls = 0;
    complete(closure, &event_address, &status);
    check(error_calls == 0 && success_calls == 1, "corrected marked data can retry successfully");
    auto first = *reinterpret_cast<byte**>(manager);
    auto last = *reinterpret_cast<byte**>(manager + 4);
    check(last - first == 2 * 0xd0, "retry commits both results");
}
}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(codec::receiver_supported(id),"identity");
 base=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(base,"load");
 rf::HookManager hooks(base,id.image_size);
 hooks.install("protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("dto",codec::dto_unicode_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("routing",codec::routed_receiver_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("search_recovery",rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 unsigned cases=0;
 for(bool chat:{false,true})for(bool marked:{false,true})for(bool supplementary:{false,true})for(unsigned fault=0;fault<(marked?4u:1u);++fault){
  if(chat&&marked)continue; // New transport is game-only; chat remains the native format.
  alignas(8) byte service[0x900]{};
  auto manager = service + 0x350;
  reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(manager+0x18);
  reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(manager+0x184);
  std::wstring text=marked?L"Lobby;EOP:":L"Lobby";if(supplementary){text.push_back(wchar_t(0xd83d));text.push_back(wchar_t(0xde00));}else text.push_back(wchar_t(0xe4));
  const std::u16string units(text.begin(),text.end());auto utf8=codec::utf16_to_utf8(units);
  codec::OwnedFields wire;Properties legacy{};
  std::vector<const char*> keys,values;
  if(marked){
   const char* reserved[]={"1","0","8","Game","invite","public","owner","fallback","8",""};codec::OwnedFields search;
   for(unsigned i=0;i<10;++i)search.emplace_back(codec::reserved_search_keys[i],i==9?utf8:reserved[i]);
   codec::OwnedFields fields{{"mod_name",utf8}};wire=codec::encode_transport(codec::field_views(fields),codec::PacketSpace::search_data,codec::field_views(search));
   std::reverse(wire.begin(),wire.end());
   if(fault==1)for(auto& p:wire)if(p.first==codec::search_protocol_key)p.second="RoNFixes/unsupported";
   if(fault==2)wire.emplace_back(codec::search_protocol_key,codec::protocol_version);
   for(auto& p:wire){keys.push_back(p.first.c_str());values.push_back(p.second.c_str());}
  }else{
   std::unordered_map<std::wstring,std::wstring> fields{{L"name",text},{L"mod_name",text}};
   std::wstring invite=L"invite",visibility=L"public",fallback=L"fallback";std::string owner="owner";
   reinterpret_cast<void*(__thiscall*)(Properties*,const void*,int,int,int,int,const void*,const void*,const void*,const void*,int)>(base+0x2e430)(&legacy,&fields,1,0,8,chat?2:3,&invite,&visibility,&owner,&fallback,8);
   for(unsigned i=0;i<legacy.count;++i){keys.push_back(legacy.keys[i]);values.push_back(legacy.values[i]);}
  }
  if(fault==3)values.back()=nullptr;
  const auto before=wire;
  const char* entity[]={"owner","title_player_account"};Search input{"new-lobby","connection",const_cast<char**>(entity),8,0,static_cast<unsigned>(keys.size()),keys.data(),values.data(),0,nullptr,0};
  bool rejected=false;
  try{reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(base+0xe1d0)(manager,&input,1,chat);}
  catch(const std::invalid_argument&){rejected=true;}
  check(rejected==(fault!=0),"marked invalid input rejected by native caller composition");
  auto selected=manager+(chat?12:0);auto first=*reinterpret_cast<byte**>(selected);auto last=*reinterpret_cast<byte**>(selected+4);
  if(!fault){check(last-first==0xd0,"one result in selected native list");auto result=attributes(first);
  check(result.at(L"name")==text&&result.at(L"mod_name")==text,"native search preserves text through routed decoder and DTO");}
  else check(first==last,"rejected result not published");
  check(word(manager+(chat?0:12),0)==0,"unselected list remains empty");
  check(wire==before,"borrowed wire unchanged");
  if(marked && fault==0)exercise_transport_limit(service,manager,input,keys,values);
  check(codec::native_cache_protocol_count()==0,"temporary search cache tag released before return");
  reinterpret_cast<void(__thiscall*)(void*)>(base+0x109b0)(manager);reinterpret_cast<void(__thiscall*)(void*)>(base+0x109b0)(manager+12);
  reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(manager+0x18);reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(manager+0x184);
  if(!marked)reinterpret_cast<void(__thiscall*)(void*)>(base+0x2ff90)(&legacy);
  std::cout<<"PASS chat="<<chat<<" marked="<<marked<<" supplementary="<<supplementary<<" fault="<<fault<<'\n';++cases;
 }
 std::cout<<"PASS "<<cases<<" full native search routing cases plus two installed recovery cases; no SDK/network\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
