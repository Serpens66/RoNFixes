#pragma once
// Test-only native entry bridge; no runtime registration.
void* originalUpdate;std::uintptr_t nativeBase;unsigned entryCalls=0;bool recoverEntry=false;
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
 ++entryCalls;IncomingCallback owned{&arguments.callback};
 if(!recoverEntry){forwardUpdate(self,&arguments);return;}
 auto dispatcher=static_cast<unsigned char*>(self)+0x30;
 rf::multiplayer_text_codec::UpdateSubmission frame(dispatcher);
 auto recover=[&](long error){
  auto failure=frame.finish_failed();
  if(!failure.before_submission)return false;
  if(failure.token&&!rf::multiplayer_text_codec::cancel_native_update_registration(nativeBase,dispatcher,failure.token))return false;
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
 push ebp
 mov ebp,esp
 lea eax,[ebp+8]
 push eax
 push ecx
 call entryBody
 add esp,8
 pop ebp
 ret 48h
}}
