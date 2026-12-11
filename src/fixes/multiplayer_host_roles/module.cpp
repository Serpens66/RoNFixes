#include "module.hpp"
#include <cstring>
namespace rf::multiplayer_host_roles {
namespace {
template<class T>T read(const void* p,unsigned off) noexcept {
 T value;std::memcpy(&value,static_cast<const unsigned char*>(p)+off,sizeof value);return value;
}
void role_bit(void* p,unsigned off,unsigned bit) noexcept {
 auto value=(read<unsigned>(p,off)&~1u)|bit;
 std::memcpy(static_cast<unsigned char*>(p)+off,&value,sizeof value);
}
void normalize(void* sys) noexcept {
 const auto count=read<unsigned>(sys,4);if(count>8)return;
 const auto host=read<void*>(sys,0x2c),local=read<void*>(sys,0x28);
 bool host_found=false,local_found=false;
 for(unsigned i=0;i<count;++i){auto player=read<void*>(sys,8+i*4);host_found|=player==host;local_found|=player==local;}
 if(host&&!host_found)return;
 for(unsigned i=0;i<count;++i){auto player=read<void*>(sys,8+i*4);if(player)role_bit(player,0x20,unsigned(player==host));}
 // Hosting can precede local native player creation. Finalize it when identity exists.
 if(local&&local_found)role_bit(sys,0x58,unsigned(host==local));
}
void owner_from_ebx(safetyhook::Context& c){normalize(reinterpret_cast<void*>(c.ebx));}
void owner_from_edi(safetyhook::Context& c){normalize(reinterpret_cast<void*>(c.edi));}
void local_assigned(safetyhook::Context& c){
 auto sys=reinterpret_cast<void*>(c.ebx),player=reinterpret_cast<void*>(c.edi);
 if(player&&read<void*>(sys,0x28)==player)role_bit(sys,0x58,read<unsigned>(player,0x20)&1u);
}
std::uintptr_t assignment{},host_updated{},publication_continuation{};
std::uintptr_t staging_join_return{};
const void* text(const void* id) noexcept {return read<unsigned>(id,20)<8?id:read<const void*>(id,0);}
bool equal_id(const void* a,const void* b) noexcept {
 const auto n=read<unsigned>(a,16);
 return n==read<unsigned>(b,16)&&(!n||std::memcmp(text(a),text(b),static_cast<std::size_t>(n)*2)==0);
}
void reject_staging_self_owner(safetyhook::Context& context) {
 const auto* frame=reinterpret_cast<const void*>(context.ebp);
 if(read<std::uintptr_t>(frame,4)!=staging_join_return)return;
 const auto* joined=reinterpret_cast<const unsigned char*>(context.ecx);
 // A staging guest can inherit the service lobby while still connecting.
 // Use the native failed-join path before NetSys creates a host player.
 if(read<unsigned>(joined,0x10)!=0 && equal_id(joined,joined+0x78))
  context.edx&=~0xffu;
}
void* __fastcall publish_owner(void* dest,void*,void* source){
 auto sys=static_cast<unsigned char*>(dest)-0xd0;
 auto owner=static_cast<unsigned char*>(source)+0x18;
 // Same order as native remote publication: notify before replacing the DTO.
 if(!equal_id(sys+0xe8,owner))reinterpret_cast<void(__thiscall*)(void*,void*)>(host_updated)(sys,owner);
 return reinterpret_cast<void*(__thiscall*)(void*,void*)>(assignment)(dest,source);
}
// Re-create the replaced CALL's return address so native caller EH remains the caller.
__declspec(naked)void publication_entry(){__asm {
 push dword ptr [publication_continuation]
 jmp publish_owner
}}
}
bool supported_net(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"&&i.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7"&&i.age==1;}
bool supported_rise(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079"&&i.guid=="51d4f219-61c6-4f84-9d5b-c3361b0d291f"&&i.age==1;}
std::vector<HookRequest> net_hooks_at(std::uintptr_t base){
 std::vector<unsigned char> load_free{0x8b,0x1d,0,0,0,0};auto address=static_cast<std::uint32_t>(base+0x6f210);std::memcpy(load_free.data()+2,&address,4);
 return {
 {"host_update_roles",0x19665,{0x8b,0x43,0x2c,0x85,0xc0},HookKind::mid_hook,reinterpret_cast<void*>(owner_from_ebx)},
 {"host_packet_roles",0x198bc,load_free,HookKind::mid_hook,reinterpret_cast<void*>(owner_from_edi)},
 {"joined_owner_roles",0x19103,{0x8b,0x8b,0xcc,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(owner_from_ebx)},
 {"joined_local_role",0x19228,{0x8b,0x01,0xff,0x90,0xd8,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(local_assigned)}};
}
std::vector<HookRequest> rise_hooks_at(std::uintptr_t rise,std::uintptr_t net){
 assignment=rise+0x4b5b0;host_updated=net+0x19540;publication_continuation=rise+0x4ac68;
 return {{"local_publication_owner",0x4ac63,{0xe8,0x48,0x09,0,0},HookKind::inline_hook,reinterpret_cast<void*>(publication_entry)}};
}
std::vector<HookRequest> staging_join_hooks_at(std::uintptr_t rise){
 staging_join_return=rise+0xbaee6;
 return {{"reject_staging_join_as_owner",0x55f454,{0xe8,0x27,0x33,0,0},
          HookKind::mid_hook,reinterpret_cast<void*>(reject_staging_self_owner)}};
}
}
