#include "rejected_clear_self.hpp"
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
std::vector<HookRequest> rejected_clear_self_hooks_at(std::uintptr_t b){
 const unsigned char contract[]{0xc6,0x80,0x98,0x04,0,0,0,0xe8,0x93,0x1b,0,0};
 if(std::memcmp(reinterpret_cast<const void*>(b+0x377c1),contract,sizeof contract))
  throw std::runtime_error("Rejected ClearSelf callback contract differs");
 return_address=b+0x377cd;pop_address=b+0x39360;variant_destroy=b+0x26510;context_delete=b+0x864c6;
 // A call-site replacement preserves the original pending-flag clearing and EH state.
 return {{"rejected_clear_self_context",0x377c8,{contract+7,contract+12},HookKind::inline_hook,reinterpret_cast<void*>(entry)}};
}
}
