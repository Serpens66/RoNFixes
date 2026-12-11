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

#include <functional>
std::function<void()> onKeys;
struct Input {const char* id;codec::OwnedFields fields;std::vector<const char*> keys;};
int __stdcall getId(void* h,const char** out){*out=static_cast<Input*>(h)->id;return 0;}
int __stdcall getKeys(void* h,unsigned* n,const char*** out){if(onKeys){auto callback=std::move(onKeys);onKeys=nullptr;callback();}auto& in=*static_cast<Input*>(h);*n=static_cast<unsigned>(in.keys.size());*out=in.keys.data();return 0;}
int __stdcall getValue(void* h,const char* key,const char** out){for(auto& p:static_cast<Input*>(h)->fields)if(p.first==key){*out=p.second.c_str();return 0;}throw std::logic_error("missing fixture key");}
struct Import {void** slot;void* old;Import(unsigned r,void* fn):slot(reinterpret_cast<void**>(base+r)),old(*slot){set(fn);}void set(void* fn){DWORD protection,unused;check(VirtualProtect(slot,4,PAGE_READWRITE,&protection)!=0,"protect import");*slot=fn;check(VirtualProtect(slot,4,protection,&unused)!=0,"restore import protection");}~Import(){set(old);}};
#include "codec_receive_roster_fixture.hpp"

int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);check(codec::receiver_supported(id),"identity");
 base=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(base,"load");
 rf::HookManager hooks(base,id.image_size);
 hooks.install("protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("dto",codec::dto_unicode_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 hooks.install("routing",codec::routed_receiver_hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 Import i0(0x9820c,reinterpret_cast<void*>(getId)),i1(0x981ec,reinterpret_cast<void*>(getKeys)),i2(0x981e4,reinterpret_cast<void*>(getKeys)),i3(0x98200,reinterpret_cast<void*>(getValue)),i4(0x981e8,reinterpret_cast<void*>(getValue));
 unsigned cases=0;
 for(unsigned selection=0;selection<3;++selection)for(bool search:{false,true})for(bool marked:{false,true}){
  const bool chat=selection==1;if(chat&&marked)continue;
  alignas(8) byte manager[0x300]{};
  auto game=manager+0x18,room=manager+0x184,selected=chat?room:game,other=chat?game:room;
  reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(game);reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(room);
  assign(game+0x11c,"game",4);assign(room+0x11c,selection==2?"game":"chat",4);
  std::string text=marked?"value;EOP:":"value";if(marked){text+=codec::utf16_to_utf8(std::u16string{char16_t(0xd83d),char16_t(0xde00)});}
  Input input{chat?"chat":"game"};auto space=search?codec::PacketSpace::search_data:codec::PacketSpace::private_data;
  if(marked){codec::OwnedFields payload{{"mod_name",text}},reserved;
   if(search){const char* v[]={"1","0","8","Game","invite","public","owner","fallback","8","name"};for(unsigned i=0;i<10;++i)reserved.emplace_back(codec::reserved_search_keys[i],v[i]);}
   input.fields=codec::encode_transport(codec::field_views(payload),space,codec::field_views(reserved));
  }else input.fields={{search?"string_key11":"1","mod_name:value;"}};
  std::reverse(input.fields.begin(),input.fields.end());for(auto& p:input.fields)input.keys.push_back(p.first.c_str());
  alignas(8) byte event[0x24]{};*reinterpret_cast<void**>(event+4)=&input;*reinterpret_cast<unsigned*>(event+(search?0xc:0x14))=1;
  const auto offset=search?0xf4:0xd4;
  // Fail before publication, then reuse the same manager for a valid update.
  if(marked){for(auto& p:input.fields)if(p.first==codec::protocol_key(space))p.second="unsupported";
   bool rejected=false;try{reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xe910)(manager,event);}catch(const std::invalid_argument&){rejected=true;}
   check(rejected&&word(selected+offset,8)==0&&codec::native_cache_protocol_count()==0,"rejection preserves empty cache and releases temporary metadata");
   for(auto& p:input.fields)if(p.first==codec::protocol_key(space))p.second=codec::protocol_version;
  }
  if(marked)onKeys=[&]{
   // Re-enter with another manager and reject there; outer TLS scope must resume.
   alignas(8) byte nested[0x300]{};
   reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(nested+0x18);reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830)(nested+0x184);
   assign(nested+0x134,"game",4);assign(nested+0x2a0,"chat",4);
   for(auto& p:input.fields)if(p.first==codec::protocol_key(space))p.second="unsupported";
   bool rejected=false;try{reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xe910)(nested,event);}catch(const std::invalid_argument&){rejected=true;}
   check(rejected,"nested rejection observed");
   for(auto& p:input.fields)if(p.first==codec::protocol_key(space))p.second=codec::protocol_version;
   reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(nested+0x18);reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(nested+0x184);
   check(codec::native_cache_protocol_count()==0,"nested rejection metadata removed");
  };
  auto result=reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0xe910)(manager,event);check(result==selected,"original selected lobby return preserved");
  check(codec::native_cache_protocol_marked(selected+offset)==marked,"selected cache protocol");check(word(other+offset,8)==0,"other lobby untouched");
  const auto units=codec::utf8_to_utf16(text);auto dto=reinterpret_cast<void*(__thiscall*)(void*)>(base+0x4050)(selected);check(attributes(dto).at(L"mod_name")==std::wstring(units.begin(),units.end()),"updated DTO text");
  reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(game);reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20)(room);
  check(codec::native_cache_protocol_count()==0,"event metadata fully released");
  std::cout<<"PASS selection="<<selection<<" search="<<search<<" marked="<<marked<<'\n';++cases;
 }
 for(bool pending:{false,true})combinedMemberSettings(false,pending);
 hooks.install("member-batch",rf::multiplayer_member_batch::hooks_at(reinterpret_cast<std::uintptr_t>(base)));
 for(bool pending:{false,true})combinedMemberSettings(true,pending);
 check(codec::native_cache_protocol_count()==0,"combined update metadata fully released");
 std::cout<<"PASS "<<cases<<" full native event routing cases and 28 combined member/settings cases; SDK getters replaced, no network\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
