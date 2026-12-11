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
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 base=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(base,"load");
 rf::HookManager hooks(base,id.image_size);hooks.install("protocol",codec::cache_protocol_hooks_at(reinterpret_cast<std::uintptr_t>(base)));auto dtoHooks=codec::dto_unicode_hooks_at(reinterpret_cast<std::uintptr_t>(base));
 unsigned cases=0,pipelineCases=0;
 for(unsigned phase=0;phase<3;++phase){if(phase==1)hooks.install("dto",dtoHooks);if(phase==2)hooks.remove("dto");
 for(unsigned field=0;field<5;++field)for(bool marked:{false,true})for(bool oppositeMarked:{false,true})for(unsigned encoding=0;encoding<3;++encoding){
  const bool supplementary=encoding==1,malformed=encoding==2;
  {
   Lobby lobby;
   const char* reserved[]={"1","0","0","Game","Public","","host","","0","Lobby"};
   for(unsigned i=0;i<10;++i)put(lobby.bytes+0xf4,codec::reserved_search_keys[i],reserved[i]);
   std::string value=malformed?"\xff":supplementary?"text;EOP:\xf0\x9f\x98\x80":"text;EOP:\xc3\xa4";
   const std::wstring expected=supplementary?((phase==1&&marked)?L"text;EOP:\xd83d\xde00":L"text;EOP:\uf600"):L"text;EOP:\u00e4";
   const unsigned offset=field<2?0xd4:0xf4;
   std::wstring expectedKey=L"desc",expectedValue=expected;
   if(field==4){put(lobby.bytes+offset,"string_key10",value);expectedKey=L"name";}
   else if(field==1||field==3){put(lobby.bytes+offset,value,"value");expectedKey=expected;expectedValue=L"value";}
   else put(lobby.bytes+offset,"desc",value);
   if(marked&&!malformed){
    const auto space=offset==0xd4?codec::PacketSpace::private_data:codec::PacketSpace::search_data;
    codec::OwnedFields payload,search;
    if(field!=4)payload.emplace_back((field==1||field==3)?value:"desc",(field==1||field==3)?"value":value);
    if(space==codec::PacketSpace::search_data)for(unsigned i=0;i<10;++i)search.emplace_back(codec::reserved_search_keys[i],field==4&&i==9?value:reserved[i]);
    auto wire=codec::encode_transport(codec::field_views(payload),space,codec::field_views(search));
    // Property enumeration order is not part of the transport contract.
    std::reverse(wire.begin(),wire.end());
    check(codec::select_protocol(codec::field_views(wire),space,true)==codec::Protocol::version1,"explicit protocol selection");
    alignas(8) byte decoded[32]{};
    codec::decode_tracked_transport_result(decoded,codec::field_views(wire),space,initialize,api);
    {
     codec::NativeResult owned(decoded,api);
     if(space==codec::PacketSpace::private_data)codec::consume_native_private_cache(reinterpret_cast<std::uintptr_t>(base),lobby.bytes,decoded);
     else codec::consume_native_search_cache(reinterpret_cast<std::uintptr_t>(base),lobby.bytes+offset,decoded);
     check(!codec::native_cache_protocol_marked(decoded),"consumed temporary loses protocol identity");
    }
    check(codec::native_cache_protocol_marked(lobby.bytes+offset),"decoder protocol follows received cache");++pipelineCases;
   }else if(marked){
    // Deliberately corrupt an already tagged cache; malformed wire never reaches this state.
    codec::mark_native_cache_protocol(lobby.bytes+offset);
   }
   if(oppositeMarked)codec::mark_native_cache_protocol(lobby.bytes+(offset==0xd4?0xf4:0xd4));
   bool caught=false;
   try{
    auto dto=reinterpret_cast<void*(__thiscall*)(void*)>(base+0x4050)(lobby.bytes);
    auto output=attributes(dto);
    if(!output.contains(expectedKey)||output.at(expectedKey)!=expectedValue){
     std::cout<<"DTO mismatch phase="<<phase<<" field="<<field<<" attributes="<<output.size()<<"\n";
     for(const auto& item:output){std::cout<<"key:";for(auto c:item.first)std::cout<<std::hex<<unsigned(c)<<',';std::cout<<" value:";for(auto c:item.second)std::cout<<std::hex<<unsigned(c)<<',';std::cout<<std::dec<<'\n';}
    }
    check(output.contains(expectedKey)&&output.at(expectedKey)==expectedValue,"full original DTO payload");
    check(lobby.bytes[0xd0]==0,"successful DTO clears dirty flag");
   }catch(const std::range_error&){caught=true;}
   check(caught==malformed,"legacy truncation, marked Unicode correction, malformed rejection");
   if(caught)check(lobby.bytes[0xd0]!=0,"failed original conversion remains dirty");
   std::cout<<"PASS phase="<<phase<<" field="<<field<<" marked="<<marked<<" opposite-marked="<<oppositeMarked<<" encoding="<<encoding<<" threw="<<caught<<'\n';
  }
  check(codec::native_cache_protocol_count()==0,"no metadata after DTO fixture");++cases;
 }
 }
 std::cout<<"PASS "<<pipelineCases<<" encode/decode/native-cache/full-DTO compositions with reversed property enumeration\n";
 std::cout<<"PASS "<<cases<<" full native DTO cases; five sites, legacy controls, installation/removal, no game/network\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
