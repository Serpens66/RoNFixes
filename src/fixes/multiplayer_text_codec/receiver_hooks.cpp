#include "receiver_hooks.hpp"
#include "receiver_array.hpp"
#include "native_cache_consume.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_text_codec {
namespace {
std::uintptr_t decoder,private_consumer,search_consumer,array_delete;
std::uintptr_t returns[8],native_base;bool consume_cache;ReceiverDecoder routed_decoder;
void release(void* p) noexcept {reinterpret_cast<void(__cdecl*)(void*)>(array_delete)(p);}
__declspec(naked) void* invoke_decoder(void*,const char**,const char**,unsigned){__asm {
 push ebp
 mov ebp,esp
 push dword ptr [ebp+20]
 push dword ptr [ebp+16]
 mov edx,[ebp+12]
 mov ecx,[ebp+8]
 call dword ptr [decoder]
 add esp,8
 pop ebp
 ret
}}
void* __cdecl guarded_decode(void* output,const char** keys,const char** values,unsigned count,unsigned site,std::uintptr_t frame,std::uintptr_t arguments){
 return with_receiver_array(values,release,[&]{
  return routed_decoder?routed_decoder(output,keys,values,count,site,frame,arguments):invoke_decoder(output,keys,values,count);
 });
}
__declspec(naked) void decode_entry(){__asm {
 push ebx
 push ebp
 push eax
 push dword ptr [esp+20]
 push dword ptr [esp+20]
 push edx
 push ecx
 call guarded_decode
 add esp,28
 ret
}}
void __cdecl guarded_private(void* self,void* output,void* values){
 with_receiver_array(values,release,[&]{
  if(consume_cache)consume_native_private_cache(native_base,self,output);
  else reinterpret_cast<void(__thiscall*)(void*,void*)>(private_consumer)(self,output);
 });
}
void* __cdecl guarded_search(void* self,void* output,void* values){
 return with_receiver_array(values,release,[&]{
  if(consume_cache)return consume_native_search_cache(native_base,self,output);
  return reinterpret_cast<void*(__thiscall*)(void*,void*)>(search_consumer)(self,output);
 });
}
__declspec(naked) void entry0(){__asm {
 mov eax,0
 push dword ptr [returns+0]
 jmp decode_entry
}}
__declspec(naked) void entry1(){__asm {
 mov eax,1
 push dword ptr [returns+4]
 jmp decode_entry
}}
__declspec(naked) void entry2(){__asm {
 mov eax,2
 push dword ptr [returns+8]
 jmp decode_entry
}}
__declspec(naked) void entry3(){__asm {
 mov eax,3
 push dword ptr [returns+12]
 jmp decode_entry
}}
__declspec(naked) void entry4(){__asm {
 push dword ptr [returns+16]
 push dword ptr [ebp-324h]
 push dword ptr [esp+8]
 push ecx
 call guarded_search
 add esp,12
 ret 4
}}
__declspec(naked) void entry5(){__asm {
 push dword ptr [returns+20]
 push dword ptr [ebp-324h]
 push dword ptr [esp+8]
 push ecx
 call guarded_private
 add esp,12
 ret 4
}}
__declspec(naked) void entry6(){__asm {
 push dword ptr [returns+24]
 push dword ptr [ebp-0a0h]
 push dword ptr [esp+8]
 push ecx
 call guarded_private
 add esp,12
 ret 4
}}
__declspec(naked) void entry7(){__asm {
 push dword ptr [returns+28]
 push dword ptr [ebp-98h]
 push dword ptr [esp+8]
 push ecx
 call guarded_search
 add esp,12
 ret 4
}}
}
bool receiver_supported(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> receiver_hooks_at(std::uintptr_t b,bool consume,ReceiverDecoder decode){
 const unsigned char move[]={0x55,0x8b,0xec,0x56,0x57,0x8b,0x7d,0x08,0x8b,0xf1,0x3b,0xf7};
 if(consume&&std::memcmp(reinterpret_cast<const void*>(b+0x10660),move,sizeof move))throw std::runtime_error("Receiver cache move contract differs");
 const unsigned char c0[]={0xe8,0xa5,0x2d,0x0,0x0,0x83,0xc4,0x8,0xc6,0x45,0xfc,0x5,0x8d,0x8d};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xc066),c0,sizeof c0))throw std::runtime_error("Receiver array contract 0 differs");
 const unsigned char c1[]={0xe8,0xc6,0x2c,0x0,0x0,0x83,0xc4,0x8,0x50,0x8d,0x8d,0x70,0xfe,0xff};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xc145),c1,sizeof c1))throw std::runtime_error("Receiver array contract 1 differs");
 const unsigned char c2[]={0xe8,0xa3,0x2,0x0,0x0,0x83,0xc4,0x8,0x50,0x8b,0xcf,0xc6,0x45,0xfc};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xeb68),c2,sizeof c2))throw std::runtime_error("Receiver array contract 2 differs");
 const unsigned char c3[]={0xe8,0xe6,0x1,0x0,0x0,0x83,0xc4,0x8,0xc6,0x45,0xfc,0x4,0x8d,0x8f};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xec25),c3,sizeof c3))throw std::runtime_error("Receiver array contract 3 differs");
 const unsigned char c4[]={0xe8,0x5b,0x46,0x0,0x0,0x8d,0x8d,0xb8,0xfc,0xff,0xff,0xc6,0x45,0xfc};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xc080),c4,sizeof c4))throw std::runtime_error("Receiver array contract 4 differs");
 const unsigned char c5[]={0xe8,0xd3,0xf2,0xff,0xff,0x8d,0x8d,0x94,0xfc,0xff,0xff,0xc6,0x45,0xfc};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xc158),c5,sizeof c5))throw std::runtime_error("Receiver array contract 5 differs");
 const unsigned char c6[]={0xe8,0xb4,0xc8,0xff,0xff,0x8d,0x8d,0x20,0xff,0xff,0xff,0xc6,0x45,0xfc};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xeb77),c6,sizeof c6))throw std::runtime_error("Receiver array contract 6 differs");
 const unsigned char c7[]={0xe8,0x9c,0x1a,0x0,0x0,0x8d,0x8d,0x20,0xff,0xff,0xff,0xc6,0x45,0xfc};
 if(std::memcmp(reinterpret_cast<const void*>(b+0xec3f),c7,sizeof c7))throw std::runtime_error("Receiver array contract 7 differs");
 // Bind only after every call-site contract has passed. Borrowed e58c is excluded.
 native_base=b;consume_cache=consume;routed_decoder=decode;
 decoder=b+0xee10;private_consumer=b+0xb430;search_consumer=b+0x106e0;array_delete=b+0x86811;
 returns[0]=b+0xc06b;
 returns[1]=b+0xc14a;
 returns[2]=b+0xeb6d;
 returns[3]=b+0xec2a;
 returns[4]=b+0xc085;
 returns[5]=b+0xc15d;
 returns[6]=b+0xeb7c;
 returns[7]=b+0xec44;
 return {
 {"receiver_array_0",0xc066,{c0,c0+5},HookKind::inline_hook,reinterpret_cast<void*>(entry0)},
 {"receiver_array_1",0xc145,{c1,c1+5},HookKind::inline_hook,reinterpret_cast<void*>(entry1)},
 {"receiver_array_2",0xeb68,{c2,c2+5},HookKind::inline_hook,reinterpret_cast<void*>(entry2)},
 {"receiver_array_3",0xec25,{c3,c3+5},HookKind::inline_hook,reinterpret_cast<void*>(entry3)},
 {"receiver_array_4",0xc080,{c4,c4+5},HookKind::inline_hook,reinterpret_cast<void*>(entry4)},
 {"receiver_array_5",0xc158,{c5,c5+5},HookKind::inline_hook,reinterpret_cast<void*>(entry5)},
 {"receiver_array_6",0xeb77,{c6,c6+5},HookKind::inline_hook,reinterpret_cast<void*>(entry6)},
 {"receiver_array_7",0xec3f,{c7,c7+5},HookKind::inline_hook,reinterpret_cast<void*>(entry7)},
 };
}
}
