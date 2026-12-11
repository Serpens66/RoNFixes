#include "receive_routing.hpp"
#include "tracked_transport_result.hpp"
#include <cstring>
namespace rf::multiplayer_text_codec {
namespace {
std::uintptr_t nativeBase,legacyDecoder,searchReturn,consumeReturn,moveMap;
void* originalEvent;
struct EventScope {
 void* manager;EventScope* previous;inline static thread_local EventScope* current;
 explicit EventScope(void* p):manager(p),previous(current){current=this;}
 ~EventScope(){current=previous;}
};
void* __fastcall event(void* self,void*,void* change){
 EventScope scope(self);return reinterpret_cast<void*(__thiscall*)(void*,void*)>(originalEvent)(self,change);
}
void destroyMap(void* p){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0x6290)(p);}
void destroyPair(void* p){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0x9510)(p);}
void assign(void* p,const char* s,unsigned n){reinterpret_cast<void*(__thiscall*)(void*,const char*,unsigned)>(nativeBase+0x2770)(p,s,n);}
void* index(void* p,const void* k){return reinterpret_cast<void*(__thiscall*)(void*,const void*)>(nativeBase+0x6dd0)(p,k);}
void initialize(void* p){float load=0;reinterpret_cast<void*(__thiscall*)(void*,const float*,const void*)>(nativeBase+0x7a30)(p,&load,nullptr);}
__declspec(naked)void* legacy(void*,const char**,const char**,unsigned){__asm {
 push ebp
 mov ebp,esp
 push dword ptr[ebp+20]
 push dword ptr[ebp+16]
 mov edx,[ebp+12]
 mov ecx,[ebp+8]
 call dword ptr[legacyDecoder]
 add esp,8
 pop ebp
 ret
}}
void* decode(void* output,const char** keys,const char** values,unsigned count,PacketSpace space,bool game){
 // Preserve all native chat/legacy behavior before interpreting any payload.
 if(!game)return legacy(output,keys,values,count);
 bool marker=false;const auto expected=protocol_key(space);
 for(unsigned i=0;i<count;++i)if(keys[i]&&std::string_view(keys[i])==expected){marker=true;break;}
 if(!marker)return legacy(output,keys,values,count);
 if(count>30)throw std::length_error("Marked lobby property count");
 std::vector<TextField> properties;properties.reserve(count);
 for(unsigned i=0;i<count;++i){if(!keys[i]||!values[i])throw std::invalid_argument("Null marked lobby property");properties.emplace_back(keys[i],values[i]);}
 if(select_protocol(properties,space,true)!=Protocol::version1)throw std::invalid_argument("Unsupported or malformed lobby protocol");
 return decode_tracked_transport_result(output,properties,space,initialize,{destroyMap,destroyPair,assign,index});
}
void* routed(void* output,const char** keys,const char** values,unsigned count,unsigned site,std::uintptr_t frame,std::uintptr_t arguments){
 bool game;
 if(site<2)game=*reinterpret_cast<const unsigned char*>(arguments+0xc)==0;
 else {
  if(!EventScope::current)throw std::logic_error("Missing native update scope");
  const auto manager=reinterpret_cast<std::uintptr_t>(EventScope::current->manager);
  const auto selected=*reinterpret_cast<const std::uintptr_t*>(frame-0x9c);
  if(selected==manager+0x18)game=true;
  else if(selected==manager+0x184)game=false;
  else throw std::logic_error("Unknown selected native lobby");
 }
 return decode(output,keys,values,count,(site==0||site==3)?PacketSpace::search_data:PacketSpace::private_data,game);
}
void* __cdecl search(void* output,const char** keys,const char** values,unsigned count,unsigned chat){
 return decode(output,keys,values,count,PacketSpace::search_data,chat==0);
}
__declspec(naked)void searchEntry(){__asm {
 push dword ptr[searchReturn]
 movzx eax,byte ptr[ebp+10h]
 push eax
 push dword ptr[esp+12]
 push dword ptr[esp+12]
 push edx
 push ecx
 call search
 add esp,20
 ret
}}
__declspec(naked)void consumeEntry(){__asm {
 push dword ptr[consumeReturn]
 jmp dword ptr[moveMap]
}}
}
std::vector<HookRequest> routed_receiver_hooks_at(std::uintptr_t base){
 if(!base||originalEvent||(nativeBase&&nativeBase!=base))throw std::logic_error("Invalid receiver routing preparation");
 const unsigned char searchCall[]={0xe8,0x7f,0x08,0,0},consumeCall[]={0xe8,0xe3,0x1f,0,0};
 if(std::memcmp(reinterpret_cast<const void*>(base+0xe58c),searchCall,5)||std::memcmp(reinterpret_cast<const void*>(base+0xe6f8),consumeCall,5))throw std::runtime_error("Search routing contract differs");
 auto hooks=receiver_hooks_at(base,true,routed);
 hooks.push_back({"receive_event_scope",0xe910,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(event),&originalEvent});
 hooks.push_back({"receive_search_decode",0xe58c,{searchCall,searchCall+5},HookKind::inline_hook,reinterpret_cast<void*>(searchEntry)});
 hooks.push_back({"receive_search_consume",0xe6f8,{consumeCall,consumeCall+5},HookKind::inline_hook,reinterpret_cast<void*>(consumeEntry)});
 nativeBase=base;legacyDecoder=base+0xee10;searchReturn=base+0xe591;consumeReturn=base+0xe6fd;moveMap=base+0x10660;
 return hooks;
}
}
