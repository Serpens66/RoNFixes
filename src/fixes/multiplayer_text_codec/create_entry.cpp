#include "create_entry.hpp"
#include <windows.h>
#include <intrin.h>
#include <stdexcept>
namespace rf::multiplayer_text_codec {
namespace {
void* originalCreate;std::uintptr_t nativeBase;
struct Frame {
 void* self;Frame* previous;bool recoverable=true,active=true;
 inline static thread_local Frame* current=nullptr;
 explicit Frame(void* p):self(p),previous(current){current=this;}
 ~Frame(){close();}
 void close()noexcept{if(active&&current==this){current=previous;active=false;}}
 bool claim()noexcept{if(!active||current!=this)return false;close();return recoverable;}
};
struct NativeCallback{unsigned char bytes[40];};
struct Arguments{unsigned words[6];NativeCallback callback;unsigned type;};
static_assert(sizeof(Arguments)==68);
// Native function owns its forwarded copy; retain the incoming object until recovery ends.
__declspec(naked)void forwardCreate(void*,Arguments*){__asm{
 push ebp
 mov ebp,esp
 push esi
 push edi
 sub esp,44h
 mov edi,esp
 mov esi,[ebp+12]
 mov ecx,6
 rep movsd
 mov dword ptr[esp+3ch],0
 mov eax,[ebp+12]
 mov edx,[eax+40h]
 mov [esp+40h],edx
 mov ecx,[eax+3ch]
 test ecx,ecx
 jz empty
 mov eax,[ecx]
 lea edx,[esp+18h]
 push edx
 call dword ptr[eax]
 mov [esp+3ch],eax
empty:
 mov ecx,[ebp+8]
 call dword ptr[originalCreate]
 pop edi
 pop esi
 pop ebp
 ret
}}
struct Incoming{void* object;~Incoming(){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0xa870)(object);}};
void __cdecl body(void* self,Arguments* args){
 Incoming incoming{&args->callback};Frame frame(self);
 auto recover=[&](long error){
  if(!frame.claim())return false; // Detach before notification can reenter Create.
  auto callable=*reinterpret_cast<void**>(args->callback.bytes+36);
  if(!callable)return false;
  auto table=*reinterpret_cast<void***>(callable);
  reinterpret_cast<void(__thiscall*)(void*,long*)>(table[2])(callable,&error);
  return true;
 };
 try{forwardCreate(self,args);}
 catch(const std::bad_alloc&){if(!recover(static_cast<long>(0x8007000eUL)))throw;}
 catch(const std::length_error&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
 catch(const std::range_error&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
 catch(const std::invalid_argument&){if(!recover(static_cast<long>(0x80070057UL)))throw;}
}
__declspec(naked)void entry(){__asm{
 cmp dword ptr[esp+44h],3
 jne passthrough
 push ebp
 mov ebp,esp
 lea eax,[ebp+8]
 push eax
 push ecx
 call body
 add esp,8
 pop ebp
 ret 44h
passthrough:
 jmp dword ptr[originalCreate]
}}
void disable(safetyhook::Context& c){
 // Chat bypasses this entry; never let nested chat disable an outer game frame.
 if(*reinterpret_cast<const unsigned*>(c.ebp+0x48)!=3)return;
 auto frame=Frame::current;
 if(frame&&frame->self==*reinterpret_cast<void**>(c.ebp-0x30))frame->recoverable=false;
}
}
std::vector<HookRequest> create_entry_hooks_at(std::uintptr_t base){
 if(!base||originalCreate||(nativeBase&&nativeBase!=base))throw std::logic_error("Create entry already prepared or invalid base");
 nativeBase=base;
 return {
  {"create_pre_submit_entry",0x31f20,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(&entry),&originalCreate},
  {"create_already_notifying",0x31fe1,{0x8b,0x4d,0x44,0xc7,0x45,0xd0,0xc9,0x56,0x23,0x89},HookKind::mid_hook,reinterpret_cast<void*>(&disable)},
  {"create_begin_registration",0x327bb,{0x8b,0x7d,0xec,0x8b,0xcf},HookKind::mid_hook,reinterpret_cast<void*>(&disable)}
 };
}
}
