#include "update_entry.hpp"
#include "update_submission.hpp"
#include "native_update_registration.hpp"
#include <windows.h>
#include <intrin.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_text_codec {
namespace {
void* originalUpdate;std::uintptr_t nativeBase;RegistrationTap registrationTap{};CancellationTap cancellationTap{};
struct Environment {
 alignas(16) unsigned char floating[512];DWORD error=GetLastError();
 Environment(){_fxsave(floating);}~Environment(){SetLastError(error);_fxrstor(floating);}
};
struct NativeCallback {unsigned char bytes[40];};
struct NativeArguments {unsigned words[8];NativeCallback callback;};
static_assert(sizeof(NativeArguments)==72);
// Construct the forwarded native callable directly in its final argument slot.
// A byte copy would leave an inline callable pointing into the outer frame.
__declspec(naked)void forwardUpdate(void*,NativeArguments*){__asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 sub esp,48h
 mov edi,esp
 mov esi,[ebp+12]
 mov ecx,8
 rep movsd
 mov dword ptr[esp+44h],0
 mov eax,[ebp+12]
 mov ecx,[eax+44h]
 test ecx,ecx
 jz forward_empty
 mov eax,[ecx]
 lea edx,[esp+20h]
 push edx
 call dword ptr[eax]
 mov [esp+44h],eax
forward_empty:
 mov ecx,[ebp+8]
 call dword ptr[originalUpdate]
 pop edi
 pop esi
 pop ebp
 ret
}}
struct IncomingCallback {
 void* value;
 ~IncomingCallback(){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0xa870)(value);}
};
void __cdecl entryBody(void* self,NativeArguments* incoming){
 auto& arguments=*incoming;
 IncomingCallback owned{&arguments.callback};
 auto dispatcher=static_cast<unsigned char*>(self)+0x30;
 rf::multiplayer_text_codec::UpdateSubmission frame(dispatcher);
 auto recover=[&](long error){
  auto failure=frame.finish_failed();
  if(!failure.before_submission)return false;
  if(failure.token&&!rf::multiplayer_text_codec::cancel_native_update_registration(nativeBase,dispatcher,failure.token))return false;
  if(failure.token&&cancellationTap){
   Environment keep;
   cancellationTap(reinterpret_cast<std::uintptr_t>(dispatcher),reinterpret_cast<std::uintptr_t>(failure.token),error);
  }
  auto callable=*reinterpret_cast<void**>(arguments.callback.bytes+36);
  if(!callable)return false;
  auto table=*reinterpret_cast<void***>(callable);
  reinterpret_cast<void(__thiscall*)(void*,long*)>(table[2])(callable,&error);
  return true;
 };
 try{forwardUpdate(self,&arguments);}
 catch(const std::bad_alloc&){if(!recover(static_cast<long>(0x8007000eUL)))throw;}
 catch(const std::length_error&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
 catch(const std::range_error&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
 catch(const std::invalid_argument&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
}

// Keep the original argument storage. An aggregate C++ parameter may be copied
// by the compiler, invalidating native inline-callable self pointers.
__declspec(naked)void entryBridge(){__asm {
 cmp dword ptr[esp+20h],3
 jne entry_original
 push ebp
 mov ebp,esp
 lea eax,[ebp+8]
 push eax
 push ecx
 call entryBody
 add esp,8
 pop ebp
 ret 48h
entry_original:
 jmp dword ptr[originalUpdate]
}}


void notifying(safetyhook::Context& c){
 if(*reinterpret_cast<const std::uint32_t*>(c.ebx+0x24)!=3)return;
 Environment keep;
 // The ID-mismatch branch precedes dispatcher-local initialization. Use the
 // original this saved in the prologue; a throwing recipient is not a writer failure.
 auto self=*reinterpret_cast<std::uintptr_t*>(c.ebp-0x4fc);
 UpdateSubmission::notifying(reinterpret_cast<void*>(self+0x30));
}
void registered(safetyhook::Context& c){
 if(*reinterpret_cast<const std::uint32_t*>(c.ebx+0x24)!=3)return;
 Environment keep;
 UpdateSubmission::registered(*reinterpret_cast<void**>(c.ebp-0x530),reinterpret_cast<void*>(c.eax));
 if(registrationTap)registrationTap(*reinterpret_cast<std::uintptr_t*>(c.ebp-0x530),c.eax);
}
void submitting(safetyhook::Context& c){
 if(*reinterpret_cast<const std::uint32_t*>(c.ebx+0x24)!=3)return;
 Environment keep;
 UpdateSubmission::submitted(*reinterpret_cast<void**>(c.ebp-0x530));
}
}
std::vector<HookRequest> update_entry_hooks_at(std::uintptr_t base,RegistrationTap tap,CancellationTap cancelled){
 if(!base||originalUpdate||(nativeBase&&nativeBase!=base))throw std::logic_error("update entry already prepared or invalid base");
 nativeBase=base;registrationTap=tap;cancellationTap=cancelled;
 std::vector<std::uint8_t> sdkCall{0xff,0x15,0,0,0,0};
 const auto import=static_cast<std::uint32_t>(base+0x981d4);std::memcpy(sdkCall.data()+2,&import,4);
 return {
  {"update_pre_submit_entry",0x34880,{0x53,0x8b,0xdc,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(entryBridge),&originalUpdate},
  {"update_early_notifying",0x358aa,{0x8b,0x4b,0x4c,0xc7,0x45,0xe8,0xce,0x56,0x23,0x89},HookKind::mid_hook,reinterpret_cast<void*>(notifying)},
  {"update_pre_submit_registered",0x34ba3,{0x89,0x85,0xf0,0xfa,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(registered)},
  {"update_owner_submitting",0x352db,sdkCall,HookKind::mid_hook,reinterpret_cast<void*>(submitting)},
  {"update_member_submitting",0x35742,sdkCall,HookKind::mid_hook,reinterpret_cast<void*>(submitting)}
 };
}
}
