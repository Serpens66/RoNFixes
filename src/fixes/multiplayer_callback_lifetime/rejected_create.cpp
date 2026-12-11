#include "rejected_create.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_callback_lifetime {
namespace {
std::uintptr_t pop_address,variant_destroy,context_delete,return_address;
__declspec(naked)void destroy_variant(void*){__asm{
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
void* __fastcall pop_rejected(void* dispatcher,void*,void* key){
 auto context=reinterpret_cast<void*(__thiscall*)(void*,void*)>(pop_address)(dispatcher,key);
 if(context){
  // Immediate rejection transferred ownership out of the list; no event will own it.
  destroy_variant(context);
  reinterpret_cast<void(__cdecl*)(void*,unsigned)>(context_delete)(context,0x38);
 }
 return nullptr;
}
__declspec(naked)void entry(){__asm {push dword ptr[return_address]
 jmp pop_rejected}}
}
std::vector<HookRequest> rejected_create_hooks_at(std::uintptr_t b){
 const unsigned char contract[]{0xe8,0x49,0x6b,0,0,0x8b,0x4d,0x44,0x8b,0x85,0xe8,0xfd,0xff,0xff};
 if(std::memcmp(reinterpret_cast<const void*>(b+0x32812),contract,sizeof contract))
  throw std::runtime_error("Rejected Create callback contract differs");
 return_address=b+0x32817;pop_address=b+0x39360;variant_destroy=b+0x26510;context_delete=b+0x864c6;
 // A call-site replacement preserves the existing caller's notification and EH state.
 return {{"rejected_create_context",0x32812,{contract,contract+5},HookKind::inline_hook,reinterpret_cast<void*>(entry)}};
}
}
