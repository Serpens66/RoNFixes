#include "module.hpp"
namespace rf::multiplayer_join_lifetime {
namespace {
std::uintptr_t name_assign,id_assign,delete_player;
std::uintptr_t name_return,id_return,platform_return,entity_return;
void release_unpublished(void* destination,unsigned offset) {
 auto player=static_cast<unsigned char*>(destination)-offset;
 // OnPlayerJoined allocated a one-element array with its count at player-4.
 reinterpret_cast<void*(__thiscall*)(void*,unsigned)>(delete_player)(player,3);
}
void* __fastcall copy_name(void* dest,void*,void* source){
 try{return reinterpret_cast<void*(__thiscall*)(void*,void*)>(name_assign)(dest,source);}
 catch(...){release_unpublished(dest,0x74);throw;}
}
template<unsigned Offset>void* __fastcall copy_id(void* dest,void*,void* source,unsigned pos,unsigned count){
 try{return reinterpret_cast<void*(__thiscall*)(void*,void*,unsigned,unsigned)>(id_assign)(dest,source,pos,count);}
 catch(...){release_unpublished(dest,Offset);throw;}
}
void* __fastcall copy_member(void* d,void* e,void* s,unsigned p,unsigned n){return copy_id<0x2c>(d,e,s,p,n);}
void* __fastcall copy_platform(void* d,void* e,void* s,unsigned p,unsigned n){return copy_id<0x5c>(d,e,s,p,n);}
void* __fastcall copy_entity(void* d,void* e,void* s,unsigned p,unsigned n){return copy_id<0x44>(d,e,s,p,n);}
// Replace CALL sites, preserving their native return addresses and caller EH state.
__declspec(naked)void name_entry(){__asm {push dword ptr [name_return]
 jmp copy_name}}
__declspec(naked)void member_entry(){__asm {push dword ptr [id_return]
 jmp copy_member}}
__declspec(naked)void platform_entry(){__asm {push dword ptr [platform_return]
 jmp copy_platform}}
__declspec(naked)void entity_entry(){__asm {push dword ptr [entity_return]
 jmp copy_entity}}
}
bool supported(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"&&i.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7"&&i.age==1;}
std::vector<HookRequest> hooks_at(std::uintptr_t b){
 name_assign=b+0x9060;id_assign=b+0x1d610;delete_player=b+0x194a0;
 name_return=b+0x18fce;id_return=b+0x18fe2;platform_return=b+0x18ff9;entity_return=b+0x19010;
 return {
 {"unpublished_name_copy",0x18fc9,{0xe8,0x92,0x00,0xff,0xff},HookKind::inline_hook,reinterpret_cast<void*>(name_entry)},
 {"unpublished_member_copy",0x18fdd,{0xe8,0x2e,0x46,0x00,0x00},HookKind::inline_hook,reinterpret_cast<void*>(member_entry)},
 {"unpublished_platform_copy",0x18ff4,{0xe8,0x17,0x46,0x00,0x00},HookKind::inline_hook,reinterpret_cast<void*>(platform_entry)},
 {"unpublished_entity_copy",0x1900b,{0xe8,0x00,0x46,0x00,0x00},HookKind::inline_hook,reinterpret_cast<void*>(entity_entry)}};
}
}
