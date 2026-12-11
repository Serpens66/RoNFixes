#include "sender_hooks.hpp"
#include "native_transport_writer.hpp"
#include "cache_protocol_hooks.hpp"
#include <cstring>
namespace rf::multiplayer_text_codec {
namespace {
std::uintptr_t nativeBase,returns[4];
ArrayAllocator allocator;
bool marked(unsigned site,std::uintptr_t frame){
 const bool update=site>=2;
 const auto type=*reinterpret_cast<const unsigned*>(update?frame-0x538:frame+0x48);
 if(type!=3)return false;
 if(!update)return true;
 // Original Update owns this snapshot from34948 until native unwind/return.
 // Use the same snapshot for both writers, not mutable live manager state.
 const auto snapshot=reinterpret_cast<const unsigned char*>(frame-0x400);
 const bool priv=native_cache_protocol_marked(snapshot+0xd4),search=native_cache_protocol_marked(snapshot+0xf4);
 if(priv!=search)throw std::invalid_argument("Inconsistent lobby transport protocol");
 return priv;
}
Properties* publicWrite(Properties* output,const std::uintptr_t* a,unsigned site,std::uintptr_t frame){
 auto map=reinterpret_cast<const void*>(a[0]);
 auto text5=reinterpret_cast<const void*>(a[5]),text6=reinterpret_cast<const void*>(a[6]),text7=reinterpret_cast<const void*>(a[7]),text8=reinterpret_cast<const void*>(a[8]);
 if(!marked(site,frame))return reinterpret_cast<Properties*(__thiscall*)(Properties*,const void*,int,int,int,int,const void*,const void*,const void*,const void*,int)>(nativeBase+0x2e430)(output,map,a[1],a[2],a[3],a[4],text5,text6,text7,text8,a[9]);
 return write_native_transport_public_arguments(output,map,a[1],a[2],a[3],a[4],text5,text6,text7,text8,a[9],site>=2?TransportOperation::update:TransportOperation::create,allocator);
}
Properties* privateWrite(Properties* output,const std::uintptr_t* a,unsigned site,std::uintptr_t frame){
 auto map=reinterpret_cast<const void*>(a[0]);
 if(!marked(site,frame))return reinterpret_cast<Properties*(__thiscall*)(Properties*,const void*)>(nativeBase+0x2f780)(output,map);
 return write_native_transport(output,map,PacketSpace::private_data,site>=2?TransportOperation::update:TransportOperation::create,{},allocator);
}
__declspec(naked)void publicBridge(){__asm {
 push ebp
 push eax
 lea edx,[esp+12]
 push edx
 push ecx
 call publicWrite
 add esp,16
 ret 40
}}
__declspec(naked)void privateBridge(){__asm {
 push ebp
 push eax
 lea edx,[esp+12]
 push edx
 push ecx
 call privateWrite
 add esp,16
 ret 4
}}
__declspec(naked)void createPublic(){__asm {
 mov eax,0
 push dword ptr[returns]
 jmp publicBridge
}}
__declspec(naked)void createPrivate(){__asm {
 mov eax,1
 push dword ptr[returns+4]
 jmp privateBridge
}}
__declspec(naked)void updatePublic(){__asm {
 mov eax,2
 push dword ptr[returns+8]
 jmp publicBridge
}}
__declspec(naked)void updatePrivate(){__asm {
 mov eax,3
 push dword ptr[returns+12]
 jmp privateBridge
}}
}
std::vector<HookRequest> sender_hooks_at(std::uintptr_t base){
 if(!base||(nativeBase&&nativeBase!=base))throw std::logic_error("Invalid sender preparation");
 const unsigned rvas[]{0x32474,0x32610,0x350a0,0x35212};
 const unsigned targets[]{0x2e430,0x2f780,0x2e430,0x2f780};
 void* entries[]{reinterpret_cast<void*>(createPublic),reinterpret_cast<void*>(createPrivate),reinterpret_cast<void*>(updatePublic),reinterpret_cast<void*>(updatePrivate)};
 std::vector<HookRequest> hooks;
 for(unsigned i=0;i<4;++i){std::vector<std::uint8_t> bytes{0xe8,0,0,0,0};auto relative=targets[i]-rvas[i]-5;std::memcpy(bytes.data()+1,&relative,4);
  if(std::memcmp(reinterpret_cast<const void*>(base+rvas[i]),bytes.data(),5))throw std::runtime_error("Sender call contract differs");
  hooks.push_back({"transport_sender_"+std::to_string(i),rvas[i],bytes,HookKind::inline_hook,entries[i]});
 }
 nativeBase=base;for(unsigned i=0;i<4;++i)returns[i]=base+rvas[i]+5;
 allocator={reinterpret_cast<void*(__cdecl*)(std::size_t)>(base+0x868f6),reinterpret_cast<void(__cdecl*)(void*)>(base+0x86811)};
 return hooks;
}
}
