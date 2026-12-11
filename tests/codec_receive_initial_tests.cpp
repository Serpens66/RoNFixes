#include <windows.h>
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
#include "fixes/multiplayer_text_codec/dto_unicode_hooks.hpp"
#include "fixes/multiplayer_text_codec/native_result.hpp"
#include "fixes/multiplayer_text_codec/search_packets.hpp"
#include "fixes/multiplayer_text_codec/tracked_transport_result.hpp"
#include "fixes/multiplayer_text_codec/native_cache_consume.hpp"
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
struct Import {void** slot;void* old;Import(unsigned r,void* fn):slot(reinterpret_cast<void**>(base+r)),old(*slot){set(fn);}void set(void* fn){DWORD protection,unused;check(VirtualProtect(slot,4,PAGE_READWRITE,&protection)!=0,"protect import");*slot=fn;check(VirtualProtect(slot,4,protection,&unused)!=0,"restore import protection");}~Import(){set(old);}};

struct Bag {codec::OwnedFields fields;std::vector<const char*> keys;void bind(){keys.clear();for(auto& p:fields)keys.push_back(p.first.c_str());}};
struct Input {Bag search,priv;};
int __stdcall getId(void*,const char** out){*out="joined-lobby";return 0;}
int __stdcall getOwner(void*,const void** out){static const char* owner[]={"owner","title_player_account"};*out=owner;return 0;}
int __stdcall getMembers(void*,unsigned* n,const void** out){*n=0;*out=nullptr;return 0;}
int __stdcall getMax(void*,unsigned* n){*n=8;return 0;}
int __stdcall getConnection(void*,const char** out){*out="connection";return 0;}
int keys(Bag& b,unsigned* n,const char*** out){*n=static_cast<unsigned>(b.keys.size());*out=b.keys.data();return 0;}
int value(Bag& b,const char* key,const char** out){for(auto& p:b.fields)if(p.first==key){*out=p.second.c_str();return 0;}throw std::logic_error("missing fixture key");}
int __stdcall searchKeys(void* h,unsigned* n,const char*** out){return keys(static_cast<Input*>(h)->search,n,out);}
int __stdcall privateKeys(void* h,unsigned* n,const char*** out){return keys(static_cast<Input*>(h)->priv,n,out);}
int __stdcall searchValue(void* h,const char* key,const char** out){return value(static_cast<Input*>(h)->search,key,out);}
int __stdcall privateValue(void* h,const char* key,const char** out){return value(static_cast<Input*>(h)->priv,key,out);}
void populate(Input& in,bool marked,unsigned revision,const std::string& text){
 codec::OwnedFields reserved;const char* v[]={"1","0","8","Game","invite","public","owner","fallback","8","name"};
 for(unsigned i=0;i<10;++i)reserved.emplace_back(codec::reserved_search_keys[i],i==2?std::to_string(revision):i==9?text:v[i]);
 if(marked){codec::OwnedFields fields{{"mod_name",text}};in.search.fields=codec::encode_transport({},codec::PacketSpace::search_data,codec::field_views(reserved));in.priv.fields=codec::encode_transport(codec::field_views(fields),codec::PacketSpace::private_data);}
 else {in.search.fields=reserved;in.search.fields.emplace_back("string_key11","EOP");in.priv.fields={{"1","mod_name:"+text+";"},{"2","EOP"}};}
 for(auto* b:{&in.search,&in.priv}){std::reverse(b->fields.begin(),b->fields.end());b->bind();}
}
int main(int argc,char** argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);check(codec::receiver_supported(id),"identity");
 base=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(base,"load");
 rf::HookManager hooks(base,id.image_size);hooks.install("protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(base)));hooks.install("dto",codec::dto_unicode_hooks_at(reinterpret_cast<std::uintptr_t>(base)));hooks.install("routing",codec::routed_receiver_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 Import a(0x9820c,(void*)getId),b(0x981e0,(void*)getOwner),c(0x98204,(void*)getMembers),d(0x981f8,(void*)getMax),e(0x98208,(void*)getConnection),f(0x981e4,(void*)searchKeys),g(0x981e8,(void*)searchValue),h(0x981ec,(void*)privateKeys),i(0x98200,(void*)privateValue);
 unsigned cases=0;
 for(bool chat:{false,true})for(bool marked:{false,true}){if(chat&&marked)continue;
  alignas(8) byte manager[0x300]{};auto selected=manager+(chat?0x184:0x18),other=manager+(chat?0x18:0x184);
  reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(manager+0x18);reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(manager+0x184);
  Input input;std::string suffix=marked?";EOP:"+codec::utf16_to_utf8(std::u16string{char16_t(0xd83d),char16_t(0xde00)}):"plain";
  std::wstring expected;unsigned expectedRevision=0;
  for(unsigned stage=0;stage<4;++stage){unsigned revision=stage==1?7:stage==3?9:8;const auto text=std::to_string(stage)+suffix;populate(input,marked,revision,text);
   if(marked&&stage==3)for(auto* bag:{&input.search,&input.priv}){
    auto key=bag==&input.search?codec::search_protocol_key:codec::private_protocol_key;
    for(auto& p:bag->fields)if(p.first==key)p.second="unsupported";
    bool rejected=false;try{reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(base+0xbc50)(manager,&input,chat);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected&&codec::native_cache_protocol_count()==2,"rejected candidate releases temporary tags, preserves committed pair");
    auto committed=reinterpret_cast<void*(__thiscall*)(void*)>(base+0x4050)(selected);auto fields=attributes(committed);
    check(word(committed,0x54)==expectedRevision&&fields.at(L"name")==expected&&fields.at(L"mod_name")==expected,"decode rejection preserves previously committed DTO");
    for(auto& p:bag->fields)if(p.first==key)p.second=codec::protocol_version;
   }
   reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(base+0xbc50)(manager,&input,chat);
   if(stage!=1){auto units=codec::utf8_to_utf16(text);expected.assign(units.begin(),units.end());expectedRevision=revision;}
   auto dto=reinterpret_cast<void*(__thiscall*)(void*)>(base+0x4050)(selected);auto fields=attributes(dto);
   check(word(dto,0x54)==expectedRevision,"native revision order retained");check(fields.at(L"name")==expected&&fields.at(L"mod_name")==expected,"initial committed text and stale candidate rejection");
   check(codec::native_cache_protocol_marked(selected+0xd4)==marked&&codec::native_cache_protocol_marked(selected+0xf4)==marked,"both cache heads retain protocol through native moves");
   check(word(other+0xd4,8)==0&&word(other+0xf4,8)==0,"other lobby unchanged");check(codec::native_cache_protocol_count()==(marked?2u:0u),"temporary metadata released");
   std::cout<<"PASS chat="<<chat<<" marked="<<marked<<" stage="<<stage<<'\n';++cases;
  }
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(base+0xbc50)(manager,nullptr,chat);check(codec::native_cache_protocol_count()==0,"null-handle native reset releases protocol");
  reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(manager+0x18);reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(manager+0x184);
 }
 std::cout<<"PASS "<<cases<<" full native initial routing cases; controlled SDK getters, no network\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
