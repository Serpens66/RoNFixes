#include "module.hpp"
namespace rf::multiplayer_callback_lifetime {
namespace {
std::uintptr_t variant_destroy,context_delete,first_return,second_return;
__declspec(naked) void destroy_variant(void*){__asm {
 push ebp
 mov ebp,esp
 mov eax,[ebp+8]
 push eax
 movsx ecx,byte ptr[eax+28h]
 inc ecx
 call dword ptr[variant_destroy]
 add esp,4
 pop ebp
 ret
}}
void __fastcall invoke(void* callback,void* context,void* event,void* result){
 auto table=*reinterpret_cast<void***>(callback);
 try {reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(table[2])(callback,event,result);}
 catch(...) {
  // popCallback already transferred ownership; native caller only deletes on normal return.
  destroy_variant(context);
  reinterpret_cast<void(__cdecl*)(void*,unsigned)>(context_delete)(context,0x38);
  throw;
 }
}
// Recreate both argument pushes and retain the original caller's continuation/EH state.
__declspec(naked) void first_entry(){__asm {
 push edx
 lea edx,[ebp-34h]
 push edx
 mov edx,[ebp-38h]
 push dword ptr[first_return]
 jmp invoke
}}
__declspec(naked) void second_entry(){__asm {
 push edx
 lea edx,[ebp-30h]
 push edx
 mov edx,esi
 push dword ptr[second_return]
 jmp invoke
}}
}
bool supported(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> hooks_at(std::uintptr_t b){
 variant_destroy=b+0x26510;context_delete=b+0x864c6;first_return=b+0x31d2c;second_return=b+0x31e43;
 return {{"detached_callback",0x31d24,{0x52,0x8d,0x55,0xcc,0x52,0xff,0x50,0x08},HookKind::inline_hook,reinterpret_cast<void*>(first_entry)},
 {"detached_update_callback",0x31e3b,{0x52,0x8d,0x55,0xd0,0x52,0xff,0x50,0x08},HookKind::inline_hook,reinterpret_cast<void*>(second_entry)}};
}
}
